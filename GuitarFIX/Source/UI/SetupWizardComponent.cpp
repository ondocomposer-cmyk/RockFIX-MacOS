#include "SetupWizardComponent.h"
#include "../Common/GuitarIconImages.h"
#include "../Common/Localization.h"
#include <cmath>

namespace GuitarFixUI
{

// ==============================================================================
// MiniStageMapComponent Implementation
// ==============================================================================
MiniStageMapComponent::MiniStageMapComponent()
{
}

void MiniStageMapComponent::setConfiguration(int slotIndex, int trackModeIndex, bool isLead)
{
    slot = slotIndex;
    trackMode = trackModeIndex;
    lead = isLead;
    repaint();
}

void MiniStageMapComponent::setLanguage(int langIndex)
{
    currentLang = langIndex;
    repaint();
}

void MiniStageMapComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const bool isEn = (currentLang == 1);

    // Frame background
    g.setColour(juce::Colour(0xff12161c));
    g.fillRoundedRectangle(bounds, 8.0f);
    g.setColour(juce::Colour(0xff222a36));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 8.0f, 1.0f);

    const float cx = bounds.getCentreX();
    const float cy = bounds.getBottom() - 18.0f;
    const float radius = std::min(cx - bounds.getX() - 20.0f, cy - bounds.getY() - 24.0f);

    if (radius <= 10.0f)
        return;

    // Header label
    g.setFont(getUnifiedFont(10.5f, true));
    g.setColour(Colors::textMuted);
    g.drawText(isEn ? "MINI STAGE MAP (PAN RADAR)" : GUITARFIX_STR("РАДАР СТЕРЕОБАЗЫ СЦЕНЫ"),
               bounds.getX() + 8.0f, bounds.getY() + 4.0f, bounds.getWidth() - 16.0f, 16.0f,
               juce::Justification::centred);

    // Grid arcs
    g.setColour(juce::Colour(0xff1e2632));
    const float rSteps[3] = { radius * 0.45f, radius * 0.75f, radius };
    for (float r : rSteps)
    {
        juce::Path arc;
        arc.addCentredArc(cx, cy, r, r, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        g.strokePath(arc, juce::PathStrokeType(1.0f));
    }

    // Radial guide lines (-90, -60, -45, -30, 0, 30, 45, 60, 90 deg)
    const float anglesDeg[] = { -90.0f, -60.0f, -45.0f, -30.0f, 0.0f, 30.0f, 45.0f, 60.0f, 90.0f };
    for (float deg : anglesDeg)
    {
        float rad = juce::degreesToRadians(deg);
        float x2 = cx + radius * std::sin(rad);
        float y2 = cy - radius * std::cos(rad);
        g.setColour(deg == 0.0f ? juce::Colour(0xff2e3a4b) : juce::Colour(0xff1a212c));
        g.drawLine(cx, cy, x2, y2, deg == 0.0f ? 1.2f : 0.8f);
    }

    // Active Sector Highlight
    if (!lead)
    {
        if (trackMode == 0) // Left
        {
            float startAngleDeg = -90.0f;
            float endAngleDeg = -45.0f;
            if (slot == 1) { startAngleDeg = -85.0f; endAngleDeg = -50.0f; } // 75% L
            else if (slot == 3) { startAngleDeg = -70.0f; endAngleDeg = -35.0f; } // 55% L

            juce::Path wedge;
            wedge.startNewSubPath(cx, cy);
            wedge.addCentredArc(cx, cy, radius, radius, 0.0f,
                                juce::degreesToRadians(startAngleDeg),
                                juce::degreesToRadians(endAngleDeg), false);
            wedge.closeSubPath();

            juce::ColourGradient grad(Colors::neonCyan.withAlpha(0.40f), cx, cy,
                                      Colors::neonCyan.withAlpha(0.05f),
                                      cx + radius * std::sin(juce::degreesToRadians(startAngleDeg)),
                                      cy - radius * std::cos(juce::degreesToRadians(startAngleDeg)), true);
            g.setGradientFill(grad);
            g.fillPath(wedge);

            g.setColour(Colors::neonCyan);
            juce::Path arcEdge;
            arcEdge.addCentredArc(cx, cy, radius, radius, 0.0f,
                                  juce::degreesToRadians(startAngleDeg),
                                  juce::degreesToRadians(endAngleDeg), true);
            g.strokePath(arcEdge, juce::PathStrokeType(2.0f));
        }
        else if (trackMode == 1) // Right
        {
            float startAngleDeg = 45.0f;
            float endAngleDeg = 90.0f;
            if (slot == 1) { startAngleDeg = 50.0f; endAngleDeg = 85.0f; } // 75% R
            else if (slot == 3) { startAngleDeg = 35.0f; endAngleDeg = 70.0f; } // 55% R

            juce::Path wedge;
            wedge.startNewSubPath(cx, cy);
            wedge.addCentredArc(cx, cy, radius, radius, 0.0f,
                                juce::degreesToRadians(startAngleDeg),
                                juce::degreesToRadians(endAngleDeg), false);
            wedge.closeSubPath();

            juce::ColourGradient grad(Colors::neonCyan.withAlpha(0.40f), cx, cy,
                                      Colors::neonCyan.withAlpha(0.05f),
                                      cx + radius * std::sin(juce::degreesToRadians(endAngleDeg)),
                                      cy - radius * std::cos(juce::degreesToRadians(endAngleDeg)), true);
            g.setGradientFill(grad);
            g.fillPath(wedge);

            g.setColour(Colors::neonCyan);
            juce::Path arcEdge;
            arcEdge.addCentredArc(cx, cy, radius, radius, 0.0f,
                                  juce::degreesToRadians(startAngleDeg),
                                  juce::degreesToRadians(endAngleDeg), true);
            g.strokePath(arcEdge, juce::PathStrokeType(2.0f));
        }
        else // Doubler (Stereo Wings)
        {
            // Left wing
            juce::Path leftWedge;
            leftWedge.startNewSubPath(cx, cy);
            leftWedge.addCentredArc(cx, cy, radius, radius, 0.0f,
                                    juce::degreesToRadians(-90.0f),
                                    juce::degreesToRadians(-45.0f), false);
            leftWedge.closeSubPath();
            g.setColour(Colors::accentAmber.withAlpha(0.35f));
            g.fillPath(leftWedge);

            // Right wing
            juce::Path rightWedge;
            rightWedge.startNewSubPath(cx, cy);
            rightWedge.addCentredArc(cx, cy, radius, radius, 0.0f,
                                     juce::degreesToRadians(45.0f),
                                     juce::degreesToRadians(90.0f), false);
            rightWedge.closeSubPath();
            g.fillPath(rightWedge);

            g.setColour(Colors::accentAmber);
            juce::Path dualArcs;
            dualArcs.addCentredArc(cx, cy, radius, radius, 0.0f, juce::degreesToRadians(-90.0f), juce::degreesToRadians(-45.0f), true);
            dualArcs.addCentredArc(cx, cy, radius, radius, 0.0f, juce::degreesToRadians(45.0f), juce::degreesToRadians(90.0f), true);
            g.strokePath(dualArcs, juce::PathStrokeType(2.0f));
        }
    }
    else // Lead Mode
    {
        if (trackMode == 0) // Solo Center
        {
            juce::Path cone;
            cone.startNewSubPath(cx, cy);
            cone.addCentredArc(cx, cy, radius, radius, 0.0f,
                               juce::degreesToRadians(-16.0f),
                               juce::degreesToRadians(16.0f), false);
            cone.closeSubPath();

            g.setColour(Colors::neonCyan.withAlpha(0.40f));
            g.fillPath(cone);

            g.setColour(Colors::neonCyan);
            juce::Path arcEdge;
            arcEdge.addCentredArc(cx, cy, radius, radius, 0.0f,
                                  juce::degreesToRadians(-16.0f),
                                  juce::degreesToRadians(16.0f), true);
            g.strokePath(arcEdge, juce::PathStrokeType(2.2f));
        }
        else // Vocal Duet (Two 45 deg arcs around center)
        {
            g.setColour(Colors::accentAmber.withAlpha(0.40f));

            // Dual 45 deg pockets
            juce::Path leftPocket;
            leftPocket.startNewSubPath(cx, cy);
            leftPocket.addCentredArc(cx, cy, radius * 0.9f, radius * 0.9f, 0.0f,
                                     juce::degreesToRadians(-55.0f),
                                     juce::degreesToRadians(-25.0f), false);
            leftPocket.closeSubPath();
            g.fillPath(leftPocket);

            juce::Path rightPocket;
            rightPocket.startNewSubPath(cx, cy);
            rightPocket.addCentredArc(cx, cy, radius * 0.9f, radius * 0.9f, 0.0f,
                                      juce::degreesToRadians(25.0f),
                                      juce::degreesToRadians(55.0f), false);
            rightPocket.closeSubPath();
            g.fillPath(rightPocket);

            g.setColour(Colors::accentAmber);
            juce::Path pocketsOutline;
            pocketsOutline.addCentredArc(cx, cy, radius * 0.9f, radius * 0.9f, 0.0f, juce::degreesToRadians(-55.0f), juce::degreesToRadians(-25.0f), true);
            pocketsOutline.addCentredArc(cx, cy, radius * 0.9f, radius * 0.9f, 0.0f, juce::degreesToRadians(25.0f), juce::degreesToRadians(55.0f), true);
            g.strokePath(pocketsOutline, juce::PathStrokeType(2.0f));
        }
    }

    // Center Vocal Microphone Glyph
    g.setColour(juce::Colour(0xff090c10));
    g.fillEllipse(cx - 8.0f, cy - 8.0f, 16.0f, 16.0f);
    g.setColour(Colors::neonCyan);
    g.drawEllipse(cx - 8.0f, cy - 8.0f, 16.0f, 16.0f, 1.5f);
    g.fillEllipse(cx - 3.0f, cy - 3.0f, 6.0f, 6.0f);

    // Edge Labels: L, C, R
    g.setFont(getUnifiedFont(10.0f, true));
    g.setColour(Colors::textMuted);
    g.drawText("L", cx - radius - 16.0f, cy - 14.0f, 14.0f, 14.0f, juce::Justification::centred);
    g.drawText("R", cx + radius + 2.0f, cy - 14.0f, 14.0f, 14.0f, juce::Justification::centred);
    g.drawText(isEn ? "VOCAL" : GUITARFIX_STR("ВОКАЛ"), cx - 24.0f, cy + 2.0f, 48.0f, 12.0f, juce::Justification::centred);
}

