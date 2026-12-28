#pragma once

#include <vector>
#include <mutex>
#include <algorithm>

namespace AsanovSound
{
    class VocalFixAudioProcessor;

    class InstanceRegistry
    {
    public:
        static InstanceRegistry& getInstance()
        {
            static InstanceRegistry instance;
            return instance;
        }

        void registerInstance(VocalFixAudioProcessor* proc)
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (std::find(instances.begin(), instances.end(), proc) == instances.end())
                instances.push_back(proc);
        }

        void unregisterInstance(VocalFixAudioProcessor* proc)
        {
            std::lock_guard<std::mutex> lock(mutex);
            instances.erase(std::remove(instances.begin(), instances.end(), proc), instances.end());
        }

        std::vector<VocalFixAudioProcessor*> getInstances()
        {
            std::lock_guard<std::mutex> lock(mutex);
            return instances;
        }

    private:
        InstanceRegistry() = default;
        std::mutex mutex;
        std::vector<VocalFixAudioProcessor*> instances;
    };
}
