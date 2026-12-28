#include "CompModuleView.h"
#include "../Common/Localization.h"

namespace OthersFixUI
{

CompModuleView::CompModuleView(juce::AudioProcessorValueTreeState& apvts)
    : apvtsRef(apvts)
{
    visualizer.setMode(VisualizerMode::Comp);
    addAndMakeVisible(visualizer);

    banner.setTitle(OTHERSFIX_STR("СТУДИЙНАЯ КОМПРЕССИЯ И АВТО-ДАКИНГ (COMPRESSION & DUCKING)"));
    addAndMakeVisible(banner);

    addAndMakeVisible(infoCard);

    // 1. Comp Density
    faderDensity = std::make_unique<FaderCardComponent>(
        OTHERSFIX_STR("ПЛОТНОСТЬ"),
        OTHERSFIX_STR("Целевое сжатие (GR)"),
        Colors::accentAmber, true);
    faderDensity->attachToParameter(apvtsRef, "others_comp_density");
    addAndMakeVisible(*faderDensity);

    // 2. Comp Attack
    faderAttack = std::make_unique<FaderCardComponent>(
        OTHERSFIX_STR("АТАКА"),
        OTHERSFIX_STR("Сохранение удара (10..35 ms)"),
        Colors::accentRed, false);
    faderAttack->attachToParameter(apvtsRef, "others_comp_attack");
    addAndMakeVisible(*faderAttack);

    // 3. Comp Release
    faderRelease = std::make_unique<FaderCardComponent>(
        OTHERSFIX_STR("РЕЛИЗ"),
        OTHERSFIX_STR("Восстановление (80..250 ms)"),
        Colors::accentOrange, false);
    faderRelease->attachToParameter(apvtsRef, "others_comp_release");
    addAndMakeVisible(*faderRelease);

    // Universal Output Card
    outputCard.attachToParameter(apvtsRef, "output_gain");
    addAndMakeVisible(outputCard);

    updateTexts();
}

void CompModuleView::updateTexts()
{
    infoCard.clearEntries();
    infoCard.setTopAccentColor(Colors::accentAmber);

    if (currentLanguage == 0)
    {
        banner.setTitle(OTHERSFIX_STR("СТУДИЙНАЯ КОМПРЕССИЯ И АВТО-ДАКИНГ (COMPRESSION & DUCKING)"));
        infoCard.addEntry(OTHERSFIX_STR("ПЛОТНОСТЬ"), Colors::accentAmber,
            OTHERSFIX_STR("задает усредненный уровень сжатия Opto/VCA (обычно 2..4 dB GR)."));
        infoCard.addEntry(OTHERSFIX_STR("АТАКА"), Colors::accentRed,
            OTHERSFIX_STR("пропускает естественный начальный удар молоточков пианино или щипок струн."));
        infoCard.addEntry(OTHERSFIX_STR("АВТО-ДАКИНГ"), Colors::neonCyan,
            OTHERSFIX_STR("автоматически уступает 2 dB вокалу и снейру через межплагинный сайдчейн."));
        infoCard.setFooterText(OTHERSFIX_STR("ПРИ НАСТРОЙКЕ СЛУШАТЬ СО ВСЕМ МИКСОМ ДЛЯ БАЛАНСА."));

        faderDensity->setTitle(OTHERSFIX_STR("ПЛОТНОСТЬ"));
        faderDensity->setSubtitle(OTHERSFIX_STR("Целевое сжатие (GR)"));
        faderAttack->setTitle(OTHERSFIX_STR("АТАКА"));
        faderAttack->setSubtitle(OTHERSFIX_STR("Сохранение удара"));
        faderRelease->setTitle(OTHERSFIX_STR("РЕЛИЗ"));
        faderRelease->setSubtitle(OTHERSFIX_STR("Восстановление"));
    }
    else
    {
        banner.setTitle("STUDIO OPTO-VCA COMPRESSION & AUTOMATIC DUCKING");
        infoCard.addEntry("DENSITY", Colors::accentAmber,
            "controls target Opto/VCA dynamic reduction (typically 2..4 dB GR).");
        infoCard.addEntry("ATTACK", Colors::accentRed,
            "preserves natural hammer transients on piano and initial string plucks.");
        infoCard.addEntry("AUTO DUCKER", Colors::neonCyan,
            "automatically yields 2 dB to lead vocals and snare via inter-plugin sidechain.");
        infoCard.setFooterText("ALWAYS LISTEN IN THE FULL MIX WHEN ADJUSTING DYNAMICS.");

        faderDensity->setTitle("DENSITY");
        faderDensity->setSubtitle("Target gain reduction");
        faderAttack->setTitle("ATTACK");
        faderAttack->setSubtitle("Transient punch");
        faderRelease->setTitle("RELEASE");
        faderRelease->setSubtitle("Recovery timing");
    }
}

void CompModuleView::setTelemetry(float compGR, bool vocalDuck, bool snareDuck)
{
    faderDensity->setGainReduction(compGR);
    visualizer.setTelemetry(compGR, vocalDuck, snareDuck);
}

void CompModuleView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    visualizer.setLanguage(langIndex);
    updateTexts();
    repaint();
}

void CompModuleView::setPreset(int presetIndex)
{
    currentPreset = presetIndex;
    updateTexts();
    repaint();
}

void CompModuleView::paint(juce::Graphics& g)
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

void CompModuleView::resized()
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

    // 3 Fader Cards in remaining space
    int fadersAreaX = infoCard.getRight() + 16;
    int fadersAreaW = outputCard.getX() - fadersAreaX - 12;
    int faderW = 145;
    int spacing = (fadersAreaW - 3 * faderW) / 2;
    if (spacing < 10) spacing = 10;

    faderDensity->setBounds(fadersAreaX + 0 * (faderW + spacing), cardsY, faderW, cardsH);
    faderAttack->setBounds(fadersAreaX + 1 * (faderW + spacing), cardsY, faderW, cardsH);
    faderRelease->setBounds(fadersAreaX + 2 * (faderW + spacing), cardsY, faderW, cardsH);
}

} // namespace OthersFixUI
