#pragma once

#include "ChainNode.h"
#include "TubeAmpModel.h"
#include <NAM/dsp.h>
#include <NAM/get_dsp.h>
#include <array>
#include <memory>
#include <vector>

namespace ToneForge
{
    class AmpNode final : public ChainNode
    {
    public:
        enum ModelIndex
        {
            NAMModel = 0,
            JazzChorus = 1,
            EVH5150 = 2,
            MesaDualRec = 3
        };

        AmpNode() : ChainNode(NodeId::Amp) {}

        void prepare(const juce::dsp::ProcessSpec& spec) override;
        void reset() override;
        void updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo& ctx) override;
        void process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx) override;

        // Loads a .nam file on a non-audio thread and swaps it in safely
        bool loadNamModel(const juce::File& file, juce::String& errorOut);
        void clearNamModel();
        juce::String getLoadedNamPath() const;
        juce::String getLoadedNamName() const;
        bool hasNamModel() const noexcept { return namModelLoaded.load(std::memory_order_relaxed); }

    private:
        void processNam(juce::AudioBuffer<float>& buffer);
        void processInternalAmp(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx);
        void updateToneStack();

        bool bypassed = false;
        int modelIndex = EVH5150;
        float gain = 0.62f;
        float bass = 0.52f;
        float mid = 0.50f;
        float treble = 0.58f;
        float presence = 0.55f;
        float master = 0.60f;
        bool jcChorusEnabled = false;

        double sampleRate = 44100.0;
        int maxBlockSize = 512;

        // Oversamplers for non-linear internal amp stages
        std::unique_ptr<juce::dsp::Oversampling<float>> os2x;
        std::unique_ptr<juce::dsp::Oversampling<float>> os4x;
        TubeAmpModel tubeAmpModel;
        int tubeModelOsFactor = -1;

        // Tone stack & voicing biquads (per channel)
        std::array<juce::dsp::IIR::Filter<float>, 2> preShapeFilter;
        std::array<juce::dsp::IIR::Filter<float>, 2> bassFilter;
        std::array<juce::dsp::IIR::Filter<float>, 2> midFilter;
        std::array<juce::dsp::IIR::Filter<float>, 2> trebleFilter;
        std::array<juce::dsp::IIR::Filter<float>, 2> presenceFilter;
        std::array<juce::dsp::IIR::Filter<float>, 2> dcBlocker;

        // Integrated Jazz Chorus stereo shimmer
        float jcLfoPhase = 0.0f;
        std::array<juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd>, 2> jcDelay;

        // NAM runtime state
        mutable juce::SpinLock namLock;
        std::unique_ptr<nam::DSP> namModel;
        double namLoudnessGain = 1.0;
        juce::String loadedNamPath;
        std::atomic<bool> namModelLoaded { false };
        std::vector<NAM_SAMPLE> namInBuf;
        std::vector<NAM_SAMPLE> namOutBuf;
    };
}
