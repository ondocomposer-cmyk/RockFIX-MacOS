#include "MixModuleView.h"
#include "../PluginProcessor.h"
#include "../Common/Localization.h"

namespace MasterFixUI
{

// ==============================================================================
// VcaSlider Implementation
// ==============================================================================
VcaSlider::VcaSlider()
{
    setSliderStyle(juce::Slider::LinearVertical);
    setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    setRange(-24.0, 6.0, 0.1);
    setDoubleClickReturnValue(true, 0.0);
}

void VcaSlider::mouseDoubleClick(const juce::MouseEvent&)
{
    setValue(0.0, juce::sendNotificationAsync);
}

void VcaSlider::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (wheel.deltaY != 0.0f)
    {
        float step = (wheel.deltaY > 0.0f) ? 0.5f : -0.5f;
        setValue(std::clamp((float)getValue() + step, -24.0f, 6.0f), juce::sendNotificationAsync);
    }
}

// ==============================================================================
// SoloMuteLookAndFeel Implementation
// ==============================================================================
void SoloMuteLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                              const juce::Colour& /*backgroundColour*/,
                                              bool isMouseOverButton, bool isButtonDown)
{
    auto bounds = button.getLocalBounds().toFloat();
    const bool isToggled = button.getToggleState();
    const juce::String text = button.getButtonText();
    const bool isMute = (text == "M");

    juce::Colour bgCol;
    juce::Colour borderCol;

    if (isMute)
    {
        if (isToggled)
        {
            bgCol = juce::Colour(0xffef4444); // Bright Red
            borderCol = juce::Colour(0xffff7675);
        }
        else
        {
            bgCol = isMouseOverButton ? juce::Colour(0xff222730) : juce::Colour(0xff181c22);
            borderCol = juce::Colour(0xff2d3644);
        }
    }
    else // Solo
    {
        if (isToggled)
        {
            bgCol = juce::Colour(0xfff59e0b); // Bright Amber / Yellow
            borderCol = juce::Colour(0xfffcd34d);
        }
        else
        {
            bgCol = isMouseOverButton ? juce::Colour(0xff222730) : juce::Colour(0xff181c22);
            borderCol = juce::Colour(0xff2d3644);
        }
    }

    if (isButtonDown)
        bgCol = bgCol.darker(0.2f);

    g.setColour(bgCol);
    g.fillRoundedRectangle(bounds, 3.0f);

    g.setColour(borderCol);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 3.0f, 1.0f);
}

void SoloMuteLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button,
                                        bool /*isMouseOverButton*/, bool /*isButtonDown*/)
{
    const bool isToggled = button.getToggleState();
    const juce::String text = button.getButtonText();
    const bool isMute = (text == "M");

    juce::Colour textCol;
    if (isMute)
    {
        textCol = isToggled ? juce::Colours::white : juce::Colour(0xff8a94a6);
    }
    else
    {
        textCol = isToggled ? juce::Colours::black : juce::Colour(0xff8a94a6);
    }

    g.setFont(getUnifiedFont(11.0f, true));
    g.setColour(textCol);
    g.drawText(text, button.getLocalBounds(), juce::Justification::centred, false);
}

// ==============================================================================
// VcaChannelStrip Implementation
// ==============================================================================
VcaChannelStrip::VcaChannelStrip(AsanovSound::VcaGroupId grp,
                                 juce::AudioProcessorValueTreeState& apvts,
                                 juce::LookAndFeel* faderLaf,
                                 SoloMuteLookAndFeel* smLaf)
    : groupId(grp)
{
    const char* paramId = AsanovSound::getVcaParamId(groupId);

    // Solo & Mute Buttons
    soloBtn.setLookAndFeel(smLaf);
    soloBtn.setClickingTogglesState(true);
    addAndMakeVisible(soloBtn);
    soloAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, juce::String(paramId) + "_solo", soloBtn);

    muteBtn.setLookAndFeel(smLaf);
    muteBtn.setClickingTogglesState(true);
    addAndMakeVisible(muteBtn);
    muteAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, juce::String(paramId) + "_mute", muteBtn);

    // Fader
    slider.setLookAndFeel(faderLaf);
    slider.onValueChange = [this]() { repaint(); };
    addAndMakeVisible(slider);
    sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, paramId, slider);
}

VcaChannelStrip::~VcaChannelStrip()
{
    sliderAttachment.reset();
    soloAttachment.reset();
    muteAttachment.reset();
    slider.setLookAndFeel(nullptr);
    soloBtn.setLookAndFeel(nullptr);
    muteBtn.setLookAndFeel(nullptr);
}

void VcaChannelStrip::setTrackCount(int count)
{
    if (trackCount != count)
    {
        trackCount = count;
        repaint();
    }
}

void VcaChannelStrip::updatePeak()
{
    float newPeak = AsanovSound::InterPluginGlobalHub::getInstance().fetchAndResetGroupPeak(groupId);
    if (newPeak > currentPeakLin)
    {
        currentPeakLin = newPeak;
    }
    else
    {
        // 350 ms decay ballistic at 30 Hz: ~0.90
        currentPeakLin *= 0.90f;
        if (currentPeakLin < 0.0001f)
            currentPeakLin = 0.0f;
    }
}

