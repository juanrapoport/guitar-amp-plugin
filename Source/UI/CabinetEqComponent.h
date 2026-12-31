#pragma once

#include "ToneForgeLookAndFeel.h"
#include "../PluginProcessor.h"

namespace ToneForgeUI
{
    class CabinetEqComponent final : public juce::Component
    {
    public:
        explicit CabinetEqComponent(ToneForgeAudioProcessor& proc);

        void paint(juce::Graphics& g) override;
        void resized() override;
        void refreshState();

    private:
        struct KnobControl
        {
            juce::Slider slider;
            juce::Label label;
            std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        };

        void addEqKnob(const juce::String& name, const juce::String& paramId);
        void openIrChooser(int slot);

        ToneForgeAudioProcessor& processor;

        // EQ section
        juce::OwnedArray<KnobControl> eqKnobs;
        juce::TextButton eqBypassBtn { "EQ ON" };

        // Cabinet section
        juce::TextButton cabBypassBtn { "CAB ON" };
        juce::ComboBox micABox, micBBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> micAAtt, micBAtt;
        juce::TextButton loadIrABtn { "Load A..." }, loadIrBBtn { "Load B..." };
        juce::Label irALabel, irBLabel;

        juce::Slider micMixSlider, micPosSlider;
        juce::Label micMixLabel, micPosLabel;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> micMixAtt, micPosAtt;

        std::unique_ptr<juce::FileChooser> fileChooser;
        bool eqBypassed = false;
        bool cabBypassed = false;
    };
}
