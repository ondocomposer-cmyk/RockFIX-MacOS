#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <array>

namespace KickFixer
{

/**
 * LimiterDSP: Classic Direct Brickwall Limiter based on FabFilter Pro-L 2 "Kick It SM"
 *
 * Signal Flow:
 * Input -> Gain Boost (0.0 dB to +30.0 dB) -> Lookahead Delay (0.74 ms)
 *       -> Envelope Follower (Attack 30.28 ms, Release 213.9 ms)
 *       -> Gain Reduction (Brickwall Ceiling -1.0 dBFS) -> Output
 *
 * Hardcoded Engine Calibration:
 * - Lookahead: strictly 0.740 ms (reported via getLatencySamples())
 * - Attack Time: strictly 30.28 ms (Aggressive punch-preserving profile)
 * - Release Time: strictly 213.9 ms (Smooth recovery without sub-bass pumping)
 * - True Peak Limiting: enabled via 4x Oversampling (filterHalfBandPolyphaseIIR)
 * - Output Ceiling: strictly hardcoded at -1.0 dBFS (0.89125 linear)
 * - Zero dynamic allocations in process()
 */
class LimiterDSP
{
public:
    LimiterDSP() = default;

    void prepare(double sr, int samplesPerBlock)
    {
        sampleRate = sr > 0.0 ? sr : 44100.0;

        // Stage 1 Lookahead: 0.740 ms (Character Leveler)
        lookaheadSamples = (int)std::max(1, (int)std::round(0.000740 * sampleRate));

        // Stage 2 Lookahead: 0.760 ms (Automatic Brickwall Safety Limiter)
        safetyLookaheadSamples = (int)std::max(1, (int)std::round(0.000760 * sampleRate));

        // Ensure max block size is at least 4096 to prevent real-time reallocations
        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = (juce::uint32)std::max(4096, samplesPerBlock * 2);
        spec.numChannels = 2;

        // 4x Oversampling (factor 2 = 2^2 = 4x) for True Peak limiting
        oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
            2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false);
        oversampling->initProcessing((size_t)spec.maximumBlockSize);
        oversampling->reset();

        // 4x oversampled rate for envelope and delay calculations
        double osSampleRate = sampleRate * 4.0;
        osLookaheadSamples = lookaheadSamples * 4;
        osSafetyLookaheadSamples = safetyLookaheadSamples * 4;

        // Pre-emphasis filter for Stage 1 Sidechain: +8 dB peak at 3.0 kHz, Q = 1.0
        auto preEmphasisCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            osSampleRate, 3000.0, 1.0f, juce::Decibels::decibelsToGain(8.0f));
        sidechainPreEmphasisL.coefficients = preEmphasisCoeffs;
        sidechainPreEmphasisR.coefficients = preEmphasisCoeffs;

        // Stage 1: Attack 30.28 ms, Release 213.9 ms (Punch & Character)
        attackCoeff = 1.0f - std::exp(-1.0f / (0.03028f * (float)osSampleRate));
        releaseCoeff = 1.0f - std::exp(-1.0f / (0.2139f * (float)osSampleRate));

        // Stage 2: Attack 0.15 ms, Release 25.0 ms (Ultra-fast transparent safety brickwall)
        safetyAttackCoeff = 1.0f - std::exp(-1.0f / (0.00015f * (float)osSampleRate));
        safetyReleaseCoeff = 1.0f - std::exp(-1.0f / (0.0250f * (float)osSampleRate));

        // Telemetry ballistic decay (~350 ms)
        decayCoeff = std::exp(-1.0f / (0.350f * (float)sampleRate));

