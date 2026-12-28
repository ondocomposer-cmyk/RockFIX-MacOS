#include "StartModuleView.h"
#include "../Common/Localization.h"

namespace VocalFixUI
{

StartModuleView::StartModuleView(juce::AudioProcessorValueTreeState& apvts)
    : apvtsRef(apvts)
{
    visualizer.setMode(VisualizerMode::Start);
    addAndMakeVisible(visualizer);

    addAndMakeVisible(banner);
    addAndMakeVisible(infoCard);
    addAndMakeVisible(calibCard);

    // Universal Output Card
    outputCard.attachToParameter(apvtsRef, "master_output_gain");
    addAndMakeVisible(outputCard);

    updateInfoText();
}

void StartModuleView::syncFromParameters()
{
    // Auto-trim is handled under the hood via MasterFIX InterPluginOfflineScanner
}

void StartModuleView::updateInfoText()
{
    infoCard.clearEntries();
    calibCard.clearEntries();

    auto accentCol = currentMode == 0 ? Colors::accentRed : (currentMode == 1 ? Colors::neonCyan : Colors::accentPurple);
    infoCard.setTopAccentColor(accentCol);
    calibCard.setTopAccentColor(Colors::accentAmber);

    bool isRu = (currentLanguage == 0);

    if (currentMode == 0) // AGGRESSIVE / EXTREME VOCAL
    {
        if (isRu)
        {
            banner.setTitle(VOCALFIX_STR("ВХОДНОЙ ТРАКТ: ЭКСТРИМ-ВОКАЛ — АВТО-КАЛИБРОВКА И СРЕЗ САБ-ГУЛА"));
            
            // Left Card: Role & Strategy
            infoCard.addEntry(VOCALFIX_STR("ЭКСТРИМ-ЛИД"), Colors::accentRed,
                VOCALFIX_STR("скрим, гроул и расщепление требуют бескомпромиссного контроля пиков и отсутствия фазового размытия."));
            infoCard.addEntry(VOCALFIX_STR("МОНО-ЦЕНТР"), Colors::neonCyan,
                VOCALFIX_STR("экстрим-вокал зафиксирован строго по центру (0%), удерживая фокус со снейром и басом."));
            infoCard.addEntry(VOCALFIX_STR("ПРИНЦИП ZERO-UI"), Colors::mintWhite,
                VOCALFIX_STR("ручной трим скрыт: оптимальный студийный уровень калибруется автоматически."));
            infoCard.setFooterText(VOCALFIX_STR("СЛУШАТЬ ВМЕСТЕ СО СТЕНОЙ РИТМ-ГИТАР И БАСОМ."));

            // Right Card: Calibration & Engine Status
            calibCard.addEntry(VOCALFIX_STR("АВТО-ТРИМ MASTERFIX"), Colors::accentAmber,
                VOCALFIX_STR("под капотом: калибрует входной пик крика до -12 dBFS через шину InterPluginOfflineScanner."));
            calibCard.addEntry(VOCALFIX_STR("HPF СРЕЗ 110 Гц"), Colors::accentOrange,
                VOCALFIX_STR("зафиксирован в DSP: отсекает грохот гортани и удары стойки, отображается на графике EQ."));
            calibCard.addEntry(VOCALFIX_STR("AUTO-DOUBLER (ВЫКЛ)"), Colors::textMuted,
                VOCALFIX_STR("0% CPU: даблер отключен в экстриме для максимальной плотности и удара в центр микса."));
            calibCard.setFooterText(VOCALFIX_STR("ВХОДНОЙ ТРАКТ ПОЛНОСТЬЮ ОТКАЛИБРОВАН К ОБРАБОТКЕ."));
        }
        else
        {
            banner.setTitle("INPUT STAGE: AGGRESSIVE VOCAL - AUTO-CALIBRATION & SUB RUMBLE CUT");

            // Left Card: Role & Strategy
            infoCard.addEntry("AGGRESSIVE LEAD", Colors::accentRed,
                "screams and growls require absolute peak control and zero phase smearing.");
            infoCard.addEntry("MONO CENTER", Colors::neonCyan,
                "aggressive lead is locked dead center (0%) to anchor the rhythm section with kick & snare.");
            infoCard.addEntry("ZERO-UI PHILOSOPHY", Colors::mintWhite,
                "manual trim is hidden: optimal studio headroom is managed completely automatically.");
            infoCard.setFooterText("ALWAYS LISTEN ALONGSIDE HEAVY RHYTHM GUITARS AND BASS.");

            // Right Card: Calibration & Engine Status
            calibCard.addEntry("MASTERFIX AUTO-TRIM", Colors::accentAmber,
                "under the hood: calibrates scream peaks to -12 dBFS via InterPluginOfflineScanner.");
            calibCard.addEntry("HPF CUT 110 Hz", Colors::accentOrange,
                "hardwired in DSP: eliminates microphone thumps and chest rumble, shown on EQ graph.");
            calibCard.addEntry("AUTO-DOUBLER (OFF)", Colors::textMuted,
                "0% CPU: doubler is bypassed in aggressive mode for punchy direct center impact.");
            calibCard.setFooterText("INPUT STAGE IS FULLY CALIBRATED FOR PROCESSING.");
        }
    }
    else if (currentMode == 1) // MELODIC CLEAN VOCAL
    {
        if (isRu)
        {
            banner.setTitle(VOCALFIX_STR("ВХОДНОЙ ТРАКТ: МЕЛОДИЧНЫЙ ВОКАЛ — СОХРАНЕНИЕ ГРУДНОГО ТЕЛА"));

            // Left Card: Role & Strategy
            infoCard.addEntry(VOCALFIX_STR("МЕЛОДИЧНЫЙ ЛИД"), Colors::neonCyan,
                VOCALFIX_STR("чистый вокал требует сохранения бархатного грудного регистра и широкого динамического дыхания."));
            infoCard.addEntry(VOCALFIX_STR("СТЕРЕО-СТЕРЖЕНЬ"), Colors::mintWhite,
                VOCALFIX_STR("лид-голос является главным эмоциональным стержнем микса с 100% фазовой целостностью."));
            infoCard.addEntry(VOCALFIX_STR("БЕЗ ЛИШНИХ РУЧЕК"), Colors::accentAmber,
                VOCALFIX_STR("входной трим управляется централизованно, исключая перегрузку опто-каскада."));
            infoCard.setFooterText(VOCALFIX_STR("СЛУШАТЬ В БАЛАНСЕ С БОЧКОЙ, СНЕЙРОМ И БАСОМ."));

            // Right Card: Calibration & Engine Status
            calibCard.addEntry(VOCALFIX_STR("АВТО-ТРИМ MASTERFIX"), Colors::accentAmber,
                VOCALFIX_STR("под капотом: выравнивает входной уровень до эталона -12 dBFS перед опто-компрессией."));
            calibCard.addEntry(VOCALFIX_STR("HPF СРЕЗ 85 Гц"), Colors::accentOrange,
                VOCALFIX_STR("зафиксирован в DSP: щадящий срез сохраняет теплоту груди выше 85 Гц (график EQ)."));
            calibCard.addEntry(VOCALFIX_STR("AUTO-DOUBLER (-16.5 dB)"), Colors::neonCyan,
                VOCALFIX_STR("активен под капотом: микро-ореол (45% L/R) усаживает вокал в гитары без реверберации."));
            calibCard.setFooterText(VOCALFIX_STR("ОПТИМАЛЬНАЯ РАБОЧАЯ ТОЧКА ДЛЯ ОПТО-СУСТЕЙНА."));
        }
        else
        {
            banner.setTitle("INPUT STAGE: MELODIC VOCAL - PRESERVE CHEST BODY");

            // Left Card: Role & Strategy
            infoCard.addEntry("MELODIC LEAD", Colors::neonCyan,
                "clean singing demands preservation of rich chest resonance and emotional breathing.");
            infoCard.addEntry("STEREO ANCHOR", Colors::mintWhite,
                "lead vocal serves as the emotional anchor of the track with 100% phase integrity.");
            infoCard.addEntry("SEAMLESS TRIM", Colors::accentAmber,
                "input trim is governed centrally, eliminating manual guesswork before optical leveling.");
            infoCard.setFooterText("ALWAYS LISTEN IN BALANCE WITH KICK, SNARE, AND BASS.");

            // Right Card: Calibration & Engine Status
            calibCard.addEntry("MASTERFIX AUTO-TRIM", Colors::accentAmber,
                "under the hood: locks incoming peak level to -12 dBFS prior to optical leveling.");
            calibCard.addEntry("HPF CUT 85 Hz", Colors::accentOrange,
                "hardwired in DSP: gentle cut preserves warm body above 85 Hz (shown on EQ graph).");
            calibCard.addEntry("AUTO-DOUBLER (-16.5 dB)", Colors::neonCyan,
                "active under hood: subtle micro-halo (45% L/R) embeds clean vocal in rhythm guitars.");
            calibCard.setFooterText("OPTIMAL OPERATING HEADROOM FOR OPTO SUSTAIN.");
        }
    }
    else // BACKING VOCALS / HARMONIES
    {
        if (isRu)
        {
            banner.setTitle(VOCALFIX_STR("ВХОДНОЙ ТРАКТ: БЭК-ВОКАЛ — РАЗВЕДЕНИЕ ПАНОРАМЫ И ВЫСОКИЙ СРЕЗ"));

            // Left Card: Role & Strategy
            infoCard.addEntry(VOCALFIX_STR("ПАЧКА БЭКОВ"), Colors::accentPurple,
                VOCALFIX_STR("хоры и вторые голоса обязаны поддерживать лидера, не споря с ним за центр и частоты."));
            infoCard.addEntry(VOCALFIX_STR("УСТУПКА ЛИДУ"), Colors::neonCyan,
                VOCALFIX_STR("середина панорамы автоматически притоплена (-1.5 dB) для свободного дыхания лид-вокала."));
            infoCard.addEntry(VOCALFIX_STR("АВТО-БАЛАНС"), Colors::mintWhite,
                VOCALFIX_STR("входной трим пачки калибруется хостом под общую структуру микса."));
            infoCard.setFooterText(VOCALFIX_STR("БЭКИ НЕ ДОЛЖНЫ БОРОТЬСЯ С ЛИДОМ — СТЕРЕОБАЗА РЕШАЕТ ВСЁ."));

            // Right Card: Calibration & Engine Status
            calibCard.addEntry(VOCALFIX_STR("АВТО-ТРИМ MASTERFIX"), Colors::accentAmber,
                VOCALFIX_STR("под капотом: удерживает суммарную пачку бэков на уровне -12 dBFS Peak."));
            calibCard.addEntry(VOCALFIX_STR("HPF СРЕЗ 145 Гц"), Colors::accentOrange,
                VOCALFIX_STR("зафиксирован в DSP: высокий срез полностью освобождает нижнюю середину под лид (график EQ)."));
            calibCard.addEntry(VOCALFIX_STR("AUTO-DOUBLER (70% L/R)"), Colors::accentPurple,
                VOCALFIX_STR("активен под капотом: декореляция (-6.0 dB, 70% L/R) создает широкую стерео-подкову."));
            calibCard.setFooterText(VOCALFIX_STR("ИДЕАЛЬНАЯ ШИРОКАЯ ПОСТАНОВКА ПАЧКИ ВОКРУГ ЛИДА."));
        }
        else
        {
            banner.setTitle("INPUT STAGE: BACKING VOCALS - STEREO SPREAD & HIGH CUT");

            // Left Card: Role & Strategy
            infoCard.addEntry("BACKING PACK", Colors::accentPurple,
                "choirs and harmonies must wrap around the lead vocal without fighting for the center channel.");
            infoCard.addEntry("LEAD POCKET", Colors::neonCyan,
                "center channel dips -1.5 dB in spread mode to seat backing cleanly behind lead.");
            infoCard.addEntry("AUTO-CALIBRATED", Colors::mintWhite,
                "backing pack gain is aligned by MasterFIX InterPluginOfflineScanner.");
            infoCard.setFooterText("BACKING VOCALS MUST NEVER FIGHT LEAD - STEREO PLACEMENT IS KEY.");

            // Right Card: Calibration & Engine Status
            calibCard.addEntry("MASTERFIX AUTO-TRIM", Colors::accentAmber,
                "under the hood: maintains the composite backing pack at -12 dBFS Peak.");
            calibCard.addEntry("HPF CUT 145 Hz", Colors::accentOrange,
                "hardwired in DSP: steep cut clears low fundamental below 145 Hz for lead (EQ graph).");
            calibCard.addEntry("AUTO-DOUBLER (70% L/R)", Colors::accentPurple,
                "active under hood: decorrelates harmonies (-6.0 dB, 70% L/R) into a wide horseshoe.");
            calibCard.setFooterText("PERFECT WIDE STAGING FOR VOCAL HARMONIES.");
        }
    }
}

void StartModuleView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    visualizer.setLanguage(langIndex);
    updateInfoText();
    repaint();
}

void StartModuleView::setVocalMode(int modeIndex)
{
    currentMode = modeIndex;
    updateInfoText();
    syncFromParameters();
    repaint();
}

void StartModuleView::paint(juce::Graphics& g)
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

void StartModuleView::resized()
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
    calibCard.setBounds(marginX + cardW + spacing, cardsY, cardW, cardsH);
}

} // namespace VocalFixUI