void VcaChannelStrip::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const int w = getWidth();
    const int h = getHeight();

    // Channel strip chassis gradient
    juce::ColourGradient bg(juce::Colour(0xff181d24), bounds.getCentreX(), bounds.getY(),
                            juce::Colour(0xff12161c), bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillRoundedRectangle(bounds, 6.0f);

    g.setColour(juce::Colour(0xff273341));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 6.0f, 1.0f);

    // Subtle cyan top glowing highlight
    g.setColour(Colors::neonCyan.withAlpha(0.35f));
    g.fillRoundedRectangle(bounds.getX() + 8.0f, bounds.getY(), bounds.getWidth() - 16.0f, 2.0f, 1.0f);

    // Group Title (Adaptive font size)
    const float titleFontPt = (w >= 85) ? 11.0f : ((w >= 65) ? 9.5f : 8.5f);
    g.setFont(getUnifiedFont(titleFontPt, true));
    g.setColour(Colors::mintWhite);
    const int titleH = (w >= 70) ? 16 : 14;
    g.drawFittedText(AsanovSound::getVcaGroupName(groupId),
                     juce::Rectangle<int>(2, 4, w - 4, titleH),
                     juce::Justification::centred, 1, 0.60f);

    // Track Count Badge (e.g. ×1, ×5)
    const int badgeW = (w >= 80) ? 28 : 22;
    const int badgeH = (w >= 80) ? 15 : 13;
    const int badgeX = (w - badgeW) / 2;
    const int badgeY = (w >= 70) ? 23 : 19;

    g.setColour(Colors::neonCyan.withAlpha(0.18f));
    g.fillRoundedRectangle((float)badgeX, (float)badgeY, (float)badgeW, (float)badgeH, 3.5f);
    g.setColour(Colors::neonCyan.withAlpha(0.60f));
    g.drawRoundedRectangle((float)badgeX, (float)badgeY, (float)badgeW, (float)badgeH, 3.5f, 0.8f);

    juce::String badgeStr = juce::String::charToString(0x00D7) + juce::String(trackCount); // "×N"
    const float badgeFontPt = (w >= 80) ? 9.5f : 8.5f;
    g.setFont(getUnifiedFont(badgeFontPt, true));
    g.setColour(Colors::neonCyan);
    g.drawText(badgeStr, badgeX, badgeY, badgeW, badgeH, juce::Justification::centred);

    // 0.0 dB reference tick across slider groove
    const float trackY = (float)slider.getY() + 8.0f;
    const float trackH = (float)slider.getHeight() - 16.0f;
    const float zeroY = trackY + trackH * 0.20f;

    g.setColour(Colors::neonCyan.withAlpha(0.40f));
    g.drawLine((float)slider.getX() + 3.0f, zeroY, (float)slider.getRight() - 3.0f, zeroY, 1.0f);

    // Peak Meter Bar right beside slider
    const float mW = (w >= 75) ? 5.0f : ((w >= 60) ? 4.0f : 3.0f);
    const float mSpacing = (w >= 75) ? 4.0f : 2.0f;
    const float mX = (float)slider.getRight() + mSpacing;
    const float mY = trackY;
    const float mH = trackH;

    // Meter groove
    g.setColour(juce::Colour(0xff090c0f));
    g.fillRoundedRectangle(mX, mY, mW, mH, mW * 0.5f);
    g.setColour(juce::Colour(0xff1d2530));
    g.drawRoundedRectangle(mX, mY, mW, mH, mW * 0.5f, 0.8f);

    if (currentPeakLin > 0.0001f && !muteBtn.getToggleState())
    {
        float peakDb = juce::Decibels::gainToDecibels(currentPeakLin, -60.0f);
        float norm = std::clamp((peakDb + 60.0f) / 60.0f, 0.0f, 1.0f);
        float barH = mH * norm;
        if (barH >= 1.0f)
        {
            float barY = mY + mH - barH;
            juce::Colour col = (peakDb >= -0.5f) ? Colors::accentRed
                             : ((peakDb >= -6.0f) ? Colors::accentAmber : Colors::accentGreen);

            g.setColour(col);
            g.fillRoundedRectangle(mX + 0.5f, barY, mW - 1.0f, barH, std::max(1.0f, mW * 0.4f));
        }
    }

    // Value readout below slider
    const int valH = (w >= 70) ? 20 : 16;
    const int valY = h - valH - 4;
    if (muteBtn.getToggleState())
    {
        const float valFontPt = (w >= 80) ? 10.5f : 9.0f;
        g.setFont(getUnifiedFont(valFontPt, true));
        g.setColour(juce::Colour(0xffef4444));
        g.drawText("MUTE", 0, valY, w, valH, juce::Justification::centred);
    }
    else
    {
        float val = (float)slider.getValue();
        juce::String valStr = (val > 0.05f ? "+" : "") + juce::String(val, 1) + " dB";
        const float valFontPt = (w >= 80) ? 10.0f : ((w >= 65) ? 9.0f : 8.0f);
        g.setFont(getUnifiedFont(valFontPt, true));
        juce::Colour textCol = (std::abs(val) < 0.05f) ? Colors::mintWhite
                             : ((val > 0.0f) ? Colors::neonCyan : Colors::textMuted);
        g.setColour(textCol);
        g.drawText(valStr, 0, valY, w, valH, juce::Justification::centred);
    }
}

