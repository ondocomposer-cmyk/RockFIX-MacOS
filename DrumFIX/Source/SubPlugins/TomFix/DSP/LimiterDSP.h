#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <array>

namespace TomFix
{

/**
 * LimiterDSP: Dedicated Toms Limiter Engine
 *
 * Technical Specifications for Toms (Rack Tom, Floor Tom):
 * 1. UI Philosophy: Single vertical fader "GAIN / LEVEL" (0.0 dB ... +18.0 dB)
 *    to drive and level quiet hits and ghost notes with loud accent fills.
 * 2. Lookahead: Strictly 1.50 ms (reported via getLatencySamples()).
 * 3. Attack Time: Strictly 10.5 ms (preserves stick-click transient intact, catches tom body).
 * 4. Release Time: Strictly 520.0 ms (musical long decay matching 12-16" shells, zero pumping).
 * 5. Compression Characteristic: Soft Knee 5.0 dB.
 * 6. Output Ceiling: Strictly -1.0 dBFS (0.89125f linear).
 * 7. Safety Output Clamp: std::clamp(sample, -0.89125f, 0.89125f) post-reconstruction.
 * 8. 4x Oversampling: True-Peak intersample limiting with zero dynamic allocation in process().
 */
class LimiterDSP
{
public:
    LimiterDSP() = default;

    void prepare(double sr, int samplesPerBlock)
    {
        sampleRate = sr > 0.0 ? sr : 44100.0;

        // Strictly 1.50 ms Lookahead
        lookaheadSamples = (int)std::max(1, (int)std::round(0.0015 * sampleRate));

        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = (juce::uint32)std::max(4096, samplesPerBlock * 2);
        spec.numChannels = 2;

        // 4x Oversampling (2 stages of 2x = 4x) for True-Peak intersample limiting
        oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
            2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false);
        oversampling->initProcessing((size_t)spec.maximumBlockSize);
        oversampling->reset();

        double osSampleRate = sampleRate * 4.0;
        osLookaheadSamples = lookaheadSamples * 4;

        // Attack 10.5 ms, Release 520.0 ms at oversampled rate
        attackCoeff  = 1.0f - std::exp(-1.0f / (0.0105f * (float)osSampleRate));
        releaseCoeff = 1.0f - std::exp(-1.0f / (0.5200f * (float)osSampleRate));

        // Detector peak hold decay (~40 ms to bridge zero crossings of 70-250 Hz tom resonance)
        detectorHoldCoeff = std::exp(-1.0f / (0.040f * (float)osSampleRate));

        // Sidechain pre-emphasis (+4 dB peak at 3.5 kHz for stick-click transient detection)
        auto preEmph = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            osSampleRate, 3500.0, 1.2f, juce::Decibels::decibelsToGain(4.0f));
        sidechainFilterL.coefficients = preEmph;
        sidechainFilterR.coefficients = preEmph;

        // Telemetry decay (~350 ms)
        decayCoeff = std::exp(-1.0f / (0.350f * (float)sampleRate));

