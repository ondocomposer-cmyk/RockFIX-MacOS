#include "ReverbModuleView.h"
#include "../Common/Localization.h"

namespace MasterFixUI
{

ReverbModuleView::ReverbModuleView(juce::AudioProcessorValueTreeState& apvts)
    : apvtsRef(apvts)
{
    // 1. On / Off Power Buttons
    onBtn.setLookAndFeel(&toggleLaf);
    offBtn.setLookAndFeel(&toggleLaf);
    onBtn.setClickingTogglesState(false);
    offBtn.setClickingTogglesState(false);

    onBtn.onClick = [this]()
    {
        lastUserEditTimeMs = juce::Time::currentTimeMillis();
        isEnabledCached = true;
        if (auto* raw = apvtsRef.getRawParameterValue("reverb_enable"))
            raw->store(1.0f, std::memory_order_relaxed);

        if (auto* param = apvtsRef.getParameter("reverb_enable"))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost(1.0f);
            param->endChangeGesture();
        }
        updateToggleStates(true);
    };

    offBtn.onClick = [this]()
    {
        lastUserEditTimeMs = juce::Time::currentTimeMillis();
        isEnabledCached = false;
        if (auto* raw = apvtsRef.getRawParameterValue("reverb_enable"))
            raw->store(0.0f, std::memory_order_relaxed);

        if (auto* param = apvtsRef.getParameter("reverb_enable"))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost(0.0f);
            param->endChangeGesture();
        }
        updateToggleStates(false);
    };

    addAndMakeVisible(onBtn);
    addAndMakeVisible(offBtn);

    // 2. Space Size Selector ComboBox with Bidirectional Attachment
    sizeCombo.setLookAndFeel(&comboLaf);
    isLangEnglishCached = AsanovSound::Localization::isEnglish();
    populateSizeCombo();

    sizeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvtsRef, "reverb_size", sizeCombo);

    sizeCombo.onChange = [this]()
    {
        int idx = sizeCombo.getSelectedItemIndex();
        if (idx >= 0 && idx < 3)
        {
            sizeIdxCached = idx;
            if (auto* raw = apvtsRef.getRawParameterValue("reverb_size"))
                raw->store(static_cast<float>(idx), std::memory_order_relaxed);
            repaint();
        }
    };
    addAndMakeVisible(sizeCombo);

    // 3. Fader for Space Amount / Blend
    amountSlider.setSliderStyle(juce::Slider::LinearVertical);
    amountSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    amountSlider.setLookAndFeel(&faderLaf);
    amountSlider.onValueChange = [this]()
    {
        if (auto* raw = apvtsRef.getRawParameterValue("reverb_space_amount"))
            raw->store(static_cast<float>(amountSlider.getValue()), std::memory_order_relaxed);
        repaint();
    };
    addAndMakeVisible(amountSlider);

    amountAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvtsRef, "reverb_space_amount", amountSlider);

    // Initial state from APVTS
    if (auto* enableParam = apvtsRef.getRawParameterValue("reverb_enable"))
        isEnabledCached = (enableParam->load(std::memory_order_relaxed) > 0.5f);

    if (auto* sizeParam = apvtsRef.getRawParameterValue("reverb_size"))
        sizeIdxCached = std::clamp(static_cast<int>(std::round(sizeParam->load(std::memory_order_relaxed))), 0, 2);

    updateToggleStates(isEnabledCached);

    // Synchronous 30 Hz UI synchronization timer (zero callAsync, zero dangling pointers)
    startTimerHz(30);
}

ReverbModuleView::~ReverbModuleView()
{
    stopTimer();

    amountAttachment.reset();
    sizeAttachment.reset();
    amountSlider.setLookAndFeel(nullptr);
    sizeCombo.setLookAndFeel(nullptr);
    onBtn.setLookAndFeel(nullptr);
    offBtn.setLookAndFeel(nullptr);
}

void ReverbModuleView::timerCallback()
{
    const bool currentLang = AsanovSound::Localization::isEnglish();
    if (currentLang != isLangEnglishCached)
    {
        isLangEnglishCached = currentLang;
        populateSizeCombo();
    }

    const int64_t nowMs = juce::Time::currentTimeMillis();
    if (nowMs - lastUserEditTimeMs > 400)
    {
        if (auto* enableParam = apvtsRef.getRawParameterValue("reverb_enable"))
        {
            bool cur = (enableParam->load(std::memory_order_relaxed) > 0.5f);
            if (cur != isEnabledCached)
            {
                updateToggleStates(cur);
            }
        }
    }

    int currentIdx = sizeCombo.getSelectedItemIndex();
    if (currentIdx >= 0 && currentIdx < 3 && currentIdx != sizeIdxCached)
    {
        sizeIdxCached = currentIdx;
        repaint();
    }
}

