#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <array>
#include <vector>

namespace SnareFix
{

/**
 * FastBiquad: Ultra-fast biquad IIR filter for offline transient detection
 * Used for 160-360 Hz band-pass filtering of snare fundamental body
 */
struct FastBiquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float s1 = 0.0f, s2 = 0.0f;

    void reset() noexcept { s1 = 0.0f; s2 = 0.0f; }

    static FastBiquad makeHPF(double sr, double freq, double q = 0.7071) noexcept
    {
        FastBiquad f;
        double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
        double cosw0 = std::cos(w0);
        double sinw0 = std::sin(w0);
        double alpha = sinw0 / (2.0 * q);
        double a0 = 1.0 + alpha;
        f.b0 = (float)(((1.0 + cosw0) / 2.0) / a0);
        f.b1 = (float)(-(1.0 + cosw0) / a0);
        f.b2 = (float)(((1.0 + cosw0) / 2.0) / a0);
        f.a1 = (float)(-2.0 * cosw0 / a0);
        f.a2 = (float)((1.0 - alpha) / a0);
        return f;
    }

    static FastBiquad makeLPF(double sr, double freq, double q = 0.7071) noexcept
    {
        FastBiquad f;
        double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
        double cosw0 = std::cos(w0);
        double sinw0 = std::sin(w0);
        double alpha = sinw0 / (2.0 * q);
        double a0 = 1.0 + alpha;
        f.b0 = (float)(((1.0 - cosw0) / 2.0) / a0);
        f.b1 = (float)((1.0 - cosw0) / a0);
        f.b2 = (float)(((1.0 - cosw0) / 2.0) / a0);
        f.a1 = (float)(-2.0 * cosw0 / a0);
        f.a2 = (float)((1.0 - alpha) / a0);
        return f;
    }

    inline float process(float in) noexcept
    {
        float out = b0 * in + s1;
        s1 = b1 * in - a1 * out + s2;
        s2 = b2 * in - a2 * out;
        return out;
    }
};

/**
 * LockFreeHitFifo: Wait-free lock-free single-producer single-consumer FIFO
 * Used for real-time fallback hit detection from audio thread to UI thread.
 */
struct LockFreeHitFifo
{
    static constexpr size_t Capacity = 4096;
    std::array<float, Capacity> buffer {};
    std::atomic<size_t> writeIdx { 0 };
    std::atomic<size_t> readIdx { 0 };

    void push(float peakDb) noexcept
    {
        size_t w = writeIdx.load(std::memory_order_relaxed);
        size_t r = readIdx.load(std::memory_order_relaxed);
        if (w - r < Capacity)
        {
            buffer[w % Capacity] = peakDb;
            writeIdx.store(w + 1, std::memory_order_release);
        }
    }

    bool pop(float& outVal) noexcept
    {
        size_t r = readIdx.load(std::memory_order_relaxed);
        size_t w = writeIdx.load(std::memory_order_acquire);
        if (r < w)
        {
            outVal = buffer[r % Capacity];
            readIdx.store(r + 1, std::memory_order_release);
            return true;
        }
        return false;
    }

    void reset() noexcept
    {
        writeIdx.store(0, std::memory_order_relaxed);
        readIdx.store(0, std::memory_order_relaxed);
    }
};

/**
 * FinalLimiterDSP: Kick Drum Smart Limiter with ARA2 Instant Offline Track Profiling & Dual Leveling Modes
 *
 * Core Hardcoded Specs (FabFilter Pro-L 2 Kick It SM character):
 * 1. Lookahead: strictly 0.740 ms (reported via getLatencySamples())
 * 2. Attack Time: strictly 30.28 ms (preserves 2-4 kHz beater click punch intact)
 * 3. Release Time: strictly 213.9 ms (analog S-curve release holding kick body sustain)
 * 4. Output Ceiling: strictly -1.0 dBFS (0.89125 linear)
 * 5. Safety Output Clamp: std::clamp(sample, -0.8912509f, 0.8912509f) post-interpolator
 *
 * Dual Modes:
 * - SMOOTH: Gain = (-1.0 dBFS) - Peak_Avg (clamped 0..+12 dB)
 * - HARD:   Gain = (-1.0 dBFS) - Peak_Min (clamped 0..+18 dB) + Soft-Knee Pre-Saturator (tanh)
 *
 * Default unanalyzed mode: Smooth, Gain = +6.0 dB.
 */
