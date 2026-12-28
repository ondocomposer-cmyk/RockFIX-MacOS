#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "DrumIconImages.h"

namespace DrumFixUI
{

/**
 * DrumIcons: High-Quality Realistic 3D Rendered Studio Drum Kit Element Icons.
 * Replaces vector lines with realistic, photo-grade artwork across DrumFIX suite.
 */
class DrumIcons
{
public:
    static void drawKickIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour /*col*/ = juce::Colour(0xff00d4ff))
    {
        auto img = DrumIconImages::get_kick();
        if (img.isValid())
        {
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImage(img, r, juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize);
        }
    }

    static void drawSnareIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour /*col*/ = juce::Colour(0xff00d4ff))
    {
        auto img = DrumIconImages::get_snare();
        if (img.isValid())
        {
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImage(img, r, juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize);
        }
    }

    static void drawTomsIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour /*col*/ = juce::Colour(0xff00d4ff))
    {
        auto img = DrumIconImages::get_toms();
        if (img.isValid())
        {
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImage(img, r, juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize);
        }
    }

    static void drawHiHatIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour /*col*/ = juce::Colour(0xff00d4ff))
    {
        auto img = DrumIconImages::get_hihat();
        if (img.isValid())
        {
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImage(img, r, juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize);
        }
    }

    static void drawOverheadsIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour /*col*/ = juce::Colour(0xff00d4ff))
    {
        auto img = DrumIconImages::get_overheads();
        if (img.isValid())
        {
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImage(img, r, juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize);
        }
    }

    static void drawRoomIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour /*col*/ = juce::Colour(0xff00d4ff))
    {
        auto img = DrumIconImages::get_room();
        if (img.isValid())
        {
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImage(img, r, juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize);
        }
    }

    static void drawDrumBusIcon(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour /*col*/ = juce::Colour(0xff00d4ff))
    {
        auto img = DrumIconImages::get_drumbus();
        if (img.isValid())
        {
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImage(img, r, juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize);
        }
    }
};

} // namespace DrumFixUI
