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

namespace HatFix
{

/**
 * FastBiquad: Ultra-fast biquad IIR filter
 * Used for 3 kHz - 12 kHz bandpass filtering in transient detection,
 * as well as sidechain filtering for the dynamic de-esser.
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

    static FastBiquad makeBPF(double sr, double freq, double q = 1.0) noexcept
    {
        FastBiquad f;
        double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
        double cosw0 = std::cos(w0);
        double sinw0 = std::sin(w0);
        double alpha = sinw0 / (2.0 * q);
        double a0 = 1.0 + alpha;
        f.b0 = (float)(alpha / a0);
        f.b1 = 0.0f;
        f.b2 = (float)(-alpha / a0);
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
 * PeakingFilter: Parametric Peaking/Dip Biquad Filter for Dynamic De-Esser (4–7 kHz)
 * Audio EQ Cookbook implementation: exactly 0 dB (transparent wire) when not cutting.
 */
struct PeakingFilter
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float s1 = 0.0f, s2 = 0.0f;
    float currentGainDb = 0.0f;

    void reset() noexcept
    {
        s1 = 0.0f;
        s2 = 0.0f;
        currentGainDb = 0.0f;
        b0 = 1.0f; b1 = 0.0f; b2 = 0.0f;
        a1 = 0.0f; a2 = 0.0f;
    }

