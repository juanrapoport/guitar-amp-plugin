#pragma once

#include "PluginProcessor.h"
#include "UI/ToneForgeLookAndFeel.h"
#include "UI/MeterComponent.h"
#include "UI/TunerComponent.h"
#include "UI/SignalChainBar.h"
#include "UI/PedalCardComponent.h"
#include "UI/AmpSectionComponent.h"
#include "UI/CabinetEqComponent.h"
#include "UI/ToneMatchComponent.h"

class ToneForgeAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                            public juce::DragAndDropContainer,
                                            private juce::Timer
{
public:
    explicit ToneForgeAudioProcessorEditor(ToneForgeAudioProcessor&);
    ~ToneForgeAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class EditorContent final : public juce::Component
    {
    public:
        explicit EditorContent(ToneForgeAudioProcessorEditor& editorRef) : editor(editorRef) {}
        void paint(juce::Graphics& g) override;
    private:
        ToneForgeAudioProcessorEditor& editor;
    };

    void timerCallback() override;
    void rebuildPedalRackOrder();
    void setActiveTab(int tabIndex);
    void saveUserPreset();
    void loadUserPreset();
    void paintContent(juce::Graphics& g);

    ToneForgeAudioProcessor& processor;
    ToneForgeUI::ToneForgeLookAndFeel lookAndFeel;
    EditorContent content;

    // Navigation tabs (0 = Rig, 1 = Tone Match)
    int activeTab = 0;
    juce::TextButton rigTabBtn { "RIG" };
    juce::TextButton toneMatchTabBtn { "TONE MATCH" };

    // Top bar controls
    juce::ComboBox presetBox;
    juce::TextButton savePresetBtn { "Save" };
    juce::TextButton loadPresetBtn { "Load" };

    juce::ToggleButton gateBtn { "GATE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> gateAtt;
    juce::Slider gateThreshSlider, inputGainSlider, pitchSlider, outputMasterSlider;
    juce::Label gateLabel, inLabel, pitchLabel, outLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gateThreshAtt, inGainAtt, pitchAtt, outMasterAtt;

    ToneForgeUI::MeterComponent inputMeter { "IN" };
    ToneForgeUI::MeterComponent outputMeter { "OUT" };
    ToneForgeUI::TunerComponent tunerView;

    // Reorderable Signal Chain & Pedalboard
    ToneForgeUI::SignalChainBar signalChainBar;
    juce::OwnedArray<ToneForgeUI::PedalCardComponent> pedalCards;

    // Center Amp & Bottom EQ/Cabinet
    ToneForgeUI::AmpSectionComponent ampSection;
    ToneForgeUI::CabinetEqComponent cabinetEqSection;

    // Tone Match Tab View
    ToneForgeUI::ToneMatchComponent toneMatchSection;

    std::unique_ptr<juce::FileChooser> presetChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToneForgeAudioProcessorEditor)
};