        reset();
    }

    void reset()
    {
        if (oversampling != nullptr)
            oversampling->reset();

        sidechainPreEmphasisL.reset();
        sidechainPreEmphasisR.reset();

        delayBufferL.fill(0.0f);
        delayBufferR.fill(0.0f);
        delayReadPos = 0;
        delayWritePos = (size_t)osLookaheadSamples;

        safetyDelayBufferL.fill(0.0f);
        safetyDelayBufferR.fill(0.0f);
        safetyReadPos = 0;
        safetyWritePos = (size_t)osSafetyLookaheadSamples;

        levelerGainFactor = 1.0f;
        safetyGainFactor = 1.0f;
        currentGainReductionDb = 0.0f;
        currentOutputPeak = 0.0f;

        gainReductionDbMeter.store(0.0f, std::memory_order_relaxed);
        outputPeakMeter.store(0.0f, std::memory_order_relaxed);
    }

    // Total plugin latency = Stage 1 + Stage 2 lookahead (fully PDC compensated)
    int getLatencySamples() const noexcept { return lookaheadSamples + safetyLookaheadSamples; }

    void setGainBoost(float boostDb) noexcept
    {
        targetGainBoostDb = juce::jlimit(0.0f, 30.0f, boostDb);
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        // Smooth parameter transition
        currentGainBoostDb += (targetGainBoostDb - currentGainBoostDb) * 0.15f;
        const float inputGainLin = std::pow(10.0f, currentGainBoostDb / 20.0f);

        // Internal Oversampled Ceiling: strictly -1.5 dBFS (0.8413951 linear)
        // Leaving 0.5 dB headroom for decimation reconstruction filter Gibbs ripple / overshoot
        const float internalCeilingLin = 0.8413951f;

        // 1. Upsample 4x
        juce::dsp::AudioBlock<float> inBlock(buffer);
        auto osBlock = oversampling->processSamplesUp(inBlock);
        const size_t osNumSamples = osBlock.getNumSamples();

        float* osChannelL = osBlock.getChannelPointer(0);
        float* osChannelR = osBlock.getNumChannels() > 1 ? osBlock.getChannelPointer(1) : osBlock.getChannelPointer(0);

        float blockMaxGRDb = 0.0f;

        for (size_t i = 0; i < osNumSamples; ++i)
        {
            // Apply input gain boost (0.0 to +30.0 dB)
            float inL = osChannelL[i] * inputGainLin;
            float inR = osChannelR[i] * inputGainLin;

            // -------------------------------------------------------------
            // STAGE 1: Character Leveler / Limiter (30.28 ms attack)
            // -------------------------------------------------------------
            // Unaltered dry audio goes into the lookahead ring buffer
            delayBufferL[delayWritePos] = inL;
            delayBufferR[delayWritePos] = inR;

            float delayed1L = delayBufferL[delayReadPos];
            float delayed1R = delayBufferR[delayReadPos];

            delayWritePos = (delayWritePos + 1) & bufMask;
            delayReadPos  = (delayReadPos  + 1) & bufMask;

            // Sidechain Pre-emphasis: +8 dB boost at 3 kHz for instant trigger on beater clicks
            float sideL = sidechainPreEmphasisL.processSample(inL);
            float sideR = sidechainPreEmphasisR.processSample(inR);

            // Lookahead Detector 1
            float detectorPeak1 = std::max(std::abs(sideL), std::abs(sideR));
            float targetGain1 = 1.0f;
            if (detectorPeak1 > internalCeilingLin)
                targetGain1 = internalCeilingLin / detectorPeak1;

            if (targetGain1 < levelerGainFactor)
                levelerGainFactor += (targetGain1 - levelerGainFactor) * attackCoeff;
            else
                levelerGainFactor += (targetGain1 - levelerGainFactor) * releaseCoeff;

            levelerGainFactor = juce::jlimit(0.0005f, 1.0f, levelerGainFactor);

            float stg1L = delayed1L * levelerGainFactor;
            float stg1R = delayed1R * levelerGainFactor;

            // -------------------------------------------------------------
            // STAGE 2: Automatic Brickwall Safety Limiter (0.15 ms attack)
            // Catches any overshoot from Stage 1 on extreme boost (+30 dB)
            // -------------------------------------------------------------
            safetyDelayBufferL[safetyWritePos] = stg1L;
            safetyDelayBufferR[safetyWritePos] = stg1R;

            float delayed2L = safetyDelayBufferL[safetyReadPos];
            float delayed2R = safetyDelayBufferR[safetyReadPos];

            safetyWritePos = (safetyWritePos + 1) & bufMask;
            safetyReadPos  = (safetyReadPos  + 1) & bufMask;

            // Lookahead Detector 2 (evaluates Stage 1 output ahead of time)
            float detectorPeak2 = std::max(std::abs(stg1L), std::abs(stg1R));
            float targetGain2 = 1.0f;
            if (detectorPeak2 > internalCeilingLin)
                targetGain2 = internalCeilingLin / detectorPeak2;

            if (targetGain2 < safetyGainFactor)
                safetyGainFactor += (targetGain2 - safetyGainFactor) * safetyAttackCoeff;
            else
                safetyGainFactor += (targetGain2 - safetyGainFactor) * safetyReleaseCoeff;

            safetyGainFactor = juce::jlimit(0.0005f, 1.0f, safetyGainFactor);

            float outL = delayed2L * safetyGainFactor;
            float outR = delayed2R * safetyGainFactor;

            // Internal True-Peak safety clamp inside oversampler (-1.5 dBFS)
            outL = juce::jlimit(-internalCeilingLin, internalCeilingLin, outL);
            outR = juce::jlimit(-internalCeilingLin, internalCeilingLin, outR);

            osChannelL[i] = outL;
            osChannelR[i] = outR;

            // Total combined Gain Reduction in dB
            float totalGain = levelerGainFactor * safetyGainFactor;
            float sampleGRDb = -20.0f * std::log10(std::max(totalGain, 0.0001f));
            blockMaxGRDb = std::max(blockMaxGRDb, sampleGRDb);
        }

        // 3. Downsample 4x back to session sample rate
        oversampling->processSamplesDown(inBlock);

        // 4. Output Uncompromising Brickwall Clipper strictly at -1.0 dBFS (0.8912509 linear)
        // Guarantees zero clipping (> 0 dBFS) after decimation filter reconstruction
        const float finalCeilingLin = 0.8912509f;
        float blockMaxOut = 0.0f;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* chData = buffer.getWritePointer(ch);
            for (int s = 0; s < numSamples; ++s)
            {
                chData[s] = std::clamp(chData[s], -finalCeilingLin, finalCeilingLin);
                blockMaxOut = std::max(blockMaxOut, std::abs(chData[s]));
            }
        }

        // 5. Telemetry update with analog ballistic return
        if (blockMaxGRDb > currentGainReductionDb)
            currentGainReductionDb = blockMaxGRDb;
        else
            currentGainReductionDb *= decayCoeff;

        if (blockMaxOut > currentOutputPeak)
            currentOutputPeak = blockMaxOut;
        else
            currentOutputPeak *= decayCoeff;

        gainReductionDbMeter.store(currentGainReductionDb, std::memory_order_relaxed);
        outputPeakMeter.store(currentOutputPeak, std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept { return gainReductionDbMeter.load(std::memory_order_relaxed); }
    float getOutputPeak() const noexcept      { return outputPeakMeter.load(std::memory_order_relaxed); }

private:
    static constexpr size_t MaxDelaySize = 8192; // Power of 2 for fast bitmask
    static constexpr size_t bufMask = MaxDelaySize - 1;

    double sampleRate = 44100.0;

    // Stage 1 Lookahead
    int lookaheadSamples = 33;
    int osLookaheadSamples = 132;

    // Stage 2 Safety Lookahead
    int safetyLookaheadSamples = 34;
    int osSafetyLookaheadSamples = 136;

    float targetGainBoostDb = 0.0f;
    float currentGainBoostDb = 0.0f;

    // Stage 1 ballistics
    float attackCoeff = 0.01f;
    float releaseCoeff = 0.001f;

    // Stage 2 safety ballistics
    float safetyAttackCoeff = 0.1f;
    float safetyReleaseCoeff = 0.005f;

    float decayCoeff = 0.99f;

    float levelerGainFactor = 1.0f;
    float safetyGainFactor = 1.0f;

    // Sidechain Pre-emphasis filter (+8 dB Peak @ 3 kHz)
    juce::dsp::IIR::Filter<float> sidechainPreEmphasisL;
    juce::dsp::IIR::Filter<float> sidechainPreEmphasisR;

    // Stage 1 Delay Ring Buffer
    std::array<float, MaxDelaySize> delayBufferL {};
    std::array<float, MaxDelaySize> delayBufferR {};
    size_t delayWritePos = 0;
    size_t delayReadPos = 0;

    // Stage 2 Safety Delay Ring Buffer
    std::array<float, MaxDelaySize> safetyDelayBufferL {};
    std::array<float, MaxDelaySize> safetyDelayBufferR {};
    size_t safetyWritePos = 0;
    size_t safetyReadPos = 0;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;

    float currentGainReductionDb = 0.0f;
    float currentOutputPeak = 0.0f;

    std::atomic<float> gainReductionDbMeter { 0.0f };
    std::atomic<float> outputPeakMeter { 0.0f };
};

} // namespace KickFixer
