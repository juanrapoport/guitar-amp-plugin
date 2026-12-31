#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <unordered_map>

namespace ToneForge
{
    struct MidiBinding
    {
        juce::String paramId;
        bool isToggle = true;
        int lastCcValue = 0;
    };

    class MidiLearnManager
    {
    public:
        void startLearning(const juce::String& paramId, bool isToggle);
        void cancelLearning();
        bool isLearning() const;
        juce::String getLearningParamId() const;

        void clearMappingForParam(const juce::String& paramId);
        void clearAllMappings();
        int getCcForParam(const juce::String& paramId) const;

        // Called on audio thread for incoming MIDI buffer
        void processMidiBuffer(const juce::MidiBuffer& midi, juce::AudioProcessorValueTreeState& apvts);

        std::unique_ptr<juce::XmlElement> saveToXml() const;
        void loadFromXml(const juce::XmlElement* xml);

    private:
        mutable juce::SpinLock lock;
        bool learning = false;
        juce::String learningParamId;
        bool learningIsToggle = true;

        std::unordered_map<int, MidiBinding> ccToBinding;
    };
}
