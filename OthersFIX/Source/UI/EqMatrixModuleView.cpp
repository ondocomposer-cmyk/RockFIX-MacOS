#include "EqMatrixModuleView.h"
#include "../Common/Localization.h"

namespace OthersFixUI
{

EqMatrixModuleView::EqMatrixModuleView(juce::AudioProcessorValueTreeState& apvts)
    : apvtsRef(apvts)
{
    visualizer.setMode(VisualizerMode::Equalizer);
    addAndMakeVisible(visualizer);

    banner.setTitle(OTHERSFIX_STR("АНТИМАСКИРУЮЩИЙ ЭКВАЛАЙЗЕР И СПЕКТРАЛЬНАЯ РАСЧИСТКА (EQ MATRIX)"));
    addAndMakeVisible(banner);

    // 1. Low Cut HPF (fixed under the hood per instrument)
    faderLowCut = std::make_unique<FaderCardComponent>(
        OTHERSFIX_STR("СУБ-НИЗ (HPF)"),
        OTHERSFIX_STR("Расчистка под бас"),
        Colors::accentOrange);
    faderLowCut->attachToParameter(apvtsRef, "others_eq_lowcut");

    // 2. De-Mud Bell at 400 Hz
    faderDeMud = std::make_unique<FaderCardComponent>(
        OTHERSFIX_STR("МУТНОСТЬ (400 Гц)"),
        OTHERSFIX_STR("Вырез коробочного гула"),
        Colors::accentAmber);
    faderDeMud->attachToParameter(apvtsRef, "others_eq_demud");
    addAndMakeVisible(*faderDeMud);

    // 3. High Cut LPF (fixed under the hood per instrument)
    faderHighCut = std::make_unique<FaderCardComponent>(
        OTHERSFIX_STR("HIGH CUT (14 кГц)"),
        OTHERSFIX_STR("Срез колючего верха"),
        Colors::accentPurple);
    faderHighCut->attachToParameter(apvtsRef, "others_eq_highcut");

    // Universal Output Card
    outputCard.attachToParameter(apvtsRef, "output_gain");
    addAndMakeVisible(outputCard);

    // Visualizer draggable nodes
    std::vector<EQBandNode> nodes = {
        { 100.0f,   0.0f, Colors::accentOrange, "100Hz" },
        { 400.0f,   0.0f, Colors::accentAmber,  "400Hz" },
        { 1200.0f,  0.0f, Colors::accentGreen,  "1.2kHz" },
        { 4000.0f,  0.0f, Colors::accentCyan,   "4kHz" },
        { 15000.0f, 0.0f, Colors::accentPurple, "15kHz" }
    };
    visualizer.setEQBands(nodes);

    // Live Slider to Visualizer Sync
    faderLowCut->onValueChanged = [this](float val)
    {
        visualizer.updateEQBandFreq(0, val);
    };

    faderDeMud->onValueChanged = [this](float val)
    {
        visualizer.updateEQBandGain(1, -val);
    };

    faderHighCut->onValueChanged = [this](float val)
    {
        visualizer.updateEQBandFreq(4, val);
    };

    visualizer.onEQNodeDragged = [this](int band, float gainDb, float /*freqHz*/)
    {
        if (band == 1)
        {
            faderDeMud->getSlider().setValue(-gainDb);
        }
    };

    updateTelemetryFromParameters();
    updateTexts();
}

void EqMatrixModuleView::updateTelemetryFromParameters()
{
    if (auto* p = apvtsRef.getRawParameterValue("others_eq_lowcut"))
        visualizer.updateEQBandFreq(0, p->load());

    if (auto* p = apvtsRef.getRawParameterValue("others_eq_demud"))
        visualizer.updateEQBandGain(1, -p->load());

    if (auto* p = apvtsRef.getRawParameterValue("others_eq_highcut"))
        visualizer.updateEQBandFreq(4, p->load());
}

void EqMatrixModuleView::updateTexts()
{
    if (currentLanguage == 0)
    {
        banner.setTitle(OTHERSFIX_STR("АНТИМАСКИРУЮЩИЙ ЭКВАЛАЙЗЕР И СПЕКТРАЛЬНАЯ РАСЧИСТКА (EQ MATRIX)"));
        faderLowCut->setTitle(OTHERSFIX_STR("СУБ-НИЗ (HPF)"));
        faderLowCut->setSubtitle(OTHERSFIX_STR("Расчистка под бас"));
        faderDeMud->setTitle(OTHERSFIX_STR("МУТНОСТЬ (400 Гц)"));
        faderDeMud->setSubtitle(OTHERSFIX_STR("Вырез коробочного гула"));
        faderHighCut->setTitle(OTHERSFIX_STR("HIGH CUT (14 кГц)"));
        faderHighCut->setSubtitle(OTHERSFIX_STR("Срез колючего верха"));
    }
    else
    {
        banner.setTitle("ANTI-MASKING EQ MATRIX & SPECTRAL CONFLICT CLEANUP");
        faderLowCut->setTitle("LOW CUT (HPF)");
        faderLowCut->setSubtitle("Clear space for bass");
        faderDeMud->setTitle("DE-MUD (400 Hz)");
        faderDeMud->setSubtitle("Cut boxy resonances");
        faderHighCut->setTitle("HIGH CUT (14 kHz)");
        faderHighCut->setSubtitle("Tame harsh ultra-highs");
    }
}

void EqMatrixModuleView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    visualizer.setLanguage(langIndex);
    updateTexts();
    repaint();
}

void EqMatrixModuleView::setPreset(int presetIndex)
{
    currentPreset = presetIndex;
    updateTelemetryFromParameters();
    updateTexts();
    repaint();
}

void EqMatrixModuleView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg(Colors::bgTop, bounds.getCentreX(), bounds.getY(),
                           Colors::bgBottom, bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();

    // Decorative etched corner lines in bottom right
    const float cx = bounds.getRight();
    const float cy = bounds.getBottom();
    for (int i = 0; i < 6; ++i)
    {
        float offset = (float)(i * 12 + 10);
        g.setColour(juce::Colour(0x0cffffff));
        g.drawLine(cx - offset - 80.0f, cy, cx, cy - offset - 80.0f, 1.0f);
    }
}

void EqMatrixModuleView::resized()
{
    const int marginX = 14;
    const int visualizerH = 195;
    const int bannerH = 34;

    visualizer.setBounds(marginX, 6, getWidth() - marginX * 2, visualizerH);
    banner.setBounds(marginX, visualizer.getBottom() + 6, getWidth() - marginX * 2, bannerH);

    int cardsY = banner.getBottom() + 17;
    int cardsH = getHeight() - cardsY - 8;
    int outputW = 150;
    outputCard.setBounds(getWidth() - marginX - outputW, cardsY, outputW, cardsH);

    // 1 De-Mud Fader Centered in the card area before outputCard
    int faderW = 160;
    int fadersAreaW = outputCard.getX() - marginX - 14;
    int startX = marginX + (fadersAreaW - faderW) / 2;

    faderDeMud->setBounds(startX, cardsY, faderW, cardsH);
}

} // namespace OthersFixUI
