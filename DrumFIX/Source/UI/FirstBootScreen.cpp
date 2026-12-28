#include "FirstBootScreen.h"
#include "../Common/Localization.h"
#include "../Common/DrumIconImages.h"

namespace DrumFixUI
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
    juce::File imgDir = juce::File("F:\\RockFIX\\DrumFIX\\Source\\Resources\\Images");
    if (!imgDir.exists())
        imgDir = juce::File("D:\\impact\\DrumFIX\\image");

    struct TileDef
    {
        int slot;
        juce::String nameRu;
        juce::String nameEn;
        juce::Colour glow;
        juce::String fileName;
    };

    const TileDef defs[6] = {
        { 0, DRUMFIX_STR("KICK / БОЧКА"),         "KICK DRUM",  Colors::accentBlue,   "kick_drum.png" },
        { 1, DRUMFIX_STR("SNARE / МАЛЫЙ"),        "SNARE DRUM", Colors::accentOrange, "snare_drum.png" },
        { 2, DRUMFIX_STR("TOMS / ТОМЫ"),          "TOM-TOMS",   Colors::accentPurple, "tom_toms.png" },
        { 3, DRUMFIX_STR("HI-HAT / ХЭТ"),         "HI-HAT",     Colors::accentGreen,  "hi_hats.png" },
        { 4, DRUMFIX_STR("OVERHEADS / ОВЕРХЕДЫ"), "OVERHEADS",  Colors::accentPurple, "overheads.png" },
        { 5, DRUMFIX_STR("ROOM / РУМ"),           "DRUM ROOM",  juce::Colour(0xff5c6bc0), "drum_room.png" }
    };

    for (int i = 0; i < 6; ++i)
    {
        tiles[(size_t)i] = std::make_unique<InstrumentTile>();
        tiles[(size_t)i]->slotIndex = defs[i].slot;
        tiles[(size_t)i]->nameRu = defs[i].nameRu;
        tiles[(size_t)i]->nameEn = defs[i].nameEn;
        tiles[(size_t)i]->glowColor = defs[i].glow;

        juce::File f = imgDir.getChildFile(defs[i].fileName);
        if (f.existsAsFile())
            tiles[(size_t)i]->iconImage = juce::ImageFileFormat::loadFrom(f);
        if (!tiles[(size_t)i]->iconImage.isValid())
        {
            switch (defs[i].slot)
            {
                case 0: tiles[(size_t)i]->iconImage = DrumIconImages::get_kick(); break;
                case 1: tiles[(size_t)i]->iconImage = DrumIconImages::get_snare(); break;
                case 2: tiles[(size_t)i]->iconImage = DrumIconImages::get_toms(); break;
                case 3: tiles[(size_t)i]->iconImage = DrumIconImages::get_hihat(); break;
                case 4: tiles[(size_t)i]->iconImage = DrumIconImages::get_overheads(); break;
                case 5: tiles[(size_t)i]->iconImage = DrumIconImages::get_room(); break;
                default: break;
            }
        }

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
    g.drawFittedText(AsanovSound::Localization::isEnglish() ? "Which drum track is this plugin placed on?" : DRUMFIX_STR("Укажите, на каком треке стоит плагин?"), titleArea, juce::Justification::centred, 1);

    // Subtitle (Segoe UI, 13.5pt, textMuted)
    juce::Rectangle<int> subArea(20, 62, getWidth() - 40, 24);
    g.setFont(getUnifiedFont(13.5f, false));
    g.setColour(Colors::textMuted);
    g.drawFittedText(AsanovSound::Localization::isEnglish() ? "Select instrument — the plugin will automatically calibrate gates, compressors and EQ curves" : DRUMFIX_STR("Выберите инструмент — плагин автоматически откалибрует работу гейта, компрессора и эквалайзера"),
                     subArea, juce::Justification::centred, 1);
}

void FirstBootScreen::resized()
{
    int startY = 100;
    int availableH = getHeight() - startY - 20;

    // Row 1: 4 cards (Kick, Snare, Toms, Hi-Hat)
    // Row 2: 2 cards (Overheads, Room)
    int row1Cards = 4;
    int row2Cards = 2;

    int cardW = 180;
    int cardH = 240;
    int spacingX = 24;
    int spacingY = 24;

    // Center Row 1
    int row1TotalW = row1Cards * cardW + (row1Cards - 1) * spacingX;
    int row1StartX = (getWidth() - row1TotalW) / 2;
    int row1Y = startY + 10;

    for (int i = 0; i < 4; ++i)
    {
        tiles[(size_t)i]->setBounds(row1StartX + i * (cardW + spacingX), row1Y, cardW, cardH);
    }

    // Center Row 2
    int row2TotalW = row2Cards * cardW + (row2Cards - 1) * spacingX;
    int row2StartX = (getWidth() - row2TotalW) / 2;
    int row2Y = row1Y + cardH + spacingY;

    for (int i = 0; i < 2; ++i)
    {
        tiles[(size_t)(i + 4)]->setBounds(row2StartX + i * (cardW + spacingX), row2Y, cardW, cardH);
    }
}

} // namespace DrumFixUI