void VcaChannelStrip::resized()
{
    const int w = getWidth();
    const int h = getHeight();

    // 1. Top Section & Solo/Mute
    const int topH = (w >= 70) ? 44 : 38;

    // Solo / Mute Buttons adaptive sizing
    int smBtnW, smBtnH, smGap;
    if (w >= 85)
    {
        smBtnW = 28;
        smBtnH = 20;
        smGap = 5;
    }
    else if (w >= 65)
    {
        smBtnW = std::clamp((w - 16) / 2, 20, 26);
        smBtnH = 18;
        smGap = 4;
    }
    else
    {
        smBtnW = std::clamp((w - 10) / 2, 16, 22);
        smBtnH = 16;
        smGap = 3;
    }

    const int smTotalW = smBtnW * 2 + smGap;
    const int smStartX = (w - smTotalW) / 2;

    soloBtn.setBounds(smStartX, topH, smBtnW, smBtnH);
    muteBtn.setBounds(smStartX + smBtnW + smGap, topH, smBtnW, smBtnH);

    // 2. Fader & Peak Meter
    const int sliderY = topH + smBtnH + ((w >= 70) ? 6 : 4);
    const int bottomH = (w >= 70) ? 26 : 22;
    const int sliderH = h - sliderY - bottomH;

    // Meter spacing & Slider bounds
    const int meterW = (w >= 75) ? 5 : ((w >= 60) ? 4 : 3);
    const int meterSpacing = (w >= 75) ? 4 : 2;
    const int sideMargin = (w >= 75) ? 6 : 3;

    const int sliderX = sideMargin;
    int sliderW = w - sideMargin * 2 - meterW - meterSpacing;
    sliderW = std::max(24, sliderW);

    slider.setBounds(sliderX, sliderY, sliderW, sliderH);
}

// ==============================================================================
// MasterReverbStrip Implementation
// ==============================================================================
MasterReverbStrip::MasterReverbStrip(MasterFixAudioProcessor& processor,
                                     juce::LookAndFeel* faderLaf,
                                     SoloMuteLookAndFeel* smLaf)
    : processorRef(processor)
{
    auto& apvts = processorRef.getAPVTS();

    // Power Toggle Buttons
    onBtn.setLookAndFeel(&powerLaf);
    offBtn.setLookAndFeel(&powerLaf);
    onBtn.setClickingTogglesState(false);
    offBtn.setClickingTogglesState(false);

    onBtn.onClick = [this]()
    {
        if (auto* p = processorRef.getAPVTS().getParameter("reverb_enable"))
            p->setValueNotifyingHost(1.0f);
        updatePowerButtonStates(true);
    };

    offBtn.onClick = [this]()
    {
        if (auto* p = processorRef.getAPVTS().getParameter("reverb_enable"))
            p->setValueNotifyingHost(0.0f);
        updatePowerButtonStates(false);
    };

    addAndMakeVisible(onBtn);
    addAndMakeVisible(offBtn);

    // Preset Buttons (Small, Medium, Large)
    smallBtn.setLookAndFeel(&presetLaf);
    mediumBtn.setLookAndFeel(&presetLaf);
    largeBtn.setLookAndFeel(&presetLaf);

    smallBtn.onClick = [this]()
    {
        if (auto* p = processorRef.getAPVTS().getParameter("reverb_size"))
            p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        updatePresetButtonStates(0);
    };
    mediumBtn.onClick = [this]()
    {
        if (auto* p = processorRef.getAPVTS().getParameter("reverb_size"))
            p->setValueNotifyingHost(p->convertTo0to1(1.0f));
        updatePresetButtonStates(1);
    };
    largeBtn.onClick = [this]()
    {
        if (auto* p = processorRef.getAPVTS().getParameter("reverb_size"))
            p->setValueNotifyingHost(p->convertTo0to1(2.0f));
        updatePresetButtonStates(2);
    };

    addAndMakeVisible(smallBtn);
    addAndMakeVisible(mediumBtn);
    addAndMakeVisible(largeBtn);

    // Solo & Mute
    soloBtn.setLookAndFeel(smLaf);
    soloBtn.setClickingTogglesState(true);
    addAndMakeVisible(soloBtn);
    soloAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, "reverb_solo", soloBtn);

    muteBtn.setLookAndFeel(smLaf);
    muteBtn.setClickingTogglesState(true);
    addAndMakeVisible(muteBtn);
    muteAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, "reverb_mute", muteBtn);

    // Fader
    amountSlider.setSliderStyle(juce::Slider::LinearVertical);
    amountSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    amountSlider.setLookAndFeel(faderLaf);
    amountSlider.onValueChange = [this]() { repaint(); };
    addAndMakeVisible(amountSlider);
    amountAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, "reverb_space_amount", amountSlider);

    // Initial states
    if (auto* enParam = apvts.getRawParameterValue("reverb_enable"))
        updatePowerButtonStates(enParam->load() > 0.5f);
    if (auto* szParam = apvts.getRawParameterValue("reverb_size"))
        updatePresetButtonStates(std::clamp((int)std::round(szParam->load()), 0, 2));
}