class FinalLimiterDSP
{
public:
    enum class Mode : int
    {
        Smooth = 0,
        Hard   = 1,
        Off    = 2
    };

    FinalLimiterDSP() = default;

    void prepare(double sr, int samplesPerBlock)
    {
        sampleRate = sr > 0.0 ? sr : 44100.0;

        // Strictly 0.740 ms Lookahead
        lookaheadSamples = (int)std::max(1, (int)std::round(0.000740 * sampleRate));

        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = (juce::uint32)std::max(4096, samplesPerBlock * 2);
        spec.numChannels = 2;

        // 4x Oversampling for True Peak intersample detection
        oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
            2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false);
        oversampling->initProcessing((size_t)spec.maximumBlockSize);
        oversampling->reset();

        double osSampleRate = sampleRate * 4.0;
        osLookaheadSamples = lookaheadSamples * 4;

        // Attack 30.28 ms, Release 213.9 ms
        attackCoeff = 1.0f - std::exp(-1.0f / (0.03028f * (float)osSampleRate));
        releaseCoeff = 1.0f - std::exp(-1.0f / (0.2139f * (float)osSampleRate));
        decayCoeff = std::exp(-1.0f / (0.350f * (float)sampleRate));

        // 60 ms hold time for hit detector
        minHitHoldSamples = (int)std::max(1, (int)std::round(0.060 * osSampleRate));

        reset();
    }

    void reset()
    {
        if (oversampling != nullptr)
            oversampling->reset();

        delayBufferL.fill(0.0f);
        delayBufferR.fill(0.0f);
        delayReadPos = 0;
        delayWritePos = (size_t)osLookaheadSamples;

        envelope = 0.0f;
        gainFactor = 1.0f;
        currentGainReductionDb = 0.0f;
        currentOutputPeak = 0.0f;

        gainReductionDbMeter.store(0.0f, std::memory_order_relaxed);
        outputPeakMeter.store(0.0f, std::memory_order_relaxed);

        inHit = false;
        currentHitPeak = 0.0f;
        hitHoldSamples = 0;
    }

    int getLatencySamples() const noexcept { return lookaheadSamples; }

    void setBypassed(bool b) noexcept { isBypassedFlag.store(b, std::memory_order_release); }
    bool isBypassed() const noexcept { return isBypassedFlag.load(std::memory_order_relaxed); }

    void setMode(Mode m) noexcept
    {
        currentMode.store(static_cast<int>(m), std::memory_order_release);
        applyCurrentModeGain();
    }

    Mode getMode() const noexcept
    {
        return static_cast<Mode>(currentMode.load(std::memory_order_relaxed));
    }

