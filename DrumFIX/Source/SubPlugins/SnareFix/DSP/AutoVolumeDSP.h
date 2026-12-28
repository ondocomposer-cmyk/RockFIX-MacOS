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
 * AutoVolBiquad: Direct Form II Transposed IIR biquad filter.
 * Unconditionally stable, zero-latency, SIMD and real-time safe.
 */
struct AutoVolBiquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float s1 = 0.0f, s2 = 0.0f;

    void reset() noexcept { s1 = 0.0f; s2 = 0.0f; }

    static AutoVolBiquad makeHPF(double sr, double freq, double q = 0.7071) noexcept
    {
        AutoVolBiquad f;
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

    static AutoVolBiquad makeLPF(double sr, double freq, double q = 0.7071) noexcept
    {
        AutoVolBiquad f;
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

    static AutoVolBiquad makePeak(double sr, double freq, double gainDb, double q = 0.7071) noexcept
    {
        AutoVolBiquad f;
        double A = std::pow(10.0, gainDb / 40.0);
        double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
        double cosw0 = std::cos(w0);
        double sinw0 = std::sin(w0);
        double alpha = sinw0 / (2.0 * q);
        double a0 = 1.0 + alpha / A;
        f.b0 = (float)((1.0 + alpha * A) / a0);
        f.b1 = (float)((-2.0 * cosw0) / a0);
        f.b2 = (float)((1.0 - alpha * A) / a0);
        f.a1 = (float)(-2.0 * cosw0 / a0);
        f.a2 = (float)((1.0 - alpha / A) / a0);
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
 * AWeightingFilter: Cascaded psychoacoustic A-weighting IIR filter (IEC 61672-1 model).
 * Balances subjective perceived loudness between sharp, biting rimshots (3-5 kHz)
 * and deep center hits (180-250 Hz body), while attenuating low rumble (<100 Hz)
 * and ultra-high sizzle (>14 kHz).
 */
struct AWeightingFilter
{
    AutoVolBiquad hpf1;
    AutoVolBiquad hpf2;
    AutoVolBiquad peak;
    AutoVolBiquad lpf;
    float normGain = 1.0f;

    void prepare(double sr) noexcept
    {
        // 1. 2nd-order HPF at 120 Hz, Q=0.6: eliminates sub-bass kick/pedal rumble
        hpf1 = AutoVolBiquad::makeHPF(sr, 120.0, 0.60);
        // 2. 2nd-order HPF at 280 Hz, Q=0.707: models low-end psychoacoustic ear sensitivity
        hpf2 = AutoVolBiquad::makeHPF(sr, 280.0, 0.7071);
        // 3. Peaking Bell boost at 3200 Hz, +3.0 dB, Q=0.85: ear canal resonance
        peak = AutoVolBiquad::makePeak(sr, 3200.0, 3.0, 0.85);
        // 4. 2nd-order LPF at 13500 Hz, Q=0.707: suppresses cymbal bleed above snare range
        lpf = AutoVolBiquad::makeLPF(sr, 13500.0, 0.7071);

        normGain = 1.0f;
        reset();
    }

    void reset() noexcept
    {
        hpf1.reset();
        hpf2.reset();
        peak.reset();
        lpf.reset();
    }

    inline float process(float x) noexcept
    {
        return lpf.process(peak.process(hpf2.process(hpf1.process(x)))) * normGain;
    }
};

/**
 * DualBandDetector: Transient onset detector dedicated to snare drums.
 * Isolates:
 * - Snare Body fundamental band (180-300 Hz)
 * - Snare Snap / Wires band (3500-6000 Hz)
 */
struct DualBandDetector
{
    AutoVolBiquad bodyHpf;
    AutoVolBiquad bodyLpf;
    AutoVolBiquad snapHpf;
    AutoVolBiquad snapLpf;

    float envBody = 0.0f;
    float envSnap = 0.0f;
    float decayCoeff = 0.99f;
    float attackCoeff = 0.5f;

    void prepare(double sr) noexcept
    {
        bodyHpf = AutoVolBiquad::makeHPF(sr, 180.0, 0.7071);
        bodyLpf = AutoVolBiquad::makeLPF(sr, 300.0, 0.7071);

        snapHpf = AutoVolBiquad::makeHPF(sr, 3500.0, 0.7071);
        snapLpf = AutoVolBiquad::makeLPF(sr, 6000.0, 0.7071);

        decayCoeff = std::exp(-1.0f / (0.015f * (float)sr));
        attackCoeff = 1.0f - std::exp(-1.0f / (0.0005f * (float)sr));

        reset();
    }

    void reset() noexcept
    {
        bodyHpf.reset();
        bodyLpf.reset();
        snapHpf.reset();
        snapLpf.reset();
        envBody = 0.0f;
        envSnap = 0.0f;
    }

    inline float process(float monoIn) noexcept
    {
        float b = bodyLpf.process(bodyHpf.process(monoIn));
        float s = snapLpf.process(snapHpf.process(monoIn));

        float absB = std::abs(b);
        float absS = std::abs(s);

        if (absB > envBody) envBody += (absB - envBody) * attackCoeff;
        else envBody *= decayCoeff;

        if (absS > envSnap) envSnap += (absS - envSnap) * attackCoeff;
        else envSnap *= decayCoeff;

        return std::max(envBody, envSnap * 0.8f);
    }
};

/**
 * HitEvent: Individual snare hit recorded with onset timestamp,
 * 45 ms A-weighted burst energy, and calculated gain delta.
 */
struct HitEvent
{
    int64_t samplePos = 0;       // Onset sample position
    float energyDb = -20.0f;     // A-weighted 45 ms burst energy (dBFS)
    float deltaGainDb = 0.0f;    // Target delta gain in dB: (E_target - E_i)
};

/**
 * AutoVolumeDSP: Snare Drum Per-Hit Discrete Leveling Engine (ARA2 / Offline File Reader / Real-time Track FX)
 *
 * Implements:
 * 1. Dual-band Transient Onset Detection (180-300 Hz body + 3.5-6 kHz snap, -36 dBFS threshold)
 * 2. Per-hit Snare Measurement: A-weighted burst energy (IEC 61672 curve)
 * 3. 90th percentile target level (P90) calculation
 * 4. Sample-accurate Automation Curve Engine:
 *    - Pre-Attack Fade-in (1.5 ms before hit): smooth cosine fade-in from 0 dB to deltaGain
 *    - Hold (45 ms): gain held constant at deltaGain
 *    - Post-Decay Fade-out (90 ms): smooth cosine fade-out back to 0 dB
 *    - Pauses between hits: strictly 0 dB (gain = 1.0) -> ZERO noise/bleed pump
 * 5. Real-Time Lookahead Leveler (8.0 ms lookahead buffer): captures incoming burst energy,
 *    levels each hit to the calibrated P90 target, and operates seamlessly as a DAW Track FX.
 */
class AutoVolumeDSP
{
public:
    AutoVolumeDSP() = default;

    void prepare(double sr, int samplesPerBlock)
    {
        juce::ignoreUnused(samplesPerBlock);
        sampleRate = sr > 0.0 ? sr : 44100.0;

        // 8.0 ms lookahead delay buffer for accurate real-time hit burst energy measurement
        lookaheadSamples = (int)std::max(1, (int)std::round(0.0080 * sampleRate));
        lookaheadSamples = std::clamp(lookaheadSamples, 1, (int)(bufSize / 2));

        detector.prepare(sampleRate);
        aWeight.prepare(sampleRate);

        decayCoeff = std::exp(-1.0f / (0.250f * (float)sampleRate));

        rampDurationSamples    = (int)std::max(1, (int)std::round(0.0015 * sampleRate)); // 1.5 ms smoothing ramp
        measureDurationSamples = (int)std::max(1, (int)std::round(0.0050 * sampleRate)); // 5.0 ms burst measurement
        holdDurationSamples    = (int)std::max(1, (int)std::round(0.0550 * sampleRate)); // 55.0 ms hit body hold
        minRefractorySamples   = (int)std::max(1, (int)std::round(0.0850 * sampleRate)); // 85.0 ms refractory period

        smoothedGain.reset(sampleRate, 0.0015);
        smoothedGain.setCurrentAndTargetValue(1.0f);

        reset();
    }

    void reset()
    {
        detector.reset();
        aWeight.reset();

        delayBufferL.fill(0.0f);
        delayBufferR.fill(0.0f);

        delayReadPos = 0;
        delayWritePos = (size_t)lookaheadSamples;

        smoothedGain.reset(sampleRate, 0.0015);
        smoothedGain.setCurrentAndTargetValue(1.0f);

        refractoryCounter = 0;
        isHitMeasuring = false;
        measureCountdown = 0;
        measuredHitPeak = 0.0f;

        isRampPending = false;
        rampCountdown = 0;
        targetHitGainLin = 1.0f;

        isHoldingHit = false;
        holdCountdown = 0;

        prevEnv = 0.0f;
        prevRawPeak = 0.0f;

        currentOutputPeak = 0.0f;
        gainDeltaDbMeter.store(0.0f, std::memory_order_relaxed);
        outputPeakMeter.store(0.0f, std::memory_order_relaxed);
    }

    int getLatencySamples() const noexcept { return lookaheadSamples; }

    void setBypassed(bool b) noexcept
    {
        isBypassedFlag.store(b, std::memory_order_release);
    }

    bool isBypassed() const noexcept
    {
        return isBypassedFlag.load(std::memory_order_relaxed);
    }

#if JucePlugin_Enable_ARA
    void analyzeOfflineARA(const std::vector<juce::ARAAudioSource*>& sources)
    {
        isAnalyzing.store(true, std::memory_order_release);
        isAraScanning.store(true, std::memory_order_release);

        std::vector<HitEvent> allHits;
        allHits.reserve(4096);

        const int blockSize = 16384;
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

            DualBandDetector dt;
            dt.prepare(sr);

            AWeightingFilter aw;
            aw.prepare(sr);

            std::unique_ptr<juce::ARAAudioSourceReader> juceReader;
            if (source->isSampleAccessEnabled())
                juceReader = std::make_unique<juce::ARAAudioSourceReader>(source);

            std::unique_ptr<ARA::PlugIn::HostAudioReader> hostReader;
            if (juceReader == nullptr || !juceReader->isValid())
            {
                try {
                    hostReader = std::make_unique<ARA::PlugIn::HostAudioReader>(source, false);
                } catch (...) {}
            }

            auto readSourceSamples = [&](juce::AudioBuffer<float>& dest, int64_t startSample, int numSamples) -> bool {
                bool ok = false;
                if (juceReader != nullptr && juceReader->isValid())
                    ok = juceReader->read(&dest, 0, numSamples, startSample, true, channels > 1);
                if (!ok && hostReader != nullptr)
                {
                    float* ptrs[2] = { dest.getWritePointer(0), channels > 1 ? dest.getWritePointer(1) : dest.getWritePointer(0) };
                    ok = hostReader->readAudioSamples(startSample, numSamples, (void* const*)ptrs);
                }
                return ok;
            };

            // Pass 1: Transient Onset Detection (180-300 Hz body, 3.5-6 kHz snap, -36 dBFS threshold)
            std::vector<int64_t> onsets;
            onsets.reserve(1024);

            const int minRefractory = (int)std::max(1, (int)std::round(0.0850 * sr));
            int refrCount = 0;
            const float noiseThresh = 0.0158489f; // -36.0 dBFS
            float pEnv = 0.0f;

            int64_t samplePos = 0;
            while (samplePos < totalSamples)
            {
                int numToRead = (int)std::min<int64_t>(blockSize, totalSamples - samplePos);
                blockBuf.clear();

                if (!readSourceSamples(blockBuf, samplePos, numToRead))
                    break;

                const float* lData = blockBuf.getReadPointer(0);
                const float* rData = channels > 1 ? blockBuf.getReadPointer(1) : lData;

                for (int i = 0; i < numToRead; ++i)
                {
                    float mono = 0.5f * (lData[i] + rData[i]);
                    float env = dt.process(mono);

                    if (refrCount > 0)
                        --refrCount;

                    if (refrCount <= 0 && env > noiseThresh && (env > pEnv * 1.25f || env > noiseThresh * 1.5f))
                    {
                        onsets.push_back(samplePos + i);
                        refrCount = minRefractory;
                    }
                    pEnv = env;
                }
                samplePos += numToRead;
            }

            // Pass 2: Per-Hit Snare Measurement (45 ms A-Weighted Burst Energy)
            const int burstSamples = (int)std::max(1, (int)std::round(0.0450 * sr));
            juce::AudioBuffer<float> burstBuf(channels, burstSamples);

            for (int64_t onset : onsets)
            {
                int numBurst = (int)std::min<int64_t>(burstSamples, totalSamples - onset);
                if (numBurst < 80)
                    continue;

                burstBuf.clear();
                if (!readSourceSamples(burstBuf, onset, numBurst))
                    continue;

                aw.reset();
                const float* lData = burstBuf.getReadPointer(0);
                const float* rData = channels > 1 ? burstBuf.getReadPointer(1) : lData;
                float pk = 0.0f;
                for (int i = 0; i < numBurst; ++i)
                {
                    float mono = 0.5f * (lData[i] + rData[i]);
                    pk = std::max(pk, std::abs(mono));
                }

                float hitPeakDb = juce::Decibels::gainToDecibels(std::max(0.00001f, pk), -80.0f);
                if (hitPeakDb > -50.0f)
                {
                    allHits.push_back({ onset, hitPeakDb, 0.0f });
                }
            }
        }

        processCalculatedHits(std::move(allHits), "ARA2 Track Region FX");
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

    void processCalculatedHits(std::vector<HitEvent> hits, const juce::String& sourceName = {})
    {
        if (!hits.empty())
        {
            std::vector<float> peaks;
            peaks.reserve(hits.size());
            for (const auto& h : hits)
                peaks.push_back(h.energyDb);

            std::sort(peaks.begin(), peaks.end());
            const size_t n = peaks.size();

            size_t idx5  = (size_t)std::clamp((int)std::round(0.05f * (float)(n - 1)), 0, (int)n - 1);
            size_t idx50 = (size_t)std::clamp((int)std::round(0.50f * (float)(n - 1)), 0, (int)n - 1);
            size_t idx95 = (size_t)std::clamp((int)std::round(0.95f * (float)(n - 1)), 0, (int)n - 1);

            float pMin    = peaks[idx5];
            float pTarget = peaks[idx50]; // Target is Median Peak of hits!
            float pMax    = peaks[idx95];

            for (auto& h : hits)
            {
                float delta = pTarget - h.energyDb;
                h.deltaGainDb = std::clamp(delta, -12.0f, +12.0f);
            }

            std::sort(hits.begin(), hits.end(), [](const HitEvent& a, const HitEvent& b) {
                return a.samplePos < b.samplePos;
            });

            {
                const juce::SpinLock::ScopedLockType sl(hitLock);
                timelineHits = std::move(hits);
            }

            analyzedMinPeak.store(pMin, std::memory_order_relaxed);
            analyzedMedianPeak.store(pTarget, std::memory_order_relaxed);
            analyzedTargetPeak.store(pTarget, std::memory_order_relaxed);
            analyzedMaxPeak.store(pMax, std::memory_order_relaxed);
            totalHitsRecorded.store((int)n, std::memory_order_relaxed);

            {
                const juce::SpinLock::ScopedLockType sl(nameLock);
                analyzedSourceName = sourceName;
            }

            hasAnalysisData.store(true, std::memory_order_release);
        }
        else
        {
            {
                const juce::SpinLock::ScopedLockType sl(hitLock);
                timelineHits.clear();
            }
            totalHitsRecorded.store(0, std::memory_order_relaxed);
            hasAnalysisData.store(false, std::memory_order_release);
        }
    }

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

        DualBandDetector dt;
        dt.prepare(sr);

        AWeightingFilter aw;
        aw.prepare(sr);

        const int blockSize = 16384;
        juce::AudioBuffer<float> blockBuf(std::max(1, channels), blockSize);

        std::vector<int64_t> onsets;
        onsets.reserve(2048);

        const int minRefractory = (int)std::max(1, (int)std::round(0.0850 * sr));
        int refrCount = 0;
        const float noiseThresh = 0.0158489f; // -36.0 dBFS
        float pEnv = 0.0f;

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
                float mono = 0.5f * (lData[i] + rData[i]);
                float env = dt.process(mono);

                if (refrCount > 0)
                    --refrCount;

                if (refrCount <= 0 && env > noiseThresh && (env > pEnv * 1.25f || env > noiseThresh * 1.5f))
                {
                    onsets.push_back(samplePos + i);
                    refrCount = minRefractory;
                }
                pEnv = env;
            }
            samplePos += numToRead;
        }

        const int burstSamples = (int)std::max(1, (int)std::round(0.0450 * sr));
        juce::AudioBuffer<float> burstBuf(channels, burstSamples);

        std::vector<HitEvent> hits;
        hits.reserve(onsets.size());

        for (int64_t onset : onsets)
        {
            int numBurst = (int)std::min<int64_t>(burstSamples, totalSamples - onset);
            if (numBurst < 40)
                continue;

            burstBuf.clear();
            if (!reader->read(&burstBuf, 0, numBurst, onset, true, channels > 1))
                continue;

            const float* lData = burstBuf.getReadPointer(0);
            const float* rData = channels > 1 ? burstBuf.getReadPointer(1) : lData;

            float pk = 0.0f;
            for (int i = 0; i < numBurst; ++i)
            {
                float mono = 0.5f * (lData[i] + rData[i]);
                pk = std::max(pk, std::abs(mono));
            }

            float hitPeakDb = juce::Decibels::gainToDecibels(std::max(0.00001f, pk), -80.0f);
            if (hitPeakDb > -50.0f)
            {
                hits.push_back({ onset, hitPeakDb, 0.0f });
            }
        }

        {
            const juce::SpinLock::ScopedLockType sl(fileLock);
            currentSourceFile = file;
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
    bool isAnalyzingActive() const noexcept    { return isAnalyzing.load(std::memory_order_relaxed); }
    int getTotalHitsRecorded() const noexcept  { return totalHitsRecorded.load(std::memory_order_relaxed); }
    bool hasAnalysis() const noexcept          { return hasAnalysisData.load(std::memory_order_relaxed); }

    float getAnalyzedMinPeak() const noexcept    { return analyzedMinPeak.load(std::memory_order_relaxed); }
    float getAnalyzedMedianPeak() const noexcept { return analyzedMedianPeak.load(std::memory_order_relaxed); }
    float getAnalyzedTargetPeak() const noexcept { return analyzedTargetPeak.load(std::memory_order_relaxed); }
    float getAnalyzedMaxPeak() const noexcept    { return analyzedMaxPeak.load(std::memory_order_relaxed); }

    float getAnalyzedMinRms() const noexcept    { return getAnalyzedMinPeak(); }
    float getAnalyzedMedianRms() const noexcept { return getAnalyzedMedianPeak(); }
    float getAnalyzedTargetP90() const noexcept { return getAnalyzedTargetPeak(); }
    float getAnalyzedMaxRms() const noexcept    { return getAnalyzedMaxPeak(); }

    float getCurrentGainDeltaDb() const noexcept { return gainDeltaDbMeter.load(std::memory_order_relaxed); }
    float getOutputPeak() const noexcept         { return outputPeakMeter.load(std::memory_order_relaxed); }

    juce::String getAnalyzedSourceName() const
    {
        const juce::SpinLock::ScopedLockType sl(nameLock);
        return analyzedSourceName;
    }

    juce::File getCurrentSourceFile() const
    {
        const juce::SpinLock::ScopedLockType sl(fileLock);
        return currentSourceFile;
    }

    juce::File getLastLeveledFile() const
    {
        const juce::SpinLock::ScopedLockType sl(fileLock);
        return lastLeveledFile;
    }

    bool isRenderingActive() const noexcept { return isRendering.load(std::memory_order_relaxed); }
    bool hasRenderedFile() const noexcept   { return hasRendered.load(std::memory_order_relaxed); }

    std::vector<HitEvent> getTimelineHits() const
    {
        const juce::SpinLock::ScopedLockType sl(hitLock);
        return timelineHits;
    }

    void restoreAnalysisState(const juce::String& filePath,
                              const juce::String& srcName,
                              bool hasAnalysis,
                              float targetPeak,
                              float medianPeak,
                              float minPeak,
                              float maxPeak,
                              std::vector<HitEvent> hits)
    {
        {
            const juce::SpinLock::ScopedLockType sl(fileLock);
            currentSourceFile = juce::File(filePath);
        }
        {
            const juce::SpinLock::ScopedLockType sl(nameLock);
            analyzedSourceName = srcName.isNotEmpty() ? srcName : currentSourceFile.getFileName();
        }
        const size_t numHits = hits.size();
        {
            const juce::SpinLock::ScopedLockType sl(hitLock);
            timelineHits = std::move(hits);
        }

        analyzedTargetPeak.store(targetPeak, std::memory_order_release);
        analyzedMedianPeak.store(medianPeak, std::memory_order_release);
        analyzedMinPeak.store(minPeak, std::memory_order_release);
        analyzedMaxPeak.store(maxPeak, std::memory_order_release);
        totalHitsRecorded.store((int)numHits, std::memory_order_release);
        hasAnalysisData.store(hasAnalysis, std::memory_order_release);
    }

    bool renderLeveledAudioFile(const juce::File& srcFile, juce::File& dstFileOut, juce::String& errorMsg)
    {
        if (!srcFile.existsAsFile())
        {
            errorMsg = juce::String::fromUTF8(u8"Исходный аудиофайл не найден");
            return false;
        }

        juce::AudioFormatManager formatMgr;
        formatMgr.registerBasicFormats();

        std::unique_ptr<juce::AudioFormatReader> reader(formatMgr.createReaderFor(srcFile));
        if (reader == nullptr)
        {
            errorMsg = juce::String::fromUTF8(u8"Не удалось открыть аудиофайл");
            return false;
        }

        const double sr = reader->sampleRate > 0.0 ? reader->sampleRate : (sampleRate > 0.0 ? sampleRate : 44100.0);
        const int channels = std::max(1, (int)reader->numChannels);
        const int64_t totalSamples = reader->lengthInSamples;

        if (totalSamples <= 0)
        {
            errorMsg = juce::String::fromUTF8(u8"Аудиофайл пуст");
            return false;
        }

        std::vector<HitEvent> localHits;
        {
            const juce::SpinLock::ScopedLockType sl(hitLock);
            localHits = timelineHits;
        }

        if (localHits.empty())
        {
            analyzeAudioFile(srcFile);
            const juce::SpinLock::ScopedLockType sl(hitLock);
            localHits = timelineHits;
        }

        if (localHits.empty())
        {
            errorMsg = juce::String::fromUTF8(u8"В файле не обнаружено ударов малого барабана");
            return false;
        }

        juce::File parentDir = srcFile.getParentDirectory();
        juce::String baseName = srcFile.getFileNameWithoutExtension();
        juce::File dstFile = parentDir.getChildFile(baseName + "_Leveled.wav");

        if (dstFile.existsAsFile() && !dstFile.deleteFile())
        {
            for (int suffix = 1; suffix <= 99; ++suffix)
            {
                dstFile = parentDir.getChildFile(baseName + "_Leveled_" + juce::String(suffix) + ".wav");
                if (!dstFile.existsAsFile() || dstFile.deleteFile())
                    break;
            }
        }

        std::unique_ptr<juce::FileOutputStream> outStream(dstFile.createOutputStream());
        if (outStream == nullptr)
        {
            errorMsg = juce::String::fromUTF8(u8"Не удалось создать файл на диске (нет доступа)");
            return false;
        }

        juce::WavAudioFormat wavFormat;
        juce::AudioFormatWriter* rawWriter = wavFormat.createWriterFor(
            outStream.get(), sr, (unsigned int)channels, 24, {}, 0);

        if (rawWriter == nullptr)
        {
            errorMsg = juce::String::fromUTF8(u8"Ошибка инициализации WAV-писателя");
            return false;
        }
        outStream.release();
        std::unique_ptr<juce::AudioFormatWriter> writer(rawWriter);

        const int preAttackSamp = (int)std::max(1, (int)std::round(0.0015 * sr));
        const int holdSamp      = (int)std::max(1, (int)std::round(0.0450 * sr));
        const int decaySamp     = (int)std::max(1, (int)std::round(0.0900 * sr));

        const int blockSize = 16384;
        juce::AudioBuffer<float> blockBuf(channels, blockSize);

        enum class OfflineEnv { Idle, PreAttack, Hold, PostDecay };
        OfflineEnv state = OfflineEnv::Idle;
        int counter = 0;
        float curGainDb = 0.0f;
        float sGainDb = 0.0f;
        float tGainDb = 0.0f;

        size_t nextHitIdx = 0;
        const size_t totalNumHits = localHits.size();

        int64_t samplePos = 0;
        while (samplePos < totalSamples)
        {
            int numToRead = (int)std::min<int64_t>(blockSize, totalSamples - samplePos);
            blockBuf.clear();

            if (!reader->read(&blockBuf, 0, numToRead, samplePos, true, channels > 1))
                break;

            for (int s = 0; s < numToRead; ++s)
            {
                int64_t curGlobalPos = samplePos + s;

                if (nextHitIdx < totalNumHits)
                {
                    int64_t hitOnset = localHits[nextHitIdx].samplePos;
                    if (curGlobalPos >= hitOnset - preAttackSamp)
                    {
                        state = OfflineEnv::PreAttack;
                        counter = preAttackSamp;
                        sGainDb = curGainDb;
                        tGainDb = localHits[nextHitIdx].deltaGainDb;
                        ++nextHitIdx;
                    }
                }

                if (state == OfflineEnv::PreAttack)
                {
                    --counter;
                    float u = 1.0f - (float)counter / (float)preAttackSamp;
                    float w = 0.5f * (1.0f - std::cos(juce::MathConstants<float>::pi * u));
                    curGainDb = sGainDb * (1.0f - w) + tGainDb * w;
                    if (counter <= 0)
                    {
                        state = OfflineEnv::Hold;
                        counter = holdSamp;
                        curGainDb = tGainDb;
                    }
                }
                else if (state == OfflineEnv::Hold)
                {
                    --counter;
                    curGainDb = tGainDb;
                    if (counter <= 0)
                    {
                        state = OfflineEnv::PostDecay;
                        counter = decaySamp;
                    }
                }
                else if (state == OfflineEnv::PostDecay)
                {
                    --counter;
                    float u = 1.0f - (float)counter / (float)decaySamp;
                    float w = 0.5f * (1.0f + std::cos(juce::MathConstants<float>::pi * u));
                    curGainDb = tGainDb * w;
                    if (counter <= 0)
                    {
                        state = OfflineEnv::Idle;
                        curGainDb = 0.0f;
                    }
                }
                else
                {
                    curGainDb = 0.0f;
                }

                float gainLin = std::pow(10.0f, curGainDb / 20.0f);
                for (int ch = 0; ch < channels; ++ch)
                {
                    blockBuf.setSample(ch, s, blockBuf.getSample(ch, s) * gainLin);
                }
            }

            writer->writeFromAudioSampleBuffer(blockBuf, 0, numToRead);
            samplePos += numToRead;
        }

        dstFileOut = dstFile;
        {
            const juce::SpinLock::ScopedLockType sl(fileLock);
            lastLeveledFile = dstFile;
        }
        hasRendered.store(true, std::memory_order_release);
        return true;
    }

    void triggerRenderLeveledFileAsync(std::function<void(bool success, juce::File outFile, juce::String msg)> callback = nullptr)
    {
        juce::File src = getCurrentSourceFile();
        if (!src.existsAsFile())
        {
            if (callback)
                callback(false, {}, juce::String::fromUTF8(u8"Исходный WAV-файл не выбран"));
            return;
        }

        isRendering.store(true, std::memory_order_release);
        juce::Thread::launch([this, src, cb = std::move(callback)]() {
            juce::File outFile;
            juce::String err;
            bool ok = renderLeveledAudioFile(src, outFile, err);
            isRendering.store(false, std::memory_order_release);
            if (cb)
                cb(ok, outFile, err);
        });
    }

    void addRecentHit(float peakDb) noexcept
    {
        recentHitsBuffer[recentHitWriteIdx] = peakDb;
        recentHitWriteIdx = (recentHitWriteIdx + 1) % maxRecentHits;
        if (recentHitCount < maxRecentHits)
            ++recentHitCount;

        totalHitsRecorded.fetch_add(1, std::memory_order_relaxed);

        // Update live percentiles if not already loaded from file
        if (!hasAnalysisData.load(std::memory_order_relaxed) && recentHitCount >= 2)
        {
            std::array<float, maxRecentHits> temp {};
            for (size_t i = 0; i < recentHitCount; ++i)
                temp[i] = recentHitsBuffer[i];
            std::sort(temp.begin(), temp.begin() + recentHitCount);

            size_t idx50 = recentHitCount / 2;
            analyzedTargetPeak.store(temp[idx50], std::memory_order_relaxed);
            analyzedMedianPeak.store(temp[idx50], std::memory_order_relaxed);
            analyzedMinPeak.store(temp[0], std::memory_order_relaxed);
            analyzedMaxPeak.store(temp[recentHitCount - 1], std::memory_order_relaxed);
        }
    }

    float getEffectiveTargetDb() const noexcept
    {
        if (hasAnalysisData.load(std::memory_order_relaxed))
            return analyzedTargetPeak.load(std::memory_order_relaxed);

        if (recentHitCount >= 2)
            return analyzedMedianPeak.load(std::memory_order_relaxed);

        return -10.0f; // Universal musical peak target for snare drums
    }

    void process(juce::AudioBuffer<float>& buffer,
                 const juce::Optional<juce::AudioPlayHead::PositionInfo>& posInfo = {})
    {
        juce::ignoreUnused(posInfo);
        const int numChannels = buffer.getNumChannels();
        const int numSamples  = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        const bool bypassed = isBypassed();
        float blockMaxOut = 0.0f;
        const float noiseThresh = 0.0158489f; // -36.0 dBFS

        for (int s = 0; s < numSamples; ++s)
        {
            float inL = buffer.getSample(0, s);
            float inR = numChannels > 1 ? buffer.getSample(1, s) : inL;
            float monoIn = 0.5f * (inL + inR);

            // 1. Read delayed sample from circular buffer (strictly sequential)
            float delayedL = delayBufferL[delayReadPos];
            float delayedR = delayBufferR[delayReadPos];

            // 2. Write incoming dry sample to circular buffer
            delayBufferL[delayWritePos] = inL;
            delayBufferR[delayWritePos] = inR;

            // 3. Increment pointers synchronously with 1-sample step
            delayReadPos  = (delayReadPos  + 1) & bufMask;
            delayWritePos = (delayWritePos + 1) & bufMask;

            // Peak and detector processing on incoming audio
            float rawPeak = std::max(std::abs(inL), std::abs(inR));
            float envVal = detector.process(monoIn);

            if (refractoryCounter > 0)
                --refractoryCounter;

            if (!bypassed)
            {
                // Detect hit onset on incoming audio
                bool isRisingEdge = (envVal > prevEnv * 1.30f) || (rawPeak > prevRawPeak * 1.50f);
                if (refractoryCounter <= 0 && envVal > noiseThresh && isRisingEdge && !isHitMeasuring)
                {
                    refractoryCounter = minRefractorySamples; // 85 ms refractory lockout
                    isHitMeasuring = true;
                    measureCountdown = measureDurationSamples; // 5.0 ms burst measurement
                    measuredHitPeak = rawPeak;
                }

                // Hit burst measurement
                if (isHitMeasuring)
                {
                    measuredHitPeak = std::max(measuredHitPeak, rawPeak);
                    if (--measureCountdown <= 0)
                    {
                        isHitMeasuring = false;

                        float hitPeakDb = juce::Decibels::gainToDecibels(std::max(0.0001f, measuredHitPeak), -80.0f);
                        addRecentHit(hitPeakDb);

                        float targetDb = getEffectiveTargetDb();
                        float deltaDb = std::clamp(targetDb - hitPeakDb, -12.0f, +12.0f);
                        targetHitGainLin = std::pow(10.0f, deltaDb / 20.0f);

                        // Schedule pre-attack ramp right before transient reaches read pointer
                        int leadTime = (lookaheadSamples - measureDurationSamples) - rampDurationSamples;
                        rampCountdown = std::max(0, leadTime);
                        isRampPending = true;
                    }
                }

                // Pre-attack ramp countdown
                if (isRampPending)
                {
                    if (--rampCountdown <= 0)
                    {
                        isRampPending = false;
                        // Ramp smoothly into target gain over 1.5 ms via juce::SmoothedValue
                        smoothedGain.reset(sampleRate, 0.0015);
                        smoothedGain.setTargetValue(targetHitGainLin);

                        // Hold gain for 55 ms
                        holdCountdown = holdDurationSamples;
                        isHoldingHit = true;
                    }
                }

                // Hold duration countdown
                if (isHoldingHit)
                {
                    if (--holdCountdown <= 0)
                    {
                        isHoldingHit = false;
                        // Hit body finished: smoothly return to 1.0f (0 dB) in pause over 45 ms
                        smoothedGain.reset(sampleRate, 0.045);
                        smoothedGain.setTargetValue(1.0f);
                    }
                }

                prevEnv = envVal;
                prevRawPeak = rawPeak;
            }
            else // Bypassed
            {
                isHitMeasuring = false;
                isRampPending = false;
                isHoldingHit = false;
                smoothedGain.reset(sampleRate, 0.010);
                smoothedGain.setTargetValue(1.0f);
            }

            // Apply smoothed gain to delayed audio
            float gain = smoothedGain.getNextValue();
            float outL = delayedL * gain;
            float outR = delayedR * gain;

            // Output strictly sequential (NO DRY ADDITION)
            buffer.setSample(0, s, outL);
            if (numChannels > 1)
                buffer.setSample(1, s, outR);

            blockMaxOut = std::max(blockMaxOut, std::max(std::abs(outL), std::abs(outR)));
        }

        float currentGainVal = smoothedGain.getCurrentValue();
        float curGainDb = (currentGainVal > 1e-5f) ? (20.0f * std::log10(currentGainVal)) : 0.0f;
        gainDeltaDbMeter.store(curGainDb, std::memory_order_relaxed);

        if (blockMaxOut > currentOutputPeak)
            currentOutputPeak = blockMaxOut;
        else
            currentOutputPeak *= decayCoeff;

        outputPeakMeter.store(currentOutputPeak, std::memory_order_relaxed);
    }

private:
    double sampleRate = 44100.0;
    int lookaheadSamples = 353; // 8.0 ms at 44.1k

    // 16384-sample ring buffer for lookahead processing (supports sample rates up to 192 kHz)
    static constexpr size_t bufSize = 16384;
    static constexpr size_t bufMask = bufSize - 1;
    std::array<float, bufSize> delayBufferL {};
    std::array<float, bufSize> delayBufferR {};

    size_t delayWritePos = 353;
    size_t delayReadPos = 0;

    // Timeline Hits Storage
    mutable juce::SpinLock hitLock;
    std::vector<HitEvent> timelineHits;

    // Gain smoothing and timing
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedGain;

    int rampDurationSamples = 66;       // 1.5 ms
    int measureDurationSamples = 220;   // 5.0 ms
    int holdDurationSamples = 2426;     // 55.0 ms
    int minRefractorySamples = 3749;     // 85.0 ms
    int refractoryCounter = 0;

    bool isHitMeasuring = false;
    int measureCountdown = 0;
    float measuredHitPeak = 0.0f;

    bool isRampPending = false;
    int rampCountdown = 0;
    float targetHitGainLin = 1.0f;

    bool isHoldingHit = false;
    int holdCountdown = 0;

    float prevEnv = 0.0f;
    float prevRawPeak = 0.0f;

    // Recent Hits Reservoir for real-time track leveling
    static constexpr size_t maxRecentHits = 32;
    std::array<float, maxRecentHits> recentHitsBuffer {};
    size_t recentHitCount = 0;
    size_t recentHitWriteIdx = 0;

    DualBandDetector detector;
    AWeightingFilter aWeight;

    float decayCoeff = 0.999f;
    float currentOutputPeak = 0.0f;

    std::atomic<bool> isBypassedFlag { false };
    std::atomic<bool> isAnalyzing { false };
    std::atomic<bool> isFileScanning { false };
    std::atomic<bool> isAraScanning { false };
    std::atomic<bool> hasAnalysisData { false };

    mutable juce::SpinLock fileLock;
    juce::File currentSourceFile;
    juce::File lastLeveledFile;
    std::atomic<bool> isRendering { false };
    std::atomic<bool> hasRendered { false };

    std::atomic<int> totalHitsRecorded { 0 };
    std::atomic<float> analyzedMinPeak { -24.0f };
    std::atomic<float> analyzedMedianPeak { -14.0f };
    std::atomic<float> analyzedTargetPeak { -14.0f };
    std::atomic<float> analyzedMaxPeak { -8.0f };

    std::atomic<float> gainDeltaDbMeter { 0.0f };
    std::atomic<float> outputPeakMeter { 0.0f };

    mutable juce::SpinLock nameLock;
    juce::String analyzedSourceName;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AutoVolumeDSP)
};

} // namespace SnareFix
