#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../DSP/ChainNode.h"
#include <vector>

class ToneForgeAudioProcessor;

namespace ToneForge
{
    struct FactoryPreset
    {
        juce::String name;
        juce::String category;
        std::vector<std::pair<juce::String, float>> values;
        std::array<NodeId, kNumChainNodes> chainOrder = getDefaultChainOrder();
    };

    class PresetManager
    {
    public:
        explicit PresetManager(ToneForgeAudioProcessor& proc);

        int getNumFactoryPresets() const noexcept { return static_cast<int>(factoryPresets.size()); }
        juce::String getFactoryPresetName(int index) const;
        void loadFactoryPreset(int index);

        bool saveUserPreset(const juce::File& file);
        bool loadUserPreset(const juce::File& file);

        juce::File getDefaultUserPresetsFolder() const;
        int getCurrentPresetIndex() const noexcept { return currentPresetIndex; }

    private:
        void buildFactoryPresets();

        ToneForgeAudioProcessor& processor;
        std::vector<FactoryPreset> factoryPresets;
        int currentPresetIndex = 0;
    };
}