void ReverbModuleView::populateSizeCombo()
{
    const bool isEn = AsanovSound::Localization::isEnglish();
    int currentSelected = sizeCombo.getSelectedItemIndex();
    if (currentSelected < 0) currentSelected = sizeIdxCached;

    sizeCombo.clear(juce::dontSendNotification);

    if (isEn)
    {
        sizeCombo.addItem("1. SMALL (Tight / Fast)", 1);
        sizeCombo.addItem("2. MEDIUM (Studio Standard)", 2);
        sizeCombo.addItem("3. LARGE (Stadium / Arena)", 3);
    }
    else
    {
        sizeCombo.addItem(MASTERFIX_STR("1. МАЛЫЙ (Быстрый / Плотный)"), 1);
        sizeCombo.addItem(MASTERFIX_STR("2. СРЕДНИЙ (Студийный стандарт)"), 2);
        sizeCombo.addItem(MASTERFIX_STR("3. БОЛЬШОЙ (Стадион / Арена)"), 3);
    }

    sizeCombo.setSelectedItemIndex(std::clamp(currentSelected, 0, 2), juce::dontSendNotification);
    repaint();
}

void ReverbModuleView::updateToggleStates(bool isEnabled)
{
    isEnabledCached = isEnabled;
    onBtn.setToggleState(isEnabled, juce::dontSendNotification);
    offBtn.setToggleState(!isEnabled, juce::dontSendNotification);
    repaint();
}

