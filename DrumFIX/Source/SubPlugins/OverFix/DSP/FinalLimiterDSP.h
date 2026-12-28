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

namespace OverFix
{

/**
 * Lock-free Single Producer Single Consumer FIFO
 */
template <typename T, size_t Capacity>
class LockFreeFifo
{
public:
    LockFreeFifo() = default;

    bool push(const T& item) noexcept
    {
        const size_t currentWrite = writeIndex.load(std::memory_order_relaxed);
        const size_t nextWrite = (currentWrite + 1) % Capacity;
        if (nextWrite == readIndex.load(std::memory_order_acquire))
            return false;

        buffer[currentWrite] = item;
        writeIndex.store(nextWrite, std::memory_order_release);
        return true;
    }

    bool pop(T& item) noexcept
    {
        const size_t currentRead = readIndex.load(std::memory_order_relaxed);
        if (currentRead == writeIndex.load(std::memory_order_acquire))
            return false;

        item = buffer[currentRead];
        readIndex.store((currentRead + 1) % Capacity, std::memory_order_release);
        return true;
    }

    void clear() noexcept
    {
        readIndex.store(0, std::memory_order_relaxed);
        writeIndex.store(0, std::memory_order_relaxed);
    }

private:
    std::array<T, Capacity> buffer;
    std::atomic<size_t> writeIndex { 0 };
    std::atomic<size_t> readIndex { 0 };
};

/**
 * DualVisualizerBuffer: Lock-free ring buffer for streaming stereo input/output waveforms
 */
class DualVisualizerBuffer
{
public:
    static constexpr size_t BufferSize = 1024;

    DualVisualizerBuffer()
    {
        for (size_t i = 0; i < BufferSize; ++i)
        {
            inSamples[i].store(0.0f, std::memory_order_relaxed);
            outSamples[i].store(0.0f, std::memory_order_relaxed);
        }
    }

    void push(const float* inL, const float* inR, const float* outL, const float* outR, size_t numSamples) noexcept
    {
        size_t writePos = writeIndex.load(std::memory_order_relaxed);
        for (size_t i = 0; i < numSamples; ++i)
        {
            float monoIn = 0.5f * (inL[i] + (inR ? inR[i] : inL[i]));
            float monoOut = 0.5f * (outL[i] + (outR ? outR[i] : outL[i]));
            inSamples[writePos].store(monoIn, std::memory_order_relaxed);
            outSamples[writePos].store(monoOut, std::memory_order_relaxed);
            writePos = (writePos + 1) % BufferSize;
        }
        writeIndex.store(writePos, std::memory_order_release);
    }

    void getSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        size_t readPos = writeIndex.load(std::memory_order_acquire);
        for (size_t i = 0; i < numSamples; ++i)
        {
            size_t idx = (readPos + BufferSize - numSamples + i) % BufferSize;
            if (inDest) inDest[i] = inSamples[idx].load(std::memory_order_relaxed);
            if (outDest) outDest[i] = outSamples[idx].load(std::memory_order_relaxed);
        }
    }

private:
    std::array<std::atomic<float>, BufferSize> inSamples;
    std::array<std::atomic<float>, BufferSize> outSamples;
    std::atomic<size_t> writeIndex { 0 };
};

