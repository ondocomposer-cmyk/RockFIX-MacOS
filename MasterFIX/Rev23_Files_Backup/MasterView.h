#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"
#include "VisualizerComponent.h"
#include "BannerComponent.h"
#include "FaderCardComponent.h"
#include "OutputCardComponent.h"
#include "InfoCardComponent.h"
#include "../Common/InterPluginOfflineScanner.h"

class MasterFixAudioProcessor;

namespace MasterFixUI
{

class MasterView : public juce::Component, public juce::Timer
{
public:
    explicit MasterView(MasterFixAudioProcessor& proc);
    ~MasterView() override;

    void setTab(int tabIndex);
    int getTab() const noexcept { return currentTab; }

    void setLanguage(int langIndex);
    void updateMetering();

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    MasterFixAudioProcessor& processor;
    int currentTab = 0;
    int currentLanguage = 0;

    VisualizerComponent visualizer;
    BannerComponent banner;
    OutputCardComponent outputCard;

    // =========================================================================
    // TAB 0: START (Instant Offline Global Learn)
    // =========================================================================
    class StartScanCard : public juce::Component
    {
    public:
        StartScanCard();
        void paint(juce::Graphics& g) override;
        void resized() override;
        void setScanState(AsanovSound::OfflineScannerState state, int count);
        void setLanguage(int lang) { currentLang = lang; repaint(); }

        class ScanButton : public juce::Button
        {
        public:
            ScanButton();
            void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;
            void setScanState(AsanovSound::OfflineScannerState state, int count);

        private:
            AsanovSound::OfflineScannerState currentState { AsanovSound::OfflineScannerState::Idle };
            int calibratedCount { 0 };
            float pulsePhase { 0.0f };
        };

        ScanButton scanBtn;

    private:
        AsanovSound::OfflineScannerState currentState { AsanovSound::OfflineScannerState::Idle };
        int calibratedCount { 0 };
        int currentLang { 0 };
    };

    std::unique_ptr<StartScanCard> startScanCard;
    std::unique_ptr<InfoCardComponent> startWorkflowCard;

    // =========================================================================
    // TAB 1: REVERB (Parallel Plate Reverb)
    // =========================================================================
    class ReverbSpaceCard : public juce::Component
    {
    public:
        explicit ReverbSpaceCard(juce::AudioProcessorValueTreeState& apvts);
        ~ReverbSpaceCard() override;
        void paint(juce::Graphics& g) override;
        void resized() override;
        void setLanguage(int lang);

    private:
        juce::AudioProcessorValueTreeState& apvtsRef;
        juce::TextButton onBtn { "ON" };
        juce::TextButton offBtn { "OFF" };
        UnifiedTabLookAndFeel toggleLaf;

        juce::ComboBox sizeCombo;
        UnifiedComboBoxLookAndFeel comboLaf;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> sizeAttachment;

        int currentLang = 0;
        int sizeIdxCached = 1;
        bool isEnabledCached = true;

        void populateCombo();
        void updateToggleStates(bool isEnabled);
    };

    std::unique_ptr<ReverbSpaceCard> reverbSpaceCard;
    std::unique_ptr<FaderCardComponent> reverbAmountFader;
    std::unique_ptr<InfoCardComponent> reverbInfoCard;

    // =========================================================================
    // TAB 2: EQ (Master Bus Foundation & Genre Shapers)
    // =========================================================================
    class EQProfileCard : public juce::Component
    {
    public:
        explicit EQProfileCard(juce::AudioProcessorValueTreeState& apvts);
        ~EQProfileCard() override;
        void paint(juce::Graphics& g) override;
        void resized() override;
        void setLanguage(int lang);
        int getSelectedProfileIndex() const { return profileCombo.getSelectedId() - 1; }

        std::function<void(int profileIdx)> onProfileChanged;

    private:
        juce::AudioProcessorValueTreeState& apvtsRef;
        juce::ComboBox profileCombo;
        UnifiedComboBoxLookAndFeel comboLaf;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> profileAttachment;

        int currentLang = 0;
        int cachedProfileIdx = 1;
        void populateCombo();
    };

    std::unique_ptr<EQProfileCard> eqProfileCard;
    std::unique_ptr<FaderCardComponent> cleanMudFader;
    std::unique_ptr<FaderCardComponent> stereoAirFader;

    // =========================================================================
    // TAB 3: COMP
    // =========================================================================
    std::unique_ptr<InfoCardComponent> compInfo;
    std::unique_ptr<FaderCardComponent> compGlue;

    // =========================================================================
    // TAB 4: LIMIT
    // =========================================================================
    std::unique_ptr<InfoCardComponent> limitInfo;
    std::unique_ptr<FaderCardComponent> limitCeiling;

    // =========================================================================
    // TAB 5: CLIP
    // =========================================================================
    std::unique_ptr<InfoCardComponent> clipInfo;
    std::unique_ptr<FaderCardComponent> clipDrive;

    void updateTabVisibility();
    void syncEQNodes();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MasterView)
};

} // namespace MasterFixUI
