#include "SpaceModuleView.h"
#include "../Common/Localization.h"

namespace VocalFixUI
{

SpaceModuleView::SpaceModuleView(juce::AudioProcessorValueTreeState& apvts)
    : apvtsRef(apvts)
{
    visualizer.setMode(VisualizerMode::Space);
    addAndMakeVisible(visualizer);

    addAndMakeVisible(banner);
    addAndMakeVisible(infoCard);
    addAndMakeVisible(statusCard);

    // Universal Output Card
    outputCard.attachToParameter(apvtsRef, "master_output_gain");
    addAndMakeVisible(outputCard);

    updateTexts();
}

void SpaceModuleView::updateTexts()
{
    infoCard.clearEntries();
    statusCard.clearEntries();

    bool isRu = (currentLanguage == 0);

    if (currentMode == 0) // AGGRESSIVE / EXTREME VOCAL
    {
        infoCard.setTopAccentColor(Colors::neonCyan);
        statusCard.setTopAccentColor(Colors::accentAmber);

        if (isRu)
        {
            banner.setTitle(VOCALFIX_STR("ПРОСТРАНСТВО: ЧЕТКИЙ СЛЭП-ДИЛЕЙ И МИКРО-ПОСЫЛ В LONG PLATE"));

            // Left Card: Studio Strategy & Role
            infoCard.addEntry(VOCALFIX_STR("СЛЭПБЕК ДИЛЕЙ"), Colors::neonCyan,
                VOCALFIX_STR("быстрое эхо 180/220 мс (-18 dB) дает объем без размытия согласных и атаки скрима."));
            infoCard.addEntry(VOCALFIX_STR("ПОСЫЛ MASTERFIX"), Colors::accentAmber,
                VOCALFIX_STR("микро-посыл -22 dB (0.08) в Long Plate дает тонкий ореол, сохраняя вокал в лицо."));
            infoCard.addEntry(VOCALFIX_STR("АВТО-ДАКИНГ"), Colors::accentRed,
                VOCALFIX_STR("приседание -4 dB на словах: пространство полностью очищается во время крика."));
            infoCard.setFooterText(VOCALFIX_STR("ДЛЯ ТЯЖЕЛОГО МЕТАЛЛА ГЛАВНОЕ — СУХОЙ ПАНЧ И ЧЕТКАЯ ДИКЦИЯ."));

            // Right Card: Parameters & Integration
            statusCard.addEntry(VOCALFIX_STR("ЛОКАЛЬНЫЙ ДИЛЕЙ"), Colors::neonCyan,
                VOCALFIX_STR("Слэпбек 180 мс L / 220 мс R | Wet -18.0 dB | Abbey Road HPF 350 / LPF 6.0k | Duck -4 dB"));
            statusCard.addEntry(VOCALFIX_STR("РЕВЕРБ MASTERFIX"), Colors::accentAmber,
                VOCALFIX_STR("Посыл -22.0 dB (0.08) в Long Plate | Входной фильтр HPF 250 / LPF 6.5k | Duck -3 dB"));
            statusCard.addEntry(VOCALFIX_STR("ЦЕНТРАЛИЗОВАННЫЙ ХАБ"), Colors::mintWhite,
                VOCALFIX_STR("Длина хвоста и Pre-Delay синхронизированы с размером комнаты и темпом MasterFIX"));
            statusCard.setFooterText(VOCALFIX_STR("ОБЩИЙ УРОВЕНЬ РЕГУЛИРУЕТСЯ РУЧКОЙ SPACE AMOUNT НА МАСТЕРЕ."));
        }
        else
        {
            banner.setTitle("SPACE: SLAPBACK DELAY & MICRO-SEND TO MASTER LONG PLATE");

            // Left Card: Studio Strategy & Role
            infoCard.addEntry("SLAPBACK DELAY", Colors::neonCyan,
                "rapid 180/220 ms echo (-18 dB) provides dimension without washing out scream transients.");
            infoCard.addEntry("MASTERFIX SEND", Colors::accentAmber,
                "micro-send -22 dB (0.08) to Long Plate adds subtle space while keeping vocals in your face.");
            infoCard.addEntry("AUTO-DUCKING", Colors::accentRed,
                "-4 dB attenuation during singing clears space so echoes only bloom in pauses.");
            infoCard.setFooterText("FOR HEAVY METAL DIRECT PUNCH AND CRISP DICTION ARE PARAMOUNT.");

            // Right Card: Parameters & Integration
            statusCard.addEntry("LOCAL DELAY", Colors::neonCyan,
                "Slapback 180 ms L / 220 ms R | Wet -18.0 dB | Abbey Road HPF 350 / LPF 6.0k | Duck -4 dB");
            statusCard.addEntry("MASTERFIX REVERB", Colors::accentAmber,
                "Send -22.0 dB (0.08) to Long Plate | Input filter HPF 250 / LPF 6.5k | Duck -3 dB");
            statusCard.addEntry("CENTRALIZED HUB", Colors::mintWhite,
                "Decay time and Pre-Delay track MasterFIX Space Size and project BPM automatically");
            statusCard.setFooterText("OVERALL REVERB LEVEL GOVERNED BY MASTERFIX SPACE AMOUNT FADER.");
        }
    }
    else if (currentMode == 1) // MELODIC CLEAN VOCAL
    {
        infoCard.setTopAccentColor(Colors::neonCyan);
        statusCard.setTopAccentColor(Colors::accentPurple);

        if (isRu)
        {
            banner.setTitle(VOCALFIX_STR("ПРОСТРАНСТВО: ТЕМПОВЫЙ ПИНГ-ПОНГ ДИЛЕЙ И ОБЪЕМНЫЙ ПЛЕЙТ"));

            // Left Card: Studio Strategy & Role
            infoCard.addEntry(VOCALFIX_STR("ПИНГ-ПОНГ ДИЛЕЙ"), Colors::neonCyan,
                VOCALFIX_STR("темповые повторы 1/8 L и 1/4 R синхронизированы с BPM проекта и создают ширину сцены."));
            infoCard.addEntry(VOCALFIX_STR("ПОСЫЛ MASTERFIX"), Colors::accentPurple,
                VOCALFIX_STR("посыл -12 dB (0.25) в Long Plate усаживает вокал в единое студийное помещение со снейром."));
            infoCard.addEntry(VOCALFIX_STR("МЯГКИЙ ДАКИНГ"), Colors::accentAmber,
                VOCALFIX_STR("подавление -3 dB: реверб уступает место голосу и благородно раскрывается в паузах."));
            infoCard.setFooterText(VOCALFIX_STR("ГОЛОС И БАРАБАНЫ ДЫШАТ В ОДНОМ ПРОСТРАНСТВЕ БЕЗ ЧАСТОТНОЙ КАШИ."));

            // Right Card: Parameters & Integration
            statusCard.addEntry(VOCALFIX_STR("ЛОКАЛЬНЫЙ ДИЛЕЙ"), Colors::neonCyan,
                VOCALFIX_STR("Пинг-понг 1/8 L + 1/4 R (BPM Sync) | Wet -14.0 dB | Loop HPF 350 / LPF 6.0k | Duck -3 dB"));
            statusCard.addEntry(VOCALFIX_STR("РЕВЕРБ MASTERFIX"), Colors::accentPurple,
                VOCALFIX_STR("Посыл -12.0 dB (0.25) в Long Plate | Входной фильтр HPF 250 / LPF 6.5k | Duck -3 dB"));
            statusCard.addEntry(VOCALFIX_STR("ЕДИНАЯ КОНСОЛЬ"), Colors::mintWhite,
                VOCALFIX_STR("Pre-Delay и затухание Long Plate масштабируются ручкой Space Size на MasterFIX"));
            statusCard.setFooterText(VOCALFIX_STR("ОБЩИЙ УРОВЕНЬ РЕГУЛИРУЕТСЯ РУЧКОЙ SPACE AMOUNT НА МАСТЕРЕ."));
        }
        else
        {
            banner.setTitle("SPACE: TEMPO PING-PONG DELAY & LUSH VOCAL PLATE");

            // Left Card: Studio Strategy & Role
            infoCard.addEntry("PING-PONG DELAY", Colors::neonCyan,
                "tempo-synced 1/8 L and 1/4 R echoes track DAW BPM to widen the stereo soundstage.");
            infoCard.addEntry("MASTERFIX SEND", Colors::accentPurple,
                "send -12 dB (0.25) to Long Plate embeds vocals in the exact same room as the snare drum.");
            infoCard.addEntry("GENTLE DUCKING", Colors::accentAmber,
                "-3 dB ducking ducks the reverb during phrases, letting the lush tail bloom in gaps.");
            infoCard.setFooterText("VOCALS AND DRUMS BREATHE IN THE SAME ROOM WITH ZERO ACOUSTIC CLASH.");

            // Right Card: Parameters & Integration
            statusCard.addEntry("LOCAL DELAY", Colors::neonCyan,
                "Ping-Pong 1/8 L + 1/4 R (BPM Sync) | Wet -14.0 dB | Loop HPF 350 / LPF 6.0k | Duck -3 dB");
            statusCard.addEntry("MASTERFIX REVERB", Colors::accentPurple,
                "Send -12.0 dB (0.25) to Long Plate | Input filter HPF 250 / LPF 6.5k | Duck -3 dB");
            statusCard.addEntry("CONSOLE INTEGRATION", Colors::mintWhite,
                "Long Plate Pre-Delay and decay scale seamlessly via MasterFIX Space Size");
            statusCard.setFooterText("OVERALL REVERB LEVEL GOVERNED BY MASTERFIX SPACE AMOUNT FADER.");
        }
    }
    else // BACKING VOCALS / HARMONIES
    {
        infoCard.setTopAccentColor(Colors::accentPurple);
        statusCard.setTopAccentColor(Colors::textMuted);

        if (isRu)
        {
            banner.setTitle(VOCALFIX_STR("ПРОСТРАНСТВО: ГЛУБОКИЙ ДИФФУЗНЫЙ ХОЛЛ И ДИЛЕЙ-БАЙПАС"));

            // Left Card: Studio Strategy & Role
            infoCard.addEntry(VOCALFIX_STR("ДИЛЕЙ ОТКЛЮЧЕН"), Colors::textMuted,
                VOCALFIX_STR("0% CPU: эхо отключено на бэках, чтобы не создавать ритмической каши с лидером."));
            infoCard.addEntry(VOCALFIX_STR("ГЛУБОКИЙ ХОЛЛ"), Colors::accentPurple,
                VOCALFIX_STR("повышенный посыл -8 dB (0.40) отдаляет бэки на второй план микса за солиста."));
            infoCard.addEntry(VOCALFIX_STR("ПРИОРИТЕТ ЛИДА"), Colors::neonCyan,
                VOCALFIX_STR("пространство пачки садится по бокам стереобазы, оставляя центр чистым для лид-вокала."));
            infoCard.setFooterText(VOCALFIX_STR("БОЛЬШОЙ ХОЛЛ И ВЫСОКИЙ СРЕЗ АВТОМАТИЧЕСКИ ПРЯЧУТ БЭКИ ЗА СПИНУ ЛИДА."));

            // Right Card: Parameters & Integration
            statusCard.addEntry(VOCALFIX_STR("ЛОКАЛЬНЫЙ ДИЛЕЙ"), Colors::textMuted,
                VOCALFIX_STR("Полный Bypass (0% CPU) | Чистый тракт без ритмического размытия пачки"));
            statusCard.addEntry(VOCALFIX_STR("РЕВЕРБ MASTERFIX"), Colors::accentPurple,
                VOCALFIX_STR("Посыл -8.0 dB (0.40) в Long Plate | Входной фильтр HPF 250 / LPF 6.5k | Duck -3 dB"));
            statusCard.addEntry(VOCALFIX_STR("УВОД НА ЗАДНИЙ ПЛАН"), Colors::mintWhite,
                VOCALFIX_STR("Гармонии масштабируются ручкой Space Amount синхронно со всем миксом"));
            statusCard.setFooterText(VOCALFIX_STR("ПРИ ВЫКЛЮЧЕНИИ РЕВЕРБА НА MASTERFIX ПРОСТРАНСТВО ОТКЛЮЧАЕТСЯ ПОЛНОСТЬЮ."));
        }
        else
        {
            banner.setTitle("SPACE: DEEP DIFFUSE REVERB & DELAY BYPASS");

            // Left Card: Studio Strategy & Role
            infoCard.addEntry("DELAY BYPASSED", Colors::textMuted,
                "0% CPU: echoes disabled on backing vocals to prevent rhythmic clutter against lead.");
            infoCard.addEntry("DEEP ROOM EMBED", Colors::accentPurple,
                "increased send -8 dB (0.40) pushes harmonies deeper into the background behind lead.");
            infoCard.addEntry("LEAD PRIORITY", Colors::neonCyan,
                "backing ambience wraps around the stereo sides, keeping center open for lead vocal.");
            infoCard.setFooterText("DEEP DIFFUSION COMBINED WITH HIGH CUT SEATS HARMONIES SAFELY BEHIND LEAD.");

            // Right Card: Parameters & Integration
            statusCard.addEntry("LOCAL DELAY", Colors::textMuted,
                "Fully Bypassed (0% CPU) | Clean path without rhythmic clutter across backing stack");
            statusCard.addEntry("MASTERFIX REVERB", Colors::accentPurple,
                "Send -8.0 dB (0.40) to Long Plate | Input filter HPF 250 / LPF 6.5k | Duck -3 dB");
            statusCard.addEntry("BACKDROP STAGING", Colors::mintWhite,
                "Harmonies track MasterFIX Space Amount in lockstep with the whole mix");
            statusCard.setFooterText("TURNING OFF REVERB IN MASTERFIX COMPLETELY MUTES IT ON VOCALS.");
        }
    }
}

void SpaceModuleView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    visualizer.setLanguage(langIndex);
    updateTexts();
    repaint();
}

void SpaceModuleView::setVocalMode(int modeIndex)
{
    currentMode = modeIndex;
    updateTexts();
    repaint();
}

void SpaceModuleView::paint(juce::Graphics& g)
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

void SpaceModuleView::resized()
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