MasterReverbStrip::~MasterReverbStrip()
{
    amountAttachment.reset();
    soloAttachment.reset();
    muteAttachment.reset();

    amountSlider.setLookAndFeel(nullptr);
    soloBtn.setLookAndFeel(nullptr);
    muteBtn.setLookAndFeel(nullptr);
    onBtn.setLookAndFeel(nullptr);
    offBtn.setLookAndFeel(nullptr);
    smallBtn.setLookAndFeel(nullptr);
    mediumBtn.setLookAndFeel(nullptr);
    largeBtn.setLookAndFeel(nullptr);
}

void MasterReverbStrip::updatePowerButtonStates(bool isEnabled)
{
    onBtn.setToggleState(isEnabled, juce::dontSendNotification);
    offBtn.setToggleState(!isEnabled, juce::dontSendNotification);
    repaint();
}

void MasterReverbStrip::updatePresetButtonStates(int selectedIdx)
{
    smallBtn.setToggleState(selectedIdx == 0, juce::dontSendNotification);
    mediumBtn.setToggleState(selectedIdx == 1, juce::dontSendNotification);
    largeBtn.setToggleState(selectedIdx == 2, juce::dontSendNotification);
    repaint();
}

void MasterReverbStrip::updatePeak()
{
    float newPeak = processorRef.getReverbWetPeak();
    if (newPeak > currentPeakLin)
    {
        currentPeakLin = newPeak;
    }
    else
    {
        currentPeakLin *= 0.90f;
        if (currentPeakLin < 0.0001f)
            currentPeakLin = 0.0f;
    }
}

void MasterReverbStrip::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const int w = getWidth();
    const bool isEn = AsanovSound::Localization::isEnglish();

    // Dark Card Gradient
    juce::ColourGradient bg(juce::Colour(0xff1a1e26), bounds.getCentreX(), bounds.getY(),
                            juce::Colour(0xff12151c), bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillRoundedRectangle(bounds, 8.0f);

    g.setColour(juce::Colour(0xff2d3644));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 8.0f, 1.0f);

    // Glowing top accent
    g.setColour(Colors::neonCyan.withAlpha(0.40f));
    g.fillRoundedRectangle(bounds.getX() + 16.0f, bounds.getY(), bounds.getWidth() - 32.0f, 2.5f, 1.25f);

    // Title
    const float titleFontPt = (w >= 185) ? 12.0f : 10.5f;
    g.setFont(getUnifiedFont(titleFontPt, true));
    g.setColour(Colors::neonCyan);
    g.drawText("REVERB / SPACE", (int)bounds.getX() + 4, (int)bounds.getY() + 6, (int)bounds.getWidth() - 8, 16, juce::Justification::centred);

    // Preset specs info badge (Compact)
    int currentSize = 1;
    if (auto* p = processorRef.getAPVTS().getRawParameterValue("reverb_size"))
        currentSize = std::clamp((int)std::round(p->load()), 0, 2);

    juce::String specStr;
    if (currentSize == 0)
        specStr = "8 ms | 0.5 s | Warm (38%)";
    else if (currentSize == 1)
        specStr = "12 ms | 0.9 s | Studio (26%)";
    else
        specStr = "25 ms | 1.8 s | Stadium (24%)";

    const float badgeY = 86.0f;
    const float badgeH = 19.0f;
    auto badgeRect = juce::Rectangle<float>(bounds.getX() + 8.0f, bounds.getY() + badgeY, bounds.getWidth() - 16.0f, badgeH);
    g.setColour(juce::Colour(0xff13171e));
    g.fillRoundedRectangle(badgeRect, 4.0f);
    g.setColour(juce::Colour(0xff252e3b));
    g.drawRoundedRectangle(badgeRect.reduced(0.5f), 4.0f, 1.0f);

    const float specFontPt = (w >= 185) ? 9.5f : 8.5f;
    g.setFont(getUnifiedFont(specFontPt, true));
    g.setColour(Colors::accentAmber);
    g.drawText(specStr, badgeRect.toNearestInt(), juce::Justification::centred);

    // Peak Meter Bar right beside amountSlider (Width: 5 px)
    const float trackY = (float)amountSlider.getY() + 8.0f;
    const float trackH = (float)amountSlider.getHeight() - 16.0f;
    const float mW = 5.0f;
    const float mX = (float)amountSlider.getRight() + 4.0f;
    const float mY = trackY;
    const float mH = trackH;

    g.setColour(juce::Colour(0xff090c0f));
    g.fillRoundedRectangle(mX, mY, mW, mH, 2.5f);
    g.setColour(juce::Colour(0xff1d2530));
    g.drawRoundedRectangle(mX, mY, mW, mH, 2.5f, 0.8f);

    if (currentPeakLin > 0.0001f && !muteBtn.getToggleState() && onBtn.getToggleState())
    {
        float peakDb = juce::Decibels::gainToDecibels(currentPeakLin, -60.0f);
        float norm = std::clamp((peakDb + 60.0f) / 60.0f, 0.0f, 1.0f);
        float barH = mH * norm;
        if (barH >= 1.0f)
        {
            float barY = mY + mH - barH;
            juce::Colour col = (peakDb >= -0.5f) ? Colors::accentRed
                             : ((peakDb >= -6.0f) ? Colors::accentAmber : Colors::accentGreen);

            g.setColour(col);
            g.fillRoundedRectangle(mX + 0.5f, barY, mW - 1.0f, barH, 2.0f);
        }
    }

    // Fader readout below slider
    float val = (float)amountSlider.getValue();
    juce::String valStr = (val <= -59.5f) ? "-inf dB" : (juce::String(val, 1) + " dB");
    const float valFontPt = (w >= 185) ? 10.0f : 9.0f;
    g.setFont(getUnifiedFont(valFontPt, true));
    g.setColour(onBtn.getToggleState() && !muteBtn.getToggleState() ? Colors::neonCyan : Colors::textMuted);
    g.drawText(valStr, (int)bounds.getX() + 4, (int)amountSlider.getBottom() + 3, (int)bounds.getWidth() - 8, 18, juce::Justification::centred);

    // Compact Abbey Road Note
    g.setFont(getUnifiedFont(8.5f, false));
    g.setColour(Colors::textMuted);
    g.drawText("HPF 500 Hz / LPF 10 kHz", (int)bounds.getX() + 4, (int)bounds.getBottom() - 18, (int)bounds.getWidth() - 8, 14, juce::Justification::centred);
}

