#pragma once
#include <juce_core/juce_core.h>

class MasterFixAudioProcessor;

namespace MasterFixCommon
{
    /**
     * InstanceRegistry: Thread-safe in-process registry of MasterFIX plugin instances.
     */
    class InstanceRegistry
    {
    public:
        static InstanceRegistry& getInstance()
        {
            static InstanceRegistry instance;
            return instance;
        }

        void registerInstance(MasterFixAudioProcessor* proc)
        {
            const juce::ScopedLock sl(lock);
            instances.addIfNotAlreadyThere(proc);
        }

        void unregisterInstance(MasterFixAudioProcessor* proc)
        {
            const juce::ScopedLock sl(lock);
            instances.removeFirstMatchingValue(proc);
        }

        juce::Array<MasterFixAudioProcessor*> getAllInstances()
        {
            const juce::ScopedLock sl(lock);
            return instances;
        }

    private:
        InstanceRegistry() = default;
        juce::CriticalSection lock;
        juce::Array<MasterFixAudioProcessor*> instances;

        JUCE_DECLARE_NON_COPYABLE(InstanceRegistry)
    };
}
