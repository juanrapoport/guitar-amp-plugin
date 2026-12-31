#include "InputStage.h"
#include "../State/ParameterIDs.h"
#include <cmath>

namespace ToneForge
{
    void InputStage::prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        smoothedInputGain.reset(sampleRate, 0.015);
        smoothedInputGain.setCurrentAndTargetValue(1.0f);
        tuner.prepare(sampleRate);
        monoScratch.assign(static_cast<size_t>(std::max<uint32_t>(spec.maximumBlockSize, 512)), 0.0f);
        reset();
    }

    void InputStage::reset()
    {
        envLevel = 0.0f;
        currentGateGain = 1.0f;
        gateOpen = true;
        tuner.reset();
    }

    void InputStage::updateParameters(juce::AudioProcessorValueTreeState& apvts)
    {
        const float gainDb = apvts.getRawParameterValue(ParamIDs::inputGain)->load();
        smoothedInputGain.setTargetValue(juce::Decibels::decibelsToGain(gainDb));

        gateEnabled = apvts.getRawParameterValue(ParamIDs::gateEnabled)->load() > 0.5f;
        const float threshDb = apvts.getRawParameterValue(ParamIDs::gateThreshold)->load();
        openThresholdLin = juce::Decibels::decibelsToGain(threshDb);
        closeThresholdLin = juce::Decibels::decibelsToGain(threshDb - 6.0f); // 6 dB hysteresis

        const float atkMs = std::max(0.2f, apvts.getRawParameterValue(ParamIDs::gateAttack)->load());
        const float relMs = std::max(5.0f, apvts.getRawParameterValue(ParamIDs::gateRelease)->load());

        attackCoeff  = 1.0f - std::exp(-1.0f / (static_cast<float>(sampleRate) * atkMs * 0.001f));
        releaseCoeff = 1.0f - std::exp(-1.0f / (static_cast<float>(sampleRate) * relMs * 0.001f));
    }

    void InputStage::process(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples  = buffer.getNumSamples();
        if (numChannels == 0 || numSamples == 0)
            return;

        if (static_cast<int>(monoScratch.size()) < numSamples)
            monoScratch.resize(static_cast<size_t>(numSamples));

        float peak = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float g = smoothedInputGain.getNextValue();
            float mono = 0.0f;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float s = buffer.getSample(ch, i) * g;
                buffer.setSample(ch, i, s);
                mono += s;
                peak = std::max(peak, std::abs(s));
            }
            mono /= static_cast<float>(numChannels);
            monoScratch[static_cast<size_t>(i)] = mono;

            if (gateEnabled)
            {
                const float absMono = std::abs(mono);
                const float detCoeff = absMono > envLevel ? 0.15f : 0.002f;
                envLevel += detCoeff * (absMono - envLevel);

                if (gateOpen)
                {
                    if (envLevel < closeThresholdLin)
                        gateOpen = false;
                }
                else
                {
                    if (envLevel > openThresholdLin)
                        gateOpen = true;
                }

                const float target = gateOpen ? 1.0f : 0.0f;
                const float coeff  = target > currentGateGain ? attackCoeff : releaseCoeff;
                currentGateGain += coeff * (target - currentGateGain);

                for (int ch = 0; ch < numChannels; ++ch)
                    buffer.setSample(ch, i, buffer.getSample(ch, i) * currentGateGain);
            }
            else
            {
                currentGateGain = 1.0f;
            }
        }

        // Feed tuner with pre-gate dry guitar signal
        tuner.pushSamples(monoScratch.data(), numSamples);

        const float db = juce::Decibels::gainToDecibels(peak, -60.0f);
        inputLevelDb.store(db, std::memory_order_relaxed);
        gateGain.store(currentGateGain, std::memory_order_relaxed);
    }
}
