#include "EqNode.h"
#include "../State/ParameterIDs.h"

namespace ToneForge
{
    void EqNode::prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        for (size_t ch = 0; ch < 2; ++ch)
        {
            bass[ch].prepare(spec);
            mid[ch].prepare(spec);
            treble[ch].prepare(spec);
            presence[ch].prepare(spec);
        }
        reset();
    }

    void EqNode::reset()
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            bass[ch].reset();
            mid[ch].reset();
            treble[ch].reset();
            presence[ch].reset();
        }
    }

    void EqNode::updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo&)
    {
        bypassed = apvts.getRawParameterValue(ParamIDs::eqBypass)->load() > 0.5f;

        const float bassDb     = apvts.getRawParameterValue(ParamIDs::eqBass)->load();
        const float midDb      = apvts.getRawParameterValue(ParamIDs::eqMid)->load();
        const float trebleDb   = apvts.getRawParameterValue(ParamIDs::eqTreble)->load();
        const float presenceDb = apvts.getRawParameterValue(ParamIDs::eqPresence)->load();

        auto bC = juce::dsp::IIR::Coefficients<float>::makeLowShelf(sampleRate, 100.0f, 0.707f, juce::Decibels::decibelsToGain(bassDb));
        auto mC = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, 750.0f, 1.0f, juce::Decibels::decibelsToGain(midDb));
        auto tC = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sampleRate, 3200.0f, 0.707f, juce::Decibels::decibelsToGain(trebleDb));
        auto pC = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, 5500.0f, 0.9f, juce::Decibels::decibelsToGain(presenceDb));

        for (size_t ch = 0; ch < 2; ++ch)
        {
            bass[ch].coefficients     = bC;
            mid[ch].coefficients      = mC;
            treble[ch].coefficients   = tC;
            presence[ch].coefficients = pC;
        }
    }

    void EqNode::process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo&)
    {
        if (bypassed)
            return;

        const int numChannels = std::min(2, buffer.getNumChannels());
        const int numSamples  = buffer.getNumSamples();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            const auto c = static_cast<size_t>(ch);
            for (int i = 0; i < numSamples; ++i)
            {
                float s = data[i];
                s = bass[c].processSample(s);
                s = mid[c].processSample(s);
                s = treble[c].processSample(s);
                s = presence[c].processSample(s);
                data[i] = s;
            }
        }
    }
}
