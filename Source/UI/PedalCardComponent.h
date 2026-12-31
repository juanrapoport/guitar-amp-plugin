#pragma once

#include "ToneForgeLookAndFeel.h"
#include "../DSP/ChainNode.h"
#include "../State/MidiLearnManager.h"
#include <functional>

namespace ToneForgeUI
{
    struct PedalKnobSpec
    {
        juce::String label;
        juce::String paramId;
    };

    class PedalCardComponent final : public juce::Component
    {
    public:
        PedalCardComponent(ToneForge::NodeId id,
                           const juce::String& title,
                           juce::Colour accentColour,
                           const juce::String& bypassParamId,
                           const std::vector<PedalKnobSpec>& knobSpecs,
                           juce::AudioProcessorValueTreeState& apvtsRef,
                           ToneForge::MidiLearnManager& midiRef,
                           std::function<void()> onBypassOrStateChanged = {});

        void setChainSlotIndex(int idx) noexcept { chainSlotIndex = idx; }
        ToneForge::NodeId getNodeId() const noexcept { return nodeId; }

        // Optional extra controls for Delay (Sync/Div), Freeze (Hold), Looper (Mode/Clear)
        void addToggleControl(const juce::String& label, const juce::String& paramId);
        void addComboControl(const juce::String& paramId, const juce::StringArray& items);
        void addActionButton(const juce::String& label, std::function<void()> cb);
        void setExpressionMidiParam(const juce::String& paramId) { expressionParamId = paramId; }

        void paint(juce::Graphics& g) override;
        void resized() override;
        void mouseDrag(const juce::MouseEvent& e) override;
        void mouseUp(const juce::MouseEvent&) override { dragStarted = false; }

        void refreshStatus();

    private:
        ToneForge::NodeId nodeId;
        int chainSlotIndex = 0;
        juce::String titleText;
        juce::Colour accent;
        juce::String bypassId;
        juce::String expressionParamId;
        juce::AudioProcessorValueTreeState& apvts;
        ToneForge::MidiLearnManager& midiLearn;
        std::function<void()> onChanged;

        struct KnobUnit
        {
            juce::Slider slider;
            juce::Label label;
            std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        };

        juce::OwnedArray<KnobUnit> knobs;
        juce::TextButton footswitchBtn { "BYPASS" };
        juce::TextButton midiLearnBtn { "MIDI" };

        std::unique_ptr<juce::ToggleButton> extraToggle;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> extraToggleAtt;
        std::unique_ptr<juce::ComboBox> extraCombo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> extraComboAtt;
        std::unique_ptr<juce::TextButton> extraActionBtn;

        bool isBypassed = true;
        bool dragStarted = false;
    };
}