// ==============================================================================
// Step 1: RoleCard Implementation
// ==============================================================================
void SetupWizardComponent::RoleCard::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    juce::Colour cardFill = isHovered ? juce::Colour(0xff1f2732) : juce::Colour(0xff161b22);
    g.setColour(cardFill);
    g.fillRoundedRectangle(bounds, 10.0f);

    g.setColour(isHovered ? glowColor : juce::Colour(0xff273341));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, isHovered ? 1.8f : 1.0f);

    const float wellPad = 10.0f;
    const float wellW = bounds.getWidth() - wellPad * 2.0f;
    const float wellH = wellW * 0.88f;
    const float wellX = wellPad;
    const float wellY = 10.0f;
    juce::Rectangle<float> wellBounds(wellX, wellY, wellW, wellH);

    g.setColour(juce::Colour(0xff0e1218));
    g.fillRoundedRectangle(wellBounds, 8.0f);

    juce::ColourGradient wellGlow(glowColor.withAlpha(isHovered ? 0.35f : 0.18f),
                                 wellBounds.getCentreX(), wellBounds.getCentreY(),
                                 glowColor.withAlpha(0.0f), wellBounds.getX(), wellBounds.getY(), true);
    g.setGradientFill(wellGlow);
    g.fillRoundedRectangle(wellBounds, 8.0f);

    g.setColour(juce::Colour(0xff222c38));
    g.drawRoundedRectangle(wellBounds, 8.0f, 1.0f);

    if (iconImage.isValid())
    {
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(iconImage, wellBounds.reduced(6.0f), juce::RectanglePlacement::centred);
    }

    const float btnPad = 10.0f;
    const float btnH = 32.0f;
    const float btnY = bounds.getBottom() - btnH - 10.0f;
    juce::Rectangle<float> btnBounds(btnPad, btnY, bounds.getWidth() - btnPad * 2.0f, btnH);

    g.setColour(isHovered ? juce::Colour(0xff1d2531) : juce::Colour(0xff12161d));
    g.fillRoundedRectangle(btnBounds, 6.0f);
    g.setColour(isHovered ? glowColor.withAlpha(0.7f) : juce::Colour(0xff2a3645));
    g.drawRoundedRectangle(btnBounds, 6.0f, 1.0f);

    g.setFont(getUnifiedFont(13.0f, true));
    g.setColour(isHovered ? Colors::mintWhite : Colors::mintWhite.withAlpha(0.9f));
    g.drawFittedText(AsanovSound::Localization::isEnglish() ? nameEn : nameRu,
                     btnBounds.toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

// ==============================================================================
// Step 2: InputCard Implementation (3-Mode)
// ==============================================================================
void SetupWizardComponent::InputCard::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const bool isEn = (currentLang == 1);

    juce::Colour accent = juce::Colour(0xff00d2ff); // Mode 0: Cyan #00D2FF
    if (sourceMode == 1) accent = juce::Colour(0xff34d399); // Mode 1: Green #34D399
    else if (sourceMode == 2) accent = juce::Colour(0xffff9800); // Mode 2: Amber/Orange #FF9800

    juce::Colour cardBg = isSelected ? juce::Colour(0xff1a222c)
                                     : (isHovered ? juce::Colour(0xff171d25) : juce::Colour(0xff13171e));
    g.setColour(cardBg);
    g.fillRoundedRectangle(bounds, 12.0f);

    g.setColour(isSelected ? accent : (isHovered ? accent.withAlpha(0.7f) : juce::Colour(0xff263342)));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 12.0f, isSelected ? 2.0f : 1.0f);

    // Top Header Badge
    juce::Rectangle<float> badgeRect(bounds.getX() + 16.0f, bounds.getY() + 16.0f, bounds.getWidth() - 32.0f, 44.0f);
    juce::Colour badgeBg = (sourceMode == 0) ? juce::Colour(0xff0f2b38)
                         : (sourceMode == 1 ? juce::Colour(0xff122b1f) : juce::Colour(0xff332210));
    g.setColour(badgeBg);
    g.fillRoundedRectangle(badgeRect, 6.0f);
    g.setColour(accent.withAlpha(0.6f));
    g.drawRoundedRectangle(badgeRect, 6.0f, 1.0f);

    g.setFont(getUnifiedFont(14.5f, true));
    g.setColour(accent);
    juce::String title;
    if (sourceMode == 0)
        title = isEn ? "CLEAN GUITAR (DRY DI)" : GUITARFIX_STR("ЧИСТАЯ ГИТАРА В ЛИНИЮ");
    else if (sourceMode == 1)
        title = isEn ? "GUITAR + YOUR PEDAL" : GUITARFIX_STR("ГИТАРА + СВОЯ ПРИМОЧКА");
    else
        title = isEn ? "REAL AMP / MODELER" : GUITARFIX_STR("КОМБИК / ПРОЦЕССОР");

    g.drawText(title, badgeRect.toNearestInt(), juce::Justification::centred);

    // Subtitle (White Bold, 12 pt)
    juce::Rectangle<int> subRect((int)bounds.getX() + 16, (int)badgeRect.getBottom() + 10, (int)bounds.getWidth() - 32, 34);
    g.setFont(getUnifiedFont(12.0f, true));
    g.setColour(Colors::mintWhite);
    juce::String subtitle;
    if (sourceMode == 0)
        subtitle = isEn ? "Dry signal with no pedals or amp"
                        : GUITARFIX_STR("Сухой сигнал без примочек и усилителя");
    else if (sourceMode == 1)
        subtitle = isEn ? "Recorded direct through your stompbox"
                        : GUITARFIX_STR("Записано в линию через вашу педаль");
    else
        subtitle = isEn ? "Ready-made processed tone"
                        : GUITARFIX_STR("Готовый сформированный звук");

    g.drawFittedText(subtitle, subRect, juce::Justification::centred, 2, 0.9f);

    // Divider
    float divY = (float)subRect.getBottom() + 8.0f;
    g.setColour(juce::Colour(0xff232d3a));
    g.drawLine(bounds.getX() + 16.0f, divY, bounds.getRight() - 16.0f, divY, 1.0f);

    // Main Explanation Paragraph (Light-gray Regular, 11 pt, 16px margins, clean readability)
    juce::Rectangle<float> pillRect(bounds.getX() + 16.0f, bounds.getBottom() - 44.0f, bounds.getWidth() - 32.0f, 32.0f);
    juce::Rectangle<float> descRect(bounds.getX() + 16.0f, divY + 12.0f, bounds.getWidth() - 32.0f, pillRect.getY() - divY - 20.0f);

    juce::String desc;
    if (sourceMode == 0)
    {
        desc = isEn
            ? "Engages studio stompboxes matched to your global genre preset, along with amp, cabinet, and mic emulation."
            : GUITARFIX_STR("Режим включает студийные примочки под выбранный жанр глобального пресета, а также эмуляцию усилителей, кабинетов и микрофонов.");
    }
    else if (sourceMode == 1)
    {
        desc = isEn
            ? "Preserves the character of your original pedal while adding amp, cabinet, and studio mic emulation."
            : GUITARFIX_STR("Сохраняет характер вашей оригинальной примочки, добавляя эмуляцию усилителя, кабинета и студийных микрофонов.");
    }
    else
    {
        desc = isEn
            ? "Pedal, amp, cabinet, and mic emulation will not be applied. The plugin will simply fit your tone into the mix."
            : GUITARFIX_STR("Эмуляция педалей, усилителей, кабинетов и микрофонов применяться не будет. Плагин только усадит ваш тембр в микс.");
    }

    juce::AttributedString attrDesc;
    attrDesc.append(desc, getUnifiedFont(11.0f, false), juce::Colour(0xffc5d0dc));
    attrDesc.setJustification(juce::Justification::centred);
    attrDesc.setWordWrap(juce::AttributedString::WordWrap::byWord);
    attrDesc.setLineSpacing(3.0f);
    attrDesc.draw(g, descRect);

    // Selection Indicator Pill at bottom (SELECTED / SELECT or ВЫБРАНО / ВЫБРАТЬ)
    g.setColour(isSelected ? accent : juce::Colour(0xff181f28));
    g.fillRoundedRectangle(pillRect, 6.0f);
    g.setColour(isSelected ? accent : (isHovered ? accent.withAlpha(0.5f) : juce::Colour(0xff2a3645)));
    g.drawRoundedRectangle(pillRect, 6.0f, 1.0f);

    g.setFont(getUnifiedFont(13.0f, true));
    g.setColour(isSelected ? juce::Colour(0xff090c10) : Colors::textMuted);
    juce::String selectStr = isSelected
        ? (isEn ? "SELECTED" : GUITARFIX_STR("ВЫБРАНО"))
        : (isEn ? "SELECT" : GUITARFIX_STR("ВЫБРАТЬ"));
    g.drawText(selectStr, pillRect.toNearestInt(), juce::Justification::centred);
}