    void setCoefficients(double sr, double freq, double q, float gainDb) noexcept
    {
        currentGainDb = gainDb;
        if (std::abs(gainDb) < 0.05f)
        {
            b0 = 1.0f; b1 = 0.0f; b2 = 0.0f;
            a1 = 0.0f; a2 = 0.0f;
            return;
        }

        double A = std::pow(10.0, (double)gainDb / 40.0);
        double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
        double cosw0 = std::cos(w0);
        double sinw0 = std::sin(w0);
        double alpha = sinw0 / (2.0 * q);
        double a0 = 1.0 + alpha / A;

        b0 = (float)((1.0 + alpha * A) / a0);
        b1 = (float)((-2.0 * cosw0) / a0);
        b2 = (float)((1.0 - alpha * A) / a0);
        a1 = (float)((-2.0 * cosw0) / a0);
        a2 = (float)((1.0 - alpha / A) / a0);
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
 * TransientShaper: Tames sharp, piercing stick-on-metal transient clicks (-1.5 to -3 dB)
 * Leaves the body, tone and sizzle of the cymbal 100% natural and untouched.
 */
struct TransientShaper
{
    float fastEnv[2] = { 0.0f, 0.0f };
    float slowEnv[2] = { 0.0f, 0.0f };
    float fastAtt = 0.0f, fastRel = 0.0f;
    float slowAtt = 0.0f, slowRel = 0.0f;

    void prepare(double sr)
    {
        // Fast envelope detector: 0.4 ms attack, 12 ms release
        fastAtt = 1.0f - std::exp(-1.0f / (0.0004f * (float)sr));
        fastRel = 1.0f - std::exp(-1.0f / (0.0120f * (float)sr));

        // Slow body envelope: 15 ms attack, 40 ms release
        slowAtt = 1.0f - std::exp(-1.0f / (0.0150f * (float)sr));
        slowRel = 1.0f - std::exp(-1.0f / (0.0400f * (float)sr));

        reset();
    }

    void reset()
    {
        fastEnv[0] = fastEnv[1] = 0.0f;
        slowEnv[0] = slowEnv[1] = 0.0f;
    }

    inline float processSample(int ch, float x)
    {
        float absX = std::abs(x);

        if (absX > fastEnv[ch])
            fastEnv[ch] += (absX - fastEnv[ch]) * fastAtt;
        else
            fastEnv[ch] += (absX - fastEnv[ch]) * fastRel;

        if (absX > slowEnv[ch])
            slowEnv[ch] += (absX - slowEnv[ch]) * slowAtt;
        else
            slowEnv[ch] += (absX - slowEnv[ch]) * slowRel;

        // Difference identifies the piercing stick transient spike
        float diff = std::max(0.0f, fastEnv[ch] - slowEnv[ch]);
        float ratio = diff / (fastEnv[ch] + 1e-4f);

        // Tames attack spikes cleanly by -2.0 dB (-1.5 ... -3 dB)
        float attCutDb = 0.0f;
        if (ratio > 0.15f)
        {
            float normRatio = std::min(1.0f, (ratio - 0.15f) / 0.45f);
            attCutDb = 2.0f * normRatio;
        }

        float gain = juce::Decibels::decibelsToGain(-attCutDb);
        return x * gain;
    }
};

/**
 * LockFreeHitFifo: Wait-free lock-free single-producer single-consumer FIFO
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
 * FinalLimiterDSP: 4-Stage Studio Hi-Hat Leveling & Stabilization Chain
 *
 * 1. Fast VCA / Optical Compressor:
 *    - Ratio: 2.5:1 (transparent bus compressor style)
 *    - Attack: 15.0 ms (preserves stick snap without smearing)
 *    - Release: 75.0 ms (fast return before next 16th note)
 *    - Delicate compression: 2 to 4 dB max reduction
 *    - Sidechain HPF: 120 Hz
 * 2. Transient Shaper:
 *    - Tames piercing stick-on-metal impact peaks by -2.0 dB (-1.5 ... -3 dB)
 * 3. Dynamic EQ / High-Frequency De-Esser (4–7 kHz):
 *    - Centered at 5500 Hz, Q = 1.0
 *    - Suppresses harsh metallic resonance up to -3.5 dB on aggressive hits;
 *      leaves spectrum 100% open on softer hits.
 * 4. Clip-Gain / Offline File Analysis:
 *    - Profiles audio files in 3–12 kHz band, detects all hit peaks,
 *      and normalizes hit-to-hit variance.
 * Output Safety: -1.0 dBFS True Peak ceiling.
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

    void prepare(double sr, int /*samplesPerBlock*/)
    {
        sampleRate = sr > 0.0 ? sr : 44100.0;

        // Lookahead: strictly 1.0 ms
        lookaheadSamples = (int)std::max(1, (int)std::round(0.0010 * sampleRate));

        // 1. VCA Compressor Ballistics: 15.0 ms Attack, 75.0 ms Release
        vcaAttackCoeff = 1.0f - std::exp(-1.0f / (0.0150f * (float)sampleRate));
        vcaReleaseCoeff = 1.0f - std::exp(-1.0f / (0.0750f * (float)sampleRate));

        // Sidechain HPF 120 Hz (1-pole)
        scHpfCoeff = std::exp(-2.0f * juce::MathConstants<float>::pi * 120.0f / (float)sampleRate);

        decayCoeff = std::exp(-1.0f / (0.120f * (float)sampleRate));
        minHitHoldSamples = (int)std::max(1, (int)std::round(0.035 * sampleRate));

        // 2. Transient Shaper
        transientShaper.prepare(sampleRate);

        // 3. Dynamic De-Esser (4–7 kHz)
        deEsserBPF[0] = FastBiquad::makeBPF(sampleRate, 5500.0, 1.0);
        deEsserBPF[1] = FastBiquad::makeBPF(sampleRate, 5500.0, 1.0);
        deEsserFilter[0].reset();
        deEsserFilter[1].reset();
        deEsserFilter[0].setCoefficients(sampleRate, 5500.0, 1.0, 0.0f);
        deEsserFilter[1].setCoefficients(sampleRate, 5500.0, 1.0, 0.0f);

        deEsserAttCoeff = 1.0f - std::exp(-1.0f / (0.0015f * (float)sampleRate)); // 1.5 ms
        deEsserRelCoeff = 1.0f - std::exp(-1.0f / (0.0400f * (float)sampleRate)); // 40 ms

        reset();
    }

    void reset()
    {
        for (auto& ch : delayBuffer) ch.fill(0.0f);
        delayWritePos = 0;

        scHpfState[0] = scHpfState[1] = 0.0f;
        vcaEnvelopeDb = -100.0f;
        currentGainReductionDb = 0.0f;
        currentOutputPeak = 0.0f;

        hatPeakTracker = 0.05f;
        smoothedPeakDb = -20.0f;

        gainReductionDbMeter.store(0.0f, std::memory_order_relaxed);
        outputPeakMeter.store(0.0f, std::memory_order_relaxed);

        transientShaper.reset();

        deEsserBPF[0].reset();
        deEsserBPF[1].reset();
        deEsserFilter[0].reset();
        deEsserFilter[1].reset();
        deEsserFilter[0].setCoefficients(sampleRate, 5500.0, 1.0, 0.0f);
        deEsserFilter[1].setCoefficients(sampleRate, 5500.0, 1.0, 0.0f);
        deEsserEnv[0] = deEsserEnv[1] = 0.0f;

        clipGainSmoothed = 1.0f;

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
        applyCurrentMode();
    }

    Mode getMode() const noexcept
    {
        return static_cast<Mode>(currentMode.load(std::memory_order_relaxed));
    }

