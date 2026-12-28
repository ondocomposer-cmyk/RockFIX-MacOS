#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include <functional>
#include <array>
#include <vector>

namespace GuitarFixUI
{

// ==============================================================================
// Mini Stage Map (Живой полукруглый радар сцены)
// ==============================================================================
class MiniStageMapComponent : public juce::Component
{
public:
    MiniStageMapComponent();
    ~MiniStageMapComponent() override = default;

    void setConfiguration(int slotIndex, int trackModeIndex, bool isLead);
    void setLanguage(int langIndex);

    void paint(juce::Graphics& g) override;

private:
    int slot = 2;
    int trackMode = 0;
    bool lead = false;
    int currentLang = 0;
};

// ==============================================================================
// SetupWizardComponent (Интерактивный мастер настройки GuitarFIX)
// ==============================================================================
class SetupWizardComponent : public juce::Component
{
public:
    enum class Step
    {
        Role = 0,
        InputSignal = 1,
        Placement = 2,
        TonePreset = 3,
        Summary = 4
    };

    SetupWizardComponent();
    ~SetupWizardComponent() override;

    std::function<void(int slotIndex, int sourceMode, int trackMode, int presetIndex, bool openSidechain)> onWizardFinished;
    std::function<void()> onWizardSkipped;

    void startWizard(int initialSlot = -1);
    void setStepForPreview(Step step)
    {
        currentStep = step;
        rebuildPlacementCards();
        rebuildPresetCards();
        updateVisibilityForCurrentStep();
        resized();
        repaint();
    }
    void setLanguage(int langIndex);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    Step currentStep = Step::Role;
    int currentLang = 0; // 0 = RU, 1 = EN

    int selectedSlot = 2;        // 0: Bass, 1: Ac, 2: Rhy, 3: Clean, 4: LeadClean, 5: LeadDist
    int selectedSourceMode = 0;  // 0: Raw DI + Pedals, 1: Pedal In Line, 2: Mic'd Amp/Processor
    int selectedTrackMode = 0;   // 0: Left, 1: Right, 2: Doubler (or 0: Solo, 1: Duet for lead)
    int selectedPreset = 0;      // 0..5

    // Top Controls
    juce::TextButton backBtn;
    juce::TextButton skipBtn;

    // Mini Stage Map Radar
    MiniStageMapComponent stageMap;

    // Step 1: Instrument Role Tiles
    struct RoleCard : public juce::Component
    {
        int slotIndex = 0;
        juce::String nameRu;
        juce::String nameEn;
        juce::Colour glowColor;
        juce::Image iconImage;
        bool isHovered = false;
        std::function<void(int)> onClick;

        void mouseEnter(const juce::MouseEvent&) override { isHovered = true; repaint(); }
        void mouseExit(const juce::MouseEvent&) override { isHovered = false; repaint(); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (e.mouseWasClicked() && onClick)
                onClick(slotIndex);
        }
        void paint(juce::Graphics& g) override;
    };
    std::array<std::unique_ptr<RoleCard>, 6> roleCards;

    // Step 2: Input Signal Cards (3-Mode: Raw DI + Pedals, Pedal In Line, Mic'd Amp)
    struct InputCard : public juce::Component
    {
        int sourceMode = 0;
        bool isSelected = false;
        bool isHovered = false;
        int currentLang = 0;
        std::function<void(int)> onClick;

        void mouseEnter(const juce::MouseEvent&) override { isHovered = true; repaint(); }
        void mouseExit(const juce::MouseEvent&) override { isHovered = false; repaint(); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (e.mouseWasClicked() && onClick)
                onClick(sourceMode);
        }
        void paint(juce::Graphics& g) override;
    };
    std::array<std::unique_ptr<InputCard>, 3> inputCards;

    // Step 3: Mix Placement Cards
    struct PlacementCard : public juce::Component
    {
        int modeIndex = 0;
        bool isSelected = false;
        bool isHovered = false;
        juce::String titleRu, titleEn;
        juce::String subRu, subEn;
        juce::String descRu, descEn;
        int currentLang = 0;
        std::function<void(int)> onClick;

        void mouseEnter(const juce::MouseEvent&) override { isHovered = true; repaint(); }
        void mouseExit(const juce::MouseEvent&) override { isHovered = false; repaint(); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (e.mouseWasClicked() && onClick)
                onClick(modeIndex);
        }
        void paint(juce::Graphics& g) override;
    };
    std::vector<std::unique_ptr<PlacementCard>> placementCards;
    juce::TextButton placementNextBtn;

    // Step 4: Tone Preset Cards
    struct PresetCard : public juce::Component
    {
        int presetIndex = 0;
        bool isSelected = false;
        bool isHovered = false;
        juce::String name;
        juce::String desc;
        std::function<void(int)> onClick;

        void mouseEnter(const juce::MouseEvent&) override { isHovered = true; repaint(); }
        void mouseExit(const juce::MouseEvent&) override { isHovered = false; repaint(); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (e.mouseWasClicked() && onClick)
                onClick(presetIndex);
        }
        void paint(juce::Graphics& g) override;
    };
    std::array<std::unique_ptr<PresetCard>, 6> presetCards;

    // Step 5: Summary
    juce::TextButton startMixingBtn;

    void updateVisibilityForCurrentStep();
    void rebuildPlacementCards();
    void rebuildPresetCards();
    void goToNextStep();
    void goToPreviousStep();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SetupWizardComponent)
};

} // namespace GuitarFixUI