void MasterReverbStrip::resized()
{
    const int w = getWidth();
    const int h = getHeight();
    const int marginX = std::clamp(w / 22, 6, 10);
    const int innerW = w - marginX * 2;

    // 1. On / Off Buttons
    const int toggleY = 25;
    const int toggleH = 21;
    const int toggleW = (innerW - 4) / 2;
    onBtn.setBounds(marginX, toggleY, toggleW, toggleH);
    offBtn.setBounds(marginX + toggleW + 4, toggleY, toggleW, toggleH);

    // 2. Preset 3-Buttons Row ([ SMALL ] [ MEDIUM ] [ LARGE ])
    const int presetY = toggleY + toggleH + 6;
    const int presetH = 22;
    const int btnW = (innerW - 6) / 3;
    smallBtn.setBounds(marginX, presetY, btnW, presetH);
    mediumBtn.setBounds(marginX + btnW + 3, presetY, btnW, presetH);
    largeBtn.setBounds(marginX + (btnW + 3) * 2, presetY, innerW - (btnW + 3) * 2, presetH);

    // 3. Solo & Mute Buttons
    const int smY = 114;
    const int smBtnW = std::clamp((innerW - 40) / 4, 24, 30);
    const int smBtnH = 20;
    const int smGap = 6;
    const int smStartX = (w - (smBtnW * 2 + smGap)) / 2;

    soloBtn.setBounds(smStartX, smY, smBtnW, smBtnH);
    muteBtn.setBounds(smStartX + smBtnW + smGap, smY, smBtnW, smBtnH);

    // 4. Amount Fader
    const int sliderY = smY + smBtnH + 6;
    const int bottomH = 38;
    const int sliderH = h - sliderY - bottomH;

    const int meterW = 5;
    const int meterSpacing = 4;
    const int sliderSidePad = std::clamp(w / 12, 12, 22);
    const int sliderX = sliderSidePad;
    const int sliderW = w - sliderSidePad * 2 - meterW - meterSpacing;

    amountSlider.setBounds(sliderX, sliderY, sliderW, sliderH);
}

// ==============================================================================
// MixModuleView Implementation
// ==============================================================================
MixModuleView::MixModuleView(MasterFixAudioProcessor& processor)
    : processorRef(processor)
{
    clearSmBtn.setLookAndFeel(&headerBtnLaf);
    clearSmBtn.onClick = [this]() { clearAllSoloMute(); };
    addAndMakeVisible(clearSmBtn);

    resetAllBtn.setLookAndFeel(&headerBtnLaf);
    resetAllBtn.onClick = [this]() { resetAllFaders(); };
    addAndMakeVisible(resetAllBtn);

    autoBalanceBtn.setLookAndFeel(&autoBalanceLaf);
    autoBalanceBtn.onClick = [this]() { startAutoBalance(); };
    addAndMakeVisible(autoBalanceBtn);
    updateAutoBalanceButtonText(0);

    // Initialize channel strips for VCA groups
    for (int i = 0; i < (int)AsanovSound::VcaGroupId::Count; ++i)
    {
        auto grp = static_cast<AsanovSound::VcaGroupId>(i);
        auto strip = std::make_unique<VcaChannelStrip>(grp, processorRef.getAPVTS(), &faderLaf, &soloMuteLaf);
        strip->setVisible(false);
        addChildComponent(*strip);
        channelStrips.push_back(std::move(strip));
    }

    // Initialize Master Reverb Strip
    reverbStrip = std::make_unique<MasterReverbStrip>(processorRef, &faderLaf, &soloMuteLaf);
    addAndMakeVisible(*reverbStrip);

    startTimerHz(30);
}

MixModuleView::~MixModuleView()
{
    stopTimer();
    clearSmBtn.setLookAndFeel(nullptr);
    resetAllBtn.setLookAndFeel(nullptr);
    autoBalanceBtn.setLookAndFeel(nullptr);
    channelStrips.clear();
    reverbStrip.reset();
}