        reset();
    }

    void reset()
    {
        if (oversampling != nullptr)
            oversampling->reset();

        sidechainFilterL.reset();
        sidechainFilterR.reset();

        delayBufferL.fill(0.0f);
        delayBufferR.fill(0.0f);
        delayWritePos = (size_t)osLookaheadSamples;
        delayReadPos = 0;

        detectorEnv = 0.0f;
        gainFactor = 1.0f;
        currentGainReductionDb = 0.0f;
        currentOutputPeak = 0.0f;

        gainReductionDbMeter.store(0.0f, std::memory_order_relaxed);
        outputPeakMeter.store(0.0f, std::memory_order_relaxed);
    }

    int getLatencySamples() const noexcept
    {
        return lookaheadSamples;
    }

    void setGainBoost(float boostDb) noexcept
    {
        targetGainBoostDb = juce::jlimit(0.0f, 18.0f, boostDb);
    }

    void setBypassed(bool b) noexcept
    {
        isBypassedFlag.store(b, std::memory_order_release);
    }

    bool isBypassed() const noexcept
    {
        return isBypassedFlag.load(std::memory_order_relaxed);
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        if (isBypassedFlag.load(std::memory_order_relaxed))
        {
            gainReductionDbMeter.store(0.0f, std::memory_order_relaxed);
            return;
        }

        // Smooth input gain boost (0.0 dB to +18.0 dB)
        currentGainBoostDb += (targetGainBoostDb - currentGainBoostDb) * 0.15f;
        const float inputGainLin = std::pow(10.0f, currentGainBoostDb / 20.0f);

        // Ceiling parameters: -1.0 dBFS = 0.89125f linear
        constexpr float ceilingDb = -1.0f;
        constexpr float kneeWidthDb = 5.0f;
        constexpr float halfKnee = kneeWidthDb * 0.5f;
        constexpr float ceilingLin = 0.89125f;

        // 1. Upsample 4x
        juce::dsp::AudioBlock<float> inBlock(buffer);
        auto osBlock = oversampling->processSamplesUp(inBlock);
        const size_t osNumSamples = osBlock.getNumSamples();

        float* osChannelL = osBlock.getChannelPointer(0);
        float* osChannelR = osBlock.getNumChannels() > 1 ? osBlock.getChannelPointer(1) : osBlock.getChannelPointer(0);

        float blockMaxGRDb = 0.0f;

        for (size_t i = 0; i < osNumSamples; ++i)
        {
            // Apply input gain boost
            float inL = osChannelL[i] * inputGainLin;
            float inR = osChannelR[i] * inputGainLin;

            // Write into lookahead delay ring buffer (delayed by 1.50 ms)
            delayBufferL[delayWritePos] = inL;
            delayBufferR[delayWritePos] = inR;

            float delayedL = delayBufferL[delayReadPos];
            float delayedR = delayBufferR[delayReadPos];

            delayWritePos = (delayWritePos + 1) & bufMask;
            delayReadPos  = (delayReadPos  + 1) & bufMask;

            // Sidechain filtering with stick-click pre-emphasis (+4 dB @ 3.5 kHz)
            float scL = sidechainFilterL.processSample(inL);
            float scR = sidechainFilterR.processSample(inR);
            float instantPeak = std::max(std::abs(scL), std::abs(scR));

            // Peak envelope follower: instant peak capture, smooth 40 ms hold
            // Prevents detector from dropping to zero on wave zero-crossings!
            if (instantPeak > detectorEnv)
                detectorEnv = instantPeak;
            else
                detectorEnv *= detectorHoldCoeff;

            float detPeakDb = (detectorEnv > 1.0e-5f) ? (20.0f * std::log10(detectorEnv)) : -100.0f;

            // Soft-Knee 5.0 dB Limiting Curve
            float targetGainDb = 0.0f;
            if (detPeakDb <= ceilingDb - halfKnee)
            {
                targetGainDb = 0.0f; // Below soft knee (-3.5 dBFS), full pass-through
            }
            else if (detPeakDb >= ceilingDb + halfKnee)
            {
                targetGainDb = ceilingDb - detPeakDb; // Above soft knee (+1.5 dBFS), full brickwall attenuation
            }
            else
            {
                // Inside soft knee (-3.5 to +1.5 dBFS): smooth parabolic transition
                float delta = detPeakDb - ceilingDb + halfKnee;
                float reductionDb = (delta * delta) / (2.0f * kneeWidthDb);
                targetGainDb = -reductionDb;
            }

            float targetGainLin = std::pow(10.0f, targetGainDb / 20.0f);

            // Ballistics: Attack 10.5 ms, Release 520.0 ms
            if (targetGainLin < gainFactor)
                gainFactor += (targetGainLin - gainFactor) * attackCoeff;
            else
                gainFactor += (targetGainLin - gainFactor) * releaseCoeff;

            gainFactor = juce::jlimit(0.0001f, 1.0f, gainFactor);

            // Apply gain reduction to delayed audio
            float outL = delayedL * gainFactor;
            float outR = delayedR * gainFactor;

            // Strict lookahead brickwall safety clamp inside oversampler
            if (std::abs(outL) > ceilingLin)
            {
                float safeGain = ceilingLin / std::abs(outL);
                outL *= safeGain;
                outR *= safeGain;
                gainFactor = std::min(gainFactor, safeGain);
            }
            if (std::abs(outR) > ceilingLin)
            {
                float safeGain = ceilingLin / std::abs(outR);
                outL *= safeGain;
                outR *= safeGain;
                gainFactor = std::min(gainFactor, safeGain);
            }

            osChannelL[i] = std::clamp(outL, -ceilingLin, ceilingLin);
            osChannelR[i] = std::clamp(outR, -ceilingLin, ceilingLin);

            float currentGR = -20.0f * std::log10(std::max(1.0e-4f, gainFactor));
            blockMaxGRDb = std::max(blockMaxGRDb, currentGR);
        }

        // 2. Downsample 4x back to project sample rate
        oversampling->processSamplesDown(inBlock);

        // 3. Safety Clamp: бескомпромиссный аппаратный срез на самом выходе
        // sample = std::clamp(sample, -0.89125f, 0.89125f);
        float blockMaxOut = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* chData = buffer.getWritePointer(ch);
            for (int s = 0; s < numSamples; ++s)
            {
                chData[s] = std::clamp(chData[s], -ceilingLin, ceilingLin);
                blockMaxOut = std::max(blockMaxOut, std::abs(chData[s]));
            }
        }

        // 4. Telemetry update with smooth ballistic return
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
    float getTargetGainDb() const noexcept    { return targetGainBoostDb; }

private:
    static constexpr size_t MaxDelaySize = 8192; // Power of 2 for fast bitmask
    static constexpr size_t bufMask = MaxDelaySize - 1;

    double sampleRate = 44100.0;
    int lookaheadSamples = 66; // 1.50 ms at 44.1 kHz
    int osLookaheadSamples = 264;

    float targetGainBoostDb = 0.0f;
    float currentGainBoostDb = 0.0f;

    float attackCoeff  = 0.01f;
    float releaseCoeff = 0.001f;
    float detectorHoldCoeff = 0.999f;
    float decayCoeff   = 0.99f;

    float detectorEnv = 0.0f;
    float gainFactor = 1.0f;

    juce::dsp::IIR::Filter<float> sidechainFilterL;
    juce::dsp::IIR::Filter<float> sidechainFilterR;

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
};

} // namespace TomFix
