#pragma once
#include <juce_core/juce_core.h>

class GuitarFixAudioProcessor;

namespace GuitarFixCommon
{
    /**
     * InstanceRegistry: Thread-safe in-process registry of all GuitarFIX plugin instances.
     * Allows instances to coordinate unified preset saves and global parameter adjustments.
     */
    class InstanceRegistry
    {
    public:
        static InstanceRegistry& getInstance()
        {
            static InstanceRegistry instance;
            return instance;
        }

        void registerInstance(GuitarFixAudioProcessor* proc)
        {
            const juce::ScopedLock sl(lock);
            instances.addIfNotAlreadyThere(proc);
        }

        void unregisterInstance(GuitarFixAudioProcessor* proc)
        {
            const juce::ScopedLock sl(lock);
            instances.removeFirstMatchingValue(proc);
        }

        juce::Array<GuitarFixAudioProcessor*> getAllInstances()
        {
            const juce::ScopedLock sl(lock);
            return instances;
        }

    private:
        InstanceRegistry() = default;
        juce::CriticalSection lock;
        juce::Array<GuitarFixAudioProcessor*> instances;

        JUCE_DECLARE_NON_COPYABLE(InstanceRegistry)
    };
}