void ReverbModuleView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const bool isEn = AsanovSound::Localization::isEnglish();

    // 1. Main Background Panel (#212328)
    auto cardArea = bounds.reduced(8.0f);
    juce::ColourGradient cardGrad(juce::Colour(0xff212429), cardArea.getCentreX(), cardArea.getY(),
                                 juce::Colour(0xff181a1e), cardArea.getCentreX(), cardArea.getBottom(), false);
    g.setGradientFill(cardGrad);
    g.fillRoundedRectangle(cardArea, 10.0f);

    // Subtle Outer Border (#30333A)
    g.setColour(juce::Colour(0xff30333a));
    g.drawRoundedRectangle(cardArea.reduced(0.5f), 10.0f, 1.0f);

    // Top Accent Border Line (#00D2FF)
    auto topAccent = juce::Rectangle<float>(cardArea.getX() + 20.0f, cardArea.getY(), cardArea.getWidth() - 40.0f, 2.0f);
    g.setColour(Colors::neonCyan);
    g.fillRoundedRectangle(topAccent, 1.0f);

    auto inner = cardArea.reduced(14.0f);

    // 2. Banner Header
    const int bannerH = 46;
    auto bannerArea = inner.removeFromTop((float)bannerH);

    g.setColour(juce::Colour(0xff181b20));
    g.fillRoundedRectangle(bannerArea, 6.0f);
    g.setColour(juce::Colour(0xff2d3644));
    g.drawRoundedRectangle(bannerArea.reduced(0.5f), 6.0f, 1.0f);

    // Left neon accent bar
    g.setColour(Colors::neonCyan);
    g.fillRoundedRectangle(bannerArea.getX() + 8.0f, bannerArea.getY() + 8.0f, 4.0f, bannerArea.getHeight() - 16.0f, 2.0f);

    // Title: ABBEY ROAD PARALLEL DUAL PLATE REVERB
    g.setFont(getUnifiedFont(13.0f, true));
    g.setColour(Colors::mintWhite);
    juce::String bannerTitle = isEn ? "ABBEY ROAD PARALLEL DUAL-ENGINE PLATE REVERB"
                                    : MASTERFIX_STR("ПАРАЛЛЕЛЬНЫЙ ДВУХПРОЦЕССОРНЫЙ PLATE REVERB (ABBEY ROAD TRICK)");
    g.drawFittedText(bannerTitle, juce::Rectangle<int>(bannerArea.getX() + 20, bannerArea.getY() + 6, bannerArea.getWidth() - 30, 18),
                     juce::Justification::centredLeft, 1);

    // Subtitle: Inter-plugin Drums + Lead Guitar + Vocal Glue
    g.setFont(getUnifiedFont(10.5f, false));
    g.setColour(Colors::textMuted);
    juce::String bannerSub = isEn ? "Receiving live feeds: DrumFIX (Snare 100%, Toms 100%, Cymbals 25%), Lead Guitar & VocalFIX"
                                  : MASTERFIX_STR("Прием потоков: DrumFIX (Малый 100%, Томы 100%, Железо 25%), Соло-гитара и VocalFIX");
    g.drawFittedText(bannerSub, juce::Rectangle<int>(bannerArea.getX() + 20, bannerArea.getY() + 24, bannerArea.getWidth() - 30, 16),
                     juce::Justification::centredLeft, 1);

    // 3. Main Content Split: Left = Controls & Preset Info, Right = Fader Card
    inner.removeFromTop(10.0f);
    const int faderCardW = 200;
    auto leftBlock = inner.withTrimmedRight((float)faderCardW + 14.0f);
    auto rightBlock = inner.removeFromRight((float)faderCardW);

    // -------------------------------------------------------------------------
    // LEFT BLOCK: Power Section & Space Size Selector
    // -------------------------------------------------------------------------
    // Power Section Label
    g.setFont(getUnifiedFont(11.0f, true));
    g.setColour(Colors::textMuted);
    juce::String powerLabel = isEn ? "REVERB ENGINE STATE:" : MASTERFIX_STR("РЕЖИМ РЕВЕРБЕРАТОРА:");
    g.drawFittedText(powerLabel, juce::Rectangle<int>(leftBlock.getX(), leftBlock.getY(), leftBlock.getWidth(), 16),
                     juce::Justification::centredLeft, 1);

    // Space Size Label
    int sizeLabelY = onBtn.getBottom() + 10;
    juce::String sizeLabel = isEn ? "ACOUSTIC SPACE SIZE (PRESET):" : MASTERFIX_STR("РАЗМЕР ПРОСТРАНСТВА (ПРЕСЕТ):");
    g.drawFittedText(sizeLabel, juce::Rectangle<int>(leftBlock.getX(), sizeLabelY, leftBlock.getWidth(), 16),
                     juce::Justification::centredLeft, 1);

    // Info Card below sizeCombo
    int infoCardY = sizeCombo.getBottom() + 10;
    int infoCardH = leftBlock.getBottom() - infoCardY;
    if (infoCardH > 40)
    {
        auto infoRect = juce::Rectangle<float>(leftBlock.getX(), (float)infoCardY, leftBlock.getWidth(), (float)infoCardH);
        g.setColour(juce::Colour(0xff14171b));
        g.fillRoundedRectangle(infoRect, 6.0f);
        g.setColour(juce::Colour(0xff262e38));
        g.drawRoundedRectangle(infoRect.reduced(0.5f), 6.0f, 1.0f);

        // Small amber tag
        g.setColour(Colors::accentAmber);
        g.fillRoundedRectangle(infoRect.getX() + 6.0f, infoRect.getY(), 4.0f, infoRect.getHeight(), 2.0f);

        // Header for preset info
        g.setFont(getUnifiedFont(11.0f, true));
        g.setColour(Colors::accentAmber);
        juce::String infoHeader;
        if (sizeIdxCached == 0)
            infoHeader = isEn ? "PRESET: SMALL (Tight / Fast)" : MASTERFIX_STR("ПРЕСЕТ: МАЛЫЙ (Быстрый / Плотный)");
        else if (sizeIdxCached == 1)
            infoHeader = isEn ? "PRESET: MEDIUM (Studio Standard)" : MASTERFIX_STR("ПРЕСЕТ: СРЕДНИЙ (Студийный стандарт)");
        else
            infoHeader = isEn ? "PRESET: LARGE (Stadium / Arena)" : MASTERFIX_STR("ПРЕСЕТ: БОЛЬШОЙ (Стадион / Арена)");

        g.drawFittedText(infoHeader, juce::Rectangle<int>(infoRect.getX() + 16, infoRect.getY() + 8, infoRect.getWidth() - 24, 16),
                         juce::Justification::centredLeft, 1);

        // Description text
        juce::String descText;
        if (sizeIdxCached == 0)
        {
            descText = isEn ? "Short tail for fast tempos, speed rock and heavy metal. Preserves surgical clarity of fills and riffs."
                            : MASTERFIX_STR("Короткий шлейф для быстрых темпов, скоростного рока и тяжелого металла. Сохраняет хирургическую читаемость сбивок и риффов.");
        }
        else if (sizeIdxCached == 1)
        {
            descText = isEn ? "Classic studio space. Dense snare tail and natural depth of drum kit and rhythm section."
                            : MASTERFIX_STR("Классическое студийное пространство. Плотный хвост снейра и естественная глубина барабанной установки и ритм-секции.");
        }
        else
        {
            descText = isEn ? "Deep stadium ambience for ballads, doom and slow rock. Airy 3D soundstage without cluttering the center."
                            : MASTERFIX_STR("Глубокий стадионный объем для баллад, дума и медленного рока. Воздушная трехмерная сцена без забивания центра.");
        }

        g.setFont(getUnifiedFont(11.5f, false));
        g.setColour(juce::Colour(0xffc8d2dc));
        g.drawFittedText(descText,
                         juce::Rectangle<int>((int)infoRect.getX() + 16, (int)infoRect.getY() + 32, (int)infoRect.getWidth() - 32, 48),
                         juce::Justification::topLeft, 3, 0.85f);

        // 3 Technical Specs Badges
        auto drawRevBadge = [&](float x, float y, float w, float h, const juce::String& bTitle, const juce::String& bVal, juce::Colour col)
        {
            auto br = juce::Rectangle<float>(x, y, w, h);
            g.setColour(juce::Colour(0xff181c22));
            g.fillRoundedRectangle(br, 6.0f);
            g.setColour(juce::Colour(0xff293442));
            g.drawRoundedRectangle(br.reduced(0.5f), 6.0f, 1.0f);

            g.setColour(col);
            g.fillEllipse(br.getX() + 8.0f, br.getY() + (h - 8.0f) * 0.5f, 8.0f, 8.0f);

            g.setFont(getUnifiedFont(10.0f, true));
            g.setColour(Colors::textMuted);
            g.drawFittedText(bTitle, juce::Rectangle<int>((int)br.getX() + 20, (int)br.getY() + 4, (int)br.getWidth() - 24, 15),
                             juce::Justification::centredLeft, 1);

            g.setFont(getUnifiedFont(12.0f, true));
            g.setColour(Colors::mintWhite);
            g.drawFittedText(bVal, juce::Rectangle<int>((int)br.getX() + 20, (int)br.getY() + 18, (int)br.getWidth() - 24, 18),
                             juce::Justification::centredLeft, 1);
        };

        float bY = infoRect.getY() + 88.0f;
        float bW = (infoRect.getWidth() - 32.0f - 16.0f) / 3.0f;
        float bH = 40.0f;

        juce::String preStr = (sizeIdxCached == 0) ? "8 ms" : (sizeIdxCached == 1 ? "12 ms" : "25 ms");
        juce::String decStr = (sizeIdxCached == 0) ? "0.50 s" : (sizeIdxCached == 1 ? "0.90 s" : "1.80 s");
        juce::String dampStr = (sizeIdxCached == 0) ? "38 % (Warm)" : (sizeIdxCached == 1 ? "26 % (Natural)" : "24 % (Airy)");

        drawRevBadge(infoRect.getX() + 16.0f, bY, bW, bH,
                     isEn ? "PRE-DELAY" : MASTERFIX_STR("ПРЕД-ЗАДЕРЖКА"), preStr, Colors::neonCyan);
        drawRevBadge(infoRect.getX() + 16.0f + bW + 8.0f, bY, bW, bH,
                     isEn ? "DECAY TIME" : MASTERFIX_STR("ЗАТУХАНИЕ"), decStr, Colors::accentAmber);
        drawRevBadge(infoRect.getX() + 16.0f + (bW + 8.0f) * 2.0f, bY, bW, bH,
                     isEn ? "HF DAMPING" : MASTERFIX_STR("ПОГЛОЩЕНИЕ ВЧ"), dampStr, Colors::accentGreen);

        // Bottom Abbey Road Trick notice
        g.setFont(getUnifiedFont(10.5f, true));
        g.setColour(Colors::neonCyan.withAlpha(0.85f));
        juce::String abbeyText = isEn
            ? "* ABBEY ROAD TRICK: High-pass at 500 Hz & Low-pass at 10 kHz are always active to keep the master center crisp."
            : MASTERFIX_STR("* ТРЮК ABBEY ROAD: Фильтры HPF (500 Гц) и LPF (10 кГц) активны в реверб-шине для чистоты центра микса.");
        g.drawFittedText(abbeyText, juce::Rectangle<int>((int)infoRect.getX() + 16, (int)infoRect.getBottom() - 26, (int)infoRect.getWidth() - 32, 20),
                         juce::Justification::centredLeft, 1);
    }

    // -------------------------------------------------------------------------
    // RIGHT BLOCK: Fader Card (Space Amount / Blend)
    // -------------------------------------------------------------------------
    g.setColour(juce::Colour(0xff161a20));
    g.fillRoundedRectangle(rightBlock, 8.0f);
    g.setColour(juce::Colour(0xff293340));
    g.drawRoundedRectangle(rightBlock.reduced(0.5f), 8.0f, 1.0f);

    // Top Glowing Accent on Fader Card
    auto faderAccent = juce::Rectangle<float>(rightBlock.getX() + rightBlock.getWidth() * 0.2f, rightBlock.getY(), rightBlock.getWidth() * 0.6f, 2.5f);
    g.setColour(Colors::neonCyan);
    g.fillRoundedRectangle(faderAccent, 1.25f);

    // Title: SPACE AMOUNT
    g.setFont(getUnifiedFont(12.0f, true));
    g.setColour(Colors::mintWhite);
    juce::String faderTitle = isEn ? "SPACE AMOUNT" : MASTERFIX_STR("ПРИМЕШИВАНИЕ");
    g.drawFittedText(faderTitle, juce::Rectangle<int>(rightBlock.getX() + 4, rightBlock.getY() + 8, rightBlock.getWidth() - 8, 16),
                     juce::Justification::centred, 1);

    // Subtitle: WET BLEND
    g.setFont(getUnifiedFont(10.0f, false));
    g.setColour(Colors::textMuted);
    juce::String faderSub = isEn ? "PARALLEL WET" : MASTERFIX_STR("WET ПОДМЕС");
    g.drawFittedText(faderSub, juce::Rectangle<int>(rightBlock.getX() + 4, rightBlock.getY() + 24, rightBlock.getWidth() - 8, 14),
                     juce::Justification::centred, 1);

    // Value Readout Pill at bottom of rightBlock
    auto valPill = juce::Rectangle<float>(rightBlock.getX() + 14, rightBlock.getBottom() - 32, rightBlock.getWidth() - 28, 22);
    g.setColour(juce::Colour(0xff0e1216));
    g.fillRoundedRectangle(valPill, 4.0f);
    g.setColour(juce::Colour(0xff242d38));
    g.drawRoundedRectangle(valPill.reduced(0.5f), 4.0f, 1.0f);

    float currentDb = static_cast<float>(amountSlider.getValue());
    juce::String valStr;
    if (currentDb <= -59.5f)
        valStr = "-inf dB";
    else
        valStr = juce::String(currentDb, 1) + " dB";

    g.setFont(getUnifiedFont(11.5f, true));
    g.setColour(Colors::cyanBright);
    g.drawFittedText(valStr, valPill.toNearestInt(), juce::Justification::centred, 1);
}

