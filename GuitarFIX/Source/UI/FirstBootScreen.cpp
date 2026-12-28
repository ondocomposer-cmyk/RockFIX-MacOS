#include "FirstBootScreen.h"
#include "../Common/GuitarIconImages.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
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
    const float wellPad = 12.0f;
    const float wellW = bounds.getWidth() - wellPad * 2.0f;
    const float wellH = wellW;
    const float wellX = wellPad;
    const float wellY = 12.0f;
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
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        auto iconDest = wellBounds.reduced(8.0f);
        g.drawImage(iconImage, iconDest, juce::RectanglePlacement::centred);
    }

    // Bottom Pill Button for Name
    const float btnPad = 12.0f;
    const float btnH = 34.0f;
    const float btnY = bounds.getBottom() - btnH - 12.0f;
    juce::Rectangle<float> btnBounds(btnPad, btnY, bounds.getWidth() - btnPad * 2.0f, btnH);

    g.setColour(isHovered ? juce::Colour(0xff1e2632) : juce::Colour(0xff12161d));
    g.fillRoundedRectangle(btnBounds, 6.0f);
    g.setColour(isHovered ? glowColor.withAlpha(0.7f) : juce::Colour(0xff2b3746));
    g.drawRoundedRectangle(btnBounds, 6.0f, 1.0f);

    // Title Text
    g.setFont(getUnifiedFont(14.0f, true));
    g.setColour(isHovered ? Colors::mintWhite : Colors::mintWhite.withAlpha(0.9f));
    g.drawFittedText(AsanovSound::Localization::isEnglish() ? nameEn : nameRu, btnBounds.toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

FirstBootScreen::FirstBootScreen()
{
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

    for (int i = 0; i < 6; ++i)
    {
        tiles[(size_t)i] = std::make_unique<InstrumentTile>();
        tiles[(size_t)i]->slotIndex = defs[i].slot;
        tiles[(size_t)i]->nameRu = defs[i].nameRu;
        tiles[(size_t)i]->nameEn = defs[i].nameEn;
        tiles[(size_t)i]->glowColor = defs[i].glow;
        juce::File iconDir("F:\\RockFIX\\GuitarFIX\\Source\\Resources\\Icons");
        if (!iconDir.exists())
            iconDir = juce::File("D:\\impact\\GuitarFIX\\Source\\Resources\\Icons");

        const juce::String iconFiles[6] = {
            "bass.png", "acoustic.png", "rhythm.png", "clean.png", "clean_lead.png", "lead.png"
        };
        juce::File iconFile = iconDir.getChildFile(iconFiles[i]);
        if (iconFile.existsAsFile())
            tiles[(size_t)i]->iconImage = juce::ImageFileFormat::loadFrom(iconFile);
        else
            tiles[(size_t)i]->iconImage = GuitarIconImages::getIconForSlot(defs[i].slot);

        tiles[(size_t)i]->onClick = [this](int slot)
        {
            if (onInstrumentSelected)
                onInstrumentSelected(slot);
        };

        addAndMakeVisible(*tiles[(size_t)i]);
    }
}

void FirstBootScreen::paint(juce::Graphics& g)
{
    // Background gradient
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg(Colors::bgTop, bounds.getCentreX(), bounds.getY(),
                           Colors::bgBottom, bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();

    // Decorative etched corner lines in bottom right
    const float cx = bounds.getRight();
    const float cy = bounds.getBottom();
    for (int i = 0; i < 8; ++i)
    {
        float offset = (float)(i * 12 + 10);
        g.setColour(juce::Colour(0x0cffffff));
        g.drawLine(cx - offset - 100.0f, cy, cx, cy - offset - 100.0f, 1.2f);
    }

    // Title (Segoe UI Bold, 22pt, Mint White)
    juce::Rectangle<int> titleArea(20, 24, getWidth() - 40, 36);
    g.setFont(getUnifiedFont(22.0f, true));
    g.setColour(Colors::mintWhite);
    g.drawFittedText(AsanovSound::Localization::isEnglish() ? "Which guitar track is this plugin placed on?" : GUITARFIX_STR("Укажите, на каком треке стоит плагин?"), titleArea, juce::Justification::centred, 1);

    // Subtitle (Segoe UI, 13.5pt, textMuted)
    juce::Rectangle<int> subArea(20, 62, getWidth() - 40, 24);
    g.setFont(getUnifiedFont(13.5f, false));
    g.setColour(Colors::textMuted);
    g.drawFittedText(AsanovSound::Localization::isEnglish() ? "Select instrument — the plugin will automatically calibrate saturation, compression and EQ curves" : GUITARFIX_STR("Выберите инструмент — плагин автоматически откалибрует сатурацию, компрессию и эквалайзер"),
                     subArea, juce::Justification::centred, 1);
}

void FirstBootScreen::resized()
{
    int startY = 100;

    // Symmetrical 3x2 grid
    int cardsPerRow = 3;
    int cardW = 190;
    int cardH = 240;
    int spacingX = 28;
    int spacingY = 24;

    int rowTotalW = cardsPerRow * cardW + (cardsPerRow - 1) * spacingX;
    int startX = (getWidth() - rowTotalW) / 2;
    int row1Y = startY + 10;
    int row2Y = row1Y + cardH + spacingY;

    // Row 1: Bass, Acoustic, Rhythm Dist
    for (int i = 0; i < 3; ++i)
    {
        if (tiles[(size_t)i] != nullptr)
            tiles[(size_t)i]->setBounds(startX + i * (cardW + spacingX), row1Y, cardW, cardH);
    }

    // Row 2: Clean/Crunch Rhythm, Clean/Crunch Lead, Lead Dist
    for (int i = 0; i < 3; ++i)
    {
        if (tiles[(size_t)(i + 3)] != nullptr)
            tiles[(size_t)(i + 3)]->setBounds(startX + i * (cardW + spacingX), row2Y, cardW, cardH);
    }
}

} // namespace GuitarFixUI
