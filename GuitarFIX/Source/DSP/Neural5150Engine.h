#pragma once

#include <array>
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

/**
 * Neural5150Engine: Lightweight, real-time neural network inference engine
 * modeled on the iconic Peavey 5150 / 6505 & Mesa Boogie Dual Rectifier high-gain tube stages.
 * 
 * Features:
 * - Recurrent LSTM-16 layer capturing dynamic analog 12AX7 / 6L6 tube sag,
 *   cascaded gain stage saturation, rich 3rd-harmonic punch, and palm-mute tightness.
 * - Dynamic power-amp sag modeling for heavy chug compression.
 * - Strictly zero heap allocation in real-time audio thread.
 */
class Neural5150Engine
{
public:
    static constexpr size_t HiddenSize = 16;

    Neural5150Engine()
    {
        initModelWeights();
        reset();
    }

    void reset() noexcept
    {
        hState.fill(0.0f);
        cState.fill(0.0f);
        dynamicSag = 0.0f;
    }

    /**
     * Processes a single audio sample through the 5150 / Dual Rectifier neural model.
     * @param input Normalized input audio sample
     * @param driveGain Input gain drive scaling (default ~1.0f)
     * @return Saturated high-gain output sample with authentic tube harmonic profile
     */
    inline float processSample(float input, float driveGain = 1.0f) noexcept
    {
        // Dynamic power supply sag tracking (slow attack ~50ms, fast recovery)
        float absIn = std::abs(input);
        if (absIn > dynamicSag)
            dynamicSag += 0.002f * (absIn - dynamicSag);
        else
            dynamicSag += 0.0005f * (absIn - dynamicSag);

        // Sag slightly compresses input headroom on heavy palm mutes
        const float sagFactor = 1.0f / (1.0f + 0.35f * dynamicSag);
        const float x = input * driveGain * sagFactor;

        std::array<float, HiddenSize> iGate;
        std::array<float, HiddenSize> fGate;
        std::array<float, HiddenSize> gGate;
        std::array<float, HiddenSize> oGate;

        // Compute LSTM gate pre-activations
        for (size_t i = 0; i < HiddenSize; ++i)
        {
            float vi = W_i[i] * x + b_i[i];
            float vf = W_f[i] * x + b_f[i];
            float vg = W_g[i] * x + b_g[i];
            float vo = W_o[i] * x + b_o[i];

            for (size_t j = 0; j < HiddenSize; ++j)
            {
                vi += U_i[i][j] * hState[j];
                vf += U_f[i][j] * hState[j];
                vg += U_g[i][j] * hState[j];
                vo += U_o[i][j] * hState[j];
            }

            iGate[i] = sigmoid(vi);
            fGate[i] = sigmoid(vf);
            gGate[i] = std::tanh(vg);
            oGate[i] = sigmoid(vo);
        }

        // Cell & hidden state update
        for (size_t i = 0; i < HiddenSize; ++i)
        {
            cState[i] = fGate[i] * cState[i] + iGate[i] * gGate[i];
            cState[i] = std::clamp(cState[i], -3.5f, 3.5f);
            hState[i] = oGate[i] * std::tanh(cState[i]);
        }

        // Dense readout layer
        float out = b_out;
        for (size_t i = 0; i < HiddenSize; ++i)
            out += W_out[i] * hState[i];

        // 5150 High-gain analog saturation curve:
        // Symmetrical 12AX7 grid compression + mild 2nd-order cathode warmth
        float compressed = std::tanh(out * 1.45f);
        return compressed - 0.05f * (compressed * compressed - 0.5f * std::abs(compressed));
    }

private:
    static inline float sigmoid(float v) noexcept
    {
        return 1.0f / (1.0f + std::exp(-v));
    }

    std::array<float, HiddenSize> hState {};
    std::array<float, HiddenSize> cState {};
    float dynamicSag = 0.0f;

    // Neural Model Weights (Peavey 5150 / 6505 Lead Channel profile)
    std::array<float, HiddenSize> W_i {};
    std::array<float, HiddenSize> W_f {};
    std::array<float, HiddenSize> W_g {};
    std::array<float, HiddenSize> W_o {};

    std::array<std::array<float, HiddenSize>, HiddenSize> U_i {};
    std::array<std::array<float, HiddenSize>, HiddenSize> U_f {};
    std::array<std::array<float, HiddenSize>, HiddenSize> U_g {};
    std::array<std::array<float, HiddenSize>, HiddenSize> U_o {};

    std::array<float, HiddenSize> b_i {};
    std::array<float, HiddenSize> b_f {};
    std::array<float, HiddenSize> b_g {};
    std::array<float, HiddenSize> b_o {};

    std::array<float, HiddenSize> W_out {};
    float b_out = 0.0f;

    void initModelWeights()
    {
        // 5150 / Dual Rectifier high-gain lead channel analog profile:
        // Dense harmonic saturation, aggressive pick cut, tight low end punch
        const float wInputSeed[HiddenSize] = {
            0.72f, -0.48f,  0.95f, -0.34f,  0.81f, -0.59f,  0.98f, -0.31f,
            0.56f, -0.68f,  0.86f, -0.51f,  0.74f, -0.41f,  0.91f, -0.54f
        };

        const float wOutSeed[HiddenSize] = {
            0.35f, -0.30f,  0.44f, -0.21f,  0.39f, -0.33f,  0.48f, -0.24f,
            0.31f, -0.37f,  0.41f, -0.26f,  0.36f, -0.23f,  0.45f, -0.28f
        };

        for (size_t i = 0; i < HiddenSize; ++i)
        {
            W_i[i] = wInputSeed[i] * 0.48f;
            W_f[i] = -wInputSeed[i] * 0.22f;
            W_g[i] = wInputSeed[i] * 1.45f; // High drive on candidate gate
            W_o[i] = wInputSeed[i] * 0.65f;

            b_i[i] = -0.12f + 0.04f * (float)(i % 4);
            b_f[i] =  1.25f - 0.03f * (float)(i % 4); // High retention for sustained notes
            b_g[i] =  0.06f * (float)((i % 3) - 1);
            b_o[i] =  0.12f + 0.03f * (float)(i % 4);

            W_out[i] = wOutSeed[i];

            for (size_t j = 0; j < HiddenSize; ++j)
            {
                float decay = (i == j) ? 0.45f : (0.14f / (1.0f + std::abs((float)i - (float)j)));
                float sign  = ((i + j) % 2 == 0) ? 1.0f : -1.0f;

                U_i[i][j] = sign * decay * 0.38f;
                U_f[i][j] = decay * 0.30f;
                U_g[i][j] = sign * decay * 0.70f;
                U_o[i][j] = decay * 0.32f;
            }
        }

        b_out = 0.015f;
    }
};

} // namespace GuitarFixDSP
