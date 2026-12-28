#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "DesignSystem.h"
#include <vector>
#include <functional>

namespace DrumFixUI
{

enum class VisualizerMode
{
    Waveform,
    Limiter,
    Gate,
    Compressor,
    Equalizer,
    Saturation,
    TomsStart,
    OverheadsStart
};

struct EQBandNode
{
    float freqHz = 1000.0f;
    float gainDb = 0.0f;
    juce::Colour nodeColor = Colors::neonCyan;
    juce::String label;
    bool isDragging = false;
};

class VisualizerComponent : public juce::Component, public juce::Timer
{
public:
    VisualizerComponent();
    ~VisualizerComponent() override;

    void setMode(VisualizerMode newMode);
    VisualizerMode getMode() const noexcept { return mode; }

    void setLanguage(int lang) { currentLanguage = lang; repaint(); }
    int getLanguage() const noexcept { return currentLanguage; }

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

    // Audio Waveform feed
    void pushSample(float sample);
    void pushGateSamples(const float* inSamples, int numSamples, float gateEnvelope, float grDb = 0.0f);
    void pushTomsSamples(const float* outSamples, int numSamples);
    void setTomsModeIndex(int idx) { tomsModeIndex = idx; repaint(); }
    int getTomsModeIndex() const noexcept { return tomsModeIndex; }

    void pushOverheadsSamples(const float* outSamples, int numSamples);
    void setOverheadsModeIndex(int idx) { overheadsModeIndex = idx; repaint(); }
    int getOverheadsModeIndex() const noexcept { return overheadsModeIndex; }
    void pushSaturationSamples(const float* inSamples, const float* outSamples, int numSamples, float drive = 0.0f, float sub = 0.0f);
    void pushCompressorSamples(const float* inSamples, const float* outSamples, int numSamples, float grDb);
    void pushLimiterSamples(const float* inSamples, const float* outSamples, int numSamples, float grDb, float deltaDb = 0.0f);
    void setThresholdDb(float threshDb) { thresholdDb = threshDb; repaint(); }
    void setReductionDb(float redDb) { reductionDb = redDb; }

    // EQ Nodes
    void setEQBands(const std::vector<EQBandNode>& bands);
    void updateEQBandGain(int bandIndex, float gainDb);
    void updateEQBandFreq(int bandIndex, float freqHz);
    std::function<void(int bandIndex, float newGainDb)> onEQNodeDragged;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    void setSnareNotchActive(bool active)
    {
        if (snareNotchActive != active)
        {
            snareNotchActive = active;
            repaint();
        }
    }

    void setSnareBleedDuckingDb(float duckDb)
    {
        if (std::abs(snareBleedDuckingDb - duckDb) > 0.05f)
        {
            snareBleedDuckingDb = duckDb;
            repaint();
        }
    }
    float getSnareBleedDuckingDb() const noexcept { return snareBleedDuckingDb; }

private:
    VisualizerMode mode = VisualizerMode::Waveform;
    bool snareNotchActive = false;
    float snareBleedDuckingDb = 0.0f;

    // Waveform ring buffer
    static constexpr int bufferSize = 256;
    std::vector<float> waveBuffer;
    int writeIndex = 0;

    // Saturation Dual Waveform buffers & telemetry (from KickFixer Kick SAT)
    static constexpr int satWaveformSize = 512;
    std::array<float, satWaveformSize> rawInWaveform {};
    std::array<float, satWaveformSize> rawOutWaveform {};
    std::array<float, satWaveformSize> displayInWaveform {};
    std::array<float, satWaveformSize> displayOutWaveform {};
    float tapeDrive = 0.0f;
    float subEnergy = 0.0f;
    float animPhase = 0.0f;

    // Compressor Dual Waveform & Telemetry (from KickFixer Kick COMP)
    static constexpr int compHistorySize = 120;
    std::array<float, compHistorySize> compGrHistory {};
    std::array<float, compHistorySize> compInPeakHistory {};
    std::array<float, compHistorySize> compOutPeakHistory {};
    int compHistoryWritePos = 0;
    float compPeakHoldIn = 0.0f;
    float compPeakHoldOut = 0.0f;

    static constexpr int compWaveformSize = 512;
    std::array<float, compWaveformSize> compRawInWaveform {};
    std::array<float, compWaveformSize> compRawOutWaveform {};
    std::array<float, compWaveformSize> compDisplayInWaveform {};
    std::array<float, compWaveformSize> compDisplayOutWaveform {};

    // Limiter Dual Waveform & Telemetry (from SnareFix Snare LIMIT)
    static constexpr int limitHistorySize = 120;
    std::array<float, limitHistorySize> limitGrHistory {};
    std::array<float, limitHistorySize> limitDeltaHistory {};
    std::array<float, limitHistorySize> limitInPeakHistory {};
    std::array<float, limitHistorySize> limitOutPeakHistory {};
    int limitHistoryWritePos = 0;
    float limitPeakHoldIn = 0.0f;
    float limitPeakHoldOut = 0.0f;

    static constexpr int limitWaveformSize = 512;
    std::array<float, limitWaveformSize> limitRawInWaveform {};
    std::array<float, limitWaveformSize> limitRawOutWaveform {};
    std::array<float, limitWaveformSize> limitDisplayInWaveform {};
    std::array<float, limitWaveformSize> limitDisplayOutWaveform {};

    // Gate Dual Waveform & Rolling Envelope (from SnareFix Snare GATE)
    static constexpr int gateHistorySize = 120;
    std::array<float, gateHistorySize> gateEnvHistory {};
    int gateHistoryWritePos = 0;

    static constexpr int gateWaveformSize = 512;
    std::array<float, gateWaveformSize> gateRawWaveform {};
    std::array<float, gateWaveformSize> gateDisplayWaveform {};

    // Toms START Waveform & Drum Highlight (from TomFIX toms start RACK TOM)
    static constexpr int tomsWaveformSize = 512;
    std::array<float, tomsWaveformSize> tomsRawWaveform {};
    std::array<float, tomsWaveformSize> tomsDisplayWaveform {};
    int tomsModeIndex = 0; // 0=Stereo, 1=Rack1, 2=Rack2, 3=Floor1, 4=Floor2
    int overheadsModeIndex = 0; // 0=All Cymbals Stereo, 1=Crash L, 2=Crash R, 3=Ride, 4=China/Splash
    int currentLanguage = 0;

    float thresholdDb = -18.0f;
    float reductionDb = 0.0f;

    std::vector<EQBandNode> eqBands;
    int activeDraggingBand = -1;

    float freqToX(float freqHz, float width) const;
    float gainToY(float gainDb, float height) const;
    float yToGain(float y, float height) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VisualizerComponent)
};

} // namespace DrumFixUI