#if JucePlugin_Enable_ARA
    /**
     * analyzeOfflineARA: Fast Offline Kick Transient Detector via ARA2
     *
     * Scans all audio clips in blocks of 4096 samples on background thread.
     * Uses 45-85 Hz IIR Band-Pass filter to isolate kick drum fundamental energy.
     * Detects local peaks > -35.0 dBFS with 60 ms hold time.
     * Calculates 5th, 50th, and 95th percentiles to determine ideal SMOOTH and HARD gains.
     */
    void analyzeOfflineARA(const std::vector<juce::ARAAudioSource*>& sources)
    {
        isAnalyzing.store(true, std::memory_order_release);
        isAraScanning.store(true, std::memory_order_release);

        std::vector<float> hits;
        hits.reserve(4096);

        const int blockSize = 4096;
        juce::AudioBuffer<float> blockBuf(2, blockSize);

        for (auto* source : sources)
        {
            if (source == nullptr)
                continue;

            const double sr = source->getSampleRate() > 0.0 ? source->getSampleRate() : (sampleRate > 0.0 ? sampleRate : 44100.0);
            const int channels = std::max(1, (int)source->getChannelCount());
            const int64_t totalSamples = source->getSampleCount();

            if (totalSamples <= 0)
                continue;

            FastBiquad hpfL = FastBiquad::makeHPF(sr, 160.0);
            FastBiquad lpfL = FastBiquad::makeLPF(sr, 360.0);
            FastBiquad hpfR = FastBiquad::makeHPF(sr, 160.0);
            FastBiquad lpfR = FastBiquad::makeLPF(sr, 360.0);

            const int holdSamples = (int)std::max(1, (int)std::round(0.060 * sr));
            const float noiseThresh = 0.0177828f; // -35.0 dBFS linear

            bool hitActive = false;
            float currentPeak = 0.0f;
            int holdCountdown = 0;

            // Strategy 1: juce::ARAAudioSourceReader
            std::unique_ptr<juce::ARAAudioSourceReader> juceReader;
            if (source->isSampleAccessEnabled())
            {
                juceReader = std::make_unique<juce::ARAAudioSourceReader>(source);
            }

            // Strategy 2: direct ARA::PlugIn::HostAudioReader
            std::unique_ptr<ARA::PlugIn::HostAudioReader> hostReader;
            if (juceReader == nullptr || !juceReader->isValid())
            {
                try {
                    hostReader = std::make_unique<ARA::PlugIn::HostAudioReader>(source, false);
                } catch (...) {}
            }

            int64_t samplePos = 0;
            while (samplePos < totalSamples)
            {
                int numToRead = (int)std::min<int64_t>(blockSize, totalSamples - samplePos);
                blockBuf.clear();

                bool readSuccess = false;
                if (juceReader != nullptr && juceReader->isValid())
                {
                    readSuccess = juceReader->read(&blockBuf, 0, numToRead, samplePos, true, channels > 1);
                }

                if (!readSuccess && hostReader != nullptr)
                {
                    float* ptrs[2] = { blockBuf.getWritePointer(0), channels > 1 ? blockBuf.getWritePointer(1) : blockBuf.getWritePointer(0) };
                    readSuccess = hostReader->readAudioSamples(samplePos, numToRead, (void* const*)ptrs);
                }

                if (!readSuccess)
                    break;

                const float* lData = blockBuf.getReadPointer(0);
                const float* rData = channels > 1 ? blockBuf.getReadPointer(1) : lData;

                for (int i = 0; i < numToRead; ++i)
                {
                    float filteredL = lpfL.process(hpfL.process(lData[i]));
                    float filteredR = lpfR.process(hpfR.process(rData[i]));
                    float samplePeak = std::max(std::abs(filteredL), std::abs(filteredR));

                    if (samplePeak > noiseThresh)
                    {
                        if (!hitActive)
                        {
                            hitActive = true;
                            currentPeak = samplePeak;
                            holdCountdown = holdSamples;
                        }
                        else
                        {
                            if (samplePeak > currentPeak)
                                currentPeak = samplePeak;
                            holdCountdown = holdSamples;
                        }
                    }
                    else if (hitActive)
                    {
                        if (--holdCountdown <= 0)
                        {
                            float peakDb = juce::Decibels::gainToDecibels(currentPeak, -80.0f);
                            hits.push_back(peakDb);
                            hitActive = false;
                            currentPeak = 0.0f;
                        }
                    }
                }
                samplePos += numToRead;
            }

            if (hitActive && currentPeak > noiseThresh)
            {
                hits.push_back(juce::Decibels::gainToDecibels(currentPeak, -80.0f));
            }
        }

        processCalculatedHits(std::move(hits), "ARA2 Track Region FX");
        isAraScanning.store(false, std::memory_order_release);
        isAnalyzing.store(false, std::memory_order_release);
    }

    void triggerARAAnalysisAsync(std::vector<juce::ARAAudioSource*> sources)
    {
        isAnalyzing.store(true, std::memory_order_release);
        isAraScanning.store(true, std::memory_order_release);
        juce::Thread::launch([this, s = std::move(sources)]() mutable {
            analyzeOfflineARA(s);
        });
    }

    bool isAraScanningActive() const noexcept
    {
        return isAraScanning.load(std::memory_order_relaxed);
    }
#else
    bool isAraScanningActive() const noexcept { return false; }
