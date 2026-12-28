#include "DrumBusBalanceComponent.h"

namespace DrumFixUI
{

DrumBusBalanceComponent::DrumBusBalanceComponent()
{
    inputBalBtn.setEnabled(false);
    tracksBalBtn.setEnabled(false);
    addAndMakeVisible(inputBalBtn);
    addAndMakeVisible(tracksBalBtn);

    startTimerHz(30);
}

DrumBusBalanceComponent::~DrumBusBalanceComponent()
{
    stopTimer();
}

void DrumBusBalanceComponent::setLanguage(int lang)
{
    currentLanguage = lang;
    inputBalBtn.setTitle("INPUT BALANCE");
    tracksBalBtn.setTitle("TRACKS BALANCE");
    updateTimerTick();
    repaint();
}

void DrumBusBalanceComponent::timerCallback()
{
    updateTimerTick();
}

void DrumBusBalanceComponent::updateTimerTick()
{
    // Step 1: Input Balance status feedback
    auto& hub = AsanovSound::InterPluginLearnHub::getInstance();
    hub.checkCalibratedTimeout();
    auto learnState = hub.getState();
    float learnSec = hub.getSecondsRemaining();

    if (learnState == AsanovSound::LearnState::Listening)
    {
        int s = juce::jlimit(1, 5, (int)std::ceil(learnSec));
        juce::String text = (currentLanguage == 0)
            ? (DRUMFIX_STR("КАЛИБРОВКА: ") + juce::String(s) + DRUMFIX_STR("с..."))
            : ("CALIBRATING: " + juce::String(s) + "s...");
        inputBalBtn.setStatus(text, Colors::accentAmber, true);
    }
    else if (learnState == AsanovSound::LearnState::WaitingForPlayback)
    {
        juce::String text = (currentLanguage == 0) ? DRUMFIX_STR("ПУСК DAW...") : "PLAY AUDIO...";
        inputBalBtn.setStatus(text, Colors::neonCyan, true);
    }
    else if (learnState == AsanovSound::LearnState::Calibrated)
    {
        juce::String text = (currentLanguage == 0) ? DRUMFIX_STR("ГОТОВО!") : "CALIBRATED!";
        inputBalBtn.setStatus(text, Colors::accentGreen, false);
    }
    else
    {
        inputBalBtn.setStatus({}, juce::Colours::transparentWhite, false);
    }

    // Step 2: Tracks Balance status feedback
    auto& sbm = AsanovSound::SnapshotBalanceManager::getInstance();
    sbm.checkTimerTick();
    auto snapState = sbm.getState();

    if (snapState == AsanovSound::SnapshotBalanceState::Measuring)
    {
        int sec = std::max(1, (int)std::ceil(sbm.getSecondsRemaining()));
        juce::String text = (currentLanguage == 0)
            ? (DRUMFIX_STR("БАЛАНСИРОВКА: ") + juce::String(sec) + DRUMFIX_STR("с..."))
            : ("BALANCING: " + juce::String(sec) + "s...");
        tracksBalBtn.setStatus(text, Colors::neonCyan, true);
    }
    else if (snapState == AsanovSound::SnapshotBalanceState::WaitingForPlayback)
    {
        juce::String text = (currentLanguage == 0) ? DRUMFIX_STR("ПУСК DAW...") : "PLAY AUDIO...";
        tracksBalBtn.setStatus(text, Colors::neonCyan, true);
    }
    else if (snapState == AsanovSound::SnapshotBalanceState::Balanced)
    {
        juce::String text = (currentLanguage == 0) ? DRUMFIX_STR("СБАЛАНСИРОВАНО!") : "BALANCED!";
        tracksBalBtn.setStatus(text, Colors::accentGreen, false);
    }
    else
    {
        tracksBalBtn.setStatus({}, juce::Colours::transparentWhite, false);
    }

    inputBalBtn.updateAnimation(0.033f);
    tracksBalBtn.updateAnimation(0.033f);
}

void DrumBusBalanceComponent::paint(juce::Graphics& g)
{
    const int spacing = 16;
    const int cardW = (getWidth() - spacing) / 2;
    const int cardH = getHeight();

    struct TextItem {
        juce::String prefix;
        juce::String text;
    };

    auto drawInfoCard = [&](int x, int w, const juce::String& stepHeader,
                            const std::vector<TextItem>& items, const juce::String& footer)
    {
        auto bounds = juce::Rectangle<float>((float)x, 0.0f, (float)w, (float)cardH);

        // Dark Slate Card Gradient (matching InfoCardComponent & FaderCardComponent)
        juce::ColourGradient cardGrad(juce::Colour(0xff181d25), bounds.getCentreX(), bounds.getY(),
                                     juce::Colour(0xff12161c), bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(cardGrad);
        g.fillRoundedRectangle(bounds, 10.0f);

        // Subtle Outer Border
        g.setColour(Colors::cardBorder);
        g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.0f);

        // Top Glowing Yellow Accent Line (matching InfoCardComponent)
        float topW = bounds.getWidth() * 0.45f;
        float topX = bounds.getX() + (bounds.getWidth() - topW) * 0.5f;
        auto topAccent = juce::Rectangle<float>(topX, bounds.getY(), topW, 3.5f);

        g.setColour(Colors::accentYellow.withAlpha(0.40f));
        g.fillRoundedRectangle(topAccent.expanded(1.0f, 1.0f), 2.0f);
        g.setColour(Colors::accentYellow);
        g.fillRoundedRectangle(topAccent, 1.75f);

        // Header Title in Capital Letters
        g.setFont(getUnifiedFont(13.5f, true));
        g.setColour(Colors::neonCyan);
        juce::Rectangle<int> headRect(x + 12, 12, w - 24, 24);
        g.drawFittedText(toUpperUnicode(stepHeader), headRect, juce::Justification::centred, 1, 0.7f);

        // Instruction Text (Capital Letters, matching InfoCard font and style)
        const float leftPad = 16.0f;
        const float textW = (float)w - leftPad * 2.0f;
        const float textY = 96.0f;

        juce::AttributedString as;
        as.setWordWrap(juce::AttributedString::WordWrap::byWord);
        as.setJustification(juce::Justification::left);
        as.setLineSpacing(2.0f);

        for (size_t i = 0; i < items.size(); ++i)
        {
            as.append(items[i].prefix + " ", getUnifiedFont(11.0f, true), Colors::neonCyan);
            juce::String endChar = (i + 1 < items.size()) ? "\n" : "";
            as.append(toUpperUnicode(items[i].text) + endChar, getUnifiedFont(11.0f, true), Colors::mintWhite);
        }

        juce::TextLayout layout;
        layout.createLayout(as, textW);
        layout.draw(g, juce::Rectangle<float>((float)x + leftPad, textY, textW, layout.getHeight()));

        // Footer at bottom
        juce::AttributedString asFoot;
        asFoot.setWordWrap(juce::AttributedString::WordWrap::byWord);
        asFoot.setJustification(juce::Justification::horizontallyJustified);
        asFoot.setLineSpacing(2.0f);
        asFoot.append(toUpperUnicode(footer), getUnifiedFont(10.5f, true), Colors::textMuted);

        juce::TextLayout footLayout;
        footLayout.createLayout(asFoot, textW);
        float footH = footLayout.getHeight();
        float footY = (float)cardH - footH - 12.0f;
        footLayout.draw(g, juce::Rectangle<float>((float)x + leftPad, footY, textW, footH));
    };

    if (currentLanguage == 0) // Russian
    {
        const juce::String head1 = DRUMFIX_STR("ШАГ 1. КАЛИБРОВКА ВХОДА (INPUT BALANCE)");
        const std::vector<TextItem> items1 = {
            { "1.", DRUMFIX_STR("ДОБАВЬТЕ DRUMFIX НА ВСЕ ТРЕКИ И В ОБЩУЮ ШИНУ БАРАБАНОВ.") },
            { "2.", DRUMFIX_STR("В КАЖДОМ МОДУЛЕ ВЫБЕРИТЕ СВОЙ ИНСТРУМЕНТ (KICK, SNARE, TOMS).") },
            { "3.", DRUMFIX_STR("ПОСТАВЬТЕ КУРСОР ВОСПРОИЗВЕДЕНИЯ В ПЕРЕХОДНЫЙ МОМЕНТ ТРЕКА С КУПЛЕТА НА ПРИПЕВ (ЗА СЕКУНДУ ДО ПРИПЕВА).") },
            { "4.", DRUMFIX_STR("НАЖМИТЕ INPUT BALANCE И ВКЛЮЧИТЕ ВОСПРОИЗВЕДЕНИЕ МИНИМУМ НА 5 СЕКУНД.") },
            { "5.", DRUMFIX_STR("ПОСЛЕ КАЛИБРОВКИ НАСТРОЙТЕ НУЖНЫЙ ЗВУК ИНСТРУМЕНТОВ ПО ВАШЕМУ ВКУСУ НА КАЖДОЙ ДОРОЖКЕ В DRUMFIX. КОГДА ВСЕ БУДЕТ ГОТОВО, ВЕРНИТЕСЬ СЮДА В DRUMFIX / DRUM BUS НА ШИНЕ УДАРНЫХ И ПЕРЕХОДИТЕ К ШАГУ 2.") }
        };
        const juce::String foot1 = DRUMFIX_STR("ПЛАГИН АВТОМАТИЧЕСКИ ОТКАЛИБРУЕТ ВХОДЯЩИЙ СИГНАЛ ДЛЯ ВСЕХ МОДУЛЕЙ ОБРАБОТКИ.");

        const juce::String head2 = DRUMFIX_STR("ШАГ 2. ВЫРАВНИВАНИЕ БАЛАНСА (TRACKS BALANCE)");
        const std::vector<TextItem> items2 = {
            { "1.", DRUMFIX_STR("ВКЛЮЧИТЕ ВОСПРОИЗВЕДЕНИЕ В САМОМ ПЛОТНОМ ФРАГМЕНТЕ ТРЕКА.") },
            { "2.", DRUMFIX_STR("НАЖМИТЕ КНОПКУ TRACKS BALANCE И ПОДОЖДИТЕ 5 СЕКУНД.") }
        };
        const juce::String foot2 = DRUMFIX_STR("АВТОМАТИЧЕСКАЯ РАССТАНОВКА ПРОПОРЦИЙ ГРОМКОСТЕЙ В СТИЛЕ РОКА И МЕТАЛА.");

        drawInfoCard(0, cardW, head1, items1, foot1);
        drawInfoCard(cardW + spacing, cardW, head2, items2, foot2);
    }
    else // English
    {
        const juce::String head1 = "STEP 1. INPUT CALIBRATION (INPUT BALANCE)";
        const std::vector<TextItem> items1 = {
            { "1.", "INSERT DRUMFIX ON ALL DRUM TRACKS AND ON DRUM BUS." },
            { "2.", "SELECT THE CORRESPONDING INSTRUMENT IN EACH INSTANCE." },
            { "3.", "SET PLAYHEAD AT THE TRANSITION POINT FROM VERSE TO CHORUS (1 SEC BEFORE CHORUS)." },
            { "4.", "CLICK INPUT BALANCE AND START PLAYBACK FOR AT LEAST 5 SECONDS." },
            { "5.", "AFTER CALIBRATION, DIAL IN YOUR DESIRED DRUM TONE ON EACH TRACK IN DRUMFIX. ONCE READY, RETURN HERE TO DRUMFIX / DRUM BUS AND PROCEED TO STEP 2." }
        };
        const juce::String foot1 = "AUTOMATICALLY CALIBRATES INPUT LEVELS FOR OPTIMAL GAIN STAGING.";

        const juce::String head2 = "STEP 2. MIX TRACKS BALANCE (TRACKS BALANCE)";
        const std::vector<TextItem> items2 = {
            { "1.", "START PLAYBACK AT THE HIGHEST INTENSITY SECTION OF THE SONG." },
            { "2.", "CLICK TRACKS BALANCE AND WAIT 5 SECONDS." }
        };
        const juce::String foot2 = "INSTANT ONE-SHOT BALANCING OF ALL TRACK LEVELS IN ROCK/METAL STYLE.";

        drawInfoCard(0, cardW, head1, items1, foot1);
        drawInfoCard(cardW + spacing, cardW, head2, items2, foot2);
    }
}

void DrumBusBalanceComponent::resized()
{
    const int spacing = 16;
    const int cardW = (getWidth() - spacing) / 2;
    const int btnW = std::min(240, cardW - 32);
    const int btnH = 42;
    const int btnY = 42;

    inputBalBtn.setBounds((cardW - btnW) / 2, btnY, btnW, btnH);
    tracksBalBtn.setBounds(cardW + spacing + (cardW - btnW) / 2, btnY, btnW, btnH);
}

} // namespace DrumFixUI
