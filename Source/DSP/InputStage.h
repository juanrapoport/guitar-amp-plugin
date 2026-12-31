#pragma once

#include "PitchTuner.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>

namespace ToneForge
{
    class InputStage
    {
    public:
        void prepare(const juce::dsp::ProcessSpec& spec);
        void reset();
        void updateParameters(juce::AudioProcessorValueTreeState& apvts);
        void process(juce::AudioBuffer<float>& buffer);

        float getInputLevelDb() const noexcept { return inputLevelDb.load(std::memory_order_relaxed); }
        float getGateGainReduction() const noexcept { return gateGain.load(std::memory_order_relaxed); }
        PitchTuner& getTuner() noexcept { return tuner; }

    private:
        double sampleRate = 44100.0;
        juce::SmoothedValue<float> smoothedInputGain;

        bool gateEnabled = true;
        float openThresholdLin = 0.0025f;
        float closeThresholdLin = 0.0015f;
        float attackCoeff = 0.01f;
        float releaseCoeff = 0.001f;

        float envLevel = 0.0f;
        float currentGateGain = 1.0f;
        bool gateOpen = true;

        std::atomic<float> inputLevelDb { -60.0f };
        std::atomic<float> gateGain { 1.0f };
        PitchTuner tuner;
        std::vector<float> monoScratch;
    };
}