#endif

    // Uncapped Dynamics Calculation from detected hits
    void processCalculatedHits(std::vector<float> hits, const juce::String& sourceName = {})
    {
        if (!hits.empty())
        {
            std::sort(hits.begin(), hits.end());
            const size_t n = hits.size();

            size_t idx5  = (size_t)std::clamp((int)std::round(0.05f * (float)(n - 1)), 0, (int)n - 1);
            size_t idx50 = (size_t)std::clamp((int)std::round(0.50f * (float)(n - 1)), 0, (int)n - 1);
            size_t idx95 = (size_t)std::clamp((int)std::round(0.95f * (float)(n - 1)), 0, (int)n - 1);

            float pMin = hits[idx5];
            float pAvg = hits[idx50];
            float pMax = hits[idx95];

            // Gain calculated dynamically from difference between quiet/loud and average/loud:
            // HARD: Difference between loud and quiet hit (Pmax - Pmin)
            // SMOOTH: Difference between loud and average hit (Pmax - Pavg)
            // If the audio track was recorded low (Pmax < -1.0 dBFS), ensure hits reach -1.0 dBFS ceiling:
            // hGain = max(0, max(Pmax - Pmin, -1.0 - Pmin))
            // sGain = max(0, max(Pmax - Pavg, -1.0 - Pavg))
            // Absolutely NO upper dB restrictions (no 12 dB or 18 dB clamp)!
            float sGain = std::max(0.0f, std::max(pMax - pAvg, -1.0f - pAvg));
            float hGain = std::max(0.0f, std::max(pMax - pMin, -1.0f - pMin));

            analyzedPeakMin.store(pMin, std::memory_order_relaxed);
            analyzedPeakAvg.store(pAvg, std::memory_order_relaxed);
            analyzedPeakMax.store(pMax, std::memory_order_relaxed);
            analyzedSmoothGain.store(sGain, std::memory_order_relaxed);
            analyzedHardGain.store(hGain, std::memory_order_relaxed);
            totalHitsRecorded.store((int)n, std::memory_order_relaxed);

            {
                const juce::SpinLock::ScopedLockType sl(nameLock);
                analyzedSourceName = sourceName;
            }

            hasAnalysisData.store(true, std::memory_order_release);
            applyCurrentModeGain();
        }
        else
        {
            totalHitsRecorded.store(0, std::memory_order_relaxed);
            hasAnalysisData.store(false, std::memory_order_release);
        }
    }

    // Direct Offline Audio File Analysis (No DAW playback required)
    bool analyzeAudioFile(const juce::File& file)
    {
        if (!file.existsAsFile())
            return false;

        isAnalyzing.store(true, std::memory_order_release);
        isFileScanning.store(true, std::memory_order_release);

        juce::AudioFormatManager formatMgr;
        formatMgr.registerBasicFormats();

        std::unique_ptr<juce::AudioFormatReader> reader(formatMgr.createReaderFor(file));
        if (reader == nullptr)
        {
            isFileScanning.store(false, std::memory_order_release);
            isAnalyzing.store(false, std::memory_order_release);
            return false;
        }

        const double sr = reader->sampleRate > 0.0 ? reader->sampleRate : (sampleRate > 0.0 ? sampleRate : 44100.0);
        const int channels = std::max(1, (int)reader->numChannels);
        const int64_t totalSamples = reader->lengthInSamples;

        if (totalSamples <= 0)
        {
            isFileScanning.store(false, std::memory_order_release);
            isAnalyzing.store(false, std::memory_order_release);
            return false;
        }

        FastBiquad hpfL = FastBiquad::makeHPF(sr, 160.0);
        FastBiquad lpfL = FastBiquad::makeLPF(sr, 360.0);
        FastBiquad hpfR = FastBiquad::makeHPF(sr, 160.0);
        FastBiquad lpfR = FastBiquad::makeLPF(sr, 360.0);

        const int holdSamples = (int)std::max(1, (int)std::round(0.060 * sr));
        const float noiseThresh = 0.0177828f; // -35.0 dBFS linear

        bool hitActive = false;
        float currentPeak = 0.0f;
        int holdCountdown = 0;

        const int blockSize = 4096;
        juce::AudioBuffer<float> blockBuf(std::max(1, channels), blockSize);

        std::vector<float> hits;
        hits.reserve(8192);

        int64_t samplePos = 0;
        while (samplePos < totalSamples)
        {
            int numToRead = (int)std::min<int64_t>(blockSize, totalSamples - samplePos);
            blockBuf.clear();

            if (!reader->read(&blockBuf, 0, numToRead, samplePos, true, channels > 1))
                break;

            const float* lData = blockBuf.getReadPointer(0);
            const float* rData = channels > 1 ? blockBuf.getReadPointer(1) : lData;

            for (int i = 0; i < numToRead; ++i)
            {
                float filteredL = lpfL.process(hpfL.process(lData[i]));
                float filteredR = lpfR.process(hpfR.process(rData[i]));
                float samplePeak = std::max(std::abs(filteredL), std::abs(filteredR));

                if (samplePeak > noiseThresh)
                {
                    if (!hitActive)
                    {
                        hitActive = true;
                        currentPeak = samplePeak;
                        holdCountdown = holdSamples;
                    }
                    else
                    {
                        if (samplePeak > currentPeak)
                            currentPeak = samplePeak;
                        holdCountdown = holdSamples;
                    }
                }
                else if (hitActive)
                {
                    if (--holdCountdown <= 0)
                    {
                        hits.push_back(juce::Decibels::gainToDecibels(currentPeak, -80.0f));
                        hitActive = false;
                        currentPeak = 0.0f;
                    }
                }
            }
            samplePos += numToRead;
        }

        if (hitActive && currentPeak > noiseThresh)
        {
            hits.push_back(juce::Decibels::gainToDecibels(currentPeak, -80.0f));
        }

        processCalculatedHits(std::move(hits), file.getFileName());

        isFileScanning.store(false, std::memory_order_release);
        isAnalyzing.store(false, std::memory_order_release);
        return true;
    }

    void triggerAudioFileAnalysisAsync(juce::File file)
    {
        isAnalyzing.store(true, std::memory_order_release);
        isFileScanning.store(true, std::memory_order_release);
        juce::Thread::launch([this, f = std::move(file)]() {
            analyzeAudioFile(f);
        });
    }

    static juce::File findLikelyKickAudioFile()
    {
        juce::File cwDir("C:\\Cakewalk Projects");
        if (cwDir.isDirectory())
        {
            juce::Array<juce::File> foundFiles;
            cwDir.findChildFiles(foundFiles, juce::File::findFiles, true, "*KICK ALL*.wav");
            if (!foundFiles.isEmpty())
            {
                juce::File latestFile = foundFiles[0];
                auto latestTime = latestFile.getLastModificationTime();
                for (int i = 1; i < foundFiles.size(); ++i)
                {
                    auto t = foundFiles[i].getLastModificationTime();
                    if (t > latestTime)
                    {
                        latestTime = t;
                        latestFile = foundFiles[i];
                    }
                }
                return latestFile;
            }

            cwDir.findChildFiles(foundFiles, juce::File::findFiles, true, "*kick*.wav");
            if (!foundFiles.isEmpty())
            {
                juce::File latestFile = foundFiles[0];
                auto latestTime = latestFile.getLastModificationTime();
                for (int i = 1; i < foundFiles.size(); ++i)
                {
                    auto t = foundFiles[i].getLastModificationTime();
                    if (t > latestTime)
                    {
                        latestTime = t;
                        latestFile = foundFiles[i];
                    }
                }
                return latestFile;
            }
        }
        return {};
    }

    bool isFileScanningActive() const noexcept
    {
        return isFileScanning.load(std::memory_order_relaxed);
    }

    juce::String getAnalyzedSourceName() const
    {
        const juce::SpinLock::ScopedLockType sl(nameLock);
        return analyzedSourceName;
    }

    // Realtime analysis fallback (when running without ARA)
    void startAnalysis() noexcept
    {
        hitFifo.reset();
        totalHitsRecorded.store(0, std::memory_order_relaxed);
        inHit = false;
        currentHitPeak = 0.0f;
        hasAnalysisData.store(false, std::memory_order_relaxed);
        shouldClearCollected.store(true, std::memory_order_release);
        isAnalyzing.store(true, std::memory_order_release);
    }

    void stopAnalysis() noexcept
    {
        if (isAnalyzing.exchange(false, std::memory_order_acq_rel))
        {
            if (inHit && currentHitPeak > 0.0177828f)
            {
                hitFifo.push(juce::Decibels::gainToDecibels(currentHitPeak, -80.0f));
                totalHitsRecorded.fetch_add(1, std::memory_order_relaxed);
                inHit = false;
                currentHitPeak = 0.0f;
            }
            needsCalculation.store(true, std::memory_order_release);
        }
    }

    bool isAnalyzingActive() const noexcept
    {
        return isAnalyzing.load(std::memory_order_relaxed);
    }

    int getTotalHitsRecorded() const noexcept
    {
        return totalHitsRecorded.load(std::memory_order_relaxed);
    }

    bool hasAnalysis() const noexcept
    {
        return hasAnalysisData.load(std::memory_order_relaxed);
    }

    float getAnalyzedPeakMin() const noexcept { return analyzedPeakMin.load(std::memory_order_relaxed); }
    float getAnalyzedPeakAvg() const noexcept { return analyzedPeakAvg.load(std::memory_order_relaxed); }
    float getAnalyzedPeakMax() const noexcept { return analyzedPeakMax.load(std::memory_order_relaxed); }
    float getSmoothGainDb() const noexcept   { return analyzedSmoothGain.load(std::memory_order_relaxed); }
    float getHardGainDb() const noexcept     { return analyzedHardGain.load(std::memory_order_relaxed); }
    float getTargetGainDb() const noexcept   { return targetGainBoostDb; }

    float getGainReductionDb() const noexcept { return gainReductionDbMeter.load(std::memory_order_relaxed); }
    float getOutputPeak() const noexcept      { return outputPeakMeter.load(std::memory_order_relaxed); }

    // Call from UI timer thread to safely process collected hits from lock-free FIFO during realtime mode
    void updateAnalysisFromUI()
    {
        if (shouldClearCollected.exchange(false, std::memory_order_acq_rel))
        {
            collectedPeaks.clear();
        }

        float p = 0.0f;
        while (hitFifo.pop(p))
        {
            collectedPeaks.push_back(p);
        }

        if (needsCalculation.exchange(false, std::memory_order_acq_rel))
        {
            processCalculatedHits(std::move(collectedPeaks), "DAW Playback");
        }
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        const bool isByp = isBypassed() || (getMode() == Mode::Off);

        // Internal Oversampled Ceiling: -1.5 dBFS (0.8413951 linear)
        const float internalCeilingLin = 0.8413951f;

        // 1. Upsample 4x
        juce::dsp::AudioBlock<float> inBlock(buffer);
        auto osBlock = oversampling->processSamplesUp(inBlock);
        const size_t osNumSamples = osBlock.getNumSamples();

        float* osChannelL = osBlock.getChannelPointer(0);
        float* osChannelR = osBlock.getNumChannels() > 1 ? osBlock.getChannelPointer(1) : osBlock.getChannelPointer(0);

        // Hit Detection during Realtime ANALYZE TRACK mode (fallback)
        if (isAnalyzing.load(std::memory_order_relaxed) && !isByp)
        {
            const float noiseThresholdLin = 0.0177828f; // -35.0 dBFS
            for (size_t i = 0; i < osNumSamples; ++i)
            {
                float s = std::max(std::abs(osChannelL[i]), std::abs(osChannelR[i]));
                if (s > noiseThresholdLin)
                {
                    if (!inHit)
                    {
                        inHit = true;
                        currentHitPeak = s;
                        hitHoldSamples = minHitHoldSamples;
                    }
                    else
                    {
                        if (s > currentHitPeak)
                            currentHitPeak = s;
                        hitHoldSamples = minHitHoldSamples;
                    }
                }
                else if (inHit)
                {
                    if (--hitHoldSamples <= 0)
                    {
                        float peakDb = juce::Decibels::gainToDecibels(currentHitPeak, -80.0f);
                        hitFifo.push(peakDb);
                        totalHitsRecorded.fetch_add(1, std::memory_order_relaxed);
                        inHit = false;
                        currentHitPeak = 0.0f;
                    }
                }
            }
        }

        // Smooth parameter transition for zero zipper noise
        currentGainBoostDb += (targetGainBoostDb - currentGainBoostDb) * 0.15f;
        const float inputGainLin = isByp ? 1.0f : std::pow(10.0f, currentGainBoostDb / 20.0f);
        const bool isHardMode = !isByp && (getMode() == Mode::Hard);

        float blockMaxGRDb = 0.0f;

        for (size_t i = 0; i < osNumSamples; ++i)
        {
            // Input Gain Booster (+0...+18 dB)
            float inL = osChannelL[i] * inputGainLin;
            float inR = osChannelR[i] * inputGainLin;

            // In HARD mode: Anti-Distortion Soft-Knee Saturator (4 dB soft knee)
            if (isHardMode)
            {
                inL = applySoftKnee(inL);
                inR = applySoftKnee(inR);
            }

            // Circular Ring Buffer (Lookahead Delay: 0.740 ms)
            delayBufferL[delayWritePos] = inL;
            delayBufferR[delayWritePos] = inR;

            float delayedL = delayBufferL[delayReadPos];
            float delayedR = delayBufferR[delayReadPos];

            delayWritePos = (delayWritePos + 1) & bufMask;
            delayReadPos  = (delayReadPos  + 1) & bufMask;

            if (isByp)
            {
                osChannelL[i] = delayedL;
                osChannelR[i] = delayedR;
                continue;
            }

            // Sidechain Peak Follower
            float peak = std::max(std::abs(inL), std::abs(inR));
            envelope = peak;

            // Gain Reduction Calculator (Target Ceiling)
            float targetGain = 1.0f;
            if (peak > internalCeilingLin)
                targetGain = internalCeilingLin / peak;

            // Analog Ballistics: Attack 30.28 ms, Release 213.9 ms with S-shaped curve
            if (targetGain < gainFactor)
            {
                gainFactor += (targetGain - gainFactor) * attackCoeff;
            }
            else
            {
                // Smooth analog S-curve release: gentle at deep compression, natural recovery
                float sShape = 0.75f + 0.5f * gainFactor * (1.0f - 0.5f * gainFactor);
                gainFactor += (targetGain - gainFactor) * (releaseCoeff * sShape);
            }

            gainFactor = juce::jlimit(0.0001f, 1.0f, gainFactor);

            // Gain Attenuation on delayed audio
            float outL = delayedL * gainFactor;
            float outR = delayedR * gainFactor;

            // Safety limit inside oversampling domain
            outL = juce::jlimit(-internalCeilingLin, internalCeilingLin, outL);
            outR = juce::jlimit(-internalCeilingLin, internalCeilingLin, outR);

            osChannelL[i] = outL;
            osChannelR[i] = outR;

            float sampleGRDb = -20.0f * std::log10(std::max(gainFactor, 0.0001f));
            blockMaxGRDb = std::max(blockMaxGRDb, sampleGRDb);
        }

        // 2. Downsample 4x back to native sample rate
        oversampling->processSamplesDown(inBlock);

        // 3. Final Safety Sample-Clipper strictly at -1.0 dBFS (0.8912509 linear)
        const float finalCeilingLin = 0.8912509f;
        float blockMaxOut = 0.0f;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* chData = buffer.getWritePointer(ch);
            for (int s = 0; s < numSamples; ++s)
            {
                if (!isByp)
                    chData[s] = std::clamp(chData[s], -finalCeilingLin, finalCeilingLin);
                blockMaxOut = std::max(blockMaxOut, std::abs(chData[s]));
            }
        }

        // 4. Telemetry update with smooth ballistic decay (~220 ms)
        if (isByp)
        {
            gainReductionDbMeter.store(0.0f, std::memory_order_relaxed);
        }
        else
        {
            const float blockDecay = std::exp(-((float)numSamples) / (0.220f * (float)sampleRate));
            if (blockMaxGRDb > currentGainReductionDb)
                currentGainReductionDb = blockMaxGRDb;
            else
                currentGainReductionDb *= blockDecay;
            gainReductionDbMeter.store(currentGainReductionDb, std::memory_order_relaxed);
        }

        const float blockDecay = std::exp(-((float)numSamples) / (0.220f * (float)sampleRate));
        if (blockMaxOut > currentOutputPeak)
            currentOutputPeak = blockMaxOut;
        else
            currentOutputPeak *= blockDecay;

        outputPeakMeter.store(currentOutputPeak, std::memory_order_relaxed);
    }

