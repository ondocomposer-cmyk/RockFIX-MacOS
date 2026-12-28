#pragma once

#include <juce_core/juce_core.h>
#include <vector>
#include <mutex>
#include <algorithm>

namespace AsanovSound
{

class OthersFixAudioProcessor;

class InstanceRegistry
{
public:
    static InstanceRegistry& getInstance()
    {
        static InstanceRegistry instance;
        return instance;
    }

    void registerInstance(OthersFixAudioProcessor* p)
    {
        std::lock_guard<std::mutex> lock(regMutex);
        if (std::find(instances.begin(), instances.end(), p) == instances.end())
            instances.push_back(p);
    }

    void unregisterInstance(OthersFixAudioProcessor* p)
    {
        std::lock_guard<std::mutex> lock(regMutex);
        instances.erase(std::remove(instances.begin(), instances.end(), p), instances.end());
    }

    int getInstanceCount() const
    {
        std::lock_guard<std::mutex> lock(regMutex);
        return static_cast<int>(instances.size());
    }

private:
    InstanceRegistry() = default;
    ~InstanceRegistry() = default;

    mutable std::mutex regMutex;
    std::vector<OthersFixAudioProcessor*> instances;

    JUCE_DECLARE_NON_COPYABLE(InstanceRegistry)
};

} // namespace AsanovSound
