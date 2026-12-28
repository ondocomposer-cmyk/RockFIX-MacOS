#pragma once
#include <juce_core/juce_core.h>

namespace DrumFixContainer
{
    class DrumFixContainerAudioProcessor;

    /**
     * InstanceRegistry: Thread-safe in-process registry of all DrumFIX plugin instances.
     * Allows instances to coordinate unified preset saves across DAW tracks.
     */
    class InstanceRegistry
    {
    public:
        static InstanceRegistry& getInstance()
        {
            static InstanceRegistry instance;
            return instance;
        }

        void registerInstance(DrumFixContainerAudioProcessor* proc)
        {
            const juce::ScopedLock sl(lock);
            instances.addIfNotAlreadyThere(proc);
        }

        void unregisterInstance(DrumFixContainerAudioProcessor* proc)
        {
            const juce::ScopedLock sl(lock);
            instances.removeFirstMatchingValue(proc);
        }

        juce::Array<DrumFixContainerAudioProcessor*> getAllInstances()
        {
            const juce::ScopedLock sl(lock);
            return instances;
        }

    private:
        InstanceRegistry() = default;
        juce::CriticalSection lock;
        juce::Array<DrumFixContainerAudioProcessor*> instances;

        JUCE_DECLARE_NON_COPYABLE(InstanceRegistry)
    };
}
