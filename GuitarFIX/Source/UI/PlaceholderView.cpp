#include "PlaceholderView.h"
#include "../PluginProcessor.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
{

PlaceholderView::PlaceholderView(GuitarFixAudioProcessor& proc)
    : processor(proc)
{
    addAndMakeVisible(visualizer);
    addAndMakeVisible(banner);
    addAndMakeVisible(infoCard);

    outputCard.attachToParameter(processor.getAPVTS(), "output_gain");
    addAndMakeVisible(outputCard);

    visualizer.setMode(VisualizerMode::Waveform);
    updateTexts();
}

PlaceholderView::~PlaceholderView()
{
    visualizer.stopTimer();
    outputCard.stopTimer();
}

void PlaceholderView::setSlotIndex(int slotIndex)
{
    currentSlotIndex = slotIndex;
    updateTexts();
    repaint();
}

void PlaceholderView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    visualizer.setLanguage(langIndex);
    updateTexts();
    repaint();
}

void PlaceholderView::updateTexts()
{
    const bool isEn = (currentLanguage == 1);
    juce::String nameRu, nameEn, descRu, descEn, featureRu, featureEn;

    switch (currentSlotIndex)
    {
        case 1: // AC GTR
            nameRu = GUITARFIX_STR("АКУСТИЧЕСКАЯ ГИТАРА");
            nameEn = "ACOUSTIC GUITAR";
            descRu = GUITARFIX_STR("Студийный процессор пьезо/микрофонного тракта, де-буминг корпуса, Air-фильтр и компрессор.");
            descEn = "Piezo/mic strip, body de-booming, Air filter, studio optical compression.";
            featureRu = GUITARFIX_STR("0% CPU • ПРЯМОЙ СИГНАЛ БЕЗ ИСКАЖЕНИЙ • МОДУЛЬ В РАЗРАБОТКЕ");
            featureEn = "0% CPU • CLEAN DIRECT PASS-THROUGH • MODULE IN DEVELOPMENT";
            break;

        case 2: // RHY DIST
            nameRu = GUITARFIX_STR("РИТМ ДИСТОРШН ГИТАРА");
            nameEn = "RHYTHM DISTORTION GUITAR";
            descRu = GUITARFIX_STR("Оптимизация дабл-трека, плотная середина, фильтрация резонансов кабинетов и слайс-гейт.");
            descEn = "Double-track optimizer, punchy mids, cab resonance notch filter, slice gate.";
            featureRu = GUITARFIX_STR("0% CPU • ПРЯМОЙ СИГНАЛ БЕЗ ИСКАЖЕНИЙ • МОДУЛЬ В РАЗРАБОТКЕ");
            featureEn = "0% CPU • CLEAN DIRECT PASS-THROUGH • MODULE IN DEVELOPMENT";
            break;

        case 3: // LEAD DIST
            nameRu = GUITARFIX_STR("СОЛО ДИСТОРШН ГИТАРА");
            nameEn = "LEAD DISTORTION GUITAR";
            descRu = GUITARFIX_STR("Бесконечный сустейн-левелер, гармонический сатуратор, Mid-Boost презенса и аналоговый дакер.");
            descEn = "Infinite sustain leveler, harmonic saturator, Mid-Boost presence, analog ducker.";
            featureRu = GUITARFIX_STR("0% CPU • ПРЯМОЙ СИГНАЛ БЕЗ ИСКАЖЕНИЙ • МОДУЛЬ В РАЗРАБОТКЕ");
            featureEn = "0% CPU • CLEAN DIRECT PASS-THROUGH • MODULE IN DEVELOPMENT";
            break;

        case 4: // AC BUS
            nameRu = GUITARFIX_STR("ШИНА АКУСТИЧЕСКИХ ГИТАР");
            nameEn = "ACOUSTIC GUITAR BUS";
            descRu = GUITARFIX_STR("Шинный клей, подавление динамических резонансов деки и гармонизация стерео-панорамы.");
            descEn = "Bus glue, dynamic soundboard resonance ducking, stereo acoustic field imaging.";
            featureRu = GUITARFIX_STR("0% CPU • ПРЯМОЙ СИГНАЛ БЕЗ ИСКАЖЕНИЙ • МОДУЛЬ В РАЗРАБОТКЕ");
            featureEn = "0% CPU • CLEAN DIRECT PASS-THROUGH • MODULE IN DEVELOPMENT";
            break;

        case 5: // DIST BUS
            nameRu = GUITARFIX_STR("ШИНА ТЯЖЕЛЫХ ДИСТОРШН ГИТАР");
            nameEn = "DISTORTION GUITAR BUS";
            descRu = GUITARFIX_STR("Шинный дакер от бочки и снейра, многополосный клей и True Peak лимитер.");
            descEn = "Heavy guitar bus ducker from kick and snare, multi-band glue, True Peak limiter.";
            featureRu = GUITARFIX_STR("0% CPU • ПРЯМОЙ СИГНАЛ БЕЗ ИСКАЖЕНИЙ • МОДУЛЬ В РАЗРАБОТКЕ");
            featureEn = "0% CPU • CLEAN DIRECT PASS-THROUGH • MODULE IN DEVELOPMENT";
            break;

        default:
            nameRu = GUITARFIX_STR("ГИТАРНЫЙ ПРОЦЕССОР");
            nameEn = "GUITAR PROCESSOR";
            descRu = "";
            descEn = "";
            featureRu = "";
            featureEn = "";
            break;
    }

    banner.setTitle(isEn ? (nameEn + " — MODULE IN ACTIVE DEVELOPMENT")
                         : (nameRu + " — " + GUITARFIX_STR("МОДУЛЬ В АКТИВНОЙ РАЗРАБОТКЕ")));

    infoCard.clearEntries();
    infoCard.addEntry(isEn ? "STATUS:" : GUITARFIX_STR("СТАТУС:"), Colors::neonCyan, isEn ? featureEn : featureRu);
    infoCard.addEntry(isEn ? "DESCRIPTION:" : GUITARFIX_STR("ОПИСАНИЕ:"), Colors::accentAmber, isEn ? descEn : descRu);
    infoCard.setFooterText(isEn ? "AUDIO PASSES THROUGH TRANSPARENTLY WITH 0% CPU OVERHEAD."
                                : GUITARFIX_STR("АУДИО ПРОХОДИТ НАПРЯМУЮ БЕЗ НАГРУЗКИ НА ПРОЦЕССОР (0% CPU)."));
}

