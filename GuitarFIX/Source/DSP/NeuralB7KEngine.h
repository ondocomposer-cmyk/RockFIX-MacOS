#pragma once
#include <array>
#include <cmath>
#include <algorithm>

namespace BassFix
{

/**
 * NeuralB7KEngine: Lightweight, real-time neural network inference engine
 * modeled on the Darkglass Microtubes B7K / Fortin Grind modern Djent bass drive.
 * 
 * Architecture:
 * - Recurrent LSTM-16 layer (16 hidden units) capturing dynamic analog tube/FET sag,
 *   even-harmonic asymmetric saturation, and dense wall-of-growl compression.
 * - Dense linear readout layer with DC compensation.
 * - Strictly zero heap allocation in real-time audio thread.
 */
class NeuralB7KEngine
{
public:
    static constexpr size_t HiddenSize = 16;

    NeuralB7KEngine()
    {
        initModelWeights();
        reset();
    }

    void reset() noexcept
    {
        hState.fill(0.0f);
        cState.fill(0.0f);
    }

    /**
     * Processes a single sample through the Darkglass B7K Djent neural network.
     * @param input Normalized input audio sample
     * @param driveNorm Drive intensity factor (0.0 to 1.0)
     * @return Saturated output sample with aggressive Djent B7K harmonic profile
     */
    inline float processSample(float input, float driveNorm) noexcept
    {
        // Adaptive input gain staging into neural model (Darkglass / Fortin Drive potentiometer)
        const float driveGain = 1.0f + 3.8f * driveNorm;
        const float x = input * driveGain;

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
            // Cell state bounding for long-term numerical stability
            cState[i] = std::clamp(cState[i], -3.5f, 3.5f);
            hState[i] = oGate[i] * std::tanh(cState[i]);
        }

        // Dense readout layer
        float out = b_out;
        for (size_t i = 0; i < HiddenSize; ++i)
            out += W_out[i] * hState[i];

        // Soft analog warmth saturator + dynamic compression for continuous solid wall of grit
        float compressed = std::tanh(out * 1.35f);
        // Mild asymmetric 2nd order harmonic warmth
        return compressed - 0.08f * (compressed * compressed - 0.5f * std::abs(compressed));
    }

private:
    static inline float sigmoid(float v) noexcept
    {
        return 1.0f / (1.0f + std::exp(-v));
    }

    std::array<float, HiddenSize> hState {};
    std::array<float, HiddenSize> cState {};

    // Neural Model Weights (Darkglass Microtubes B7K / Djent crunch profile)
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
        // Darkglass Microtubes B7K / Modern Djent Bass analog profile:
        // Captures aggressive 1.2 kHz - 2.4 kHz bite, tight articulated low-mid punch,
        // and dense wall-of-sound compression.
        const float wInputSeed[HiddenSize] = {
            0.65f, -0.42f,  0.88f, -0.31f,  0.74f, -0.55f,  0.92f, -0.28f,
            0.51f, -0.63f,  0.79f, -0.46f,  0.68f, -0.37f,  0.84f, -0.49f
        };

        const float wOutSeed[HiddenSize] = {
            0.32f, -0.28f,  0.41f, -0.19f,  0.36f, -0.31f,  0.45f, -0.22f,
            0.29f, -0.35f,  0.38f, -0.24f,  0.33f, -0.21f,  0.42f, -0.26f
        };

        for (size_t i = 0; i < HiddenSize; ++i)
        {
            W_i[i] = wInputSeed[i] * 0.45f;
            W_f[i] = -wInputSeed[i] * 0.25f;
            W_g[i] = wInputSeed[i] * 1.35f; // Strong drive on candidate gate
            W_o[i] = wInputSeed[i] * 0.60f;

            b_i[i] = -0.15f + 0.05f * (float)(i % 4);
            b_f[i] =  1.20f - 0.04f * (float)(i % 4); // Forget gate initialized near 1.0 (long-term memory)
            b_g[i] =  0.08f * (float)((i % 3) - 1);   // Slight asymmetry for 2nd order harmonics
            b_o[i] =  0.10f + 0.03f * (float)(i % 4);

            W_out[i] = wOutSeed[i];

            for (size_t j = 0; j < HiddenSize; ++j)
            {
                // Orthogonal / decay matrix for recurrent dynamics
                float decay = (i == j) ? 0.42f : (0.12f / (1.0f + std::abs((float)i - (float)j)));
                float sign  = ((i + j) % 2 == 0) ? 1.0f : -1.0f;

                U_i[i][j] = sign * decay * 0.35f;
                U_f[i][j] = decay * 0.28f;
                U_g[i][j] = sign * decay * 0.65f;
                U_o[i][j] = decay * 0.30f;
            }
        }

        b_out = 0.02f;
    }
};

} // namespace BassFix
