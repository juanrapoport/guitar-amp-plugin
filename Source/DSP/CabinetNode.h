#pragma once

#include "ChainNode.h"
#include <array>

namespace ToneForge
{
    class CabinetNode final : public ChainNode
    {
    public:
        CabinetNode() : ChainNode(NodeId::Cabinet) {}

        void prepare(const juce::dsp::ProcessSpec& spec) override;
        void reset() override;
        void updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo& ctx) override;
        void process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx) override;

        // slot: 0 = Mic A, 1 = Mic B
        bool loadCustomIr(int slot, const juce::File& wavFile, juce::String& errorOut);
        juce::String getCustomIrPath(int slot) const;
        juce::String getCustomIrName(int slot) const;

    private:
        void loadEmbeddedIr(int slot, int presetIndex);
        static juce::AudioBuffer<float> synthesizeCabinetIr(int presetIndex, double sampleRate);

        bool bypassed = false;
        int currentIrA = -1;
        int currentIrB = -1;
        float micMix = 0.35f;
        float micPosition = 0.3f;
        double sampleRate = 44100.0;

        juce::dsp::Convolution convA;
        juce::dsp::Convolution convB;
        juce::AudioBuffer<float> scratchB;

        std::array<juce::dsp::IIR::Filter<float>, 2> positionFilter;

        mutable juce::SpinLock pathLock;
        std::array<juce::String, 2> customIrPaths;
    };
}