// ==============================================================================
// Step 3: PlacementCard Implementation
// ==============================================================================
void SetupWizardComponent::PlacementCard::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const bool isEn = (currentLang == 1);
    const juce::Colour accent = isSelected ? Colors::neonCyan : Colors::accentAmber;

    juce::Colour cardBg = isSelected ? juce::Colour(0xff1b232e)
                                     : (isHovered ? juce::Colour(0xff171d25) : juce::Colour(0xff12161d));
    g.setColour(cardBg);
    g.fillRoundedRectangle(bounds, 10.0f);

    g.setColour(isSelected ? Colors::neonCyan : (isHovered ? juce::Colour(0xff3b4a5d) : juce::Colour(0xff242e3b)));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, isSelected ? 2.0f : 1.0f);

    // Title
    juce::Rectangle<int> titleRect((int)bounds.getX() + 10, (int)bounds.getY() + 12, (int)bounds.getWidth() - 20, 24);
    g.setFont(getUnifiedFont(14.5f, true));
    g.setColour(isSelected ? Colors::neonCyan : Colors::mintWhite);
    g.drawText(isEn ? titleEn : titleRu, titleRect, juce::Justification::centred);

    // Subtitle badge
    juce::Rectangle<int> subRect((int)bounds.getX() + 16, (int)bounds.getY() + 38, (int)bounds.getWidth() - 32, 20);
    g.setColour(isSelected ? juce::Colour(0xff0d2b38) : juce::Colour(0xff1c2430));
    g.fillRoundedRectangle(subRect.toFloat(), 4.0f);
    g.setFont(getUnifiedFont(11.0f, true));
    g.setColour(isSelected ? Colors::neonCyan : Colors::textMuted);
    g.drawText(isEn ? subEn : subRu, subRect, juce::Justification::centred);

    // Description
    juce::Rectangle<int> descRect((int)bounds.getX() + 10, (int)bounds.getY() + 64, (int)bounds.getWidth() - 20, 48);
    g.setFont(getUnifiedFont(11.5f, false));
    g.setColour(Colors::textMuted);
    g.drawFittedText(isEn ? descEn : descRu, descRect, juce::Justification::centred, 2, 0.85f);
}

