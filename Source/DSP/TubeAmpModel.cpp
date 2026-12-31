#include "TubeAmpModel.h"
#include <algorithm>
#include <cmath>

namespace ToneForge
{
    namespace
    {
        float clampFrequency(double sampleRate, float frequency) noexcept
        {
            return juce::jlimit(1.0f, static_cast<float>(sampleRate * 0.45), frequency);
        }
    }

    void TubeAmpModel::Biquad::setLowPass(double sampleRate, float frequency, float q) noexcept
    {
        const float w0 = juce::MathConstants<float>::twoPi * clampFrequency(sampleRate, frequency)
                       / static_cast<float>(sampleRate);
        const float c = std::cos(w0);
        const float alpha = std::sin(w0) / (2.0f * q);
        const float a0 = 1.0f + alpha;
        b0 = (1.0f - c) * 0.5f / a0;
        b1 = (1.0f - c) / a0;
        b2 = b0;
        a1 = -2.0f * c / a0;
        a2 = (1.0f - alpha) / a0;
    }

    void TubeAmpModel::Biquad::setHighPass(double sampleRate, float frequency, float q) noexcept
    {
        const float w0 = juce::MathConstants<float>::twoPi * clampFrequency(sampleRate, frequency)
                       / static_cast<float>(sampleRate);
        const float c = std::cos(w0);
        const float alpha = std::sin(w0) / (2.0f * q);
        const float a0 = 1.0f + alpha;
        b0 = (1.0f + c) * 0.5f / a0;
        b1 = -(1.0f + c) / a0;
        b2 = b0;
        a1 = -2.0f * c / a0;
        a2 = (1.0f - alpha) / a0;
    }

    void TubeAmpModel::Biquad::setLowShelf(double sampleRate, float frequency, float gainDb) noexcept
    {
        const float w0 = juce::MathConstants<float>::twoPi * clampFrequency(sampleRate, frequency)
                       / static_cast<float>(sampleRate);
        const float c = std::cos(w0);
        const float s = std::sin(w0);
        const float a = std::pow(10.0f, gainDb / 40.0f);
        const float alpha = 0.5f * s * std::sqrt(2.0f);
        const float beta = 2.0f * std::sqrt(a) * alpha;
        const float a0 = (a + 1.0f) + (a - 1.0f) * c + beta;
        b0 = a * ((a + 1.0f) - (a - 1.0f) * c + beta) / a0;
        b1 = 2.0f * a * ((a - 1.0f) - (a + 1.0f) * c) / a0;
        b2 = a * ((a + 1.0f) - (a - 1.0f) * c - beta) / a0;
        a1 = -2.0f * ((a - 1.0f) + (a + 1.0f) * c) / a0;
        a2 = ((a + 1.0f) + (a - 1.0f) * c - beta) / a0;
    }

    void TubeAmpModel::Biquad::setHighShelf(double sampleRate, float frequency, float gainDb) noexcept
    {
        const float w0 = juce::MathConstants<float>::twoPi * clampFrequency(sampleRate, frequency)
                       / static_cast<float>(sampleRate);
        const float c = std::cos(w0);
        const float s = std::sin(w0);
        const float a = std::pow(10.0f, gainDb / 40.0f);
        const float alpha = 0.5f * s * std::sqrt(2.0f);
        const float beta = 2.0f * std::sqrt(a) * alpha;
        const float a0 = (a + 1.0f) - (a - 1.0f) * c + beta;
        b0 = a * ((a + 1.0f) + (a - 1.0f) * c + beta) / a0;
        b1 = -2.0f * a * ((a - 1.0f) + (a + 1.0f) * c) / a0;
        b2 = a * ((a + 1.0f) + (a - 1.0f) * c - beta) / a0;
        a1 = 2.0f * ((a - 1.0f) - (a + 1.0f) * c) / a0;
        a2 = ((a + 1.0f) - (a - 1.0f) * c - beta) / a0;
    }

    void TubeAmpModel::Biquad::setPeak(double sampleRate, float frequency, float q, float gainDb) noexcept
    {
        const float w0 = juce::MathConstants<float>::twoPi * clampFrequency(sampleRate, frequency)
                       / static_cast<float>(sampleRate);
        const float c = std::cos(w0);
        const float alpha = std::sin(w0) / (2.0f * q);
        const float a = std::pow(10.0f, gainDb / 40.0f);
        const float a0 = 1.0f + alpha / a;
        b0 = (1.0f + alpha * a) / a0;
        b1 = -2.0f * c / a0;
        b2 = (1.0f - alpha * a) / a0;
        a1 = -2.0f * c / a0;
        a2 = (1.0f - alpha / a) / a0;
    }

    float TubeAmpModel::Biquad::process(float input) noexcept
    {
        const float output = b0 * input + z1;
        z1 = b1 * input - a1 * output + z2;
        z2 = b2 * input - a2 * output;
        return output;
    }