void PlaceholderView::updateMetering()
{
    outputCard.setLevels(processor.getOutputPeakL(), processor.getOutputPeakR());
    visualizer.pushSample(processor.getWaveSample());
}

void PlaceholderView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg(Colors::bgTop, bounds.getCentreX(), bounds.getY(),
                           Colors::bgBottom, bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();

    // Subtle corner lines
    const float cx = bounds.getRight();
    const float cy = bounds.getBottom();
    for (int i = 0; i < 6; ++i)
    {
        float offset = (float)(i * 12 + 10);
        g.setColour(juce::Colour(0x0cffffff));
        g.drawLine(cx - offset - 80.0f, cy, cx, cy - offset - 80.0f, 1.0f);
    }
}

void PlaceholderView::resized()
{
    const int marginX = 14;
    const int visualizerH = 195;
    const int bannerH = 34;

    visualizer.setBounds(marginX, 6, getWidth() - marginX * 2, visualizerH);
    banner.setBounds(marginX, visualizer.getBottom() + 6, getWidth() - marginX * 2, bannerH);

    int cardsY = banner.getBottom() + 17;
    int cardsH = getHeight() - cardsY - 8;
    int outputW = 130;
    outputCard.setBounds(getWidth() - marginX - outputW, cardsY, outputW, cardsH);

    int infoW = outputCard.getX() - marginX - 14;
    infoCard.setBounds(marginX, cardsY, infoW, cardsH);
}

} // namespace GuitarFixUI