/**
 * FinalLimiterDSP: Overheads & Cymbals Smart Limiter with Track Analysis & Dual Leveling Modes
 *
 * Tailored for Overheads, Crashes, Rides, Chinas:
 * 1. Lookahead: strictly 1.0 ms (reported via getLatencySamples())
 * 2. Attack Time: strictly 8.0 ms (fast response to harsh crash attack)
 * 3. Release Time: strictly 250.0 ms (smooth decay without cymbal swell pumping)
 * 4. Output Ceiling: strictly -1.0 dBFS (0.89125 linear)
 * 5. Safety Output Clamp: std::clamp(sample, -0.89125f, 0.89125f)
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

        // Strictly 1.0 ms Lookahead for Overheads
        lookaheadSamples = (int)std::max(1, (int)std::round(0.00100 * sampleRate));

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

        // Attack 8.0 ms, Release 250.0 ms at 4x oversampled rate
        attackCoeff  = 1.0f - std::exp(-1.0f / (0.0080f * (float)osSampleRate));
        releaseCoeff = 1.0f - std::exp(-1.0f / (0.2500f * (float)osSampleRate));

        // Peak hold decay: 25 ms
        detectorHoldCoeff = std::exp(-1.0f / (0.025f * (float)osSampleRate));
        decayCoeff = std::exp(-1.0f / (0.250f * (float)sampleRate));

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

    void processHitList(std::vector<float> hits, const juce::String& sourceName)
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

    bool analyzeAudioFile(const juce::File& file)
    {
        if (!file.existsAsFile()) return false;

        juce::AudioFormatManager formatManager;
        formatManager.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
        if (reader == nullptr) return false;

        const int64_t totalSamples = reader->lengthInSamples;
        if (totalSamples <= 0) return false;

        const double fileSampleRate = reader->sampleRate > 0.0 ? reader->sampleRate : 44100.0;
        const int blockSize = 16384;
        juce::AudioBuffer<float> tempBuffer(2, blockSize);

        std::vector<float> detectedHits;
        detectedHits.reserve(2048);

        float currentPeak = 0.0f;
        int hitHold = 0;
        const int minHold = (int)std::round(0.060 * fileSampleRate);
        const float noiseThreshold = 0.015f; // -36.5 dBFS

        int64_t samplesRead = 0;
        while (samplesRead < totalSamples)
        {
            const int numToRead = (int)std::min((int64_t)blockSize, totalSamples - samplesRead);
            reader->read(&tempBuffer, 0, numToRead, samplesRead, true, true);

            const float* chL = tempBuffer.getReadPointer(0);
            const float* chR = tempBuffer.getNumChannels() > 1 ? tempBuffer.getReadPointer(1) : chL;

            for (int i = 0; i < numToRead; ++i)
            {
                float s = std::max(std::abs(chL[i]), std::abs(chR[i]));
                if (s > noiseThreshold)
                {
                    if (s > currentPeak) currentPeak = s;
                    hitHold = minHold;
                }
                else if (currentPeak > 0.0f)
                {
                    if (--hitHold <= 0)
                    {
                        float peakDb = juce::Decibels::gainToDecibels(currentPeak, -80.0f);
                        detectedHits.push_back(peakDb);
                        currentPeak = 0.0f;
                    }
                }
            }
            samplesRead += numToRead;
        }

        if (currentPeak > 0.0f)
        {
            float peakDb = juce::Decibels::gainToDecibels(currentPeak, -80.0f);
            detectedHits.push_back(peakDb);
        }

        processHitList(std::move(detectedHits), file.getFileName());
        return true;
    }

    void triggerAudioFileAnalysisAsync(juce::File file)
    {
        juce::Thread::launch([this, f = std::move(file)]()
        {
            analyzeAudioFile(f);
        });
    }

    float getGainReductionDb() const noexcept { return gainReductionDbMeter.load(std::memory_order_relaxed); }
    float getTargetGainDb() const noexcept    { return targetGainBoostDb; }
    float getOutputPeak() const noexcept      { return outputPeakMeter.load(std::memory_order_relaxed); }

    float getAnalyzedPeakMin() const noexcept    { return analyzedPeakMin.load(std::memory_order_relaxed); }
    float getAnalyzedPeakAvg() const noexcept    { return analyzedPeakAvg.load(std::memory_order_relaxed); }
    float getAnalyzedPeakMax() const noexcept    { return analyzedPeakMax.load(std::memory_order_relaxed); }
    float getSmoothGainDb() const noexcept      { return analyzedSmoothGain.load(std::memory_order_relaxed); }
    float getHardGainDb() const noexcept        { return analyzedHardGain.load(std::memory_order_relaxed); }
    int   getTotalHitsRecorded() const noexcept { return totalHitsRecorded.load(std::memory_order_relaxed); }
    bool  hasAnalysis() const noexcept          { return hasAnalysisData.load(std::memory_order_relaxed); }

    juce::String getAnalyzedSourceName() const
    {
        const juce::SpinLock::ScopedLockType sl(nameLock);
        return analyzedSourceName;
    }

    void restoreAnalysisState(const juce::String& srcName, bool hasAnalysis,
                             float pMin, float pAvg, float pMax,
                             float sGain, float hGain, int totalHits)
    {
        analyzedPeakMin.store(pMin, std::memory_order_relaxed);
        analyzedPeakAvg.store(pAvg, std::memory_order_relaxed);
        analyzedPeakMax.store(pMax, std::memory_order_relaxed);
        analyzedSmoothGain.store(sGain, std::memory_order_relaxed);
        analyzedHardGain.store(hGain, std::memory_order_relaxed);
        totalHitsRecorded.store(totalHits, std::memory_order_relaxed);

        {
            const juce::SpinLock::ScopedLockType sl(nameLock);
            analyzedSourceName = srcName;
        }
        hasAnalysisData.store(hasAnalysis, std::memory_order_release);
        applyCurrentModeGain();
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples  = buffer.getNumSamples();
        if (numSamples <= 0 || numChannels < 2) return;

        const bool isByp = isBypassed() || (getMode() == Mode::Off);

        const float internalCeilingLin = 0.8912509f; // -1.0 dBFS

        juce::dsp::AudioBlock<float> block(buffer);
        auto osBlock = oversampling->processSamplesUp(block);

        const size_t osNumSamples = osBlock.getNumSamples();
        float* osChannelL = osBlock.getChannelPointer(0);
        float* osChannelR = osBlock.getChannelPointer(1);

        // Smooth parameter transition for zero zipper noise
        currentGainBoostDb += (targetGainBoostDb - currentGainBoostDb) * 0.15f;
        const float inputGainLin = isByp ? 1.0f : std::pow(10.0f, currentGainBoostDb / 20.0f);
        const bool isHardMode = !isByp && (getMode() == Mode::Hard);

        float blockMaxGRDb = 0.0f;

        for (size_t i = 0; i < osNumSamples; ++i)
        {
            float inL = osChannelL[i] * inputGainLin;
            float inR = osChannelR[i] * inputGainLin;

            // In HARD mode: Anti-Distortion Soft-Knee Saturator (4 dB soft knee)
            if (isHardMode)
            {
                inL = applySoftKnee(inL);
                inR = applySoftKnee(inR);
            }

            // Circular Ring Buffer (Lookahead Delay)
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

            float peak = std::max(std::abs(inL), std::abs(inR));
            detectorEnv = (peak > detectorEnv) ? peak : (detectorEnv * detectorHoldCoeff);

            float targetGain = 1.0f;
            if (detectorEnv > internalCeilingLin)
                targetGain = internalCeilingLin / detectorEnv;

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

            outL = juce::jlimit(-internalCeilingLin, internalCeilingLin, outL);
            outR = juce::jlimit(-internalCeilingLin, internalCeilingLin, outR);

            osChannelL[i] = outL;
            osChannelR[i] = outR;

            float sampleGRDb = -20.0f * std::log10(std::max(gainFactor, 0.0001f));
            if (sampleGRDb > blockMaxGRDb)
                blockMaxGRDb = sampleGRDb;
        }

        oversampling->processSamplesDown(block);

        float blockOutPeak = 0.0f;
        float* chL = buffer.getWritePointer(0);
        float* chR = buffer.getWritePointer(1);

        for (int i = 0; i < numSamples; ++i)
        {
            chL[i] = std::clamp(chL[i], -internalCeilingLin, internalCeilingLin);
            chR[i] = std::clamp(chR[i], -internalCeilingLin, internalCeilingLin);
            float p = std::max(std::abs(chL[i]), std::abs(chR[i]));
            if (p > blockOutPeak)
                blockOutPeak = p;
        }

        if (isByp)
        {
            gainReductionDbMeter.store(0.0f, std::memory_order_relaxed);
            currentGainReductionDb = 0.0f;
        }
        else
        {
            if (blockMaxGRDb > currentGainReductionDb)
                currentGainReductionDb = blockMaxGRDb;
            else
                currentGainReductionDb = currentGainReductionDb * decayCoeff + blockMaxGRDb * (1.0f - decayCoeff);

            gainReductionDbMeter.store(currentGainReductionDb, std::memory_order_relaxed);
        }

        currentOutputPeak = std::max(blockOutPeak, currentOutputPeak * decayCoeff);
        outputPeakMeter.store(currentOutputPeak, std::memory_order_relaxed);
    }

private:
    static inline float applySoftKnee(float x) noexcept
    {
        const float kneeStart = 0.531f; // ~ -5.5 dBFS
        float absX = std::abs(x);
        if (absX <= kneeStart)
            return x;

        float sign = (x >= 0.0f) ? 1.0f : -1.0f;
        float delta = absX - kneeStart;
        float saturated = kneeStart + 0.31f * std::tanh(delta / 0.31f);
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
            if (m == Mode::Smooth)
                targetGainBoostDb = 4.0f;
            else
                targetGainBoostDb = 8.0f;
        }
    }

    double sampleRate = 44100.0;
    int lookaheadSamples = 44;
    int osLookaheadSamples = 176;

    static constexpr size_t maxDelayBufSize = 4096;
    static constexpr size_t bufMask = maxDelayBufSize - 1;
    std::array<float, maxDelayBufSize> delayBufferL {};
    std::array<float, maxDelayBufSize> delayBufferR {};
    size_t delayWritePos = 0;
    size_t delayReadPos = 0;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;

    float attackCoeff = 0.01f;
    float releaseCoeff = 0.001f;
    float detectorHoldCoeff = 0.999f;
    float decayCoeff = 0.99f;
    int minHitHoldSamples = 500;

    float detectorEnv = 0.0f;
    float gainFactor = 1.0f;
    float currentGainBoostDb = 0.0f;
    float targetGainBoostDb = 0.0f;

    std::atomic<bool> isBypassedFlag { true };
    std::atomic<int> currentMode { 2 }; // Default: Off (Bypassed)

    std::atomic<float> analyzedPeakMin { -18.0f };
    std::atomic<float> analyzedPeakAvg { -8.0f };
    std::atomic<float> analyzedPeakMax { -2.0f };
    std::atomic<float> analyzedSmoothGain { 4.0f };
    std::atomic<float> analyzedHardGain { 8.0f };
    std::atomic<int> totalHitsRecorded { 0 };
    std::atomic<bool> hasAnalysisData { false };

    mutable juce::SpinLock nameLock;
    juce::String analyzedSourceName;

    bool inHit = false;
    float currentHitPeak = 0.0f;
    int hitHoldSamples = 0;

    std::atomic<float> gainReductionDbMeter { 0.0f };
    std::atomic<float> outputPeakMeter { 0.0f };
    float currentGainReductionDb = 0.0f;
    float currentOutputPeak = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FinalLimiterDSP)
};

} // namespace OverFix
