#include "CompModuleView.h"
#include "../Common/Localization.h"

namespace VocalFixUI
{

CompModuleView::CompModuleView(juce::AudioProcessorValueTreeState& apvts)
    : apvtsRef(apvts)
{
    visualizer.setMode(VisualizerMode::Dynamics);
    addAndMakeVisible(visualizer);

    addAndMakeVisible(banner);
    addAndMakeVisible(infoCard);
    addAndMakeVisible(statusCard);

    // Universal Output Card
    outputCard.attachToParameter(apvtsRef, "master_output_gain");
    addAndMakeVisible(outputCard);

    updateTexts();
}

void CompModuleView::updateTexts()
{
    infoCard.clearEntries();
    statusCard.clearEntries();

    bool isRu = (currentLanguage == 0);

    if (currentMode == 0) // AGGRESSIVE / EXTREME VOCAL
    {
        infoCard.setTopAccentColor(Colors::accentRed);
        statusCard.setTopAccentColor(Colors::accentAmber);

        if (isRu)
        {
            banner.setTitle(VOCALFIX_STR("КОМПРЕССИЯ: ДВУХСТУПЕНЧАТЫЙ БРОНЕБОЙНЫЙ КОНТРОЛЬ ЭКСТРИМА"));

            // Left Card: Studio Strategy & Role
            infoCard.addEntry(VOCALFIX_STR("OPTO ПЛОТНОСТЬ"), Colors::accentAmber,
                VOCALFIX_STR("быстрое сжатие 20:1 (до 13.5 dB GR) связывает крик и гроул в монолитный блок."));
            infoCard.addEntry(VOCALFIX_STR("VCA ВЗРЫВНАЯ АТАКА"), Colors::accentRed,
                VOCALFIX_STR("вбивает согласные сквозь стену гитар и гасит плевки микрофона (до 6.5 dB GR)."));
            infoCard.addEntry(VOCALFIX_STR("СЦЕПКА КАСКАДОВ"), Colors::neonCyan,
                VOCALFIX_STR("Opto выравнивает макродинамику, затем ультрабыстрый VCA формирует пробивной панч."));
            infoCard.setFooterText(VOCALFIX_STR("НЕ БОЯТЬСЯ ГЛУБОКОГО СЖАТИЯ — ЭКСТРИМ ТРЕБУЕТ МОНОЛИТА."));

            // Right Card: Calibration & Parameters
            statusCard.addEntry(VOCALFIX_STR("КАСКАД 1: OPTO"), Colors::accentAmber,
                VOCALFIX_STR("Target GR 10.0–13.5 dB (max 13.5 dB) | Atk 8 ms, Rel 75 ms | Soft-Knee 3 dB | Makeup 70%"));
            statusCard.addEntry(VOCALFIX_STR("КАСКАД 2: VCA"), Colors::accentRed,
                VOCALFIX_STR("Target GR 4.5–6.5 dB (max 6.5 dB) | Atk 35 ms, Rel 100 ms | Hard-Knee | Makeup 60%"));
            statusCard.addEntry(VOCALFIX_STR("SIDECHAIN ФИЛЬТРЫ"), Colors::neonCyan,
                VOCALFIX_STR("Opto HPF 110 Гц (12 дБ/окт) | VCA HPF 140 Гц (12 дБ/окт) — защита от низкочастотной накачки"));
            statusCard.setFooterText(VOCALFIX_STR("АВТОМАТИЧЕСКИЙ РЕЖИМ ZERO-UI — РУЧКИ НЕ ТРЕБУЮТСЯ."));
        }
        else
        {
            banner.setTitle("COMPRESSION: DUAL-STAGE BRICKWALL CONTROL FOR AGGRESSIVE VOCALS");

            // Left Card: Studio Strategy & Role
            infoCard.addEntry("OPTO DENSITY", Colors::accentAmber,
                "fast 20:1 optical leveling (up to 13.5 dB GR) welds screams and growls into a dense monolith.");
            infoCard.addEntry("VCA EXPLOSIVE PUNCH", Colors::accentRed,
                "drives consonants straight through heavy guitars and tames explosive mic peaks (up to 6.5 dB GR).");
            infoCard.addEntry("DUAL-STAGE CASCADE", Colors::neonCyan,
                "Opto levels overall phrase dynamics first, followed by ultra-fast VCA transient punch.");
            infoCard.setFooterText("DO NOT FEAR DEEP COMPRESSION - AGGRESSIVE VOCALS REQUIRE MONOLITHIC DENSITY.");

            // Right Card: Calibration & Parameters
            statusCard.addEntry("CASCADE 1: OPTO", Colors::accentAmber,
                "Target GR 10.0-13.5 dB (max 13.5 dB) | Atk 8 ms, Rel 75 ms | Soft-Knee 3 dB | Makeup 70%");
            statusCard.addEntry("CASCADE 2: VCA", Colors::accentRed,
                "Target GR 4.5-6.5 dB (max 6.5 dB) | Atk 35 ms, Rel 100 ms | Hard-Knee | Makeup 60%");
            statusCard.addEntry("SIDECHAIN FILTERS", Colors::neonCyan,
                "Opto HPF 110 Hz (12 dB/oct) | VCA HPF 140 Hz (12 dB/oct) - immunity to low-end pumping");
            statusCard.setFooterText("ZERO-UI AUTONOMOUS MODE - NO MANUAL TWEAKING REQUIRED.");
        }
    }
    else if (currentMode == 1) // MELODIC CLEAN VOCAL
    {
        infoCard.setTopAccentColor(Colors::neonCyan);
        statusCard.setTopAccentColor(Colors::accentAmber);

        if (isRu)
        {
            banner.setTitle(VOCALFIX_STR("КОМПРЕССИЯ: МУЗЫКАЛЬНЫЙ ОПТО-СУСТЕЙН И СТУДИЙНЫЙ ПАНЧ"));

            // Left Card: Studio Strategy & Role
            infoCard.addEntry(VOCALFIX_STR("OPTO СУСТЕЙН"), Colors::accentAmber,
                VOCALFIX_STR("вытягивает тихий шепот, дыхание и хвосты нот, сохраняя живую динамику пения."));
            infoCard.addEntry(VOCALFIX_STR("VCA ДИКЦИЯ"), Colors::accentRed,
                VOCALFIX_STR("выделяет согласные и приближает артикуляцию вплотную к слушателю (до 4.5 dB GR)."));
            infoCard.addEntry(VOCALFIX_STR("ЭФФЕКТ ПРИСУТСТВИЯ"), Colors::neonCyan,
                VOCALFIX_STR("вокал сидит на переднем плане микса без пережатия и без вытягивания шума комнаты."));
            infoCard.setFooterText(VOCALFIX_STR("СЛЕДИТЕ ЗА GR — ПРИПЕВ ДОЛЖЕН ЗВУЧАТЬ ШИРОКО И ОТКРЫТО."));

            // Right Card: Calibration & Parameters
            statusCard.addEntry(VOCALFIX_STR("КАСКАД 1: OPTO"), Colors::accentAmber,
                VOCALFIX_STR("Target GR 6.0–10.0 dB (max 10.0 dB) | Atk 8 ms, Rel 75 ms | Soft-Knee 3 dB | Makeup 70%"));
            statusCard.addEntry(VOCALFIX_STR("КАСКАД 2: VCA"), Colors::accentRed,
                VOCALFIX_STR("Target GR 3.0–4.5 dB (max 4.5 dB) | Atk 35 ms, Rel 100 ms | Hard-Knee | Makeup 60%"));
            statusCard.addEntry(VOCALFIX_STR("SIDECHAIN ФИЛЬТРЫ"), Colors::neonCyan,
                VOCALFIX_STR("Opto HPF 110 Гц (12 дБ/окт) | VCA HPF 140 Гц (12 дБ/окт) — сохранение грудного регистра"));
            statusCard.setFooterText(VOCALFIX_STR("ОПТО-ПОТОЛОК ОГРАНИЧЕН 10 dB ДЛЯ ЧИСТОТЫ ПАУЗ."));
        }
        else
        {
            banner.setTitle("COMPRESSION: MUSICAL OPTO SUSTAIN & VOCAL PUNCH");

            // Left Card: Studio Strategy & Role
            infoCard.addEntry("OPTO SUSTAIN", Colors::accentAmber,
                "pulls up delicate phrase endings, breath, and whispers while preserving expressive singing dynamics.");
            infoCard.addEntry("VCA DICTION", Colors::accentRed,
                "sharpens consonant articulation and brings the singer right up to the front row (up to 4.5 dB GR).");
            infoCard.addEntry("IN-YOUR-FACE PRESENCE", Colors::neonCyan,
                "vocal stays pinned on top of the mix without excessive room noise or choking.");
            infoCard.setFooterText("MONITOR GR GAUGES - CHORUS MUST REMAIN OPEN AND EMOTIONAL.");

            // Right Card: Calibration & Parameters
            statusCard.addEntry("CASCADE 1: OPTO", Colors::accentAmber,
                "Target GR 6.0-10.0 dB (max 10.0 dB) | Atk 8 ms, Rel 75 ms | Soft-Knee 3 dB | Makeup 70%");
            statusCard.addEntry("CASCADE 2: VCA", Colors::accentRed,
                "Target GR 3.0-4.5 dB (max 4.5 dB) | Atk 35 ms, Rel 100 ms | Hard-Knee | Makeup 60%");
            statusCard.addEntry("SIDECHAIN FILTERS", Colors::neonCyan,
                "Opto HPF 110 Hz (12 dB/oct) | VCA HPF 140 Hz (12 dB/oct) - preserves chest resonance");
            statusCard.setFooterText("OPTO CEILING CAPPED AT 10 dB TO KEEP PAUSES CLEAN.");
        }
    }
    else // BACKING VOCALS / HARMONIES
    {
        infoCard.setTopAccentColor(Colors::accentPurple);
        statusCard.setTopAccentColor(Colors::accentAmber);

        if (isRu)
        {
            banner.setTitle(VOCALFIX_STR("КОМПРЕССИЯ: МОНОЛИТНАЯ ПАЧКА И ЗАЖИМ СЛУЧАЙНЫХ ВЫКРИКОВ"));

            // Left Card: Studio Strategy & Role
            infoCard.addEntry(VOCALFIX_STR("МОНОЛИТ OPTO"), Colors::accentAmber,
                VOCALFIX_STR("укладывает бэки и пачки в ровную монолитную подложку без скачков громкости (до 14 dB GR)."));
            infoCard.addEntry(VOCALFIX_STR("VCA МЯГКИЙ ЛИМИТЕР"), Colors::accentRed,
                VOCALFIX_STR("убирает лишний прострел согласных (до 2 dB), чтобы бэки не спорили с дикцией лид-вокала."));
            infoCard.addEntry(VOCALFIX_STR("ПЛОСКАЯ ДИНАМИКА"), Colors::accentPurple,
                VOCALFIX_STR("гармонии создают устойчивую подушку под лидом и не выпячиваются вперед."));
            infoCard.setFooterText(VOCALFIX_STR("МОНОЛИТНЫЕ БЭКИ СОЗДАЮТ МОЩНУЮ ПОДУШКУ ДЛЯ ЛИДА."));

            // Right Card: Calibration & Parameters
            statusCard.addEntry(VOCALFIX_STR("КАСКАД 1: OPTO"), Colors::accentAmber,
                VOCALFIX_STR("Target GR 11.0–14.0 dB (max 14.0 dB) | Atk 8 ms, Rel 75 ms | Soft-Knee 3 dB | Makeup 70%"));
            statusCard.addEntry(VOCALFIX_STR("КАСКАД 2: VCA"), Colors::accentRed,
                VOCALFIX_STR("Target GR до 2.0 dB (max 2.0 dB) | Atk 35 ms, Rel 100 ms | Hard-Knee | Makeup 60%"));
            statusCard.addEntry(VOCALFIX_STR("SIDECHAIN ФИЛЬТРЫ"), Colors::neonCyan,
                VOCALFIX_STR("Opto HPF 110 Гц (12 дБ/окт) | VCA HPF 140 Гц (12 дБ/окт) — изоляция фундаментала"));
            statusCard.setFooterText(VOCALFIX_STR("ПЛОТНОЕ ВЫРАВНИВАНИЕ МАКРОДИНАМИКИ ДЛЯ ПАЧКИ."));
        }
        else
        {
            banner.setTitle("COMPRESSION: BRICKWALL BACKING PACK & TRANSIENT CLAMP");

            // Left Card: Studio Strategy & Role
            infoCard.addEntry("BRICKWALL OPTO", Colors::accentAmber,
                "smooths backing harmonies into an even bedrock without volume leaps (up to 14 dB GR).");
            infoCard.addEntry("VCA SOFT PEAK LIMITER", Colors::accentRed,
                "tames explosive consonants (up to 2 dB) so backing diction never clashes with the lead vocal.");
            infoCard.addEntry("FLAT DYNAMICS", Colors::accentPurple,
                "harmonies provide a stable backdrop under lead without surging into the foreground.");
            infoCard.setFooterText("SOLID BACKING WALL CREATES THE PERFECT BED FOR LEAD VOCAL.");

            // Right Card: Calibration & Parameters
            statusCard.addEntry("CASCADE 1: OPTO", Colors::accentAmber,
                "Target GR 11.0-14.0 dB (max 14.0 dB) | Atk 8 ms, Rel 75 ms | Soft-Knee 3 dB | Makeup 70%");
            statusCard.addEntry("CASCADE 2: VCA", Colors::accentRed,
                "Target GR up to 2.0 dB (max 2.0 dB) | Atk 35 ms, Rel 100 ms | Hard-Knee | Makeup 60%");
            statusCard.addEntry("SIDECHAIN FILTERS", Colors::neonCyan,
                "Opto HPF 110 Hz (12 dB/oct) | VCA HPF 140 Hz (12 dB/oct) - clears low fundamental");
            statusCard.setFooterText("TIGHT MACRODYNAMIC LEVELING FOR VOCAL HARMONIES.");
        }
    }
}

void CompModuleView::setTelemetry(float comp1GR, float comp2GR)
{
    visualizer.setDynamicsTelemetry(comp1GR, comp2GR, 0.0f, 0.0f);
}

void CompModuleView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    visualizer.setLanguage(langIndex);
    updateTexts();
    repaint();
}

void CompModuleView::setVocalMode(int modeIndex)
{
    currentMode = modeIndex;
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

    // Balanced Dual Card layout between marginX and outputCard
    int availableW = outputCard.getX() - marginX - 14;
    int spacing = 14;
    int cardW = (availableW - spacing) / 2;

    infoCard.setBounds(marginX, cardsY, cardW, cardsH);
    statusCard.setBounds(marginX + cardW + spacing, cardsY, cardW, cardsH);
}

} // namespace VocalFixUI
