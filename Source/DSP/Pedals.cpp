#include "Pedals.h"
#include "../State/ParameterIDs.h"
#include <cmath>
#include <algorithm>

namespace ToneForge
{
    namespace
    {
        inline float asymmetricClip(float x) noexcept
        {
            // OD-1 style asymmetric diode soft clipping
            if (x >= 0.0f)
                return std::tanh(x * 1.35f);
            return std::tanh(x * 0.85f) * 1.05f;
        }

        inline float symmetricTubeScreamerClip(float x) noexcept
        {
            // TS808 style symmetric soft clipping with smooth knee
            return (2.0f / juce::MathConstants<float>::pi) * std::atan(x * 1.8f);
        }
    }

    // =========================================================================
    // 1. CompressorPedal
    // =========================================================================
    void CompressorPedal::prepare(const juce::dsp::ProcessSpec& spec)
    {
        comp.prepare(spec);
        reset();
    }

    void CompressorPedal::reset()
    {
        comp.reset();
    }

    void CompressorPedal::updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo&)
    {
        bypassed = apvts.getRawParameterValue(ParamIDs::compBypass)->load() > 0.5f;
        const float thresh = apvts.getRawParameterValue(ParamIDs::compThreshold)->load();
        const float ratio  = apvts.getRawParameterValue(ParamIDs::compRatio)->load();
        const float atk    = apvts.getRawParameterValue(ParamIDs::compAttack)->load();
        const float rel    = apvts.getRawParameterValue(ParamIDs::compRelease)->load();

        comp.setThreshold(thresh);
        comp.setRatio(ratio);
        comp.setAttack(atk);
        comp.setRelease(rel);

        // Gentle automatic makeup gain
        const float reductionEstDb = std::max(0.0f, (-thresh) * (1.0f - 1.0f / std::max(1.0f, ratio)) * 0.25f);
        makeupGain = juce::Decibels::decibelsToGain(std::min(reductionEstDb, 12.0f));
    }

    void CompressorPedal::process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo&)
    {
        if (bypassed)
            return;

        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        comp.process(context);
        buffer.applyGain(makeupGain);
    }

    // =========================================================================
    // 2. OverdrivePedal (OD-1)
    // =========================================================================
    void OverdrivePedal::prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        const size_t channels = std::max<size_t>(1, spec.numChannels);

        os2x = std::make_unique<juce::dsp::Oversampling<float>>(
            channels, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        os4x = std::make_unique<juce::dsp::Oversampling<float>>(
            channels, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);

        os2x->initProcessing(spec.maximumBlockSize);
        os4x->initProcessing(spec.maximumBlockSize);

        for (size_t ch = 0; ch < 2; ++ch)
        {
            preHp[ch].prepare(spec);
            postLp[ch].prepare(spec);
            preHp[ch].coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 160.0f);
            postLp[ch].coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, 3800.0f);
        }
        reset();
    }

    void OverdrivePedal::reset()
    {
        if (os2x) os2x->reset();
        if (os4x) os4x->reset();
        for (size_t ch = 0; ch < 2; ++ch)
        {
            preHp[ch].reset();
            postLp[ch].reset();
        }
    }

    void OverdrivePedal::updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo&)
    {
        bypassed = apvts.getRawParameterValue(ParamIDs::odBypass)->load() > 0.5f;
        drive    = apvts.getRawParameterValue(ParamIDs::odDrive)->load();
        tone     = apvts.getRawParameterValue(ParamIDs::odTone)->load();
        level    = apvts.getRawParameterValue(ParamIDs::odLevel)->load();

        const float cutoff = juce::jmap(tone, 0.0f, 1.0f, 1200.0f, 6500.0f);
        auto lpCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, cutoff);
        for (size_t ch = 0; ch < 2; ++ch)
            postLp[ch].coefficients = lpCoeffs;
    }

    void OverdrivePedal::process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx)
    {
        if (bypassed)
            return;

        const int numChannels = std::min(2, buffer.getNumChannels());
        const int numSamples  = buffer.getNumSamples();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
                data[i] = preHp[static_cast<size_t>(ch)].processSample(data[i]);
        }

        auto* os = (ctx.oversamplingIndex == 0) ? os2x.get() : os4x.get();
        juce::dsp::AudioBlock<float> block(buffer);
        auto osBlock = os->processSamplesUp(block);

        const float preGain = juce::jmap(drive, 0.0f, 1.0f, 1.5f, 22.0f);
        const size_t osChannels = osBlock.getNumChannels();
        const size_t osSamples  = osBlock.getNumSamples();

        for (size_t ch = 0; ch < osChannels; ++ch)
        {
            float* data = osBlock.getChannelPointer(ch);
            for (size_t i = 0; i < osSamples; ++i)
                data[i] = asymmetricClip(data[i] * preGain);
        }

        os->processSamplesDown(block);

        const float outGain = juce::jmap(level, 0.0f, 1.0f, 0.0f, 2.2f);
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
                data[i] = postLp[static_cast<size_t>(ch)].processSample(data[i]) * outGain;
        }
    }

    // =========================================================================
    // 3. TubeScreamerPedal (TS808)
    // =========================================================================
    void TubeScreamerPedal::prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        const size_t channels = std::max<size_t>(1, spec.numChannels);

        os2x = std::make_unique<juce::dsp::Oversampling<float>>(
            channels, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        os4x = std::make_unique<juce::dsp::Oversampling<float>>(
            channels, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);

        os2x->initProcessing(spec.maximumBlockSize);
        os4x->initProcessing(spec.maximumBlockSize);

        for (size_t ch = 0; ch < 2; ++ch)
        {
            midHumpHp[ch].prepare(spec);
            toneLp[ch].prepare(spec);
            // Iconic TS808 ~720 Hz pre-clipping high-pass (mixed with dry clean path in real circuit)
            midHumpHp[ch].coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 720.0f, 0.707f);
            toneLp[ch].coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, 3200.0f);
        }
        reset();
    }

    void TubeScreamerPedal::reset()
    {
        if (os2x) os2x->reset();
        if (os4x) os4x->reset();
        for (size_t ch = 0; ch < 2; ++ch)
        {
            midHumpHp[ch].reset();
            toneLp[ch].reset();
        }
    }

    void TubeScreamerPedal::updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo&)
    {
        bypassed = apvts.getRawParameterValue(ParamIDs::tsBypass)->load() > 0.5f;
        drive    = apvts.getRawParameterValue(ParamIDs::tsDrive)->load();
        tone     = apvts.getRawParameterValue(ParamIDs::tsTone)->load();
        level    = apvts.getRawParameterValue(ParamIDs::tsLevel)->load();

        const float cutoff = juce::jmap(tone, 0.0f, 1.0f, 1000.0f, 5500.0f);
        auto lpCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, cutoff);
        for (size_t ch = 0; ch < 2; ++ch)
            toneLp[ch].coefficients = lpCoeffs;
    }

    void TubeScreamerPedal::process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx)
    {
        if (bypassed)
            return;

        const int numChannels = std::min(2, buffer.getNumChannels());
        const int numSamples  = buffer.getNumSamples();

        // Pre-emphasis: blend 25% dry lows + 75% 720 Hz high-passed signal (classic TS mid-push)
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
            {
                const float dry = data[i];
                const float hp  = midHumpHp[static_cast<size_t>(ch)].processSample(dry);
                data[i] = dry * 0.25f + hp * 1.15f;
            }
        }

        auto* os = (ctx.oversamplingIndex == 0) ? os2x.get() : os4x.get();
        juce::dsp::AudioBlock<float> block(buffer);
        auto osBlock = os->processSamplesUp(block);

        const float preGain = juce::jmap(drive, 0.0f, 1.0f, 1.8f, 28.0f);
        const size_t osChannels = osBlock.getNumChannels();
        const size_t osSamples  = osBlock.getNumSamples();

        for (size_t ch = 0; ch < osChannels; ++ch)
        {
            float* data = osBlock.getChannelPointer(ch);
            for (size_t i = 0; i < osSamples; ++i)
                data[i] = symmetricTubeScreamerClip(data[i] * preGain);
        }

        os->processSamplesDown(block);

        const float outGain = juce::jmap(level, 0.0f, 1.0f, 0.0f, 2.4f);
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
                data[i] = toneLp[static_cast<size_t>(ch)].processSample(data[i]) * outGain;
        }
    }

    void DistortionPedal::prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        const size_t channels = std::max<size_t>(1, spec.numChannels);
        os2x = std::make_unique<juce::dsp::Oversampling<float>>(
            channels, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        os4x = std::make_unique<juce::dsp::Oversampling<float>>(
            channels, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        os2x->initProcessing(spec.maximumBlockSize);
        os4x->initProcessing(spec.maximumBlockSize);
        smoothedGain.reset(sampleRate * 4.0, 0.015);
        smoothedLevel.reset(sampleRate, 0.015);
        smoothedGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(6.0f));
        smoothedLevel.setCurrentAndTargetValue(0.96f);
        reset();
    }

    void DistortionPedal::reset()
    {
        if (os2x) os2x->reset();
        if (os4x) os4x->reset();
        hpInput.fill(0.0f);
        hpOutput.fill(0.0f);
        gainLpState.fill(0.0f);
        toneLpState.fill(0.0f);
    }

    void DistortionPedal::updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo&)
    {
        bypassed = apvts.getRawParameterValue(ParamIDs::distBypass)->load() > 0.5f;
        const float gain = apvts.getRawParameterValue(ParamIDs::distGain)->load();
        filter = apvts.getRawParameterValue(ParamIDs::distFilter)->load();
        const float level = apvts.getRawParameterValue(ParamIDs::distLevel)->load();
        const float gainDb = juce::jmap(gain, 0.0f, 1.0f, 6.0f, 60.0f);
        smoothedGain.setTargetValue(juce::Decibels::decibelsToGain(gainDb));
        smoothedLevel.setTargetValue(juce::jmap(level, 0.0f, 1.0f, 0.0f, 1.6f));
    }

    void DistortionPedal::process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx)
    {
        if (bypassed)
            return;

        const int numChannels = std::min(2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();
        if (numChannels == 0 || numSamples == 0)
            return;

        auto* os = (ctx.oversamplingIndex == 0) ? os2x.get() : os4x.get();
        juce::dsp::AudioBlock<float> block(buffer);
        auto osBlock = os->processSamplesUp(block);
        const float osRate = static_cast<float>(sampleRate * (ctx.oversamplingIndex == 0 ? 2.0 : 4.0));
        const float hpPole = std::exp(-juce::MathConstants<float>::twoPi * 60.0f / osRate);

        // El filtro de entrada elimina graves antes de amplificar, como en una etapa real de guitarra.
        for (size_t i = 0; i < osBlock.getNumSamples(); ++i)
        {
            const float gain = smoothedGain.getNextValue();
            const float cutoff = juce::jlimit(3000.0f, 20000.0f, 1000000.0f / gain);
            const float lpAmount = 1.0f - std::exp(-juce::MathConstants<float>::twoPi * cutoff / osRate);
            for (size_t ch = 0; ch < osBlock.getNumChannels(); ++ch)
            {
                float* data = osBlock.getChannelPointer(ch);
                const float input = data[i];
                const float hp = hpPole * (hpOutput[ch] + input - hpInput[ch]);
                hpInput[ch] = input;
                hpOutput[ch] = hp;
                const float prefiltered = gainLpState[ch] + lpAmount * (hp * gain - gainLpState[ch]);
                gainLpState[ch] = prefiltered;
                const float magnitude = std::abs(prefiltered);
                // Esta curva conserva pendiente unitaria en cero y comprime gradualmente los picos.
                data[i] = prefiltered / std::pow(1.0f + std::pow(magnitude, 2.5f), 0.4f);
            }
        }

        os->processSamplesDown(block);
        const float toneCutoff = 12000.0f * std::pow(600.0f / 12000.0f, filter);
        const float toneAmount = 1.0f - std::exp(-juce::MathConstants<float>::twoPi * toneCutoff
                                                  / static_cast<float>(sampleRate));
        for (int i = 0; i < numSamples; ++i)
        {
            const float level = smoothedLevel.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
            {
                float& state = toneLpState[static_cast<size_t>(ch)];
                const float input = buffer.getSample(ch, i);
                state += toneAmount * (input - state);
                buffer.setSample(ch, i, state * level);
            }
        }
    }

    // =========================================================================
    // 4. WahPedal
    // =========================================================================
    void WahPedal::prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        attackCoefficient = std::exp(-1.0f / (0.003f * static_cast<float>(sampleRate)));
        releaseCoefficient = std::exp(-1.0f / (0.140f * static_cast<float>(sampleRate)));
        envelope = 0.0f;
        currentCenterFrequency.store(300.0f, std::memory_order_relaxed);
        for (size_t ch = 0; ch < 2; ++ch)
        {
            bpFilter[ch].prepare(spec);
            bpFilter[ch].setType(juce::dsp::StateVariableTPTFilterType::bandpass);
        }
        reset();
    }

    void WahPedal::reset()
    {
        envelope = 0.0f;
        currentCenterFrequency.store(300.0f, std::memory_order_relaxed);
        for (size_t ch = 0; ch < 2; ++ch)
            bpFilter[ch].reset();
    }

    void WahPedal::updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo&)
    {
        bypassed = apvts.getRawParameterValue(ParamIDs::wahBypass)->load() > 0.5f;
        position = apvts.getRawParameterValue(ParamIDs::wahPosition)->load();
        sensitivity = apvts.getRawParameterValue(ParamIDs::wahSens)->load();
        qVal     = apvts.getRawParameterValue(ParamIDs::wahQ)->load();
        mix      = apvts.getRawParameterValue(ParamIDs::wahMix)->load();
    }

    void WahPedal::process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo&)
    {
        if (bypassed)
            return;

        const int numChannels = std::min(2, buffer.getNumChannels());
        const int numSamples  = buffer.getNumSamples();

        float centerFrequency = currentCenterFrequency.load(std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            float mono = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
                mono += buffer.getSample(ch, i);
            mono = std::abs(mono / static_cast<float>(numChannels));
            // La envolvente sube rápido y cae despacio para seguir el ataque sin vibrar entre notas.
            const float coefficient = mono > envelope ? attackCoefficient : releaseCoefficient;
            envelope = coefficient * envelope + (1.0f - coefficient) * mono;
            const float envDb = juce::Decibels::gainToDecibels(envelope, -80.0f);
            const float envNorm = juce::jlimit(0.0f, 1.0f, (envDb + 50.0f) / 40.0f);
            const float sweep = juce::jlimit(0.0f, 1.0f, position + sensitivity * envNorm);
            centerFrequency = 300.0f * std::pow(3000.0f / 300.0f, sweep);
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& f = bpFilter[static_cast<size_t>(ch)];
                f.setCutoffFrequency(centerFrequency);
                f.setResonance(qVal);
                const float dry = buffer.getSample(ch, i);
                const float wet = f.processSample(0, dry) * 2.2f + dry * 0.2f;
                buffer.setSample(ch, i, dry * (1.0f - mix) + wet * mix);
            }
        }
        currentCenterFrequency.store(centerFrequency, std::memory_order_relaxed);
    }

    // =========================================================================
    // 5. ChorusPedal
    // =========================================================================
    void ChorusPedal::prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        const int maxDelaySamples = static_cast<int>(sampleRate * 0.06) + 16;
        for (size_t ch = 0; ch < 2; ++ch)
        {
            delayLines[ch].setMaximumDelayInSamples(maxDelaySamples);
            delayLines[ch].prepare(spec);
        }
        reset();
    }

    void ChorusPedal::reset()
    {
        lfoPhase = 0.0f;
        for (size_t ch = 0; ch < 2; ++ch)
            delayLines[ch].reset();
    }

    void ChorusPedal::updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo&)
    {
        bypassed = apvts.getRawParameterValue(ParamIDs::chorusBypass)->load() > 0.5f;
        rate     = apvts.getRawParameterValue(ParamIDs::chorusRate)->load();
        depth    = apvts.getRawParameterValue(ParamIDs::chorusDepth)->load();
        mix      = apvts.getRawParameterValue(ParamIDs::chorusMix)->load();
    }

    void ChorusPedal::process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo&)
    {
        if (bypassed)
            return;

        const int numChannels = std::min(2, buffer.getNumChannels());
        const int numSamples  = buffer.getNumSamples();
        const float phaseInc  = juce::MathConstants<float>::twoPi * rate / static_cast<float>(sampleRate);
        const float baseMs    = 9.0f;
        const float sweepMs   = 6.0f * depth;

        for (int i = 0; i < numSamples; ++i)
        {
            lfoPhase += phaseInc;
            if (lfoPhase >= juce::MathConstants<float>::twoPi)
                lfoPhase -= juce::MathConstants<float>::twoPi;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float phaseOffset = (ch == 1) ? juce::MathConstants<float>::halfPi : 0.0f;
                const float lfo = 0.5f * (1.0f + std::sin(lfoPhase + phaseOffset));
                const float delaySamples = (baseMs + sweepMs * lfo) * 0.001f * static_cast<float>(sampleRate);

                auto& dl = delayLines[static_cast<size_t>(ch)];
                const float dry = buffer.getSample(ch, i);
                dl.pushSample(0, dry);
                const float wet = dl.popSample(0, delaySamples);
                buffer.setSample(ch, i, dry * (1.0f - mix) + wet * mix);
            }
        }
    }

    // =========================================================================
    // 6. DelayPedal (with host tempo sync)
    // =========================================================================
    void DelayPedal::prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        const int maxSamples = static_cast<int>(sampleRate * 2.5) + 64;
        smoothedDelaySamples.reset(sampleRate, 0.04);
        smoothedDelaySamples.setCurrentAndTargetValue(static_cast<float>(sampleRate * 0.38));

        for (size_t ch = 0; ch < 2; ++ch)
        {
            delayLines[ch].setMaximumDelayInSamples(maxSamples);
            delayLines[ch].prepare(spec);
            feedbackLp[ch].prepare(spec);
            feedbackLp[ch].coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, 4500.0f);
        }
        reset();
    }

    void DelayPedal::reset()
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            delayLines[ch].reset();
            feedbackLp[ch].reset();
        }
    }

    void DelayPedal::updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo& ctx)
    {
        bypassed = apvts.getRawParameterValue(ParamIDs::delayBypass)->load() > 0.5f;
        timeMs   = apvts.getRawParameterValue(ParamIDs::delayTime)->load();
        feedback = apvts.getRawParameterValue(ParamIDs::delayFeedback)->load();
        mix      = apvts.getRawParameterValue(ParamIDs::delayMix)->load();
        sync     = apvts.getRawParameterValue(ParamIDs::delaySync)->load() > 0.5f;
        division = static_cast<int>(apvts.getRawParameterValue(ParamIDs::delayDivision)->load());

        float effectiveMs = timeMs;
        if (sync && ctx.bpm > 20.0)
        {
            const double beatMs = 60000.0 / ctx.bpm;
            static constexpr double kMult[5] = { 2.0, 1.0, 0.75, 0.5, 0.25 }; // 1/2, 1/4, 1/8D, 1/8, 1/16
            const int idx = juce::jlimit(0, 4, division);
            effectiveMs = static_cast<float>(juce::jlimit(20.0, 2000.0, beatMs * kMult[idx]));
        }

        smoothedDelaySamples.setTargetValue(effectiveMs * 0.001f * static_cast<float>(sampleRate));
    }

    void DelayPedal::process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo&)
    {
        if (bypassed)
            return;

        const int numChannels = std::min(2, buffer.getNumChannels());
        const int numSamples  = buffer.getNumSamples();

        for (int i = 0; i < numSamples; ++i)
        {
            const float delaySamp = smoothedDelaySamples.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& dl = delayLines[static_cast<size_t>(ch)];
                const float dry = buffer.getSample(ch, i);
                const float delayed = dl.popSample(0, delaySamp);
                const float fbSignal = feedbackLp[static_cast<size_t>(ch)].processSample(delayed);
                dl.pushSample(0, dry + fbSignal * feedback);
                buffer.setSample(ch, i, dry * (1.0f - mix * 0.5f) + delayed * mix);
            }
        }
    }

    // =========================================================================
    // 7. ReverbPedal
    // =========================================================================
    void ReverbPedal::prepare(const juce::dsp::ProcessSpec& spec)
    {
        reverb.prepare(spec);
        reset();
    }

    void ReverbPedal::reset()
    {
        reverb.reset();
    }

    void ReverbPedal::updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo&)
    {
        bypassed        = apvts.getRawParameterValue(ParamIDs::reverbBypass)->load() > 0.5f;
        params.roomSize = apvts.getRawParameterValue(ParamIDs::reverbSize)->load();
        params.damping  = apvts.getRawParameterValue(ParamIDs::reverbDamping)->load();
        const float mix = apvts.getRawParameterValue(ParamIDs::reverbMix)->load();
        params.wetLevel = mix;
        params.dryLevel = 1.0f - mix * 0.5f;
        params.width    = 1.0f;
        params.freezeMode = 0.0f;
        reverb.setParameters(params);
    }

    void ReverbPedal::process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo&)
    {
        if (bypassed)
            return;

        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        reverb.process(context);
    }

    // =========================================================================
    // 8. FreezePedal (Granular Overlap-Add Crossfaded Loop)
    // =========================================================================
    void FreezePedal::prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        grainLen = std::max(2048, static_cast<int>(sampleRate * 0.18)); // ~180 ms grain
        for (size_t ch = 0; ch < 2; ++ch)
        {
            captureRing[ch].assign(static_cast<size_t>(grainLen), 0.0f);
            frozenGrain[ch].assign(static_cast<size_t>(grainLen), 0.0f);
        }
        reset();
    }

    void FreezePedal::reset()
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            std::fill(captureRing[ch].begin(), captureRing[ch].end(), 0.0f);
            std::fill(frozenGrain[ch].begin(), frozenGrain[ch].end(), 0.0f);
        }
        ringWritePos = 0;
        grainReadPos = 0;
        freezeEnv = 0.0f;
        wasHolding = false;
    }

    void FreezePedal::updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo&)
    {
        bypassed = apvts.getRawParameterValue(ParamIDs::freezeBypass)->load() > 0.5f;
        hold     = apvts.getRawParameterValue(ParamIDs::freezeHold)->load() > 0.5f;
        mix      = apvts.getRawParameterValue(ParamIDs::freezeMix)->load();
        decay    = apvts.getRawParameterValue(ParamIDs::freezeDecay)->load();
    }

    void FreezePedal::process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo&)
    {
        if (bypassed)
        {
            wasHolding = false;
            freezeEnv = 0.0f;
            return;
        }

        const int numChannels = std::min(2, buffer.getNumChannels());
        const int numSamples  = buffer.getNumSamples();
        const int halfGrain   = grainLen / 2;

        // Rising edge of Hold: snapshot the most recent grainLen samples
        if (hold && !wasHolding)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                for (int i = 0; i < grainLen; ++i)
                {
                    const int srcIdx = (ringWritePos + i) % grainLen;
                    frozenGrain[static_cast<size_t>(ch)][static_cast<size_t>(i)] =
                        captureRing[static_cast<size_t>(ch)][static_cast<size_t>(srcIdx)];
                }
            }
            grainReadPos = 0;
        }
        wasHolding = hold;

        const float attackStep  = 1.0f / std::max(1.0f, static_cast<float>(sampleRate) * 0.04f);
        const float releaseStep = 1.0f / std::max(1.0f, static_cast<float>(sampleRate) * juce::jmap(decay, 0.0f, 1.0f, 0.08f, 1.8f));

        for (int i = 0; i < numSamples; ++i)
        {
            if (hold)
                freezeEnv = std::min(1.0f, freezeEnv + attackStep);
            else
                freezeEnv = std::max(0.0f, freezeEnv - releaseStep);

            // Dual-pointer overlap-add with Hann window for seamless glitch-free sustain
            const int posA = grainReadPos;
            const int posB = (grainReadPos + halfGrain) % grainLen;

            const float normA = static_cast<float>(posA) / static_cast<float>(grainLen);
            const float normB = static_cast<float>(posB) / static_cast<float>(grainLen);
            const float winA  = 0.5f * (1.0f - std::cos(juce::MathConstants<float>::twoPi * normA));
            const float winB  = 0.5f * (1.0f - std::cos(juce::MathConstants<float>::twoPi * normB));

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float dry = buffer.getSample(ch, i);
                captureRing[static_cast<size_t>(ch)][static_cast<size_t>(ringWritePos)] = dry;

                if (freezeEnv > 1e-5f)
                {
                    const auto& grain = frozenGrain[static_cast<size_t>(ch)];
                    const float frozen = grain[static_cast<size_t>(posA)] * winA
                                       + grain[static_cast<size_t>(posB)] * winB;
                    buffer.setSample(ch, i, dry + frozen * freezeEnv * mix);
                }
            }

            ringWritePos = (ringWritePos + 1) % grainLen;
            grainReadPos = (grainReadPos + 1) % grainLen;
        }
    }

    // =========================================================================
    // 9. DoublerLooperPedal
    // =========================================================================
    void DoublerLooperPedal::prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        const int maxDoublerSamples = static_cast<int>(sampleRate * 0.06) + 16;
        rightDelay.setMaximumDelayInSamples(maxDoublerSamples);
        rightDelay.prepare(spec);

        maxLoopSamples = static_cast<int>(sampleRate * 30.0); // 30 seconds max loop
        for (size_t ch = 0; ch < 2; ++ch)
            loopBuffer[ch].assign(static_cast<size_t>(maxLoopSamples), 0.0f);

        reset();
    }

    void DoublerLooperPedal::reset()
    {
        rightDelay.reset();
        modPhase = 0.0f;
        loopLength = 0;
        loopPos = 0;
        prevLooperMode = 0;
    }

    void DoublerLooperPedal::updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo&)
    {
        bypassed    = apvts.getRawParameterValue(ParamIDs::doublerBypass)->load() > 0.5f;
        spreadMs    = apvts.getRawParameterValue(ParamIDs::doublerSpread)->load();
        doublerMix  = apvts.getRawParameterValue(ParamIDs::doublerMix)->load();
        looperMode  = static_cast<int>(apvts.getRawParameterValue(ParamIDs::looperState)->load());
        looperLevel = apvts.getRawParameterValue(ParamIDs::looperLevel)->load();
    }

    void DoublerLooperPedal::process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo&)
    {
        if (clearRequested.exchange(false, std::memory_order_relaxed))
        {
            loopLength = 0;
            loopPos = 0;
        }

        if (bypassed)
            return;

        const int numChannels = buffer.getNumChannels();
        const int numSamples  = buffer.getNumSamples();
        if (numChannels == 0 || numSamples == 0)
            return;

        // Handle looper state transitions
        if (looperMode != prevLooperMode)
        {
            if (looperMode == 1) // Start Record
            {
                loopLength = 0;
                loopPos = 0;
            }
            else if (prevLooperMode == 1 && (looperMode == 2 || looperMode == 3))
            {
                loopPos = 0;
            }
            prevLooperMode = looperMode;
        }

        const float modInc = juce::MathConstants<float>::twoPi * 0.45f / static_cast<float>(sampleRate);

        for (int i = 0; i < numSamples; ++i)
        {
            // Stereo ADT Doubler (delays right channel with subtle pitch modulation)
            modPhase += modInc;
            if (modPhase >= juce::MathConstants<float>::twoPi)
                modPhase -= juce::MathConstants<float>::twoPi;

            const float lIn = buffer.getSample(0, i);
            const float rIn = (numChannels > 1) ? buffer.getSample(1, i) : lIn;

            const float delayMs = spreadMs + 1.2f * std::sin(modPhase);
            const float delaySamples = delayMs * 0.001f * static_cast<float>(sampleRate);
            rightDelay.pushSample(0, rIn);
            const float doubled = rightDelay.popSample(0, delaySamples);

            float outL = lIn;
            float outR = rIn * (1.0f - doublerMix) + doubled * doublerMix;

            // Basic Looper
            if (looperMode == 1) // Record
            {
                if (loopLength < maxLoopSamples)
                {
                    loopBuffer[0][static_cast<size_t>(loopLength)] = outL;
                    loopBuffer[1][static_cast<size_t>(loopLength)] = outR;
                    ++loopLength;
                }
            }
            else if (looperMode == 2 && loopLength > 0) // Play
            {
                outL += loopBuffer[0][static_cast<size_t>(loopPos)] * looperLevel;
                outR += loopBuffer[1][static_cast<size_t>(loopPos)] * looperLevel;
                loopPos = (loopPos + 1) % loopLength;
            }
            else if (looperMode == 3 && loopLength > 0) // Overdub
            {
                const float prevL = loopBuffer[0][static_cast<size_t>(loopPos)];
                const float prevR = loopBuffer[1][static_cast<size_t>(loopPos)];
                loopBuffer[0][static_cast<size_t>(loopPos)] = juce::jlimit(-1.5f, 1.5f, prevL * 0.96f + outL);
                loopBuffer[1][static_cast<size_t>(loopPos)] = juce::jlimit(-1.5f, 1.5f, prevR * 0.96f + outR);
                outL += prevL * looperLevel;
                outR += prevR * looperLevel;
                loopPos = (loopPos + 1) % loopLength;
            }

            buffer.setSample(0, i, outL);
            if (numChannels > 1)
                buffer.setSample(1, i, outR);
        }
    }
}