void MixModuleView::clearAllSoloMute()
{
    auto& apvts = processorRef.getAPVTS();

    for (int i = 0; i < (int)AsanovSound::VcaGroupId::Count; ++i)
    {
        auto grp = static_cast<AsanovSound::VcaGroupId>(i);
        const char* paramId = AsanovSound::getVcaParamId(grp);

        if (auto* p = apvts.getParameter(juce::String(paramId) + "_mute"))
            p->setValueNotifyingHost(0.0f);
        if (auto* p = apvts.getParameter(juce::String(paramId) + "_solo"))
            p->setValueNotifyingHost(0.0f);
    }

    if (auto* p = apvts.getParameter("reverb_mute"))
        p->setValueNotifyingHost(0.0f);
    if (auto* p = apvts.getParameter("reverb_solo"))
        p->setValueNotifyingHost(0.0f);

    processorRef.updateAllVcaGains();
}

void MixModuleView::resetAllFaders()
{
    auto& apvts = processorRef.getAPVTS();

    for (int i = 0; i < (int)AsanovSound::VcaGroupId::Count; ++i)
    {
        auto grp = static_cast<AsanovSound::VcaGroupId>(i);
        const char* paramId = AsanovSound::getVcaParamId(grp);
        if (auto* p = apvts.getParameter(paramId))
            p->setValueNotifyingHost(p->convertTo0to1(0.0f));
    }

    processorRef.updateAllVcaGains();
}

void MixModuleView::startAutoBalance()
{
    if (isAutoBalancing) return;

    isAutoBalancing = true;
    showBalanceSuccess = false;
    autoBalanceStartTimeMs = juce::Time::currentTimeMillis();

    for (size_t i = 0; i < (size_t)AsanovSound::VcaGroupId::Count; ++i)
    {
        autoBalancePowerSum[i] = 0.0;
        autoBalanceFrameCount[i] = 0;
    }

    auto& hub = AsanovSound::InterPluginGlobalHub::getInstance();
    hub.resetAutoBalanceAccumulators();
    hub.setAutoBalanceCapturing(true);

    autoBalanceLaf.currentState = AutoBalanceLookAndFeel::State::Balancing;
    updateAutoBalanceButtonText(5);
}

void MixModuleView::applyAutoBalanceSnapshot()
{
    auto& apvts = processorRef.getAPVTS();

    for (int i = 0; i < (int)AsanovSound::VcaGroupId::Count; ++i)
    {
        if (autoBalanceFrameCount[(size_t)i] == 0)
            continue; // Silence gate: no active audio above -45 dBFS, leave unchanged!

        double avgPower = autoBalancePowerSum[(size_t)i] / (double)autoBalanceFrameCount[(size_t)i];
        if (avgPower <= 1e-12)
            continue;

        float measuredRmsDb = juce::Decibels::gainToDecibels((float)std::sqrt(avgPower));
        if (measuredRmsDb < -45.0f)
            continue; // Silence Gate: skip silent groups to avoid boosting noise floor!

        auto grp = static_cast<AsanovSound::VcaGroupId>(i);
        float targetRmsDb = AsanovSound::getTargetGroupRmsDb(grp);
        float deltaDb = targetRmsDb - measuredRmsDb;
        float newVcaGainDb = std::clamp(deltaDb, -12.0f, +6.0f);

        const char* paramId = AsanovSound::getVcaParamId(grp);
        if (auto* param = apvts.getParameter(paramId))
        {
            param->setValueNotifyingHost(param->convertTo0to1(newVcaGainDb));
        }
    }

    processorRef.updateAllVcaGains();
}

void MixModuleView::updateAutoBalanceButtonText(int secRemaining)
{
    const bool isEn = AsanovSound::Localization::isEnglish();

    if (isAutoBalancing)
    {
        juce::String txt = isEn ? ("BALANCING... " + juce::String(secRemaining) + "s")
                                : (juce::String::fromUTF8("ЗАМЕР... ") + juce::String(secRemaining) + juce::String::fromUTF8("с"));
        autoBalanceBtn.setButtonText(txt);
    }
    else if (showBalanceSuccess)
    {
        juce::String txt = isEn ? "MIX BALANCED!" : juce::String::fromUTF8("БАЛАНС ВЫСТАВЛЕН!");
        autoBalanceBtn.setButtonText(txt);
    }
    else
    {
        juce::String txt = isEn ? "AUTO BALANCE" : juce::String::fromUTF8("АВТОБАЛАНС");
        autoBalanceBtn.setButtonText(txt);
    }
    autoBalanceBtn.repaint();
}