// ==============================================================================
// Step 4: PresetCard Implementation
// ==============================================================================
void SetupWizardComponent::PresetCard::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    juce::Colour cardBg = isSelected ? juce::Colour(0xff1c2532)
                                     : (isHovered ? juce::Colour(0xff181e26) : juce::Colour(0xff13171e));
    g.setColour(cardBg);
    g.fillRoundedRectangle(bounds, 8.0f);

    g.setColour(isSelected ? Colors::neonCyan : (isHovered ? Colors::neonCyan.withAlpha(0.6f) : juce::Colour(0xff273342)));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 8.0f, isSelected ? 1.8f : 1.0f);

    // Name
    juce::Rectangle<int> nameRect((int)bounds.getX() + 10, (int)bounds.getY() + 10, (int)bounds.getWidth() - 20, 24);
    g.setFont(getUnifiedFont(13.5f, true));
    g.setColour(isSelected ? Colors::neonCyan : Colors::mintWhite);
    g.drawText(name, nameRect, juce::Justification::centredLeft);

    // Rig description
    juce::Rectangle<int> descRect((int)bounds.getX() + 10, (int)bounds.getY() + 34, (int)bounds.getWidth() - 20, 36);
    g.setFont(getUnifiedFont(11.5f, false));
    g.setColour(Colors::textMuted);
    g.drawFittedText(desc, descRect, juce::Justification::topLeft, 2, 0.85f);
}

// ==============================================================================
// SetupWizardComponent Main Class
// ==============================================================================
SetupWizardComponent::SetupWizardComponent()
{
    // Back & Skip Buttons
    backBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff161c24));
    backBtn.setColour(juce::TextButton::textColourOffId, Colors::textMuted);
    backBtn.onClick = [this] { goToPreviousStep(); };
    addAndMakeVisible(backBtn);

    skipBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff161c24));
    skipBtn.setColour(juce::TextButton::textColourOffId, Colors::textMuted);
    skipBtn.onClick = [this] {
        if (onWizardSkipped)
            onWizardSkipped();
    };
    addAndMakeVisible(skipBtn);

    // Add Mini Stage Map Radar
    addChildComponent(stageMap);

    // Build Role Cards (Step 1)
    struct TileDef
    {
        int slot;
        juce::String nameRu;
        juce::String nameEn;
        juce::Colour glow;
    };
    const TileDef defs[6] = {
        { 0, GUITARFIX_STR("БАС-ГИТАРА"),           "BASS GUITAR",           Colors::neonCyan },
        { 1, GUITARFIX_STR("АКУСТИКА"),             "ACOUSTIC GUITAR",       Colors::accentOrange },
        { 2, GUITARFIX_STR("ДИСТОРШН РИТМ"),        "DISTORTION RHYTHM",     Colors::accentGreen },
        { 3, GUITARFIX_STR("ЧИСТЫЙ / КРАНЧ РИТМ"),  "CLEAN / CRUNCH RHYTHM", Colors::accentCyan },
        { 4, GUITARFIX_STR("ЧИСТЫЙ / КРАНЧ ЛИД"),   "CLEAN / CRUNCH LEAD",   Colors::accentAmber },
        { 5, GUITARFIX_STR("ДИСТОРШН ЛИД"),         "DISTORTION LEAD",       Colors::accentAmber }
    };

    juce::File iconDir("F:\\RockFIX\\GuitarFIX\\Source\\Resources\\Icons");
    if (!iconDir.exists())
        iconDir = juce::File("D:\\impact\\GuitarFIX\\Source\\Resources\\Icons");

    const juce::String iconFiles[6] = {
        "bass.png", "acoustic.png", "rhythm.png", "clean.png", "clean_lead.png", "lead.png"
    };

    for (int i = 0; i < 6; ++i)
    {
        roleCards[(size_t)i] = std::make_unique<RoleCard>();
        roleCards[(size_t)i]->slotIndex = defs[i].slot;
        roleCards[(size_t)i]->nameRu = defs[i].nameRu;
        roleCards[(size_t)i]->nameEn = defs[i].nameEn;
        roleCards[(size_t)i]->glowColor = defs[i].glow;

        juce::File iconFile = iconDir.getChildFile(iconFiles[i]);
        if (iconFile.existsAsFile())
            roleCards[(size_t)i]->iconImage = juce::ImageFileFormat::loadFrom(iconFile);
        else
            roleCards[(size_t)i]->iconImage = GuitarIconImages::getIconForSlot(defs[i].slot);

        roleCards[(size_t)i]->onClick = [this](int slot)
        {
            selectedSlot = slot;
            if (slot == 0) // BASS GUITAR: finish immediately and open sidechain tab
            {
                if (onWizardFinished)
                    onWizardFinished(0, 0, 0, 0, true);
                return;
            }
            goToNextStep();
        };

        addChildComponent(*roleCards[(size_t)i]);
    }

    // Build Step 2 Cards (3-Mode: Raw DI + Pedals, Pedal In Line, Mic'd Amp)
    for (int i = 0; i < 3; ++i)
    {
        inputCards[(size_t)i] = std::make_unique<InputCard>();
        inputCards[(size_t)i]->sourceMode = i;
        inputCards[(size_t)i]->isSelected = (i == 0);
        inputCards[(size_t)i]->onClick = [this](int mode) {
            selectedSourceMode = mode;
            for (size_t k = 0; k < 3; ++k)
            {
                if (inputCards[k])
                {
                    inputCards[k]->isSelected = ((int)k == mode);
                    inputCards[k]->repaint();
                }
            }
            goToNextStep();
        };
        addChildComponent(*inputCards[(size_t)i]);
    }

    // Step 3 Placement Next Button
    placementNextBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff182330));
    placementNextBtn.setColour(juce::TextButton::textColourOffId, Colors::neonCyan);
    placementNextBtn.onClick = [this] { goToNextStep(); };
    addChildComponent(placementNextBtn);

    // Step 4 Tone Preset Cards
    for (int i = 0; i < 6; ++i)
    {
        presetCards[(size_t)i] = std::make_unique<PresetCard>();
        presetCards[(size_t)i]->presetIndex = i;
        presetCards[(size_t)i]->onClick = [this](int pIdx) {
            selectedPreset = pIdx;
            for (size_t k = 0; k < 6; ++k)
                presetCards[k]->isSelected = ((int)k == pIdx);
            goToNextStep();
        };
        addChildComponent(*presetCards[(size_t)i]);
    }

    // Step 5 Start Mixing Button
    startMixingBtn.setColour(juce::TextButton::buttonColourId, Colors::neonCyan);
    startMixingBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xff090c10));
    startMixingBtn.onClick = [this] {
        if (onWizardFinished)
            onWizardFinished(selectedSlot, selectedSourceMode, selectedTrackMode, selectedPreset, false);
    };
    addChildComponent(startMixingBtn);

    setLanguage(0);
    startWizard(-1);
}

SetupWizardComponent::~SetupWizardComponent()
{
    backBtn.onClick = nullptr;
    skipBtn.onClick = nullptr;
    placementNextBtn.onClick = nullptr;
    startMixingBtn.onClick = nullptr;

    for (auto& card : roleCards)
        if (card) card->onClick = nullptr;
    for (auto& card : inputCards)
        if (card) card->onClick = nullptr;
    for (auto& card : placementCards)
        if (card) card->onClick = nullptr;
    for (auto& card : presetCards)
        if (card) card->onClick = nullptr;
}

void SetupWizardComponent::startWizard(int initialSlot)
{
    if (initialSlot >= 1 && initialSlot <= 5)
        selectedSlot = initialSlot;
    else
        selectedSlot = 2; // Default to Rhythm Dist

    selectedSourceMode = 0;
    selectedTrackMode = 0;
    selectedPreset = 0;
    currentStep = Step::Role;

    rebuildPlacementCards();
    rebuildPresetCards();
    updateVisibilityForCurrentStep();
    resized();
    repaint();
}

