#include "CabinetNode.h"
#include "../State/ParameterIDs.h"
#include <cmath>

namespace ToneForge
{
    void CabinetNode::prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        convA.prepare(spec);
        convB.prepare(spec);
        scratchB.setSize(static_cast<int>(std::max<uint32_t>(2, spec.numChannels)),
                         static_cast<int>(std::max<uint32_t>(512, spec.maximumBlockSize)));

        for (size_t ch = 0; ch < 2; ++ch)
        {
            positionFilter[ch].prepare(spec);
            positionFilter[ch].coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, 6500.0f);
        }

        // Load initial embedded IRs
        currentIrA = -1;
        currentIrB = -1;
        loadEmbeddedIr(0, 0);
        loadEmbeddedIr(1, 1);
        currentIrA = 0;
        currentIrB = 1;
        reset();
    }

    void CabinetNode::reset()
    {
        convA.reset();
        convB.reset();
        for (size_t ch = 0; ch < 2; ++ch)
            positionFilter[ch].reset();
    }

    void CabinetNode::updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo&)
    {
        bypassed    = apvts.getRawParameterValue(ParamIDs::cabBypass)->load() > 0.5f;
        micMix      = apvts.getRawParameterValue(ParamIDs::cabMicMix)->load();
        micPosition = apvts.getRawParameterValue(ParamIDs::cabMicPosition)->load();

        const int irA = static_cast<int>(apvts.getRawParameterValue(ParamIDs::cabIrA)->load());
        const int irB = static_cast<int>(apvts.getRawParameterValue(ParamIDs::cabIrB)->load());

        if (irA != currentIrA)
        {
            currentIrA = irA;
            if (irA < 3)
                loadEmbeddedIr(0, irA);
        }

        if (irB != currentIrB)
        {
            currentIrB = irB;
            if (irB < 3)
                loadEmbeddedIr(1, irB);
        }

        // Mic position: 0.0 = on-axis cap (bright ~8 kHz), 1.0 = edge/off-axis (darker ~2.6 kHz)
        const float cutoff = juce::jmap(micPosition, 0.0f, 1.0f, 8200.0f, 2600.0f);
        auto lpC = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, cutoff);
        for (size_t ch = 0; ch < 2; ++ch)
            positionFilter[ch].coefficients = lpC;
    }

    void CabinetNode::process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo&)
    {
        if (bypassed)
            return;

        const int numChannels = buffer.getNumChannels();
        const int numSamples  = buffer.getNumSamples();
        if (numChannels == 0 || numSamples == 0)
            return;

        if (scratchB.getNumChannels() < numChannels || scratchB.getNumSamples() < numSamples)
            scratchB.setSize(numChannels, numSamples, false, false, true);

        for (int ch = 0; ch < numChannels; ++ch)
            scratchB.copyFrom(ch, 0, buffer, ch, 0, numSamples);

        juce::dsp::AudioBlock<float> blockA(buffer);
        juce::dsp::ProcessContextReplacing<float> ctxA(blockA);
        convA.process(ctxA);

        juce::dsp::AudioBlock<float> blockB(scratchB.getArrayOfWritePointers(),
                                            static_cast<size_t>(numChannels),
                                            static_cast<size_t>(numSamples));
        juce::dsp::ProcessContextReplacing<float> ctxB(blockB);
        convB.process(ctxB);

        const float gainA = std::cos(micMix * juce::MathConstants<float>::halfPi);
        const float gainB = std::sin(micMix * juce::MathConstants<float>::halfPi);

        const int stereoCh = std::min(2, numChannels);
        for (int ch = 0; ch < stereoCh; ++ch)
        {
            float* dst = buffer.getWritePointer(ch);
            const float* srcB = scratchB.getReadPointer(ch);
            auto& posF = positionFilter[static_cast<size_t>(ch)];
            for (int i = 0; i < numSamples; ++i)
            {
                const float mixed = dst[i] * gainA + srcB[i] * gainB;
                dst[i] = posF.processSample(mixed);
            }
        }
    }

    bool CabinetNode::loadCustomIr(int slot, const juce::File& wavFile, juce::String& errorOut)
    {
        if (slot < 0 || slot > 1)
            return false;
        if (!wavFile.existsAsFile())
        {
            errorOut = "IR file not found: " + wavFile.getFullPathName();
            return false;
        }

        auto& conv = (slot == 0) ? convA : convB;
        conv.loadImpulseResponse(wavFile,
                                 juce::dsp::Convolution::Stereo::yes,
                                 juce::dsp::Convolution::Trim::yes,
                                 0,
                                 juce::dsp::Convolution::Normalise::yes);

        {
            const juce::SpinLock::ScopedLockType lock(pathLock);
            customIrPaths[static_cast<size_t>(slot)] = wavFile.getFullPathName();
        }
        if (slot == 0) currentIrA = 3;
        else           currentIrB = 3;
        return true;
    }

    juce::String CabinetNode::getCustomIrPath(int slot) const
    {
        if (slot < 0 || slot > 1)
            return {};
        const juce::SpinLock::ScopedLockType lock(pathLock);
        return customIrPaths[static_cast<size_t>(slot)];
    }

    juce::String CabinetNode::getCustomIrName(int slot) const
    {
        const auto p = getCustomIrPath(slot);
        if (p.isEmpty())
            return "Load .wav IR";
        return juce::File(p).getFileName();
    }

    void CabinetNode::loadEmbeddedIr(int slot, int presetIndex)
    {
        auto irBuf = synthesizeCabinetIr(presetIndex, sampleRate);
        auto& conv = (slot == 0) ? convA : convB;
        conv.loadImpulseResponse(std::move(irBuf),
                                 sampleRate,
                                 juce::dsp::Convolution::Stereo::yes,
                                 juce::dsp::Convolution::Trim::no,
                                 juce::dsp::Convolution::Normalise::yes);
    }

    juce::AudioBuffer<float> CabinetNode::synthesizeCabinetIr(int presetIndex, double sr)
    {
        // Generate a realistic minimum-phase-like guitar cabinet impulse response
        // by passing a Dirac impulse through cascaded speaker/cabinet resonances + early reflections.
        constexpr int kLen = 1024;
        juce::AudioBuffer<float> ir(2, kLen);
        ir.clear();

        // Unit impulse + subtle cabinet box early reflections
        ir.setSample(0, 0, 1.0f);
        ir.setSample(1, 0, 1.0f);

        const int refl1 = std::min(kLen - 1, static_cast<int>(sr * 0.0014));
        const int refl2 = std::min(kLen - 1, static_cast<int>(sr * 0.0029));
        const int refl3 = std::min(kLen - 1, static_cast<int>(sr * 0.0051));

        ir.addSample(0, refl1, -0.22f);
        ir.addSample(1, refl1, -0.18f);
        ir.addSample(0, refl2,  0.14f);
        ir.addSample(1, refl2,  0.16f);
        ir.addSample(0, refl3, -0.07f);
        ir.addSample(1, refl3, -0.08f);

        // Cabinet voicing parameters
        float hpFreq = 85.0f;
        float lpFreq = 5000.0f;
        float resLowFreq = 110.0f, resLowGainDb = 4.5f;
        float resMidFreq = 2200.0f, resMidGainDb = 5.0f;
        float notchFreq  = 4100.0f, notchGainDb  = -5.0f;

        if (presetIndex == 0) // 4x12 V30 (SM57)
        {
            hpFreq = 92.0f;  lpFreq = 5200.0f;
            resLowFreq = 115.0f; resLowGainDb = 4.0f;
            resMidFreq = 2350.0f; resMidGainDb = 5.5f;
            notchFreq  = 4200.0f; notchGainDb  = -6.0f;
        }
        else if (presetIndex == 1) // 4x12 Greenback (U87 Condenser)
        {
            hpFreq = 78.0f;  lpFreq = 6200.0f;
            resLowFreq = 128.0f; resLowGainDb = 3.5f;
            resMidFreq = 1450.0f; resMidGainDb = 3.5f;
            notchFreq  = 3400.0f; notchGainDb  = -3.5f;
        }
        else // 2x12 Jazz Open-Back (Ribbon 121)
        {
            hpFreq = 70.0f;  lpFreq = 4600.0f;
            resLowFreq = 100.0f; resLowGainDb = 2.5f;
            resMidFreq = 1100.0f; resMidGainDb = 1.8f;
            notchFreq  = 3800.0f; notchGainDb  = -4.0f;
        }

        juce::dsp::ProcessSpec spec { sr, static_cast<uint32_t>(kLen), 1 };
        juce::dsp::IIR::Filter<float> hp, lp1, lp2, lowRes, midRes, notch;
        hp.prepare(spec); lp1.prepare(spec); lp2.prepare(spec);
        lowRes.prepare(spec); midRes.prepare(spec); notch.prepare(spec);

        hp.coefficients     = juce::dsp::IIR::Coefficients<float>::makeHighPass(sr, hpFreq, 0.85f);
        lp1.coefficients    = juce::dsp::IIR::Coefficients<float>::makeLowPass(sr, lpFreq, 0.8f);
        lp2.coefficients    = juce::dsp::IIR::Coefficients<float>::makeLowPass(sr, lpFreq * 1.15f, 0.707f);
        lowRes.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, resLowFreq, 1.8f, juce::Decibels::decibelsToGain(resLowGainDb));
        midRes.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, resMidFreq, 1.4f, juce::Decibels::decibelsToGain(resMidGainDb));
        notch.coefficients  = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, notchFreq, 2.5f, juce::Decibels::decibelsToGain(notchGainDb));

        for (int ch = 0; ch < 2; ++ch)
        {
            hp.reset(); lp1.reset(); lp2.reset();
            lowRes.reset(); midRes.reset(); notch.reset();

            float* data = ir.getWritePointer(ch);
            for (int i = 0; i < kLen; ++i)
            {
                float s = data[i];
                s = hp.processSample(s);
                s = lowRes.processSample(s);
                s = midRes.processSample(s);
                s = notch.processSample(s);
                s = lp1.processSample(s);
                s = lp2.processSample(s);
                // Smooth exponential tail window to prevent truncation click
                const float env = std::exp(-5.0f * static_cast<float>(i) / static_cast<float>(kLen));
                data[i] = s * env;
            }
        }

        return ir;
    }
}