void ReverbModuleView::resized()
{
    auto bounds = getLocalBounds().reduced(18);
    const int bannerH = 46;
    auto contentArea = bounds.withTrimmedTop(bannerH);

    const int faderCardW = 200;
    auto leftBlock = contentArea.withTrimmedRight(faderCardW + 14);
    auto rightBlock = contentArea.removeFromRight(faderCardW);

    // 1. Activation Buttons ([ ON ] / [ OFF ])
    int btnY = leftBlock.getY() + 20;
    int btnW = (leftBlock.getWidth() - 10) / 2;
    int btnH = 34;

    onBtn.setBounds(leftBlock.getX(), btnY, btnW, btnH);
    offBtn.setBounds(leftBlock.getX() + btnW + 10, btnY, btnW, btnH);

    // 2. Space Size Selector ComboBox
    int comboY = onBtn.getBottom() + 28;
    int comboH = 32;
    sizeCombo.setBounds(leftBlock.getX(), comboY, leftBlock.getWidth(), comboH);

    // 3. Fader Card (Space Amount / Blend)
    int sliderY = rightBlock.getY() + 42;
    int sliderH = rightBlock.getHeight() - 80;
    amountSlider.setBounds(rightBlock.getX() + (rightBlock.getWidth() - 56) / 2, sliderY, 56, sliderH);
}

} // namespace MasterFixUI
