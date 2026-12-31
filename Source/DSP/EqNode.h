#pragma once

#include "ChainNode.h"
#include <array>

namespace ToneForge
{
    class EqNode final : public ChainNode
    {
    public:
        EqNode() : ChainNode(NodeId::EQ) {}

        void prepare(const juce::dsp::ProcessSpec& spec) override;
        void reset() override;
        void updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo& ctx) override;
        void process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx) override;

    private:
        bool bypassed = false;
        double sampleRate = 44100.0;

        std::array<juce::dsp::IIR::Filter<float>, 2> bass;
        std::array<juce::dsp::IIR::Filter<float>, 2> mid;
        std::array<juce::dsp::IIR::Filter<float>, 2> treble;
        std::array<juce::dsp::IIR::Filter<float>, 2> presence;
    };
}
