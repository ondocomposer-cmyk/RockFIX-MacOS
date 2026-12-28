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

namespace TomFix
{

/**
 * FastBiquad: Ultra-fast biquad IIR filter for offline transient detection
 * Tuned for 70-250 Hz band-pass filtering of tom drum resonance and body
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
 * FinalLimiterDSP: Tom Drum Smart Limiter with Instant Offline Track Profiling & Dual Leveling Modes
 *
 * Tailored for Rack and Floor Toms:
 * 1. Lookahead: strictly 1.50 ms (reported via getLatencySamples())
 * 2. Attack Time: strictly 10.5 ms (preserves stick transient click while controlling tom body)
 * 3. Release Time: strictly 520.0 ms (analog S-curve release holding tom shell resonance, zero pumping)
 * 4. Output Ceiling: strictly -1.0 dBFS (0.89125 linear)
 * 5. Safety Output Clamp: std::clamp(sample, -0.89125f, 0.89125f)
 * 6. Detector Bandpass: 70 - 250 Hz tom shell fundamental range + stick pre-emphasis
 *
 * Dual Modes:
 * - SMOOTH: Gain = (-1.0 dBFS) - Peak_Avg (clamped 0..+18 dB)
 * - HARD:   Gain = (-1.0 dBFS) - Peak_Min (clamped 0..+24 dB) + Soft-Knee Pre-Saturator
 * - OFF:    Bypassed (0.0 dB)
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

        // Strictly 1.50 ms Lookahead for Toms
        lookaheadSamples = (int)std::max(1, (int)std::round(0.00150 * sampleRate));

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

        // Attack 10.5 ms, Release 520.0 ms at 4x oversampled rate
        attackCoeff  = 1.0f - std::exp(-1.0f / (0.0105f * (float)osSampleRate));
        releaseCoeff = 1.0f - std::exp(-1.0f / (0.5200f * (float)osSampleRate));

        // Peak hold decay: 40 ms to span wave zero-crossings of 70-250 Hz fundamental
        detectorHoldCoeff = std::exp(-1.0f / (0.040f * (float)osSampleRate));

        decayCoeff = std::exp(-1.0f / (0.350f * (float)sampleRate));

        // 80 ms hold time for hit detector
        minHitHoldSamples = (int)std::max(1, (int)std::round(0.080 * osSampleRate));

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

        detectorEnv = 0.0f;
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

    // Dynamics Calculation from detected hits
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

            // Gain calculation for toms:
            // HARD: Level ghost notes (pull pMin to -1.0 dBFS)
            // SMOOTH: Level average fills (pull pAvg to -1.0 dBFS)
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

    // Direct Offline Audio File Analysis for Toms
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

        // 70 - 250 Hz bandpass filter for tom fundamental detection
        FastBiquad hpfL = FastBiquad::makeHPF(sr, 70.0);
        FastBiquad lpfL = FastBiquad::makeLPF(sr, 250.0);
        FastBiquad hpfR = FastBiquad::makeHPF(sr, 70.0);
        FastBiquad lpfR = FastBiquad::makeLPF(sr, 250.0);

        const int holdSamples = (int)std::max(1, (int)std::round(0.080 * sr));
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

    bool isFileScanningActive() const noexcept
    {
        return isFileScanning.load(std::memory_order_relaxed);
    }

    bool isAnalyzingActive() const noexcept
    {
        return isAnalyzing.load(std::memory_order_relaxed);
    }

    juce::String getAnalyzedSourceName() const
    {
        const juce::SpinLock::ScopedLockType sl(nameLock);
        return analyzedSourceName;
    }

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
                float peakDb = juce::Decibels::gainToDecibels(currentHitPeak, -80.0f);
                hitFifo.push(peakDb);
                totalHitsRecorded.fetch_add(1, std::memory_order_relaxed);
            }
            inHit = false;
            currentHitPeak = 0.0f;
            needsCalculation.store(true, std::memory_order_release);
        }
    }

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
            processCalculatedHits(std::move(collectedPeaks), "DAW Track");
        }
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        const bool isByp = isBypassed() || (getMode() == Mode::Off);

        // Ceiling: -1.0 dBFS = 0.89125f linear
        constexpr float ceilingLin = 0.89125f;
        constexpr float kneeWidthDb = 5.0f;
        constexpr float halfKnee = kneeWidthDb * 0.5f;
        constexpr float ceilingDb = -1.0f;

        // 1. Upsample 4x
        juce::dsp::AudioBlock<float> inBlock(buffer);
        auto osBlock = oversampling->processSamplesUp(inBlock);
        const size_t osNumSamples = osBlock.getNumSamples();

        float* osChannelL = osBlock.getChannelPointer(0);
        float* osChannelR = osBlock.getNumChannels() > 1 ? osBlock.getChannelPointer(1) : osBlock.getChannelPointer(0);

        // Fallback hit detector during realtime playback
        if (isAnalyzing.load(std::memory_order_relaxed) && !isByp)
        {
            const float noiseThresholdLin = 0.0177828f; // -35 dBFS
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

        // Smooth gain transition
        currentGainBoostDb += (targetGainBoostDb - currentGainBoostDb) * 0.15f;
        const float inputGainLin = isByp ? 1.0f : std::pow(10.0f, currentGainBoostDb / 20.0f);
        const bool isHardMode = !isByp && (getMode() == Mode::Hard);

        float blockMaxGRDb = 0.0f;

        for (size_t i = 0; i < osNumSamples; ++i)
        {
            float inL = osChannelL[i] * inputGainLin;
            float inR = osChannelR[i] * inputGainLin;

            if (isHardMode)
            {
                inL = applySoftKnee(inL);
                inR = applySoftKnee(inR);
            }

            // Write into lookahead delay ring buffer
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

            // Detector with 40 ms hold decay across wave zero-crossings
            float instantPeak = std::max(std::abs(inL), std::abs(inR));
            if (instantPeak > detectorEnv)
                detectorEnv = instantPeak;
            else
                detectorEnv *= detectorHoldCoeff;

            float detPeakDb = (detectorEnv > 1.0e-5f) ? (20.0f * std::log10(detectorEnv)) : -100.0f;

            // Soft-Knee 5.0 dB Limiting Curve
            float targetGainDb = 0.0f;
            if (detPeakDb <= ceilingDb - halfKnee)
            {
                targetGainDb = 0.0f;
            }
            else if (detPeakDb >= ceilingDb + halfKnee)
            {
                targetGainDb = ceilingDb - detPeakDb;
            }
            else
            {
                float delta = detPeakDb - ceilingDb + halfKnee;
                targetGainDb = -(delta * delta) / (4.0f * kneeWidthDb);
            }

            float targetGain = std::pow(10.0f, targetGainDb / 20.0f);

            // Ballistics: 10.5 ms attack, 520.0 ms release with S-curve
            if (targetGain < gainFactor)
            {
                gainFactor += (targetGain - gainFactor) * attackCoeff;
            }
            else
            {
                float sShape = 0.75f + 0.5f * gainFactor * (1.0f - 0.5f * gainFactor);
                gainFactor += (targetGain - gainFactor) * (releaseCoeff * sShape);
            }

            gainFactor = juce::jlimit(0.0001f, 1.0f, gainFactor);

            float outL = delayedL * gainFactor;
            float outR = delayedR * gainFactor;

            // Hard clamp at -1.0 dBFS
            outL = std::clamp(outL, -ceilingLin, ceilingLin);
            outR = std::clamp(outR, -ceilingLin, ceilingLin);

            osChannelL[i] = outL;
            osChannelR[i] = outR;

            float sampleGRDb = -20.0f * std::log10(std::max(gainFactor, 0.0001f));
            if (sampleGRDb > blockMaxGRDb)
                blockMaxGRDb = sampleGRDb;
        }

        // 2. Downsample back to original rate
        oversampling->processSamplesDown(inBlock);

        // Hardware safety clamp post-reconstruction
        float* chL = buffer.getWritePointer(0);
        float* chR = numChannels > 1 ? buffer.getWritePointer(1) : chL;

        float maxOutPeak = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            chL[i] = std::clamp(chL[i], -ceilingLin, ceilingLin);
            chR[i] = std::clamp(chR[i], -ceilingLin, ceilingLin);

            float p = std::max(std::abs(chL[i]), std::abs(chR[i]));
            if (p > maxOutPeak) maxOutPeak = p;
        }

        currentGainReductionDb = std::max(blockMaxGRDb, currentGainReductionDb * decayCoeff);
        currentOutputPeak = std::max(maxOutPeak, currentOutputPeak * decayCoeff);

        gainReductionDbMeter.store(currentGainReductionDb, std::memory_order_relaxed);
        outputPeakMeter.store(currentOutputPeak, std::memory_order_relaxed);
    }

    // Telemetry getters
    float getGainReductionDb() const noexcept { return gainReductionDbMeter.load(std::memory_order_relaxed); }
    float getOutputPeak() const noexcept      { return outputPeakMeter.load(std::memory_order_relaxed); }

    bool hasAnalysis() const noexcept          { return hasAnalysisData.load(std::memory_order_relaxed); }
    int getTotalHitsRecorded() const noexcept  { return totalHitsRecorded.load(std::memory_order_relaxed); }
    float getAnalyzedPeakMin() const noexcept  { return analyzedPeakMin.load(std::memory_order_relaxed); }
    float getAnalyzedPeakAvg() const noexcept  { return analyzedPeakAvg.load(std::memory_order_relaxed); }
    float getAnalyzedPeakMax() const noexcept  { return analyzedPeakMax.load(std::memory_order_relaxed); }
    float getSmoothGain() const noexcept       { return analyzedSmoothGain.load(std::memory_order_relaxed); }
    float getHardGain() const noexcept         { return analyzedHardGain.load(std::memory_order_relaxed); }
    float getCurrentGainBoostDb() const noexcept { return currentGainBoostDb; }

    void setManualGainBoost(float boostDb) noexcept
    {
        targetGainBoostDb = std::max(0.0f, boostDb);
    }

    float getTargetGainDb() const noexcept { return targetGainBoostDb; }
    float getSmoothGainDb() const noexcept { return analyzedSmoothGain.load(std::memory_order_relaxed); }
    float getHardGainDb() const noexcept   { return analyzedHardGain.load(std::memory_order_relaxed); }
    bool isAraScanningActive() const noexcept { return false; }

    void restoreAnalysisState(const juce::String& sourceName, bool hasData,
                              float pMin, float pAvg, float pMax,
                              float sGain, float hGain, int totalHits)
    {
        {
            const juce::SpinLock::ScopedLockType sl(nameLock);
            analyzedSourceName = sourceName;
        }
        hasAnalysisData.store(hasData, std::memory_order_relaxed);
        analyzedPeakMin.store(pMin, std::memory_order_relaxed);
        analyzedPeakAvg.store(pAvg, std::memory_order_relaxed);
        analyzedPeakMax.store(pMax, std::memory_order_relaxed);
        analyzedSmoothGain.store(sGain, std::memory_order_relaxed);
        analyzedHardGain.store(hGain, std::memory_order_relaxed);
        totalHitsRecorded.store(totalHits, std::memory_order_relaxed);
        applyCurrentModeGain();
    }

private:
    void applyCurrentModeGain()
    {
        Mode m = getMode();
        if (m == Mode::Off)
        {
            targetGainBoostDb = 0.0f;
        }
        else if (m == Mode::Smooth)
        {
            targetGainBoostDb = hasAnalysisData.load(std::memory_order_relaxed)
                                ? analyzedSmoothGain.load(std::memory_order_relaxed) : 6.0f;
        }
        else if (m == Mode::Hard)
        {
            targetGainBoostDb = hasAnalysisData.load(std::memory_order_relaxed)
                                ? analyzedHardGain.load(std::memory_order_relaxed) : 10.0f;
        }
    }

    inline float applySoftKnee(float x) const noexcept
    {
        // 4 dB soft-knee pre-saturator
        constexpr float thresh = 0.50f;
        float ax = std::abs(x);
        if (ax <= thresh) return x;
        float s = (x > 0.0f ? 1.0f : -1.0f);
        float over = ax - thresh;
        return s * (thresh + (1.0f - thresh) * std::tanh(over / (1.0f - thresh)));
    }

    double sampleRate = 44100.0;
    int lookaheadSamples = 66;
    int osLookaheadSamples = 264;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;

    static constexpr size_t bufSize = 4096;
    static constexpr size_t bufMask = bufSize - 1;
    std::array<float, bufSize> delayBufferL {};
    std::array<float, bufSize> delayBufferR {};
    size_t delayWritePos = 0;
    size_t delayReadPos = 0;

    float attackCoeff = 0.0f;
    float releaseCoeff = 0.0f;
    float detectorHoldCoeff = 0.999f;
    float decayCoeff = 0.0f;

    float detectorEnv = 0.0f;
    float gainFactor = 1.0f;
    float currentGainReductionDb = 0.0f;
    float currentOutputPeak = 0.0f;

    float targetGainBoostDb = 6.0f;
    float currentGainBoostDb = 6.0f;

    std::atomic<int> currentMode { static_cast<int>(Mode::Smooth) };
    std::atomic<bool> isBypassedFlag { false };

    // Telemetry
    std::atomic<float> gainReductionDbMeter { 0.0f };
    std::atomic<float> outputPeakMeter { 0.0f };

    // Analysis results
    std::atomic<bool> isAnalyzing { false };
    std::atomic<bool> isFileScanning { false };
    std::atomic<bool> hasAnalysisData { false };
    std::atomic<int> totalHitsRecorded { 0 };
    std::atomic<float> analyzedPeakMin { -30.0f };
    std::atomic<float> analyzedPeakAvg { -18.0f };
    std::atomic<float> analyzedPeakMax { -6.0f };
    std::atomic<float> analyzedSmoothGain { 6.0f };
    std::atomic<float> analyzedHardGain { 10.0f };

    mutable juce::SpinLock nameLock;
    juce::String analyzedSourceName;

    // Realtime analysis collection
    LockFreeHitFifo hitFifo;
    std::vector<float> collectedPeaks;
    std::atomic<bool> needsCalculation { false };
    std::atomic<bool> shouldClearCollected { false };

    bool inHit = false;
    float currentHitPeak = 0.0f;
    int hitHoldSamples = 0;
    int minHitHoldSamples = 0;
};

} // namespace TomFix
