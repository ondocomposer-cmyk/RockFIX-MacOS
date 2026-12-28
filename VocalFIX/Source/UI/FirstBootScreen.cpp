#include "FirstBootScreen.h"
#include "../Common/Localization.h"
#include "../Common/VocalIconImages.h"

namespace VocalFixUI
{

void FirstBootScreen::InstrumentTile::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Outer Card
    juce::Colour cardFill = isHovered ? juce::Colour(0xff1a212a) : juce::Colour(0xff151a21);
    g.setColour(cardFill);
    g.fillRoundedRectangle(bounds, 12.0f);

    // Border (glowing if hovered)
    g.setColour(isHovered ? glowColor : juce::Colour(0xff273341));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 12.0f, isHovered ? 1.8f : 1.0f);

    // Inset Square Well for Icon
    const float wellPad = 14.0f;
    const float wellW = bounds.getWidth() - wellPad * 2.0f;
    const float wellH = wellW;
    const float wellX = wellPad;
    const float wellY = 16.0f;
    juce::Rectangle<float> wellBounds(wellX, wellY, wellW, wellH);

    // Well background with soft radial glow
    g.setColour(juce::Colour(0xff0e1218));
    g.fillRoundedRectangle(wellBounds, 8.0f);

    juce::ColourGradient wellGlow(glowColor.withAlpha(isHovered ? 0.35f : 0.20f), wellBounds.getCentreX(), wellBounds.getCentreY(),
                                 glowColor.withAlpha(0.0f), wellBounds.getX(), wellBounds.getY(), true);
    g.setGradientFill(wellGlow);
    g.fillRoundedRectangle(wellBounds, 8.0f);

    g.setColour(juce::Colour(0xff222c38));
    g.drawRoundedRectangle(wellBounds, 8.0f, 1.0f);

    // Draw Icon image inside well
    if (iconImage.isValid())
    {
        auto iconDest = wellBounds.reduced(10.0f);
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(iconImage, iconDest, juce::RectanglePlacement::centred);
    }

    // Bottom Pill Button for Name
    const float btnPad = 14.0f;
    const float btnH = 38.0f;
    const float btnY = bounds.getBottom() - btnH - 16.0f;
    juce::Rectangle<float> btnBounds(btnPad, btnY, bounds.getWidth() - btnPad * 2.0f, btnH);

    g.setColour(isHovered ? juce::Colour(0xff1e2632) : juce::Colour(0xff12161d));
    g.fillRoundedRectangle(btnBounds, 6.0f);
    g.setColour(isHovered ? glowColor.withAlpha(0.7f) : juce::Colour(0xff2b3746));
    g.drawRoundedRectangle(btnBounds, 6.0f, 1.0f);

    // Title Text
    g.setFont(getUnifiedFont(14.5f, true));
    g.setColour(isHovered ? Colors::mintWhite : Colors::mintWhite.withAlpha(0.9f));
    g.drawFittedText(AsanovSound::Localization::isEnglish() ? nameEn : nameRu, btnBounds.toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

FirstBootScreen::FirstBootScreen()
{
    juce::File iconDir("F:\\RockFIX\\VocalFIX\\Source\\Resources\\Icons");
    if (!iconDir.exists())
        iconDir = juce::File("D:\\impact\\VocalFIX\\Source\\Resources\\Icons");

    struct TileDef
    {
        int mode;
        juce::String nameRu;
        juce::String nameEn;
        juce::Colour glow;
        juce::String fileName;
    };

    const TileDef defs[3] = {
        { 0, VOCALFIX_STR("ЭКСТРИМ-ВОКАЛ"),   "LEAD AGGRESSIVE", Colors::accentRed,    "extreme_vocal.png" },
        { 1, VOCALFIX_STR("МЕЛОДИЧНЫЙ ВОКАЛ"), "LEAD MELODIC",    Colors::neonCyan,     "melodic_vocal.png" },
        { 2, VOCALFIX_STR("БЭК-ВОКАЛ"),        "BACKING VOCALS",  Colors::accentPurple, "backing_vocal.png" }
    };

    for (int i = 0; i < 3; ++i)
    {
        tiles[(size_t)i] = std::make_unique<InstrumentTile>();
        tiles[(size_t)i]->modeIndex = defs[i].mode;
        tiles[(size_t)i]->nameRu = defs[i].nameRu;
        tiles[(size_t)i]->nameEn = defs[i].nameEn;
        tiles[(size_t)i]->glowColor = defs[i].glow;

        juce::File f = iconDir.getChildFile(defs[i].fileName);
        if (f.existsAsFile())
            tiles[(size_t)i]->iconImage = juce::ImageFileFormat::loadFrom(f);
        if (!tiles[(size_t)i]->iconImage.isValid())
            tiles[(size_t)i]->iconImage = AsanovSound::getVocalIconForMode(defs[i].mode);

        tiles[(size_t)i]->onClick = [this](int mode)
        {
            if (onInstrumentSelected)
                onInstrumentSelected(mode);
        };

        addAndMakeVisible(*tiles[(size_t)i]);
    }
}

void FirstBootScreen::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg(Colors::bgTop, bounds.getCentreX(), bounds.getY(),
                           Colors::bgBottom, bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();

    // Decorative etched corner lines in bottom right (matching DrumFIX)
    const float cx = bounds.getRight();
    const float cy = bounds.getBottom();
    for (int i = 0; i < 8; ++i)
    {
        float offset = (float)(i * 12 + 10);
        g.setColour(juce::Colour(0x0cffffff));
        g.drawLine(cx - offset - 100.0f, cy, cx, cy - offset - 100.0f, 1.2f);
    }

    // Title (Segoe UI Bold, 22pt, Mint White)
    juce::Rectangle<int> titleArea(20, 48, getWidth() - 40, 36);
    g.setFont(getUnifiedFont(22.0f, true));
    g.setColour(Colors::mintWhite);
    g.drawFittedText(AsanovSound::Localization::isEnglish() ? "Which vocal track is this plugin placed on?" : VOCALFIX_STR("Укажите, на каком треке стоит плагин?"),
                     titleArea, juce::Justification::centred, 1);

    // Subtitle (Segoe UI, 13.5pt, textMuted)
    juce::Rectangle<int> subArea(20, 88, getWidth() - 40, 24);
    g.setFont(getUnifiedFont(13.5f, false));
    g.setColour(Colors::textMuted);
    g.drawFittedText(AsanovSound::Localization::isEnglish() ? "Select vocal role - the plugin will calibrate high-pass filters, dynamic compression and air presence" : VOCALFIX_STR("Выберите роль вокала — плагин откалибрует фильтры, двухступенчатую компрессию и презенс"),
                     subArea, juce::Justification::centred, 1);
}

void FirstBootScreen::resized()
{
    int startY = 160;
    int cardW = 230;
    int cardH = 290;
    int spacingX = 40;

    int totalW = 3 * cardW + 2 * spacingX;
    int startX = (getWidth() - totalW) / 2;

    for (int i = 0; i < 3; ++i)
    {
        tiles[(size_t)i]->setBounds(startX + i * (cardW + spacingX), startY, cardW, cardH);
    }
}

} // namespace VocalFixUI