void SetupWizardComponent::setLanguage(int langIndex)
{
    currentLang = langIndex;
    const bool isEn = (currentLang == 1);

    backBtn.setButtonText(isEn ? "< BACK" : GUITARFIX_STR("< НАЗАД"));
    skipBtn.setButtonText(isEn ? "Skip / Pro Mode" : GUITARFIX_STR("Пропустить / Я профи"));
    placementNextBtn.setButtonText(isEn ? "NEXT STEP >" : GUITARFIX_STR("ДАЛЕЕ >"));
    startMixingBtn.setButtonText(isEn ? "START MIXING" : GUITARFIX_STR("К РАБОТЕ"));

    stageMap.setLanguage(langIndex);
    for (auto& card : inputCards)
        if (card) card->currentLang = langIndex;

    rebuildPlacementCards();
    rebuildPresetCards();
    repaint();
}

void SetupWizardComponent::rebuildPlacementCards()
{
    const bool isEn = (currentLang == 1);
    const bool isLead = (selectedSlot == 4 || selectedSlot == 5);

    placementCards.clear();

    if (!isLead)
    {
        // 3 Cards: Left, Right, Doubler
        struct Def { juce::String tRu, tEn, sRu, sEn, dRu, dEn; };
        Def defs[3];
        if (selectedSlot == 1) // Acoustic
        {
            defs[0] = { GUITARFIX_STR("100% СЛЕВА"), "100% LEFT", "75% L", "75% L",
                        GUITARFIX_STR("Левый фланг акустической пачки"), "Left acoustic flank" };
            defs[1] = { GUITARFIX_STR("100% СПРАВА"), "100% RIGHT", "75% R", "75% R",
                        GUITARFIX_STR("Правый фланг акустической пачки"), "Right acoustic flank" };
            defs[2] = { GUITARFIX_STR("ДАБЛЕР"), "DOUBLER", "MONO -> STEREO", "MONO -> STEREO",
                        GUITARFIX_STR("Широкий стерео дабл-трек 100%"), "Wide stereo double-track 100%" };
        }
        else if (selectedSlot == 3) // Clean
        {
            defs[0] = { GUITARFIX_STR("100% СЛЕВА"), "100% LEFT", "55% L", "55% L",
                        GUITARFIX_STR("Левый фланг чистого/кранч ритма"), "Left clean rhythm flank" };
            defs[1] = { GUITARFIX_STR("100% СПРАВА"), "100% RIGHT", "55% R", "55% R",
                        GUITARFIX_STR("Правый фланг чистого/кранч ритма"), "Right clean rhythm flank" };
            defs[2] = { GUITARFIX_STR("ДАБЛЕР"), "DOUBLER", "NEURAL STEREO", "NEURAL STEREO",
                        GUITARFIX_STR("Нейро-даблер для одного моно-трека"), "Neural doubler from single mono track" };
        }
        else // Rhythm Dist (slot 2)
        {
            defs[0] = { GUITARFIX_STR("100% СЛЕВА"), "100% LEFT", "100% L", "100% L",
                        GUITARFIX_STR("Стена звука в левом канале"), "Wall of sound in left channel" };
            defs[1] = { GUITARFIX_STR("100% СПРАВА"), "100% RIGHT", "100% R", "100% R",
                        GUITARFIX_STR("Стена звука в правом канале"), "Wall of sound in right channel" };
            defs[2] = { GUITARFIX_STR("ДАБЛЕР"), "DOUBLER", "MONO -> DOUBLER", "MONO -> DOUBLER",
                        GUITARFIX_STR("Стерео дабл-трек из одной дорожки"), "Stereo double-track from single track" };
        }

        for (int i = 0; i < 3; ++i)
        {
            auto c = std::make_unique<PlacementCard>();
            c->modeIndex = i;
            c->isSelected = (selectedTrackMode == i);
            c->titleRu = defs[i].tRu;
            c->titleEn = defs[i].tEn;
            c->subRu = defs[i].sRu;
            c->subEn = defs[i].sEn;
            c->descRu = defs[i].dRu;
            c->descEn = defs[i].dEn;
            c->currentLang = currentLang;
            c->onClick = [this](int mIdx) {
                selectedTrackMode = mIdx;
                for (auto& card : placementCards)
                    card->isSelected = (card->modeIndex == mIdx);
                stageMap.setConfiguration(selectedSlot, selectedTrackMode, false);
                for (auto& card : placementCards)
                    card->repaint();
            };
            addChildComponent(*c);
            placementCards.push_back(std::move(c));
        }
    }
    else
    {
        // 2 Cards: Solo Only vs Vocal Duet
        auto c1 = std::make_unique<PlacementCard>();
        c1->modeIndex = 0;
        c1->isSelected = (selectedTrackMode == 0);
        c1->titleRu = GUITARFIX_STR("ТОЛЬКО СОЛО");
        c1->titleEn = "SOLO ONLY";
        c1->subRu = "CENTER STAGE";
        c1->subEn = "CENTER STAGE";
        c1->descRu = GUITARFIX_STR("Фокус в центре, дакинг от вокала отключен");
        c1->descEn = "Center placement, vocal ducking inactive";
        c1->currentLang = currentLang;
        c1->onClick = [this](int mIdx) {
            selectedTrackMode = mIdx;
            for (auto& card : placementCards)
                card->isSelected = (card->modeIndex == mIdx);
            stageMap.setConfiguration(selectedSlot, selectedTrackMode, true);
            for (auto& card : placementCards)
                card->repaint();
        };
        addChildComponent(*c1);
        placementCards.push_back(std::move(c1));

        auto c2 = std::make_unique<PlacementCard>();
        c2->modeIndex = 1;
        c2->isSelected = (selectedTrackMode == 1);
        c2->titleRu = GUITARFIX_STR("ДУЭТ С ВОКАЛОМ");
        c2->titleEn = "VOCAL DUET";
        c2->subRu = "45% L/R STEREO POCKET";
        c2->subEn = "45% L/R STEREO POCKET";
        c2->descRu = GUITARFIX_STR("Сайдчейн-уворачивание под главный вокал VocalFIX");
        c2->descEn = "Sidechain ducking under VocalFIX lead vocal";
        c2->currentLang = currentLang;
        c2->onClick = [this](int mIdx) {
            selectedTrackMode = mIdx;
            for (auto& card : placementCards)
                card->isSelected = (card->modeIndex == mIdx);
            stageMap.setConfiguration(selectedSlot, selectedTrackMode, true);
            for (auto& card : placementCards)
                card->repaint();
        };
        addChildComponent(*c2);
        placementCards.push_back(std::move(c2));
    }

    stageMap.setConfiguration(selectedSlot, selectedTrackMode, isLead);
}

