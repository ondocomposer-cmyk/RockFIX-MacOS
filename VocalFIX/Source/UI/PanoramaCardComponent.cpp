#include "PanoramaCardComponent.h"
#include "../Common/Localization.h"

namespace VocalFixUI
{

PanoramaCardComponent::PanoramaCardComponent()
{
}

void PanoramaCardComponent::attachToParameter(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID)
{
    apvtsRef = &apvts;
    parameterID = paramID;
    syncFromParameter();
}

void PanoramaCardComponent::syncFromParameter()
{
    if (apvtsRef != nullptr)
    {
        if (auto* p = apvtsRef->getRawParameterValue(parameterID))
            isSpreadActive = (p->load() > 0.5f);
    }
    repaint();
}

void PanoramaCardComponent::setSpreadParameter(bool spread)
{
    isSpreadActive = spread;
    if (apvtsRef != nullptr)
    {
        if (auto* p = apvtsRef->getParameter(parameterID))
            p->setValueNotifyingHost(spread ? 1.0f : 0.0f);
    }
    repaint();
}

void PanoramaCardComponent::setVocalMode(int modeIndex)
{
    currentMode = modeIndex;
    if (currentMode == 0)
        accentColor = Colors::accentRed;
    else if (currentMode == 1)
        accentColor = Colors::neonCyan;
    else
        accentColor = Colors::accentPurple;

    syncFromParameter();
    repaint();
}

void PanoramaCardComponent::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    repaint();
}

void PanoramaCardComponent::mouseMove(const juce::MouseEvent& e)
{
    if (currentMode != 2)
        return;

    auto pos = e.position;
    int oldHover = hoveredButton;

    if (btnCenterBounds.contains(pos))
        hoveredButton = 0;
    else if (btnSpreadBounds.contains(pos))
        hoveredButton = 1;
    else
        hoveredButton = -1;

    if (oldHover != hoveredButton)
        repaint();
}

void PanoramaCardComponent::mouseExit(const juce::MouseEvent&)
{
    if (hoveredButton != -1)
    {
        hoveredButton = -1;
        repaint();
    }
}

void PanoramaCardComponent::mouseUp(const juce::MouseEvent& e)
{
    if (currentMode != 2)
        return;

    auto pos = e.position;
    if (btnCenterBounds.contains(pos))
    {
        setSpreadParameter(false);
    }
    else if (btnSpreadBounds.contains(pos))
    {
        setSpreadParameter(true);
    }
}

void PanoramaCardComponent::resized()
{
    const float w = (float)getWidth();
    const float btnW = (w - 32.0f) * 0.5f;
    const float btnH = 34.0f;
    const float btnY = 82.0f;

    btnCenterBounds = juce::Rectangle<float>(12.0f, btnY, btnW, btnH);
    btnSpreadBounds = juce::Rectangle<float>(12.0f + btnW + 8.0f, btnY, btnW, btnH);
}

void PanoramaCardComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    bool isRu = (currentLanguage == 0);

    // 1. Dark Slate Card Gradient (Matching DrumFIX / FaderCard)
    juce::ColourGradient cardGrad(juce::Colour(0xff181d25), bounds.getCentreX(), bounds.getY(),
                                  juce::Colour(0xff12161c), bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(cardGrad);
    g.fillRoundedRectangle(bounds, 10.0f);

    // Subtle Outer Border
    g.setColour(Colors::cardBorder);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.0f);

    // Top Glowing Accent Line
    float topW = bounds.getWidth() * 0.45f;
    float topX = bounds.getX() + (bounds.getWidth() - topW) * 0.5f;
    auto topAccent = juce::Rectangle<float>(topX, bounds.getY(), topW, 3.5f);
    g.setColour(accentColor.withAlpha(0.40f));
    g.fillRoundedRectangle(topAccent.expanded(1.0f, 1.0f), 2.0f);
    g.setColour(accentColor);
    g.fillRoundedRectangle(topAccent, 1.75f);

    // Title
    juce::String titleStr;
    juce::String subStr;

    if (currentMode == 0) // Extreme
    {
        titleStr = isRu ? VOCALFIX_STR("ПАНОРАМА") : "PANORAMA";
        subStr = isRu ? VOCALFIX_STR("МОНО-ЦЕНТР (0%)") : "MONO CENTER (0%)";
    }
    else if (currentMode == 1) // Melodic
    {
        titleStr = isRu ? VOCALFIX_STR("ПАНОРАМА") : "PANORAMA";
        subStr = isRu ? VOCALFIX_STR("МОНО-ЦЕНТР (0%)") : "MONO CENTER (0%)";
    }
    else // Backing
    {
        titleStr = isRu ? VOCALFIX_STR("ПАНОРАМА БЭК-ВОКАЛА") : "BACKING PANORAMA";
        subStr = isSpreadActive 
            ? (isRu ? VOCALFIX_STR("СТЕРЕО-СПРЕД 70% L/R") : "STEREO SPREAD 70% L/R")
            : (isRu ? VOCALFIX_STR("ЦЕНТР (0%)") : "CENTER (0%)");
    }

    juce::Rectangle<int> titleArea(6, 6, getWidth() - 12, 30);
    g.setFont(getUnifiedFont(13.5f, true));
    g.setColour(accentColor);
    g.drawFittedText(titleStr, titleArea, juce::Justification::centred, 2, 0.7f);

    juce::Rectangle<int> subArea(6, 36, getWidth() - 12, 28);
    g.setFont(getUnifiedFont(11.5f, false));
    g.setColour(Colors::textMuted);
    g.drawFittedText(subStr, subArea, juce::Justification::centred, 2, 0.7f);

    // Mode-specific middle rendering
    if (currentMode != 2)
    {
        // -------------------------------------------------------------
        // LEAD VOCAL (LOCKED DEAD-CENTER)
        // -------------------------------------------------------------
        float gaugeY = 90.0f;
        float gaugeW = bounds.getWidth() - 32.0f;
        float gaugeX = 16.0f;
        float gaugeH = 34.0f;
        juce::Rectangle<float> gaugeRect(gaugeX, gaugeY, gaugeW, gaugeH);

        // Track background
        g.setColour(juce::Colour(0xff0d1117));
        g.fillRoundedRectangle(gaugeRect, 6.0f);
        g.setColour(juce::Colour(0xff222b37));
        g.drawRoundedRectangle(gaugeRect, 6.0f, 1.0f);

        // Scale ticks (-100%, -50%, C 0%, +50%, +100%)
        g.setFont(getUnifiedFont(9.5f, false));
        g.setColour(Colors::textMuted.withAlpha(0.6f));
        g.drawText("L 100%", (int)gaugeX + 4, (int)gaugeY + 20, 45, 12, juce::Justification::left);
        g.drawText("C", (int)(gaugeX + gaugeW * 0.5f - 10), (int)gaugeY + 20, 20, 12, juce::Justification::centred);
        g.drawText("100% R", (int)(gaugeX + gaugeW - 50), (int)gaugeY + 20, 46, 12, juce::Justification::right);

        // Center Indicator Needle & Glow
        float centerX = gaugeX + gaugeW * 0.5f;
        g.setColour(accentColor.withAlpha(0.35f));
        g.fillRoundedRectangle(centerX - 10.0f, gaugeY + 4.0f, 20.0f, 16.0f, 4.0f);

        g.setColour(accentColor);
        g.fillRoundedRectangle(centerX - 2.5f, gaugeY + 3.0f, 5.0f, 18.0f, 2.0f);

        // Lock Badge
        float badgeY = gaugeY + gaugeH + 18.0f;
        float badgeW = bounds.getWidth() - 36.0f;
        float badgeX = 18.0f;
        float badgeH = 26.0f;
        juce::Rectangle<float> badgeRect(badgeX, badgeY, badgeW, badgeH);

        g.setColour(juce::Colour(0xff161e27));
        g.fillRoundedRectangle(badgeRect, 5.0f);
        g.setColour(accentColor.withAlpha(0.6f));
        g.drawRoundedRectangle(badgeRect, 5.0f, 1.0f);

        g.setFont(getUnifiedFont(11.0f, true));
        g.setColour(Colors::mintWhite);
        juce::String lockTxt = isRu ? VOCALFIX_STR("ЗАФИКСИРОВАННЫЙ ЦЕНТР") : "LOCKED MONO CENTER";
        g.drawFittedText(lockTxt, badgeRect.toNearestInt(), juce::Justification::centred, 1, 0.7f);

        // Explanatory Studio Description
        float descY = badgeY + badgeH + 16.0f;
        juce::Rectangle<int> descRect(14, (int)descY, (int)bounds.getWidth() - 28, (int)(bounds.getBottom() - descY - 14.0f));

        g.setFont(getUnifiedFont(11.0f, false));
        g.setColour(Colors::textMuted);
        juce::String descText;
        if (currentMode == 0) // Extreme
        {
            descText = isRu 
                ? VOCALFIX_STR("Экстрим-лид всегда удерживается строго по центру (0%), образуя единый стержень трека вместе с бочкой, снейром и бас-гитарой.")
                : "Aggressive lead vocal is strictly locked dead-center (0%) to anchor the mix alongside kick, snare, and bass guitar.";
        }
        else // Melodic
        {
            descText = isRu
                ? VOCALFIX_STR("Чистый лид-вокал зафиксирован по центру (0%) для максимального фокуса и читаемости мелодии в плотном рок-миксе.")
                : "Clean lead vocal remains centered (0%) to ensure pristine focus and clarity above heavy rock rhythm guitars.";
        }
        g.drawFittedText(descText, descRect, juce::Justification::centredTop, 7, 0.75f);
    }
    else
    {
        // -------------------------------------------------------------
        // BACKING VOCALS (INTERACTIVE CENTER vs 70% L/R SPREAD)
        // -------------------------------------------------------------
        // Draw 2 Toggle Buttons
        auto drawBtn = [&](const juce::Rectangle<float>& r, const juce::String& text, bool isActive, bool isHov)
        {
            juce::Colour fillCol = isActive ? juce::Colour(0xff221d33) : (isHov ? juce::Colour(0xff1b222d) : juce::Colour(0xff11161d));
            g.setColour(fillCol);
            g.fillRoundedRectangle(r, 6.0f);

            juce::Colour borderCol = isActive ? Colors::accentPurple : (isHov ? Colors::accentPurple.withAlpha(0.6f) : juce::Colour(0xff273341));
            g.setColour(borderCol);
            g.drawRoundedRectangle(r, 6.0f, isActive ? 1.8f : 1.0f);

            g.setFont(getUnifiedFont(11.5f, true));
            g.setColour(isActive ? Colors::mintWhite : (isHov ? Colors::mintWhite.withAlpha(0.85f) : Colors::textMuted));
            g.drawFittedText(text, r.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        };

        drawBtn(btnCenterBounds, isRu ? VOCALFIX_STR("ЦЕНТР (0%)") : "CENTER (0%)", !isSpreadActive, hoveredButton == 0);
        drawBtn(btnSpreadBounds, isRu ? VOCALFIX_STR("СПРЕД (70%)") : "SPREAD (70%)", isSpreadActive, hoveredButton == 1);

        // Visual Stereo Gauge
        float gaugeY = btnCenterBounds.getBottom() + 14.0f;
        float gaugeW = bounds.getWidth() - 32.0f;
        float gaugeX = 16.0f;
        float gaugeH = 36.0f;
        juce::Rectangle<float> gaugeRect(gaugeX, gaugeY, gaugeW, gaugeH);

        g.setColour(juce::Colour(0xff0d1117));
        g.fillRoundedRectangle(gaugeRect, 6.0f);
        g.setColour(juce::Colour(0xff222b37));
        g.drawRoundedRectangle(gaugeRect, 6.0f, 1.0f);

        float centerX = gaugeX + gaugeW * 0.5f;

        if (isSpreadActive)
        {
            // 70% L/R lobes
            float leftLobeX = gaugeX + gaugeW * 0.15f;  // ~70% Left
            float rightLobeX = gaugeX + gaugeW * 0.85f; // ~70% Right

            g.setColour(Colors::accentPurple.withAlpha(0.35f));
            g.fillRoundedRectangle(leftLobeX - 16.0f, gaugeY + 4.0f, 32.0f, 20.0f, 4.0f);
            g.fillRoundedRectangle(rightLobeX - 16.0f, gaugeY + 4.0f, 32.0f, 20.0f, 4.0f);

            g.setColour(Colors::accentPurple);
            g.fillRoundedRectangle(leftLobeX - 3.0f, gaugeY + 3.0f, 6.0f, 22.0f, 2.0f);
            g.fillRoundedRectangle(rightLobeX - 3.0f, gaugeY + 3.0f, 6.0f, 22.0f, 2.0f);

            // Center Notch representation
            g.setColour(Colors::textMuted.withAlpha(0.4f));
            const float dashes[] = { 3.0f, 3.0f };
            g.drawDashedLine(juce::Line<float>(centerX, gaugeY + 5.0f, centerX, gaugeY + 23.0f), dashes, 2, 1.0f);
        }
        else
        {
            // Mono Center Cluster
            g.setColour(Colors::accentPurple.withAlpha(0.35f));
            g.fillRoundedRectangle(centerX - 14.0f, gaugeY + 4.0f, 28.0f, 20.0f, 4.0f);

            g.setColour(Colors::accentPurple);
            g.fillRoundedRectangle(centerX - 2.5f, gaugeY + 3.0f, 5.0f, 22.0f, 2.0f);
        }

        // Scale markers
        g.setFont(getUnifiedFont(9.5f, false));
        g.setColour(Colors::textMuted.withAlpha(0.6f));
        g.drawText("L 100%", (int)gaugeX + 4, (int)gaugeY + 22, 45, 12, juce::Justification::left);
        g.drawText("C", (int)(centerX - 10), (int)gaugeY + 22, 20, 12, juce::Justification::centred);
        g.drawText("100% R", (int)(gaugeX + gaugeW - 50), (int)gaugeY + 22, 46, 12, juce::Justification::right);

        // Explanatory Studio Description
        float descY = gaugeY + gaugeH + 14.0f;
        juce::Rectangle<int> descRect(14, (int)descY, (int)bounds.getWidth() - 28, (int)(bounds.getBottom() - descY - 10.0f));

        g.setFont(getUnifiedFont(11.0f, false));
        g.setColour(Colors::textMuted);
        juce::String descText;
        if (isSpreadActive)
        {
            descText = isRu
                ? VOCALFIX_STR("Стерео-спред 70% L/R: пачка бэков разводится шире центра, но уже гитар (100%). Центр притоплен на -1.5 dB, уступая место солирующему лид-вокалу.")
                : "Stereo spread 70% L/R: backing pack sits inside rhythm guitars (100%) and outside center. Center is dipped -1.5 dB to provide room for lead vocal.";
        }
        else
        {
            descText = isRu
                ? VOCALFIX_STR("Моно-центр: бэк-вокал собран в центр (0%). Подходит для шепота или плотного дабла позади основного голоса.")
                : "Mono center: backing vocals summed to dead-center (0%). Ideal for direct whispered layers or tight doubling directly behind lead.";
        }
        g.drawFittedText(descText, descRect, juce::Justification::centredTop, 7, 0.75f);
    }
}

} // namespace VocalFixUI
