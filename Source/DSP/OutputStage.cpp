#include "OutputStage.h"
#include "../State/ParameterIDs.h"
#include <cmath>
#include <algorithm>

namespace ToneForge
{
    void OutputStage::prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate  = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        numChannels = std::clamp<int>(static_cast<int>(spec.numChannels), 1, 2);

        smoothedMasterGain.reset(sampleRate, 0.015);
        smoothedMasterGain.setCurrentAndTargetValue(1.0f);

        using RBS = RubberBand::RubberBandStretcher;
        const RBS::Options opts = RBS::OptionProcessRealTime
                                | RBS::OptionPitchHighSpeed
                                | RBS::OptionWindowShort
                                | RBS::OptionThreadingNever;

        stretcher = std::make_unique<RBS>(static_cast<size_t>(sampleRate),
                                          static_cast<size_t>(numChannels),
                                          opts, 1.0, 1.0);
        stretcher->setMaxProcessSize(std::max<size_t>(512, spec.maximumBlockSize));

        const size_t bufCap = std::max<size_t>(4096, spec.maximumBlockSize * 4);
        rbOutLeft.assign(bufCap, 0.0f);
        rbOutRight.assign(bufCap, 0.0f);
        currentSemitones = 0;
    }

    void OutputStage::reset()
    {
        if (stretcher)
            stretcher->reset();
    }

    void OutputStage::updateParameters(juce::AudioProcessorValueTreeState& apvts)
    {
        const float masterDb = apvts.getRawParameterValue(ParamIDs::outputMaster)->load();
        smoothedMasterGain.setTargetValue(juce::Decibels::decibelsToGain(masterDb));

        const int semis = static_cast<int>(std::round(apvts.getRawParameterValue(ParamIDs::pitchSemitones)->load()));
        if (semis != currentSemitones)
        {
            currentSemitones = semis;
            if (stretcher)
            {
                if (semis == 0)
                {
                    stretcher->reset();
                    stretcher->setPitchScale(1.0);
                }
                else
                {
                    stretcher->setPitchScale(std::pow(2.0, static_cast<double>(semis) / 12.0));
                }
            }
        }
    }

    void OutputStage::process(juce::AudioBuffer<float>& buffer)
    {
        const int chCount = std::min(numChannels, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();
        if (chCount == 0 || numSamples == 0)
            return;

        // Real-time Rubber Band pitch shifting (±12 semitones); bypassed cleanly at 0 st
        if (currentSemitones != 0 && stretcher != nullptr)
        {
            const float* inPtrs[2] = {
                buffer.getReadPointer(0),
                (chCount > 1) ? buffer.getReadPointer(1) : buffer.getReadPointer(0)
            };

            stretcher->process(inPtrs, static_cast<size_t>(numSamples), false);

            const int avail = stretcher->available();
            if (avail >= numSamples)
            {
                float* outPtrs[2] = { rbOutLeft.data(), rbOutRight.data() };
                const size_t retrieved = stretcher->retrieve(outPtrs, static_cast<size_t>(numSamples));
                for (int ch = 0; ch < chCount; ++ch)
                {
                    float* dst = buffer.getWritePointer(ch);
                    const float* src = (ch == 0) ? rbOutLeft.data() : rbOutRight.data();
                    for (size_t i = 0; i < retrieved; ++i)
                        dst[i] = src[i];
                }
            }
            else
            {
                // Initial latency priming block: output silence until stretcher has samples ready
                buffer.clear();
            }
        }

        // Master output gain + soft safety ceiling + output peak meter
        float peak = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = smoothedMasterGain.getNextValue();
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            {
                float s = buffer.getSample(ch, i) * g;
                // Gentle safety soft-clip above ±0.95 to avoid harsh digital clipping
                if (std::abs(s) > 0.95f)
                    s = std::tanh(s);
                buffer.setSample(ch, i, s);
                peak = std::max(peak, std::abs(s));
            }
        }

        outputLevelDb.store(juce::Decibels::gainToDecibels(peak, -60.0f), std::memory_order_relaxed);
    }
}