void SetupWizardComponent::rebuildPresetCards()
{
    const bool isEn = (currentLang == 1);
    struct PresetInfo { juce::String name; juce::String desc; };
    PresetInfo info[6];

    if (selectedSlot == 1) // Acoustic
    {
        info[0] = { "1. DREADNOUGHT WARMTH", isEn ? "Rich mahogany body, warm Martin voicing" : GUITARFIX_STR("Богатый низ красного дерева, Martin тон") };
        info[1] = { "2. FINGERSTYLE AIR",     isEn ? "Extended highs, intimate stereo presence" : GUITARFIX_STR("Воздушный верх, интимное присутствие") };
        info[2] = { "3. J-45 VINTAGE BODY",   isEn ? "Classic slope-shoulder punch, mid push" : GUITARFIX_STR("Винтажный напор, читаемая середина") };
        info[3] = { "4. MODERN 80/20 CHIME",  isEn ? "Bright bronze clarity, percussive strum" : GUITARFIX_STR("Яркая бронза, артикулированный бой") };
        info[4] = { "5. FOLK 12-STRING",      isEn ? "Lush shimmer, chorus-like resonance" : GUITARFIX_STR("Пышный шиммер, 12-струнный резонанс") };
        info[5] = { "6. NASHVILLE SPARKLE",   isEn ? "High strung cut, crystal top air" : GUITARFIX_STR("Кристальный воздух, прорезание микса") };
    }
    else if (selectedSlot == 2) // Rhythm Dist
    {
        info[0] = { "1. MODERN METAL",        isEn ? "5150 High-gain + Celestion V30 punch" : GUITARFIX_STR("5150 High-gain + Celestion V30 напор") };
        info[1] = { "2. HEAVY / THRASH",      isEn ? "Dual Recto scooped mid aggression" : GUITARFIX_STR("Dual Recto агрессивный плотный рифф") };
        info[2] = { "3. CLASSIC ROCK",        isEn ? "JCM800 / Plexi British crunch roar" : GUITARFIX_STR("JCM800 / Plexi британский кранч-рык") };
        info[3] = { "4. PUNK / ALT ROCK",     isEn ? "JCM900 / Orange dirty drive bite" : GUITARFIX_STR("JCM900 / Orange сырой гаражный драйв") };
        info[4] = { "5. INDIE / GARAGE",      isEn ? "AC30 + RAT vintage fuzz edge" : GUITARFIX_STR("AC30 + RAT колючий винтажный фузз") };
        info[5] = { "6. DOOM / STONER",       isEn ? "OR120 massive low-end wall fuzz" : GUITARFIX_STR("OR120 массивная стена саб-фузза") };
    }
    else if (selectedSlot == 3) // Clean Crunch
    {
        info[0] = { "1. NASHVILLE TWANG",     isEn ? "Bright single-coil snap, country clarity" : GUITARFIX_STR("Сингловый щелчок, кантри-атака") };
        info[1] = { "2. TEXAS BLUES CRUNCH",  isEn ? "Overdriven tube breakup, SRV tone" : GUITARFIX_STR("Ламповый брейкап, блюзовый рык") };
        info[2] = { "3. BRITISH CHIME",       isEn ? "Top-boost chime, jangly pop-rock" : GUITARFIX_STR("Колокольный перезвон, брит-поп") };
        info[3] = { "4. FUNK COMPRESSED",     isEn ? "Tight percussive snap, optical squish" : GUITARFIX_STR("Хлесткий компрессированный чёс") };
        info[4] = { "5. BOUTIQUE EDGE-BREAK", isEn ? "Touch sensitive dynamic overdrive" : GUITARFIX_STR("Динамичный отзывчивый овердрайв") };
        info[5] = { "6. CALI JAZZ WARMTH",    isEn ? "Smooth rolled-off highs, archtop body" : GUITARFIX_STR("Мягкий джазовый бархатный тембр") };
    }
    else if (selectedSlot == 4) // Lead Clean
    {
        info[0] = { "1. SILKY STUDIO CLEAN",  isEn ? "Ultra-smooth pristine lead clean" : GUITARFIX_STR("Шелковистый чистый соло-тон") };
        info[1] = { "2. BLUES EDGE LEAD",     isEn ? "Singing edge-of-breakup lead warmth" : GUITARFIX_STR("Поющее блюзовое соло на грани брейкапа") };
        info[2] = { "3. DYNAMIC BOUTIQUE",    isEn ? "Expressive Dumble-style touch singing" : GUITARFIX_STR("Дамбл-стиль поющее соло") };
        info[3] = { "4. SWEET CRUNCH LEAD",   isEn ? "Harmonic crunch bite for lead lines" : GUITARFIX_STR("Певучий гармонический кранч") };
        info[4] = { "5. TEXAS OVERDRIVE",     isEn ? "Mid-boosted singing tubescreamer tone" : GUITARFIX_STR("Плотный певучий овердрайв") };
        info[5] = { "6. MODERN FUSION",       isEn ? "Legato fluid response, rich tape space" : GUITARFIX_STR("Фьюжн легато с теплым пространством") };
    }
    else // Lead Dist (slot 5)
    {
        info[0] = { "1. SCREAMING 80s SOLO",  isEn ? "High-octane hot-rodded 80s sustain" : GUITARFIX_STR("Горячий сустейн соло 80-х") };
        info[1] = { "2. LIQUID METAL LEAD",   isEn ? "Smooth liquid shred lead cutting mix" : GUITARFIX_STR("Ликвидный шред-лид сквозь стену микса") };
        info[2] = { "3. SINGING SUSTAINER",   isEn ? "Infinite vocal singing harmonics" : GUITARFIX_STR("Бесконечный певучий сустейн") };
        info[3] = { "4. MODERN PROG SHRED",   isEn ? "Ultra-fast note definition, tight punch" : GUITARFIX_STR("Высокая читаемость быстрых пассажей") };
        info[4] = { "5. VINTAGE FUZZ LEAD",   isEn ? "Thick saturated harmonic fuzz violin" : GUITARFIX_STR("Насыщенный скрипичный винтаж-фузз") };
        info[5] = { "6. DJENT CUT SOLO",      isEn ? "Razor-sharp laser attack piercing metal" : GUITARFIX_STR("Лазерная бритвенная атака в металле") };
    }

    for (int i = 0; i < 6; ++i)
    {
        if (presetCards[(size_t)i])
        {
            presetCards[(size_t)i]->name = info[i].name;
            presetCards[(size_t)i]->desc = info[i].desc;
            presetCards[(size_t)i]->isSelected = (selectedPreset == i);
            presetCards[(size_t)i]->repaint();
        }
    }
}

void SetupWizardComponent::goToNextStep()
{
    if (currentStep == Step::Role)
    {
        currentStep = Step::InputSignal;
    }
    else if (currentStep == Step::InputSignal)
    {
        currentStep = Step::Placement;
        rebuildPlacementCards();
    }
    else if (currentStep == Step::Placement)
    {
        if (selectedSourceMode != 2)
        {
            currentStep = Step::TonePreset;
            rebuildPresetCards();
        }
        else
        {
            // Skip Step 4 for Mic'd Amp / Modeler
            currentStep = Step::Summary;
        }
    }
    else if (currentStep == Step::TonePreset)
    {
        currentStep = Step::Summary;
    }

    updateVisibilityForCurrentStep();
    resized();
    repaint();
}

void SetupWizardComponent::goToPreviousStep()
{
    if (currentStep == Step::Summary)
    {
        if (selectedSourceMode != 2)
            currentStep = Step::TonePreset;
        else
            currentStep = Step::Placement;
    }
    else if (currentStep == Step::TonePreset)
    {
        currentStep = Step::Placement;
    }
    else if (currentStep == Step::Placement)
    {
        currentStep = Step::InputSignal;
    }
    else if (currentStep == Step::InputSignal)
    {
        currentStep = Step::Role;
    }

    updateVisibilityForCurrentStep();
    resized();
    repaint();
}

