#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <rubberband/RubberBandStretcher.h>
#include <atomic>
#include <memory>
#include <vector>

namespace ToneForge
{
    class OutputStage
    {
    public:
        void prepare(const juce::dsp::ProcessSpec& spec);
        void reset();
        void updateParameters(juce::AudioProcessorValueTreeState& apvts);
        void process(juce::AudioBuffer<float>& buffer);

        float getOutputLevelDb() const noexcept { return outputLevelDb.load(std::memory_order_relaxed); }

    private:
        double sampleRate = 44100.0;
        int numChannels = 2;
        int currentSemitones = 0;

        juce::SmoothedValue<float> smoothedMasterGain;
        std::unique_ptr<RubberBand::RubberBandStretcher> stretcher;
        std::vector<float> rbOutLeft;
        std::vector<float> rbOutRight;

        std::atomic<float> outputLevelDb { -60.0f };
    };
}
