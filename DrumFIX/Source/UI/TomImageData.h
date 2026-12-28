#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace DrumFixUI
{
    // Returns cached image for tom index: 0=Stereo (All), 1=Rack1, 2=Rack2, 3=Floor1, 4=Floor2
    juce::Image getTomImage(int tomIndex);
}
