#pragma once

#include "ToneForgeLookAndFeel.h"
#include "../PluginProcessor.h"

namespace ToneForgeUI
{
    class AmpSectionComponent final : public juce::Component
    {
    public:
        explicit AmpSectionComponent(ToneForgeAudioProcessor& proc);

        void paint(juce::Graphics& g) override;
        void resized() override;
        void refreshAmpSkin();

    private:
        struct BigKnob
        {
            juce::Slider slider;
            juce::Label label;
            std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        };

        void addBigKnob(const juce::String& name, const juce::String& paramId);
        void openNamFileChooser();

        ToneForgeAudioProcessor& processor;
        juce::OwnedArray<BigKnob> knobs;

        juce::ComboBox ampModelBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ampModelAtt;

        juce::ComboBox oversamplingBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> oversamplingAtt;

        juce::ToggleButton jcChorusBtn { "JC Chorus" };
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> jcChorusAtt;

        juce::TextButton bypassBtn { "AMP ON" };
        juce::TextButton loadNamBtn { "Load .nam..." };
        juce::Label namFileLabel;

        std::unique_ptr<juce::FileChooser> fileChooser;
        int currentModel = 2;
        bool isBypassed = false;
    };
}
