#include "StyleModuleView.h"
#include "../Common/Localization.h"

namespace OthersFixUI
{

StyleModuleView::StyleModuleView(juce::AudioProcessorValueTreeState& apvts)
    : apvtsRef(apvts)
{
    visualizer.setMode(VisualizerMode::Style);
    addAndMakeVisible(visualizer);

    banner.setTitle(OTHERSFIX_STR("ПАНОРАМНАЯ ИНТЕГРАЦИЯ В РОК-МИКС (STAGE PANORAMA & TRIM)"));
    addAndMakeVisible(banner);

    addAndMakeVisible(infoCard);

    // Low Cut HPF
    faderLowCut = std::make_unique<FaderCardComponent>(
        OTHERSFIX_STR("СУБ-СРЕЗ (HPF)"),
        OTHERSFIX_STR("Защита бочки и баса"),
        Colors::accentOrange);
    faderLowCut->attachToParameter(apvtsRef, "others_eq_lowcut");
    addAndMakeVisible(*faderLowCut);

    // Input Trim
    faderTrim = std::make_unique<FaderCardComponent>(
        OTHERSFIX_STR("ВХОДНОЙ ТРИМ"),
        OTHERSFIX_STR("Калибровка -12 dBFS"),
        Colors::neonCyan);
    faderTrim->attachToParameter(apvtsRef, "input_trim_db");
    addAndMakeVisible(*faderTrim);

    // Universal Output Card
    outputCard.attachToParameter(apvtsRef, "output_gain");
    addAndMakeVisible(outputCard);

    updateInfoText();
}

void StyleModuleView::updateInfoText()
{
    infoCard.clearEntries();
    infoCard.setTopAccentColor(Colors::accentAmber);

    if (currentLanguage == 0)
    {
        banner.setTitle(OTHERSFIX_STR("ПАНОРАМНАЯ ИНТЕГРАЦИЯ В РОК-МИКС (STAGE PANORAMA & TRIM)"));
        infoCard.addEntry(OTHERSFIX_STR("НИШЕВАЯ ПАНОРАМА"), Colors::neonCyan,
            OTHERSFIX_STR("размещение в свободных карманах между центром (вокал) и краями (гитары)."));
        infoCard.addEntry("SUB CUT HPF", Colors::accentOrange,
            OTHERSFIX_STR("срезает саб-низ (80..160 Гц) предотвращая частотные конфликты с басом."));
        infoCard.addEntry(OTHERSFIX_STR("ВХОДНОЙ ТРИМ"), Colors::accentPurple,
            OTHERSFIX_STR("калибрует пиковый уровень инструмента до эталонных -12 dBFS."));
        infoCard.setFooterText(OTHERSFIX_STR("ПРИ НАСТРОЙКЕ СЛУШАТЬ СО ВСЕМ МИКСОМ ДЛЯ БАЛАНСА."));

        faderLowCut->setTitle(OTHERSFIX_STR("СУБ-СРЕЗ (HPF)"));
        faderLowCut->setSubtitle(OTHERSFIX_STR("Защита бочки и баса"));
        faderTrim->setTitle(OTHERSFIX_STR("ВХОДНОЙ ТРИМ"));
        faderTrim->setSubtitle(OTHERSFIX_STR("Калибровка -12 dBFS"));
    }
    else
    {
        banner.setTitle("PANORAMIC INTEGRATION INTO ROCK MIX: STAGE PAN & TRIM");
        infoCard.addEntry("PANORAMIC NICHE", Colors::neonCyan,
            "places instrument in open pockets between mono lead center and wide rhythm guitars.");
        infoCard.addEntry("SUB CUT HPF", Colors::accentOrange,
            "removes sub mud below 80..160 Hz to leave room for kick drum and bass guitar.");
        infoCard.addEntry("INPUT TRIM", Colors::accentPurple,
            "calibrates peak levels to standard -12 dBFS for clean compression staging.");
        infoCard.setFooterText("ALWAYS LISTEN IN THE FULL MIX WHEN ADJUSTING BALANCE.");

        faderLowCut->setTitle("SUB CUT (HPF)");
        faderLowCut->setSubtitle("Kick & bass protection");
        faderTrim->setTitle("INPUT TRIM");
        faderTrim->setSubtitle("Target -12 dBFS");
    }
}

void StyleModuleView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    visualizer.setLanguage(langIndex);
    updateInfoText();
    repaint();
}

void StyleModuleView::setPreset(int presetIndex)
{
    currentPreset = presetIndex;
    updateInfoText();
    repaint();
}

void StyleModuleView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg(Colors::bgTop, bounds.getCentreX(), bounds.getY(),
                           Colors::bgBottom, bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();

    // Decorative etched corner lines in bottom right (matching DrumFIX)
    const float cx = bounds.getRight();
    const float cy = bounds.getBottom();
    for (int i = 0; i < 6; ++i)
    {
        float offset = (float)(i * 12 + 10);
        g.setColour(juce::Colour(0x0cffffff));
        g.drawLine(cx - offset - 80.0f, cy, cx, cy - offset - 80.0f, 1.0f);
    }
}

void StyleModuleView::resized()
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

    // Left info card + 2 faders
    int infoW = 288;
    infoCard.setBounds(marginX, cardsY, infoW, cardsH);

    int faderW = 150;
    int spacing = 16;
    int visualizerCenterX = visualizer.getX() + visualizer.getWidth() / 2;
    int totalFadersW = 2 * faderW + spacing;
    int startX = visualizerCenterX - totalFadersW / 2 + 60;

    faderLowCut->setBounds(startX, cardsY, faderW, cardsH);
    faderTrim->setBounds(startX + faderW + spacing, cardsY, faderW, cardsH);
}

} // namespace OthersFixUI