void SetupWizardComponent::updateVisibilityForCurrentStep()
{
    backBtn.setVisible(currentStep != Step::Role);

    const bool showRole = (currentStep == Step::Role);
    for (auto& card : roleCards)
        if (card) card->setVisible(showRole);

    const bool showInput = (currentStep == Step::InputSignal);
    for (auto& card : inputCards)
        if (card) card->setVisible(showInput);

    const bool showPlacement = (currentStep == Step::Placement);
    for (auto& card : placementCards)
        if (card) card->setVisible(showPlacement);
    placementNextBtn.setVisible(showPlacement);

    // Mini Stage Map is visible on Placement and Summary steps
    stageMap.setVisible(currentStep == Step::Placement || currentStep == Step::Summary);

    const bool showTone = (currentStep == Step::TonePreset);
    for (auto& card : presetCards)
        if (card) card->setVisible(showTone);

    const bool showSummary = (currentStep == Step::Summary);
    startMixingBtn.setVisible(showSummary);
}

void SetupWizardComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const bool isEn = (currentLang == 1);

    // Background gradient
    juce::ColourGradient bg(Colors::bgTop, bounds.getCentreX(), bounds.getY(),
                           Colors::bgBottom, bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();

    // Corner decorative lines
    const float cx = bounds.getRight();
    const float cy = bounds.getBottom();
    for (int i = 0; i < 6; ++i)
    {
        float offset = (float)(i * 12 + 10);
        g.setColour(juce::Colour(0x0cffffff));
        g.drawLine(cx - offset - 80.0f, cy, cx, cy - offset - 80.0f, 1.2f);
    }

    // Top Header & Progress Bar
    float barY = 56.0f;
    float barW = bounds.getWidth() - 320.0f;
    float barX = (bounds.getWidth() - barW) * 0.5f;

    g.setColour(juce::Colour(0xff181f28));
    g.fillRoundedRectangle(barX, barY, barW, 4.0f, 2.0f);

    float progressFrac = 0.25f;
    if (currentStep == Step::InputSignal) progressFrac = 0.50f;
    else if (currentStep == Step::Placement) progressFrac = 0.75f;
    else if (currentStep == Step::TonePreset) progressFrac = 0.90f;
    else if (currentStep == Step::Summary) progressFrac = 1.0f;

    g.setColour(Colors::neonCyan);
    g.fillRoundedRectangle(barX, barY, barW * progressFrac, 4.0f, 2.0f);

    // Title & Step Label
    juce::String stepTitle;
    juce::String stepSub;
    if (currentStep == Step::Role)
    {
        stepTitle = isEn ? "Step 1 of 4: Which guitar track is this plugin placed on?"
                         : GUITARFIX_STR("Шаг 1 из 4: Укажите, на каком треке стоит плагин?");
        stepSub = isEn ? "Select instrument — saturation, dynamic EQ and sidechain curves will be calibrated"
                       : GUITARFIX_STR("Выберите инструмент — плагин автоматически откалибрует сатурацию, эквалайзер и сайдчейн");
    }
    else if (currentStep == Step::InputSignal)
    {
        stepTitle = isEn ? "Step 2 of 4: How was your guitar recorded?"
                         : GUITARFIX_STR("Шаг 2 из 4: Как записана ваша гитара?");
        stepSub = isEn ? "Choose your input source so the plugin sets up the right signal chain"
                       : GUITARFIX_STR("Выберите исходный сигнал, чтобы плагин настроил правильную цепочку обработки");
    }
    else if (currentStep == Step::Placement)
    {
        stepTitle = isEn ? "Step 3 of 4: Mix placement and stereo width"
                         : GUITARFIX_STR("Шаг 3 из 4: Позиционирование в миксе и панорама");
        stepSub = isEn ? "Configure stereo flank, doubler spread or vocal ducking pocket"
                       : GUITARFIX_STR("Настройте фланг гитарной пачки, даблер или карман под главный вокал");
    }
    else if (currentStep == Step::TonePreset)
    {
        stepTitle = isEn ? "Step 4 of 4: Choose tone character & studio rig"
                         : GUITARFIX_STR("Шаг 4 из 4: Тональный характер и сетап студийного пресета");
        stepSub = isEn ? "Preamp, cabinet and microphone combination tailored for your genre"
                       : GUITARFIX_STR("Связка преампа, кабинета и микрофонов, оптимизированная под жанр");
    }
    else if (currentStep == Step::Summary)
    {
        stepTitle = isEn ? "Ready to Mix! Your setup summary"
                         : GUITARFIX_STR("Готово к сведению! Параметры дорожки");
        stepSub = isEn ? "Plugin is fully calibrated for your guitar track"
                       : GUITARFIX_STR("Плагин полностью откалиброван и готов к работе в проекте");
    }

    g.setFont(getUnifiedFont(20.0f, true));
    g.setColour(Colors::mintWhite);
    g.drawText(stepTitle, 0, 14, getWidth(), 26, juce::Justification::centred);

    g.setFont(getUnifiedFont(12.5f, false));
    g.setColour(juce::Colour(0xff8a8f98));
    g.drawText(stepSub, 0, 36, getWidth(), 18, juce::Justification::centred);

    // Summary Screen Painting
    if (currentStep == Step::Summary)
    {
        int cardW = 540;
        int cardH = 340;
        int cardX = (getWidth() - cardW) / 2;
        int cardY = 86;

        juce::Rectangle<float> sumRect((float)cardX, (float)cardY, (float)cardW, (float)cardH);
        g.setColour(juce::Colour(0xff161b24));
        g.fillRoundedRectangle(sumRect, 12.0f);
        g.setColour(juce::Colour(0xff273444));
        g.drawRoundedRectangle(sumRect.reduced(0.5f), 12.0f, 1.2f);

        // Header inside summary card
        g.setFont(getUnifiedFont(16.0f, true));
        g.setColour(Colors::neonCyan);
        g.drawText(isEn ? "SELECTED CONFIGURATION" : GUITARFIX_STR("ВЫБРАННАЯ КОНФИГУРАЦИЯ"),
                   cardX, cardY + 16, cardW, 24, juce::Justification::centred);

        // Details
        int rowY = cardY + 54;
        int rowH = 36;
        int leftColX = cardX + 32;
        int leftColW = 160;
        int rightColX = leftColX + leftColW + 10;
        int rightColW = cardW - 74 - leftColW;

        auto drawRow = [&](const juce::String& label, const juce::String& val, juce::Colour col) {
            g.setFont(getUnifiedFont(13.0f, true));
            g.setColour(Colors::textMuted);
            g.drawText(label, leftColX, rowY, leftColW, rowH, juce::Justification::centredLeft);
            g.setFont(getUnifiedFont(13.5f, true));
            g.setColour(col);
            g.drawText(val, rightColX, rowY, rightColW, rowH, juce::Justification::centredLeft);
            rowY += rowH;
        };

        juce::String instName;
        if (selectedSlot == 0) instName = isEn ? "BASS GUITAR" : GUITARFIX_STR("БАС-ГИТАРА");
        else if (selectedSlot == 1) instName = isEn ? "ACOUSTIC GUITAR" : GUITARFIX_STR("АКУСТИЧЕСКАЯ ГИТАРА");
        else if (selectedSlot == 2) instName = isEn ? "DISTORTION RHYTHM" : GUITARFIX_STR("ДИСТОРШН РИТМ");
        else if (selectedSlot == 3) instName = isEn ? "CLEAN / CRUNCH RHYTHM" : GUITARFIX_STR("ЧИСТЫЙ / КРАНЧ РИТМ");
        else if (selectedSlot == 4) instName = isEn ? "CLEAN / CRUNCH LEAD" : GUITARFIX_STR("ЧИСТЫЙ / КРАНЧ ЛИД");
        else if (selectedSlot == 5) instName = isEn ? "DISTORTION LEAD" : GUITARFIX_STR("ДИСТОРШН ЛИД");

        drawRow(isEn ? "INSTRUMENT:" : GUITARFIX_STR("ИНСТРУМЕНТ:"), instName, Colors::neonCyan);

        juce::String ampStr;
        juce::Colour ampColor = Colors::neonCyan;
        if (selectedSourceMode == 0)
        {
            ampStr = isEn ? "RAW DI + PEDALS (FULL RIG ACTIVE)" : GUITARFIX_STR("ЧИСТЫЙ DI + ПЕДАЛИ (ПОЛНЫЙ СТЕК АКТИВЕН)");
            ampColor = Colors::neonCyan;
        }
        else if (selectedSourceMode == 1)
        {
            ampStr = isEn ? "PEDAL IN LINE (-4 dB LEVEL COMP)" : GUITARFIX_STR("ВНЕШНЯЯ ПЕДАЛЬ (КОМПЕНСАЦИЯ -4 дБ)");
            ampColor = Colors::accentGreen;
        }
        else
        {
            ampStr = isEn ? "MIC'D AMP / PROCESSOR (AMP & CAB BYPASSED)" : GUITARFIX_STR("СВОЙ КОМБИК (ЭМУЛЯЦИЯ АМПА И КАБИНЕТА ОТКЛЮЧЕНА)");
            ampColor = Colors::accentAmber;
        }
        drawRow(isEn ? "SIGNAL INPUT:" : GUITARFIX_STR("ВХОДНОЙ СИГНАЛ:"), ampStr, ampColor);

        juce::String placeStr;
        const bool isLead = (selectedSlot == 4 || selectedSlot == 5);
        if (!isLead)
        {
            if (selectedTrackMode == 0) placeStr = isEn ? "100% LEFT FLANK" : GUITARFIX_STR("100% СЛЕВА (ЛЕВЫЙ ФЛАНГ)");
            else if (selectedTrackMode == 1) placeStr = isEn ? "100% RIGHT FLANK" : GUITARFIX_STR("100% СПРАВА (ПРАВЫЙ ФЛАНГ)");
            else placeStr = isEn ? "STEREO DOUBLER (100% SPREAD)" : GUITARFIX_STR("СТЕРЕО ДАБЛЕР (100% ШИРИНА)");
        }
        else
        {
            if (selectedTrackMode == 0) placeStr = isEn ? "SOLO CENTER (DIRECT FOCUS)" : GUITARFIX_STR("ТОЛЬКО СОЛО (ЦЕНТР)");
            else placeStr = isEn ? "VOCAL DUET (45% STEREO DUCKING)" : GUITARFIX_STR("ДУЭТ С ВОКАЛОМ (45% ДАКИНГ)");
        }
        drawRow(isEn ? "MIX PLACEMENT:" : GUITARFIX_STR("ПАНОРАМА В МИКСЕ:"), placeStr, Colors::mintWhite);

        if (selectedSourceMode != 2 && selectedPreset >= 0 && selectedPreset < 6)
        {
            juce::String pName = presetCards[(size_t)selectedPreset]->name;
            drawRow(isEn ? "TONE PRESET:" : GUITARFIX_STR("ПРЕСЕТ ТОНА:"), pName, Colors::accentAmber);
        }
        else
        {
            drawRow(isEn ? "CABINET EMULATION:" : GUITARFIX_STR("ЭМУЛЯЦИЯ КАБИНЕТА:"),
                    isEn ? "BYPASSED (STUDIO EQ & COMP ACTIVE)" : GUITARFIX_STR("ОТКЛЮЧЕНА (АКТИВНЫ СТУДИЙНЫЙ EQ И КОМПРЕССИЯ)"),
                    Colors::accentAmber);
        }
    }
}