    void TubeAmpModel::prepare(double rate, size_t channels)
    {
        sampleRate = rate > 0.0 ? rate : 192000.0;
        numChannels = std::min<size_t>(2, std::max<size_t>(1, channels));
        stage2Gain.reset(sampleRate, 0.012);
        paDrive.reset(sampleRate, 0.015);
        outLevel.reset(sampleRate, 0.015);
        sagAttackCoefficient = 1.0f - std::exp(-1.0f / (0.010f * static_cast<float>(sampleRate)));
        sagReleaseCoefficient = 1.0f - std::exp(-1.0f / (0.150f * static_cast<float>(sampleRate)));
        configureModel();
        updateToneStack();
        updatePowerAmpFilters();
        stage2Gain.setCurrentAndTargetValue(stage2Target);
        paDrive.setCurrentAndTargetValue(paDriveTarget);
        outLevel.setCurrentAndTargetValue(outLevelTarget);
        reset();
    }

    void TubeAmpModel::reset() noexcept
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            inputHighPass[ch].clear();
            brightShelf[ch].clear();
            bassShelf[ch].clear();
            midPeak[ch].clear();
            trebleShelf[ch].clear();
            resonanceShelf[ch].clear();
            presenceShelf[ch].clear();
            finalLowPass[ch].clear();
            sagEnvelope[ch].clear();
            for (auto& stage : stages)
            {
                stage.coupling[ch].clear();
                stage.miller[ch].clear();
            }
        }
        stage2Gain.setCurrentAndTargetValue(stage2Target);
        paDrive.setCurrentAndTargetValue(paDriveTarget);
        outLevel.setCurrentAndTargetValue(outLevelTarget);
    }

    void TubeAmpModel::configureModel() noexcept
    {
        const bool is5150 = activeModel == EVH5150;
        stageCount = is5150 ? 4 : 3;
        sagAmount = is5150 ? 0.12f : 0.35f;
        outputTrim = is5150 ? 0.576f : 0.49f;
        const float preHighPass = is5150 ? 110.0f : 60.0f;
        const float brightFrequency = 2000.0f;
        const float highPassHz[4] = { is5150 ? 25.0f : 20.0f, is5150 ? 160.0f : 90.0f,
                                      is5150 ? 60.0f : 45.0f, 40.0f };
        const float millerHz[4] = { is5150 ? 12000.0f : 14000.0f, is5150 ? 8000.0f : 7000.0f,
                                    is5150 ? 6500.0f : 5000.0f, 5500.0f };
        const float stageGains[4] = { is5150 ? 8.0f : 10.0f, 8.0f, is5150 ? 6.0f : 5.0f, 3.0f };
        const float biases[4] = { is5150 ? 0.25f : 0.15f, is5150 ? 0.35f : 0.30f,
                                  is5150 ? 0.20f : 0.25f, 0.10f };
        for (size_t ch = 0; ch < 2; ++ch)
        {
            inputHighPass[ch].setHighPass(sampleRate, preHighPass);
            brightShelf[ch].setHighShelf(sampleRate, brightFrequency, is5150 ? 3.0f : 0.0f);
            for (size_t i = 0; i < static_cast<size_t>(stageCount); ++i)
            {
                auto& stage = stages[i];
                stage.gain = stageGains[i];
                stage.bias = biases[i];
                stage.coupling[ch].setHighPass(sampleRate, highPassHz[i]);
                stage.miller[ch].setLowPass(sampleRate, millerHz[i]);
            }
        }
        stage2Target = is5150 ? 12.0f : 10.0f;
        lastGain = lastBass = lastMid = lastTreble = lastPresence = lastMaster = -1.0f;
    }

    void TubeAmpModel::updateToneStack() noexcept
    {
        const float bassDb = activeModel == EVH5150
            ? juce::jmap(lastBass, 0.0f, 1.0f, -12.0f, 12.0f)
            : juce::jmap(lastBass, 0.0f, 1.0f, -8.0f, 12.0f);
        const float midDb = activeModel == EVH5150
            ? juce::jmap(lastMid, 0.0f, 1.0f, -12.0f, 6.0f)
            : juce::jmap(lastMid, 0.0f, 1.0f, -14.0f, 4.0f);
        const float trebleDb = juce::jmap(lastTreble, 0.0f, 1.0f, -10.0f, 10.0f);
        const float bassFrequency = activeModel == EVH5150 ? 100.0f : 120.0f;
        const float midFrequency = activeModel == EVH5150 ? 650.0f : 500.0f;
        const float midQ = activeModel == EVH5150 ? 0.7f : 0.8f;
        const float trebleFrequency = activeModel == EVH5150 ? 2800.0f : 2500.0f;
        for (size_t ch = 0; ch < 2; ++ch)
        {
            bassShelf[ch].setLowShelf(sampleRate, bassFrequency, bassDb);
            midPeak[ch].setPeak(sampleRate, midFrequency, midQ, midDb);
            trebleShelf[ch].setHighShelf(sampleRate, trebleFrequency, trebleDb);
        }
    }

    void TubeAmpModel::updatePowerAmpFilters() noexcept
    {
        const float presenceDb = juce::jmap(lastPresence, 0.0f, 1.0f, -6.0f, 9.0f);
        const float resonanceFrequency = activeModel == EVH5150 ? 95.0f : 80.0f;
        const float resonanceDb = activeModel == EVH5150 ? 3.0f : 5.0f;
        const float presenceFrequency = activeModel == EVH5150 ? 4500.0f : 4000.0f;
        const float finalCutoff = activeModel == EVH5150 ? 11000.0f : 10000.0f;
        for (size_t ch = 0; ch < 2; ++ch)
        {
            resonanceShelf[ch].setLowShelf(sampleRate, resonanceFrequency, resonanceDb);
            presenceShelf[ch].setHighShelf(sampleRate, presenceFrequency, presenceDb);
            finalLowPass[ch].setLowPass(sampleRate, finalCutoff);
        }
    }

    void TubeAmpModel::setParameters(Model model, float gain, float bass, float mid, float treble,
                                     float presence, float master) noexcept
    {
        if (model != activeModel)
        {
            activeModel = model;
            configureModel();
            reset();
        }
        if (std::abs(gain - lastGain) > 1.0e-6f)
        {
            lastGain = gain;
            stage2Target = activeModel == EVH5150
                ? juce::jmap(gain, 0.0f, 1.0f, 2.0f, 22.0f)
                : juce::jmap(gain, 0.0f, 1.0f, 2.0f, 18.0f);
            stage2Gain.setTargetValue(stage2Target);
        }
        if (std::abs(bass - lastBass) > 1.0e-6f
            || std::abs(mid - lastMid) > 1.0e-6f
            || std::abs(treble - lastTreble) > 1.0e-6f)
        {
            lastBass = bass;
            lastMid = mid;
            lastTreble = treble;
            updateToneStack();
        }
        if (std::abs(presence - lastPresence) > 1.0e-6f)
        {
            lastPresence = presence;
            updatePowerAmpFilters();
        }
        if (std::abs(master - lastMaster) > 1.0e-6f)
        {
            lastMaster = master;
            paDriveTarget = activeModel == EVH5150
                ? juce::jmap(master, 0.0f, 1.0f, 1.0f, 4.0f)
                : juce::jmap(master, 0.0f, 1.0f, 1.2f, 4.5f);
            outLevelTarget = juce::jmap(master, 0.0f, 1.0f, 0.0f, 1.15f) * outputTrim;
            paDrive.setTargetValue(paDriveTarget);
            outLevel.setTargetValue(outLevelTarget);
        }
    }

    void TubeAmpModel::process(juce::dsp::AudioBlock<float> block) noexcept
    {
        const size_t channels = std::min(numChannels, block.getNumChannels());
        const size_t samples = block.getNumSamples();
        const float attack = sagAttackCoefficient;
        const float release = sagReleaseCoefficient;

        // Cada triodo polarizado recorta y además invierte; así se alternan los armónicos pares.
        for (size_t i = 0; i < samples; ++i)
        {
            const float dynamicStage2Gain = stage2Gain.getNextValue();
            const float drive = paDrive.getNextValue();
            const float outputGain = outLevel.getNextValue();
            for (size_t ch = 0; ch < channels; ++ch)
            {
                float x = block.getChannelPointer(ch)[i];
                x = inputHighPass[ch].process(x);
                x = brightShelf[ch].process(x);
                for (int stageIndex = 0; stageIndex < stageCount; ++stageIndex)
                {
                    auto& stage = stages[static_cast<size_t>(stageIndex)];
                    x = stage.coupling[ch].process(x);
                    const float stageGain = stageIndex == 1 ? dynamicStage2Gain : stage.gain;
                    const float biasTanh = std::tanh(stage.bias);
                    const float denominator = std::max(0.001f, 1.0f - biasTanh * biasTanh);
                    x = (std::tanh(x * stageGain + stage.bias) - biasTanh) / denominator;
                    x = -x;
                    x = stage.miller[ch].process(x);
                }

                x = bassShelf[ch].process(x);
                x = midPeak[ch].process(x);
                x = trebleShelf[ch].process(x);

                const float sag = sagEnvelope[ch].state;
                const float effectiveDrive = drive / (1.0f + sagAmount * sag);
                const float normalizer = std::tanh(effectiveDrive);
                x = std::tanh(x * effectiveDrive) / std::max(0.001f, normalizer);
                const float envelopeCoefficient = std::abs(x) > sag ? attack : release;
                sagEnvelope[ch].process(std::abs(x), envelopeCoefficient);

                x = resonanceShelf[ch].process(x);
                x = presenceShelf[ch].process(x);
                x = finalLowPass[ch].process(x);
                block.getChannelPointer(ch)[i] = x * outputGain;
            }
        }
    }
}
