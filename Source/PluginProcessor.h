#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/InputStage.h"
#include "DSP/SignalChain.h"
#include "DSP/OutputStage.h"
#include "DSP/ToneMatchEngine.h"
#include "ReferenceAnalyzer.h"
#include "State/MidiLearnManager.h"
#include "State/PresetManager.h"

class ToneForgeAudioProcessor final : public juce::AudioProcessor
{
public:
    ToneForgeAudioProcessor();
    ~ToneForgeAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ToneForge"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    std::unique_ptr<juce::XmlElement> createFullStateXml();
    void restoreFromFullStateXml(const juce::XmlElement& xml);

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    ToneForge::InputStage& getInputStage() noexcept { return inputStage; }
    ToneForge::SignalChain& getSignalChain() noexcept { return signalChain; }
    ToneForge::OutputStage& getOutputStage() noexcept { return outputStage; }
    ToneForge::MidiLearnManager& getMidiLearnManager() noexcept { return midiLearn; }
    ToneForge::PresetManager& getPresetManager() noexcept { return presetManager; }
    ToneForge::ToneMatchEngine& getToneMatchEngine() noexcept { return toneMatchEngine; }
    ToneForge::ReferenceAnalyzer& getReferenceAnalyzer() noexcept { return referenceAnalyzer; }

    // Async/safe file loaders for NAM and Cabinet IRs
    bool loadNamFile(const juce::File& file, juce::String& errorOut);
    bool loadCabIrFile(int slot, const juce::File& file, juce::String& errorOut);

private:
    juce::AudioProcessorValueTreeState apvts;
    ToneForge::InputStage inputStage;
    ToneForge::SignalChain signalChain;
    ToneForge::ToneMatchEngine toneMatchEngine;
    ToneForge::OutputStage outputStage;
    ToneForge::MidiLearnManager midiLearn;
    ToneForge::PresetManager presetManager;
    ToneForge::ReferenceAnalyzer referenceAnalyzer;

    double currentSampleRate = 44100.0;
    int lastReportedLatency = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToneForgeAudioProcessor)
};
