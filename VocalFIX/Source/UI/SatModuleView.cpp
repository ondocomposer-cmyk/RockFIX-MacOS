#include "SatModuleView.h"
#include "../Common/Localization.h"

namespace VocalFixUI
{

SatModuleView::SatModuleView(juce::AudioProcessorValueTreeState& apvts)
    : apvtsRef(apvts)
{
    visualizer.setMode(VisualizerMode::Saturation);
    addAndMakeVisible(visualizer);

    addAndMakeVisible(banner);
    addAndMakeVisible(infoCard);

    // Grit / Tube Warmth / Overdrive Fader
    faderGrit = std::make_unique<FaderCardComponent>(
        VOCALFIX_STR("ГРИТ / ОВЕРДРАЙВ"),
        VOCALFIX_STR("Ламповая сатурация"),
        Colors::accentOrange, false);
    faderGrit->attachToParameter(apvtsRef, "vocal_dyn_grit");
    addAndMakeVisible(*faderGrit);

    // Universal Output Card
    outputCard.attachToParameter(apvtsRef, "master_output_gain");
    addAndMakeVisible(outputCard);

    updateTexts();
    syncFromParameters();
}

void SatModuleView::syncFromParameters()
{
    if (auto* p = apvtsRef.getRawParameterValue("vocal_dyn_grit"))
        faderGrit->getSlider().setValue(p->load(), juce::dontSendNotification);
}

void SatModuleView::updateTexts()
{
    infoCard.clearEntries();
    infoCard.setTopAccentColor(currentMode == 0 ? Colors::accentRed : (currentMode == 1 ? Colors::neonCyan : Colors::accentPurple));

    bool isRu = (currentLanguage == 0);

    if (currentMode == 0) // AGGRESSIVE / EXTREME VOCAL
    {
        faderGrit->setAccentColor(Colors::accentOrange);

        if (isRu)
        {
            banner.setTitle(VOCALFIX_STR("САТУРАЦИЯ: ЛАМПОВЫЙ ГРИТ И АГРЕССИВНЫЙ ОВЕРДРАЙВ"));
            infoCard.addEntry(VOCALFIX_STR("ЛАМПОВЫЙ ГРИТ"), Colors::accentOrange,
                VOCALFIX_STR("насыщает середину 400-5000 Гц гармониками для склейки с дисторшн-гитарами (30%)."));
            infoCard.setFooterText(VOCALFIX_STR("ГРИТ ДОБАВЛЯЕТ ЗЛОСТИ БЕЗ ПОТЕРИ РАЗБОРЧИВОСТИ СЛОВ."));

            faderGrit->setTitle(VOCALFIX_STR("ГРИТ / ОВЕРДРАЙВ"));
            faderGrit->setSubtitle(VOCALFIX_STR("Клей с гитарами (30%)"));
        }
        else
        {
            banner.setTitle("SATURATION: TUBE GRIT & HARMONIC OVERDRIVE");
            infoCard.addEntry("TUBE GRIT", Colors::accentOrange,
                "saturates 400..5000 Hz midrange with harmonic bite to glue into heavy guitars (30%).");
            infoCard.setFooterText("GRIT ENHANCES BITE WITHOUT SACRIFICING WORD ARTICULATION.");

            faderGrit->setTitle("GRIT OVERDRIVE");
            faderGrit->setSubtitle("Heavy guitar glue (30%)");
        }
    }
    else if (currentMode == 1) // MELODIC CLEAN VOCAL
    {
        faderGrit->setAccentColor(Colors::accentOrange);

        if (isRu)
        {
            banner.setTitle(VOCALFIX_STR("САТУРАЦИЯ: АНАЛОГОВАЯ ТЕПЛОТА И ВЕС ГОЛОСА"));
            infoCard.addEntry(VOCALFIX_STR("ТЕПЛОТА / ЛАМПА"), Colors::accentOrange,
                VOCALFIX_STR("добавляет аналоговый вес и четные гармоники (10%) чистому голосу."));
            infoCard.setFooterText(VOCALFIX_STR("ДЕЛИКАТНОЕ НАСЫЩЕНИЕ: ДОСТАТОЧНО 10-15% ДЛЯ ТЕПЛОТЫ."));

            faderGrit->setTitle(VOCALFIX_STR("ТЕПЛОТА / ЛАМПА"));
            faderGrit->setSubtitle(VOCALFIX_STR("Аналоговое тепло (10%)"));
        }
        else
        {
            banner.setTitle("SATURATION: ANALOG WARMTH & HARMONIC WEIGHT");
            infoCard.addEntry("TUBE WARMTH", Colors::accentOrange,
                "adds analog weight and musical even harmonics (10%) to clean vocals.");
            infoCard.setFooterText("SUBTLE SATURATION: 10-15% IS PERFECT FOR VOCAL WARMTH.");

            faderGrit->setTitle("TUBE WARMTH");
            faderGrit->setSubtitle("Analog richness (10%)");
        }
    }
    else // BACKING VOCALS / HARMONIES
    {
        faderGrit->setAccentColor(Colors::textMuted);

        if (isRu)
        {
            banner.setTitle(VOCALFIX_STR("САТУРАЦИЯ: КРИСТАЛЬНЫЙ ФОНОВЫЙ ПЛАН (ВЫКЛ)"));
            infoCard.addEntry(VOCALFIX_STR("САТУРАЦИЯ (0%)"), Colors::textMuted,
                VOCALFIX_STR("по умолчанию отключена, чтобы бэк-вокалы оставались кристально чистыми."));
            infoCard.setFooterText(VOCALFIX_STR("ДЛЯ МАКСИМАЛЬНОЙ ЧИТАЕМОСТИ ЛИДА ОСТАВЛЯЙТЕ БЭКИ ЧИСТЫМИ."));

            faderGrit->setTitle(VOCALFIX_STR("ГРИТ (ВЫКЛ)"));
            faderGrit->setSubtitle(VOCALFIX_STR("Чистый фоновый план"));
        }
        else
        {
            banner.setTitle("SATURATION: CLEAN STUDIO BACKGROUND (MUTED)");
            infoCard.addEntry("SATURATION (0%)", Colors::textMuted,
                "muted by default to preserve maximum transparency across backing layers.");
            infoCard.setFooterText("LEAVE BACKINGS CLEAN FOR HIGHEST LEAD VOCAL ARTICULATION.");

            faderGrit->setTitle("GRIT (OFF)");
            faderGrit->setSubtitle("Clean background plan");
        }
    }
}

void SatModuleView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    visualizer.setLanguage(langIndex);
    updateTexts();
    repaint();
}

void SatModuleView::setVocalMode(int modeIndex)
{
    currentMode = modeIndex;
    visualizer.setMode(VisualizerMode::Saturation);
    updateTexts();
    syncFromParameters();
    repaint();
}

void SatModuleView::paint(juce::Graphics& g)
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

void SatModuleView::resized()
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

    // Left info card
    int infoW = 280;
    infoCard.setBounds(marginX, cardsY, infoW, cardsH);

    // Middle area between infoCard and outputCard - center faderGrit
    int middleAreaLeft = infoCard.getRight();
    int middleAreaRight = outputCard.getX();
    int middleWidth = middleAreaRight - middleAreaLeft;

    int faderW = 240;
    int startX = middleAreaLeft + (middleWidth - faderW) / 2;

    faderGrit->setBounds(startX, cardsY, faderW, cardsH);
}

} // namespace VocalFixUI
