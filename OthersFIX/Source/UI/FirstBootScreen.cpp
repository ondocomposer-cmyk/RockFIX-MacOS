#include "FirstBootScreen.h"
#include "../Common/Localization.h"
#include "../Common/OthersIconImages.h"

namespace OthersFixUI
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
    const float wellY = 14.0f;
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
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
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
    g.setFont(getUnifiedFont(13.5f, true));
    g.setColour(isHovered ? Colors::mintWhite : Colors::mintWhite.withAlpha(0.9f));
    g.drawFittedText(AsanovSound::Localization::isEnglish() ? nameEn : nameRu, btnBounds.toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

FirstBootScreen::FirstBootScreen()
{
    juce::File iconDir("F:\\RockFIX\\OthersFIX\\Source\\Resources\\Icons");
    if (!iconDir.exists())
        iconDir = juce::File("D:\\impact\\OthersFIX\\Source\\Resources\\Icons");

    struct TileDef
    {
        int preset;
        juce::String nameRu;
        juce::String nameEn;
        juce::Colour glow;
        juce::String fileName;
    };

    const TileDef defs[5] = {
        { 0, OTHERSFIX_STR("ФОРТЕПИАНО"),        "PIANO",        Colors::accentAmber,  "piano.png" },
        { 1, OTHERSFIX_STR("ОРГАН"),             "ORGAN",        Colors::accentOrange, "organ.png" },
        { 2, OTHERSFIX_STR("СТРУННЫЕ / ОРКЕСТР"), "STRINGS",      Colors::accentGreen,  "strings.png" },
        { 3, OTHERSFIX_STR("СИНТЕЗАТОР ПЭД"),    "SYNTH PAD",    Colors::accentPurple, "synth_pad.png" },
        { 4, OTHERSFIX_STR("СИНТЕЗАТОР ЛИД"),    "SYNTH LEAD",   Colors::neonCyan,     "synth_lead.png" }
    };

    for (int i = 0; i < 5; ++i)
    {
        tiles[(size_t)i] = std::make_unique<InstrumentTile>();
        tiles[(size_t)i]->presetIndex = defs[i].preset;
        tiles[(size_t)i]->nameRu = defs[i].nameRu;
        tiles[(size_t)i]->nameEn = defs[i].nameEn;
        tiles[(size_t)i]->glowColor = defs[i].glow;

        juce::File f = iconDir.getChildFile(defs[i].fileName);
        if (f.existsAsFile())
            tiles[(size_t)i]->iconImage = juce::ImageFileFormat::loadFrom(f);
        if (!tiles[(size_t)i]->iconImage.isValid())
        {
            switch (defs[i].preset)
            {
                case 0: tiles[(size_t)i]->iconImage = OthersIconImages::get_piano(); break;
                case 1: tiles[(size_t)i]->iconImage = OthersIconImages::get_organ(); break;
                case 2: tiles[(size_t)i]->iconImage = OthersIconImages::get_strings(); break;
                case 3: tiles[(size_t)i]->iconImage = OthersIconImages::get_synth_pad(); break;
                case 4: tiles[(size_t)i]->iconImage = OthersIconImages::get_synth_lead(); break;
                default: break;
            }
        }

        tiles[(size_t)i]->onClick = [this](int preset)
        {
            if (onInstrumentSelected)
                onInstrumentSelected(preset);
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
    g.drawFittedText(AsanovSound::Localization::isEnglish() ? "Which instrument track is this plugin placed on?" : OTHERSFIX_STR("Укажите, на каком треке стоит плагин?"),
                     titleArea, juce::Justification::centred, 1);

    // Subtitle (Segoe UI, 13.5pt, textMuted)
    juce::Rectangle<int> subArea(20, 88, getWidth() - 40, 24);
    g.setFont(getUnifiedFont(13.5f, false));
    g.setColour(Colors::textMuted);
    g.drawFittedText(AsanovSound::Localization::isEnglish() ? "Select instrument — the plugin will calibrate panoramic placement, anti-masking EQ and studio compression" : OTHERSFIX_STR("Выберите инструмент — плагин автоматически откалибрует панораму, антимаскировку и компрессию"),
                     subArea, juce::Justification::centred, 1);
}

void FirstBootScreen::resized()
{
    int startY = 160;
    int cardW = 175;
    int cardH = 260;
    int spacingX = 22;

    int totalW = 5 * cardW + 4 * spacingX;
    int startX = (getWidth() - totalW) / 2;

    for (int i = 0; i < 5; ++i)
    {
        tiles[(size_t)i]->setBounds(startX + i * (cardW + spacingX), startY, cardW, cardH);
    }
}

} // namespace OthersFixUI