    void setLevelPercent(float pct) noexcept
    {
        targetLevelPercent = std::clamp(pct, 0.0f, 100.0f);
    }

    float getLevelPercent() const noexcept { return targetLevelPercent; }

    // Dynamics Calculation from offline analysis (Clip-Gain per Hit)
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

            analyzedPeakMin.store(pMin, std::memory_order_relaxed);
            analyzedPeakAvg.store(pAvg, std::memory_order_relaxed);
            analyzedPeakMax.store(pMax, std::memory_order_relaxed);
            totalHitsRecorded.store((int)n, std::memory_order_relaxed);

            {
                const juce::SpinLock::ScopedLockType sl(nameLock);
                analyzedSourceName = sourceName;
            }

            hasAnalysisData.store(true, std::memory_order_release);
            applyCurrentMode();
        }
        else
        {
            totalHitsRecorded.store(0, std::memory_order_relaxed);
            hasAnalysisData.store(false, std::memory_order_release);
        }
    }

    // Direct Offline Audio File Analysis for Hi-Hats (Bandpass 3 kHz - 12 kHz)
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

        // 3000 - 12000 Hz bandpass filter for hi-hat detection (rejects kick/snare bleed)
        FastBiquad hpfL = FastBiquad::makeHPF(sr, 3000.0);
        FastBiquad lpfL = FastBiquad::makeLPF(sr, 12000.0);
        FastBiquad hpfR = FastBiquad::makeHPF(sr, 3000.0);
        FastBiquad lpfR = FastBiquad::makeLPF(sr, 12000.0);

        const int holdSamples = (int)std::max(1, (int)std::round(0.035 * sr));
        const float noiseThresh = 0.010f; // -40.0 dBFS linear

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

    bool isFileScanningActive() const noexcept { return isFileScanning.load(std::memory_order_relaxed); }
    bool isAnalyzingActive() const noexcept { return isAnalyzing.load(std::memory_order_relaxed); }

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
            if (inHit && currentHitPeak > 0.010f)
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

        if (isByp)
        {
            currentGainReductionDb *= decayCoeff;
            gainReductionDbMeter.store(currentGainReductionDb, std::memory_order_relaxed);

            float peak = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
                peak = std::max(peak, buffer.getMagnitude(ch, 0, numSamples));
            currentOutputPeak = currentOutputPeak * decayCoeff + peak * (1.0f - decayCoeff);
            outputPeakMeter.store(currentOutputPeak, std::memory_order_relaxed);
            return;
        }

        // Real-time tracking of signal peak
        float blockMaxIn = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            blockMaxIn = std::max(blockMaxIn, buffer.getMagnitude(ch, 0, numSamples));

        if (blockMaxIn > hatPeakTracker)
            hatPeakTracker = blockMaxIn;
        else
            hatPeakTracker = hatPeakTracker * decayCoeff;

        hatPeakTracker = std::max(0.005f, hatPeakTracker);
        float instantPeakDb = juce::Decibels::gainToDecibels(hatPeakTracker, -60.0f);
        smoothedPeakDb = smoothedPeakDb * 0.95f + instantPeakDb * 0.05f;

        // 4. Clip-Gain evening out based on offline file profile
        float clipGainTarget = 1.0f;
        if (hasAnalysis())
        {
            float targetAvgDb = analyzedPeakAvg.load(std::memory_order_relaxed);
            float diffDb = targetAvgDb - smoothedPeakDb;
            // Gentle leveling within +/- 2.5 dB
            float clampDiffDb = std::clamp(diffDb * 0.40f, -2.5f, 2.5f);
            clipGainTarget = juce::Decibels::decibelsToGain(clampDiffDb);
        }

        // 1. Fast VCA Compressor target reduction (delicate 2 - 4 dB GR)
        // Ratio 2.5:1 -> slope = (1 - 1/2.5) = 0.60
        constexpr float ratioSlope = 0.60f;
        constexpr float kneeWidthDb = 3.5f;
        constexpr float halfKnee = kneeWidthDb * 0.5f;
        const float targetMaxGR = 3.0f; // Delicate studio standard (2 to 4 dB max)

        float effectiveThresholdDb = smoothedPeakDb - (targetMaxGR / ratioSlope) - 0.5f;
        float makeupGainLin = juce::Decibels::decibelsToGain(targetMaxGR * 0.50f);

        // Hardware safety ceiling: -1.0 dBFS = 0.89125f linear
        constexpr float ceilingLin = 0.89125f;

        float maxBlockGRDb = 0.0f;
        float maxBlockOutPeak = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            clipGainSmoothed = clipGainSmoothed * 0.999f + clipGainTarget * 0.001f;

            float inL = buffer.getSample(0, i) * clipGainSmoothed;
            float inR = (numChannels > 1 ? buffer.getSample(1, i) : inL) * clipGainSmoothed;

            // -------------------------------------------------------------
            // Stage 2: Transient Shaper (Tames piercing stick transients by -2 dB)
            // -------------------------------------------------------------
            inL = transientShaper.processSample(0, inL);
            inR = transientShaper.processSample(1, inR);

            // -------------------------------------------------------------
            // Stage 3: Dynamic EQ / De-Esser (4–7 kHz at 5.5 kHz)
            // -------------------------------------------------------------
            float deEssMono = 0.5f * (inL + inR);
            float hfBp = deEsserBPF[0].process(deEssMono);
            float absBp = std::abs(hfBp);

            if (absBp > deEsserEnv[0])
                deEsserEnv[0] += (absBp - deEsserEnv[0]) * deEsserAttCoeff;
            else
                deEsserEnv[0] += (absBp - deEsserEnv[0]) * deEsserRelCoeff;

            float hfDb = juce::Decibels::gainToDecibels(std::max(1e-5f, deEsserEnv[0]), -80.0f);
            float deEsserThreshDb = -22.0f;
            float deEsserCutDb = 0.0f;

            if (hfDb > deEsserThreshDb)
            {
                // Soft reduction up to -3.5 dB on aggressive metallic ringing
                float over = hfDb - deEsserThreshDb;
                deEsserCutDb = -std::min(3.5f, over * 0.35f);
            }

            // Update peaking dip filter
            if ((i & 7) == 0) // Every 8 samples for smooth, ultra-low CPU update
            {
                deEsserFilter[0].setCoefficients(sampleRate, 5500.0, 1.0, deEsserCutDb);
                deEsserFilter[1].setCoefficients(sampleRate, 5500.0, 1.0, deEsserCutDb);
            }

            inL = deEsserFilter[0].process(inL);
            inR = deEsserFilter[1].process(inR);

            // -------------------------------------------------------------
            // Stage 1: Fast VCA Compressor (Ratio 2.5:1, Attack 15ms, Release 75ms)
            // -------------------------------------------------------------
            float monoIn = std::max(std::abs(inL), std::abs(inR));

            // Sidechain 120 Hz High-Pass Filter (rejects low bleed from kick/snare)
            scHpfState[0] = scHpfCoeff * scHpfState[0] + (1.0f - scHpfCoeff) * monoIn;
            float scFiltered = std::abs(monoIn - scHpfState[0]);
            float scDb = juce::Decibels::gainToDecibels(std::max(1e-5f, scFiltered), -80.0f);

            if (scDb > vcaEnvelopeDb)
                vcaEnvelopeDb += (scDb - vcaEnvelopeDb) * vcaAttackCoeff;
            else
                vcaEnvelopeDb += (scDb - vcaEnvelopeDb) * vcaReleaseCoeff;

            float overDb = vcaEnvelopeDb - effectiveThresholdDb;
            float grDb = 0.0f;

            if (overDb > halfKnee)
            {
                grDb = ratioSlope * overDb;
            }
            else if (overDb > -halfKnee)
            {
                float x = overDb + halfKnee;
                grDb = ratioSlope * (x * x / (2.0f * kneeWidthDb));
            }

            grDb = std::clamp(grDb, 0.0f, 3.5f); // Delicate 2–4 dB reduction
            if (grDb > maxBlockGRDb)
                maxBlockGRDb = grDb;

            float vcaGainLin = juce::Decibels::decibelsToGain(-grDb) * makeupGainLin;

            // Delayed audio signal from 1.0 ms lookahead buffer
            size_t readPos = (delayWritePos + delayBuffer[0].size() - (size_t)lookaheadSamples) % delayBuffer[0].size();
            float delayedL = delayBuffer[0][readPos];
            float delayedR = delayBuffer[1][readPos];

            delayBuffer[0][delayWritePos] = inL;
            delayBuffer[1][delayWritePos] = inR;
            delayWritePos = (delayWritePos + 1) % delayBuffer[0].size();

            float outL = delayedL * vcaGainLin;
            float outR = delayedR * vcaGainLin;

            // Hardware safety clamp at -1.0 dBFS
            outL = std::clamp(outL, -ceilingLin, ceilingLin);
            outR = std::clamp(outR, -ceilingLin, ceilingLin);

            buffer.setSample(0, i, outL);
            if (numChannels > 1)
                buffer.setSample(1, i, outR);

            float outPeak = std::max(std::abs(outL), std::abs(outR));
            if (outPeak > maxBlockOutPeak)
                maxBlockOutPeak = outPeak;
        }

        currentGainReductionDb = currentGainReductionDb * 0.70f + maxBlockGRDb * 0.30f;
        gainReductionDbMeter.store(currentGainReductionDb, std::memory_order_relaxed);

        currentOutputPeak = currentOutputPeak * decayCoeff + maxBlockOutPeak * (1.0f - decayCoeff);
        outputPeakMeter.store(currentOutputPeak, std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept { return gainReductionDbMeter.load(std::memory_order_relaxed); }
    float getOutputPeak() const noexcept { return outputPeakMeter.load(std::memory_order_relaxed); }
    float getOutputPeakDb() const noexcept
    {
        return juce::Decibels::gainToDecibels(std::max(1e-5f, getOutputPeak()), -80.0f);
    }

    bool hasAnalysis() const noexcept { return hasAnalysisData.load(std::memory_order_relaxed); }
    int getTotalHits() const noexcept { return totalHitsRecorded.load(std::memory_order_relaxed); }
    float getPeakMinDb() const noexcept { return analyzedPeakMin.load(std::memory_order_relaxed); }
    float getPeakAvgDb() const noexcept { return analyzedPeakAvg.load(std::memory_order_relaxed); }
    float getPeakMaxDb() const noexcept { return analyzedPeakMax.load(std::memory_order_relaxed); }

private:
    void applyCurrentMode()
    {
        Mode m = getMode();
        if (m == Mode::Off)
        {
            targetLevelPercent = 0.0f;
        }
        else if (m == Mode::Smooth)
        {
            targetLevelPercent = 50.0f;
        }
        else if (m == Mode::Hard)
        {
            targetLevelPercent = 100.0f;
        }
    }

    double sampleRate = 44100.0;
    int lookaheadSamples = 44; // 1.0 ms

    std::array<std::array<float, 2048>, 2> delayBuffer {};
    size_t delayWritePos = 0;

    // 1. Fast VCA Compressor
    float vcaAttackCoeff = 0.05f;
    float vcaReleaseCoeff = 0.001f;
    float scHpfCoeff = 0.98f;
    float scHpfState[2] = { 0.0f, 0.0f };
    float vcaEnvelopeDb = -100.0f;

    // 2. Transient Shaper
    TransientShaper transientShaper;

    // 3. Dynamic De-Esser (4–7 kHz)
    FastBiquad deEsserBPF[2];
    PeakingFilter deEsserFilter[2];
    float deEsserEnv[2] = { 0.0f, 0.0f };
    float deEsserAttCoeff = 0.05f;
    float deEsserRelCoeff = 0.001f;

    // 4. Clip-Gain Leveler
    float clipGainSmoothed = 1.0f;

    float decayCoeff = 0.95f;
    float targetLevelPercent = 50.0f;
    float hatPeakTracker = 0.05f;
    float smoothedPeakDb = -20.0f;

    std::atomic<bool> isBypassedFlag { false };
    std::atomic<int>  currentMode { static_cast<int>(Mode::Smooth) };

    std::atomic<float> gainReductionDbMeter { 0.0f };
    std::atomic<float> outputPeakMeter { 0.0f };
    float currentGainReductionDb = 0.0f;
    float currentOutputPeak = 0.0f;

    // Profiler & Detection Data
    std::atomic<bool>  hasAnalysisData { false };
    std::atomic<int>   totalHitsRecorded { 0 };
    std::atomic<float> analyzedPeakMin { -30.0f };
    std::atomic<float> analyzedPeakAvg { -18.0f };
    std::atomic<float> analyzedPeakMax { -6.0f };

    juce::SpinLock nameLock;
    juce::String analyzedSourceName;

    std::atomic<bool> isAnalyzing { false };
    std::atomic<bool> isFileScanning { false };
    std::atomic<bool> shouldClearCollected { false };
    std::atomic<bool> needsCalculation { false };

    LockFreeHitFifo hitFifo;
    std::vector<float> collectedPeaks;

    bool inHit = false;
    float currentHitPeak = 0.0f;
    int hitHoldSamples = 0;
    int minHitHoldSamples = 100;
};

} // namespace HatFix