void MixModuleView::timerCallback()
{
    int currentMask = 0;
    for (size_t i = 0; i < channelStrips.size(); ++i)
    {
        auto grp = channelStrips[i]->getGroupId();
        int count = AsanovSound::InterPluginGlobalHub::getInstance().getActiveInstanceCount(grp);
        channelStrips[i]->setTrackCount(count);
        channelStrips[i]->updatePeak();

        if (count > 0)
            currentMask |= (1 << (int)i);
    }

    if (reverbStrip != nullptr)
        reverbStrip->updatePeak();

    // Check hover status for dynamic tooltip in footer
    bool hovered = autoBalanceBtn.isMouseOver();
    if (hovered != lastAutoBalanceHovered)
    {
        lastAutoBalanceHovered = hovered;
        repaint();
    }

    // Auto Balance capturing state machine
    int64_t nowMs = juce::Time::currentTimeMillis();
    if (isAutoBalancing)
    {
        int64_t elapsedMs = nowMs - autoBalanceStartTimeMs;
        int secRemaining = std::clamp((int)std::ceil((5000.0 - (double)elapsedMs) / 1000.0), 1, 5);

        autoBalanceLaf.pulseAlpha = 0.5f + 0.5f * std::sin((float)elapsedMs * 0.008f);
        updateAutoBalanceButtonText(secRemaining);

        auto& hub = AsanovSound::InterPluginGlobalHub::getInstance();
        for (int i = 0; i < (int)AsanovSound::VcaGroupId::Count; ++i)
        {
            auto grp = static_cast<AsanovSound::VcaGroupId>(i);
            uint32_t count = 0;
            float sumPower = hub.fetchAndResetPreVcaRmsPower(grp, count);
            if (count > 0 && sumPower > 0.0f)
            {
                float meanPower = sumPower / (float)count;
                float frameRmsDb = (meanPower > 1e-12f) ? juce::Decibels::gainToDecibels(std::sqrt(meanPower)) : -100.0f;
                if (frameRmsDb > -45.0f)
                {
                    autoBalancePowerSum[(size_t)i] += (double)meanPower;
                    autoBalanceFrameCount[(size_t)i]++;
                }
            }
        }

        if (elapsedMs >= 5000)
        {
            hub.setAutoBalanceCapturing(false);
            isAutoBalancing = false;

            applyAutoBalanceSnapshot();

            showBalanceSuccess = true;
            balanceSuccessEndTimeMs = nowMs + 3000;
            autoBalanceLaf.currentState = AutoBalanceLookAndFeel::State::Success;
            updateAutoBalanceButtonText(0);
        }
    }
    else if (showBalanceSuccess)
    {
        if (nowMs >= balanceSuccessEndTimeMs)
        {
            showBalanceSuccess = false;
            autoBalanceLaf.currentState = AutoBalanceLookAndFeel::State::Idle;
            updateAutoBalanceButtonText(0);
        }
    }
    else
    {
        updateAutoBalanceButtonText(0);
    }

    if (currentMask != lastActiveMask)
    {
        lastActiveMask = currentMask;
        resized();
    }

    repaint();
}

void MixModuleView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced(6.0f);
    const float corner = 10.0f;

    // Dark chassis background
    juce::ColourGradient grad(juce::Colour(0xff181d24), bounds.getCentreX(), bounds.getY(),
                              juce::Colour(0xff101317), bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(bounds, corner);

    g.setColour(juce::Colour(0xff273341));
    g.drawRoundedRectangle(bounds.reduced(0.5f), corner, 1.0f);

    // Subtle cyan top glowing accent
    g.setColour(Colors::neonCyan.withAlpha(0.25f));
    g.fillRoundedRectangle(bounds.getX() + 30.0f, bounds.getY() + 1.0f, bounds.getWidth() - 60.0f, 2.0f, 1.0f);

    const bool isEn = AsanovSound::Localization::isEnglish();

    // Header Title
    g.setFont(getUnifiedFont(14.0f, true));
    g.setColour(Colors::neonCyan);
    g.drawText("SMART GROUP VCA MIXER", (int)bounds.getX() + 16, (int)bounds.getY() + 8, 280, 20, juce::Justification::left);

    g.setFont(getUnifiedFont(9.5f, false));
    g.setColour(Colors::textMuted);
    juce::String subtitle = isEn ? "SESSION VCA TRIMMING & MASTER SPACE REVERB"
                                 : MASTERFIX_STR("СЕССИОННЫЕ VCA-ФЕЙДЕРЫ И ПРОСТРАНСТВЕННАЯ ОБРАБОТКА");
    g.drawText(subtitle, (int)bounds.getX() + 16, (int)bounds.getY() + 27, 380, 14, juce::Justification::left);

    // Separator line between VCA channel strips area and Reverb strip
    if (reverbStrip != nullptr && reverbStrip->isVisible())
    {
        float sepX = (float)reverbStrip->getX() - 8.0f;
        float sepY = bounds.getY() + 48.0f;
        float sepH = bounds.getHeight() - 82.0f;
        g.setColour(juce::Colour(0xff273341));
        g.drawLine(sepX, sepY, sepX, sepY + sepH, 1.0f);
    }

    // Empty State (if no active track plugins detected across all groups)
    if (lastActiveMask == 0)
    {
        const int boxW = 380;
        const int boxH = 90;
        const int revStripLeft = (reverbStrip != nullptr) ? reverbStrip->getX() : (int)bounds.getRight();
        const int boxX = (int)bounds.getX() + (revStripLeft - (int)bounds.getX() - boxW) / 2;
        const int boxY = (getHeight() - boxH) / 2;

        g.setColour(juce::Colour(0x28000000));
        g.fillRoundedRectangle((float)boxX, (float)boxY, (float)boxW, (float)boxH, 8.0f);
        g.setColour(juce::Colour(0xff273341));
        g.drawRoundedRectangle((float)boxX, (float)boxY, (float)boxW, (float)boxH, 8.0f, 1.0f);

        g.setFont(getUnifiedFont(12.5f, true));
        g.setColour(Colors::mintWhite);
        juce::String emptyTitle = isEn ? "NO ACTIVE TRACK PLUGINS DETECTED IN SESSION"
                                       : MASTERFIX_STR("В СЕССИИ НЕ ОБНАРУЖЕНО АКТИВНЫХ ДОРОЖЕК");
        g.drawText(emptyTitle, boxX, boxY + 20, boxW, 20, juce::Justification::centred);

        g.setFont(getUnifiedFont(10.5f, false));
        g.setColour(Colors::textMuted);
        juce::String emptySub = isEn ? "Insert DrumFIX, GuitarFIX, VocalFIX or OthersFIX on DAW tracks"
                                     : MASTERFIX_STR("Откройте DrumFIX, GuitarFIX, VocalFIX или OthersFIX на дорожках DAW");
        g.drawText(emptySub, boxX, boxY + 46, boxW, 20, juce::Justification::centred);
    }

    // Bottom Footer Information Bar (Clean & Compact)
    const float footerY = bounds.getBottom() - 30.0f;
    const float footerH = 24.0f;
    g.setColour(juce::Colour(0xff0d1014));
    g.fillRoundedRectangle(bounds.getX() + 8.0f, footerY, bounds.getWidth() - 16.0f, footerH, 5.0f);
    g.setColour(juce::Colour(0xff1f2833));
    g.drawRoundedRectangle(bounds.getX() + 8.0f, footerY, bounds.getWidth() - 16.0f, footerH, 5.0f, 1.0f);

    g.setFont(getUnifiedFont(9.5f, false));

    if (lastAutoBalanceHovered)
    {
        g.setColour(Colors::neonCyan);
        juce::String tip = isEn
            ? "AUTO BALANCE: Play the loudest chorus for 5 seconds to automatically set all VCA group faders to studio balance"
            : MASTERFIX_STR("АВТОБАЛАНС: Поставьте курсор на припев, нажмите кнопку и включите трек на 5 сек — VCA-фейдеры встанут в студийный баланс");
        g.drawText(tip, (int)bounds.getX() + 16, (int)footerY, (int)bounds.getWidth() - 32, (int)footerH, juce::Justification::centred);
    }
    else
    {
        g.setColour(Colors::textMuted);
        juce::String footerText = isEn
            ? "VCA MIXER: Non-destructive session group balancing (DRUMS, BASS, GUITARS, VOCALS) & master space processing."
            : MASTERFIX_STR("VCA MIXER: Независимый баланс громкости групп сессии (DRUMS, BASS, GUITARS, VOCALS) и мастер-ревербератора.");
        g.drawText(footerText, (int)bounds.getX() + 16, (int)footerY, (int)bounds.getWidth() - 32, (int)footerH, juce::Justification::centred);
    }
}