private:
    // Anti-Distortion Soft-Knee Saturator for HARD mode
    // Smooth C1 transition above -5.5 dBFS (4 dB knee below ceiling)
    static inline float applySoftKnee(float x) noexcept
    {
        const float kneeStart = 0.531f; // 4 dB below ceiling
        const float absX = std::abs(x);
        if (absX <= kneeStart)
            return x;

        const float sign = x < 0.0f ? -1.0f : 1.0f;
        const float diff = absX - kneeStart;
        const float headroom = 1.0f - kneeStart;
        float saturated = kneeStart + headroom * std::tanh(diff / headroom);
        return saturated * sign;
    }

    void applyCurrentModeGain() noexcept
    {
        Mode m = getMode();
        if (m == Mode::Off)
        {
            targetGainBoostDb = 0.0f;
            return;
        }

        if (hasAnalysisData.load(std::memory_order_relaxed))
        {
            if (m == Mode::Smooth)
                targetGainBoostDb = analyzedSmoothGain.load(std::memory_order_relaxed);
            else
                targetGainBoostDb = analyzedHardGain.load(std::memory_order_relaxed);
        }
        else
        {
            // Default unanalyzed mode: Smooth +6.0 dB, Hard +12.0 dB
            if (m == Mode::Smooth)
                targetGainBoostDb = 6.0f;
            else
                targetGainBoostDb = 12.0f;
        }
    }

    static constexpr size_t MaxDelaySize = 8192;
    static constexpr size_t bufMask = MaxDelaySize - 1;

    double sampleRate = 44100.0;
    int lookaheadSamples = 33;
    int osLookaheadSamples = 132;

    float targetGainBoostDb = 6.0f; // Default 6.0 dB
    float currentGainBoostDb = 6.0f;

    float attackCoeff = 0.01f;
    float releaseCoeff = 0.001f;
    float decayCoeff = 0.99f;

    float envelope = 0.0f;
    float gainFactor = 1.0f;

    // Static ring buffers for sample-by-sample lookahead delay
    std::array<float, MaxDelaySize> delayBufferL {};
    std::array<float, MaxDelaySize> delayBufferR {};
    size_t delayWritePos = 0;
    size_t delayReadPos = 0;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;

    float currentGainReductionDb = 0.0f;
    float currentOutputPeak = 0.0f;

    std::atomic<float> gainReductionDbMeter { 0.0f };
    std::atomic<float> outputPeakMeter { 0.0f };

    std::atomic<bool> isBypassedFlag { false };

    // Mode: 0 = Smooth, 1 = Hard, 2 = Off
    std::atomic<int> currentMode { static_cast<int>(Mode::Off) };

    // Analysis State
    std::atomic<bool> isAnalyzing { false };
    std::atomic<bool> isAraScanning { false };
    std::atomic<bool> isFileScanning { false };
    std::atomic<bool> needsCalculation { false };
    std::atomic<bool> shouldClearCollected { false };
    std::atomic<bool> hasAnalysisData { false };
    std::atomic<int> totalHitsRecorded { 0 };

    mutable juce::SpinLock nameLock;
    juce::String analyzedSourceName;

    std::atomic<float> analyzedPeakMin { -18.0f };
    std::atomic<float> analyzedPeakAvg { -8.0f };
    std::atomic<float> analyzedPeakMax { -2.0f };
    std::atomic<float> analyzedSmoothGain { 6.0f };
    std::atomic<float> analyzedHardGain { 12.0f };

    // Audio thread transient hit tracking (fallback)
    bool inHit = false;
    float currentHitPeak = 0.0f;
    int hitHoldSamples = 0;
    int minHitHoldSamples = 10000;

    LockFreeHitFifo hitFifo;
    std::vector<float> collectedPeaks;
};

} // namespace SnareFix
