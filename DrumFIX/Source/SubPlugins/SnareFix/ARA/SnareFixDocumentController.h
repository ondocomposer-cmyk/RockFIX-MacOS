#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>

#if JucePlugin_Enable_ARA
namespace SnareFix
{

/**
 * SnareFixDocumentController: ARA 2 Document Controller Specialisation
 *
 * Implements ARA Document Controller interface for instant offline snare clip analysis.
 */
class SnareFixDocumentController final : public juce::ARADocumentControllerSpecialisation
{
public:
    using juce::ARADocumentControllerSpecialisation::ARADocumentControllerSpecialisation;

protected:
    bool doRestoreObjectsFromStream (juce::ARAInputStream&, const juce::ARARestoreObjectsFilter*) noexcept override
    {
        return true;
    }

    bool doStoreObjectsToStream (juce::ARAOutputStream&, const juce::ARAStoreObjectsFilter*) noexcept override
    {
        return true;
    }
};

} // namespace SnareFix
#endif