void SetupWizardComponent::resized()
{
    // Top Bar Buttons
    backBtn.setBounds(18, 14, 88, 30);
    skipBtn.setBounds(getWidth() - 170, 14, 152, 30);

    const int contentY = 76;

    if (currentStep == Step::Role)
    {
        int cardsPerRow = 3;
        int cardW = 200;
        int cardH = 240;
        int spacingX = 32;
        int spacingY = 24;

        int rowTotalW = cardsPerRow * cardW + (cardsPerRow - 1) * spacingX;
        int startX = (getWidth() - rowTotalW) / 2;
        int row1Y = contentY + 16;
        int row2Y = row1Y + cardH + spacingY;

        for (int i = 0; i < 3; ++i)
            if (roleCards[(size_t)i])
                roleCards[(size_t)i]->setBounds(startX + i * (cardW + spacingX), row1Y, cardW, cardH);

        for (int i = 0; i < 3; ++i)
            if (roleCards[(size_t)(i + 3)])
                roleCards[(size_t)(i + 3)]->setBounds(startX + i * (cardW + spacingX), row2Y, cardW, cardH);
    }
    else if (currentStep == Step::InputSignal)
    {
        int cardW = 260;
        int cardH = 340;
        int spacing = 20;
        int totalW = 3 * cardW + 2 * spacing;
        int startX = (getWidth() - totalW) / 2;
        int cardY = contentY + 50;

        for (int i = 0; i < 3; ++i)
        {
            if (inputCards[(size_t)i])
                inputCards[(size_t)i]->setBounds(startX + i * (cardW + spacing), cardY, cardW, cardH);
        }
    }
    else if (currentStep == Step::Placement)
    {
        const bool isLead = (selectedSlot == 4 || selectedSlot == 5);
        int numCards = (int)placementCards.size();

        if (numCards > 0)
        {
            int cardW = isLead ? 300 : 220;
            int cardH = 130;
            int spacing = 20;
            int totalW = numCards * cardW + (numCards - 1) * spacing;
            int startX = (getWidth() - totalW) / 2;
            int cardsY = contentY + 16;

            for (int i = 0; i < numCards; ++i)
                placementCards[(size_t)i]->setBounds(startX + i * (cardW + spacing), cardsY, cardW, cardH);
        }

        // Mini Stage Map Radar below placement cards
        int radarW = 440;
        int radarH = 220;
        int radarX = (getWidth() - radarW) / 2;
        int radarY = contentY + 166;
        stageMap.setBounds(radarX, radarY, radarW, radarH);

        // Next Button below radar
        int btnW = 180;
        int btnH = 36;
        placementNextBtn.setBounds((getWidth() - btnW) / 2, radarY + radarH + 16, btnW, btnH);
    }
    else if (currentStep == Step::TonePreset)
    {
        int cardW = 290;
        int cardH = 92;
        int spacingX = 24;
        int spacingY = 18;
        int totalW = 2 * cardW + spacingX;
        int startX = (getWidth() - totalW) / 2;
        int startY = contentY + 24;

        for (int i = 0; i < 6; ++i)
        {
            int col = i % 2;
            int row = i / 2;
            if (presetCards[(size_t)i])
                presetCards[(size_t)i]->setBounds(startX + col * (cardW + spacingX),
                                                   startY + row * (cardH + spacingY),
                                                   cardW, cardH);
        }
    }
    else if (currentStep == Step::Summary)
    {
        // Start Mixing Button below the summary card
        int btnW = 260;
        int btnH = 44;
        int btnX = (getWidth() - btnW) / 2;
        int btnY = 86 + 340 + 20;
        startMixingBtn.setBounds(btnX, btnY, btnW, btnH);

        // Compact Stage Map on the side or hidden in summary
        stageMap.setBounds(getWidth() - 250, getHeight() - 170, 230, 150);
    }
}

} // namespace GuitarFixUI