void MixModuleView::resized()
{
    auto bounds = getLocalBounds().reduced(6);

    // Top Header & Control Buttons
    const int headerH = 46;
    const int footerH = 32;

    resetAllBtn.setBounds(bounds.getRight() - 110, bounds.getY() + 10, 105, 26);
    clearSmBtn.setBounds(resetAllBtn.getX() - 95, bounds.getY() + 10, 88, 26);
    autoBalanceBtn.setBounds(clearSmBtn.getX() - 150, bounds.getY() + 10, 142, 26);

    const int workY = bounds.getY() + headerH;
    const int workH = bounds.getHeight() - headerH - footerH;

    // Master Reverb Strip on the right
    // Adaptive width: 22% of container width, clamped between 170 and 215 px
    const int reverbW = std::clamp((int)(bounds.getWidth() * 0.22f), 170, 215);
    const int reverbX = bounds.getRight() - reverbW;
    if (reverbStrip != nullptr)
        reverbStrip->setBounds(reverbX, workY + 4, reverbW, workH - 8);

    // Collect active VCA strips
    std::vector<VcaChannelStrip*> activeStrips;
    for (auto& strip : channelStrips)
    {
        if (strip->getTrackCount() > 0)
            activeStrips.push_back(strip.get());
        else
            strip->setVisible(false);
    }

    if (activeStrips.empty())
        return;

    // Fully adaptive layout in remaining width:
    // Guarantees all strips fit within available space, NEVER overflowing or hiding!
    const int availableW = reverbX - bounds.getX() - 16;
    const int count = (int)activeStrips.size();

    // Adaptive gap: wider gap if plenty of space, tight gap if many tracks
    int gap = 8;
    if (count > 1)
    {
        int perStripSpace = availableW / count;
        if (perStripSpace >= 105)
            gap = 12;
        else if (perStripSpace >= 85)
            gap = 8;
        else if (perStripSpace >= 65)
            gap = 6;
        else
            gap = 4;
    }

    // Maximum strip width that strictly fits within availableW
    const int maxFitW = (availableW - (count - 1) * gap) / count;

    // Strip width adapts smoothly: never exceeds what fits, and capped at 108 px when few tracks
    const int stripW = std::clamp(maxFitW, 36, 108);

    const int totalActiveW = count * stripW + (count - 1) * gap;
    int startX = bounds.getX() + std::max(6, (availableW - totalActiveW) / 2);

    for (auto* strip : activeStrips)
    {
        strip->setVisible(true);
        strip->setBounds(startX, workY + 4, stripW, workH - 8);
        startX += stripW + gap;
    }
}

} // namespace MasterFixUI
