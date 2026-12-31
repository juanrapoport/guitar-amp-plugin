#include "AmpNode.h"
#include "../State/ParameterIDs.h"
#include <cmath>
#include <algorithm>

namespace ToneForge
{
    namespace
    {
        inline float waveshapeJazzChorus(float x, float drive) noexcept
        {
            const float g = juce::jmap(drive, 0.0f, 1.0f, 0.8f, 3.2f);
            const float s = x * g;
            // Clean solid-state headroom with gentle peak rounding
            return s / (1.0f + 0.12f * std::abs(s));
        }

    }

    void AmpNode::prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        maxBlockSize = std::max(256, static_cast<int>(spec.maximumBlockSize));
        const size_t channels = std::max<size_t>(1, spec.numChannels);

        os2x = std::make_unique<juce::dsp::Oversampling<float>>(
            channels, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        os4x = std::make_unique<juce::dsp::Oversampling<float>>(
            channels, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        os2x->initProcessing(static_cast<size_t>(maxBlockSize));
        os4x->initProcessing(static_cast<size_t>(maxBlockSize));
        tubeModelOsFactor = -1;

        const int jcMaxDelay = static_cast<int>(sampleRate * 0.04) + 16;
        for (size_t ch = 0; ch < 2; ++ch)
        {
            preShapeFilter[ch].prepare(spec);
            bassFilter[ch].prepare(spec);
            midFilter[ch].prepare(spec);
            trebleFilter[ch].prepare(spec);
            presenceFilter[ch].prepare(spec);
            dcBlocker[ch].prepare(spec);
            dcBlocker[ch].coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 28.0f);

            jcDelay[ch].setMaximumDelayInSamples(jcMaxDelay);
            jcDelay[ch].prepare(spec);
        }

        namInBuf.assign(static_cast<size_t>(maxBlockSize), 0.0);
        namOutBuf.assign(static_cast<size_t>(maxBlockSize), 0.0);

        {
            const juce::SpinLock::ScopedLockType lock(namLock);
            if (namModel)
                namModel->Reset(sampleRate, maxBlockSize);
        }

        if (modelIndex == NAMModel || modelIndex == JazzChorus)
            updateToneStack();
        reset();
    }

    void AmpNode::reset()
    {
        if (os2x) os2x->reset();
        if (os4x) os4x->reset();
        tubeAmpModel.reset();
        jcLfoPhase = 0.0f;

        for (size_t ch = 0; ch < 2; ++ch)
        {
            preShapeFilter[ch].reset();
            bassFilter[ch].reset();
            midFilter[ch].reset();
            trebleFilter[ch].reset();
            presenceFilter[ch].reset();
            dcBlocker[ch].reset();
            jcDelay[ch].reset();
        }
    }

    void AmpNode::updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo&)
    {
        bypassed        = apvts.getRawParameterValue(ParamIDs::ampBypass)->load() > 0.5f;
        modelIndex      = static_cast<int>(apvts.getRawParameterValue(ParamIDs::ampModel)->load());
        gain            = apvts.getRawParameterValue(ParamIDs::ampGain)->load();
        bass            = apvts.getRawParameterValue(ParamIDs::ampBass)->load();
        mid             = apvts.getRawParameterValue(ParamIDs::ampMid)->load();
        treble          = apvts.getRawParameterValue(ParamIDs::ampTreble)->load();
        presence        = apvts.getRawParameterValue(ParamIDs::ampPresence)->load();
        master          = apvts.getRawParameterValue(ParamIDs::ampMaster)->load();
        jcChorusEnabled = apvts.getRawParameterValue(ParamIDs::ampJcChorus)->load() > 0.5f;

        if (modelIndex == NAMModel || modelIndex == JazzChorus)
            updateToneStack();
    }

    void AmpNode::updateToneStack()
    {
        // Map 0..1 controls to dB with model-specific voicings
        float bassDb     = juce::jmap(bass, 0.0f, 1.0f, -10.0f, 10.0f);
        float midDb      = juce::jmap(mid, 0.0f, 1.0f, -10.0f, 10.0f);
        float trebleDb   = juce::jmap(treble, 0.0f, 1.0f, -10.0f, 10.0f);
        float presenceDb = juce::jmap(presence, 0.0f, 1.0f, -8.0f, 10.0f);

        float preHpFreq  = 80.0f;
        float midFreq    = 750.0f;
        float trebleFreq = 3200.0f;

        if (modelIndex == JazzChorus)
        {
            preHpFreq  = 65.0f;
            trebleDb  += 2.5f;   // Bright crystalline JC sparkle
            midFreq    = 900.0f;
            trebleFreq = 4200.0f;
        }
        else if (modelIndex == EVH5150)
        {
            preHpFreq  = 115.0f; // Tight low-end pre-clipping
            midDb     += 1.8f;   // Punchy upper-mid grind
            midFreq    = 1100.0f;
            trebleFreq = 3400.0f;
        }
        else if (modelIndex == MesaDualRec)
        {
            preHpFreq  = 72.0f;
            bassDb    += 3.2f;   // Abundant Rectifier lows
            midDb     -= 3.5f;   // Signature mid scoop
            midFreq    = 650.0f;
            trebleFreq = 3000.0f;
        }

        auto preC  = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, preHpFreq);
        auto bC    = juce::dsp::IIR::Coefficients<float>::makeLowShelf(sampleRate, 110.0f, 0.707f, juce::Decibels::decibelsToGain(bassDb));
        auto mC    = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, midFreq, 1.1f, juce::Decibels::decibelsToGain(midDb));
        auto tC    = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sampleRate, trebleFreq, 0.707f, juce::Decibels::decibelsToGain(trebleDb));
        auto pC    = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sampleRate, 5200.0f, 0.707f, juce::Decibels::decibelsToGain(presenceDb));

        for (size_t ch = 0; ch < 2; ++ch)
        {
            preShapeFilter[ch].coefficients = preC;
            bassFilter[ch].coefficients     = bC;
            midFilter[ch].coefficients      = mC;
            trebleFilter[ch].coefficients   = tC;
            presenceFilter[ch].coefficients = pC;
        }
    }

    void AmpNode::process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx)
    {
        if (bypassed)
            return;

        if (modelIndex == NAMModel)
            processNam(buffer);
        else
            processInternalAmp(buffer, ctx);
    }

    void AmpNode::processNam(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = std::min(2, buffer.getNumChannels());
        const int numSamples  = buffer.getNumSamples();
        if (numChannels == 0 || numSamples == 0)
            return;

        const float inputDrive = juce::Decibels::decibelsToGain(juce::jmap(gain, 0.0f, 1.0f, -12.0f, 18.0f));
        const float outMaster  = juce::jmap(master, 0.0f, 1.0f, 0.0f, 2.0f);

        bool processedWithNam = false;
        {
            const juce::SpinLock::ScopedTryLockType tryLock(namLock);
            if (tryLock.isLocked() && namModel != nullptr && numSamples <= static_cast<int>(namInBuf.size()))
            {
                // Sum to mono for standard mono NAM capture
                for (int i = 0; i < numSamples; ++i)
                {
                    float mono = buffer.getSample(0, i);
                    if (numChannels > 1)
                        mono = 0.5f * (mono + buffer.getSample(1, i));
                    namInBuf[static_cast<size_t>(i)] = static_cast<NAM_SAMPLE>(mono * inputDrive);
                }

                NAM_SAMPLE* inPtr  = namInBuf.data();
                NAM_SAMPLE* outPtr = namOutBuf.data();
                namModel->process(&inPtr, &outPtr, numSamples);

                const float scale = static_cast<float>(namLoudnessGain) * outMaster;
                for (int i = 0; i < numSamples; ++i)
                {
                    const float y = static_cast<float>(namOutBuf[static_cast<size_t>(i)]) * scale;
                    for (int ch = 0; ch < numChannels; ++ch)
                        buffer.setSample(ch, i, y);
                }
                processedWithNam = true;
            }
        }

        if (!processedWithNam)
        {
            // Fallback clean pass-through with gain/master when no .nam file is loaded yet
            buffer.applyGain(inputDrive * outMaster * 0.5f);
        }

        // Apply tone stack post-shaping
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            const auto c = static_cast<size_t>(ch);
            for (int i = 0; i < numSamples; ++i)
            {
                float s = data[i];
                s = bassFilter[c].processSample(s);
                s = midFilter[c].processSample(s);
                s = trebleFilter[c].processSample(s);
                s = presenceFilter[c].processSample(s);
                s = dcBlocker[c].processSample(s);
                data[i] = s;
            }
        }
    }

    void AmpNode::processInternalAmp(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx)
    {
        const int numChannels = std::min(2, buffer.getNumChannels());
        const int numSamples  = buffer.getNumSamples();
        if (numChannels == 0 || numSamples == 0)
            return;

        if (modelIndex == EVH5150 || modelIndex == MesaDualRec)
        {
            const int factor = ctx.oversamplingIndex == 0 ? 2 : 4;
            if (tubeModelOsFactor != factor)
            {
                tubeAmpModel.prepare(sampleRate * static_cast<double>(factor), 2);
                tubeModelOsFactor = factor;
            }

            tubeAmpModel.setParameters(modelIndex == EVH5150 ? TubeAmpModel::EVH5150 : TubeAmpModel::MesaDualRec,
                                       gain, bass, mid, treble, presence, master);
            auto* ampOs = (factor == 2) ? os2x.get() : os4x.get();
            juce::dsp::AudioBlock<float> ampBlock(buffer);
            auto oversampledBlock = ampOs->processSamplesUp(ampBlock);
            tubeAmpModel.process(oversampledBlock);
            ampOs->processSamplesDown(ampBlock);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float* data = buffer.getWritePointer(ch);
                auto& blocker = dcBlocker[static_cast<size_t>(ch)];
                for (int i = 0; i < numSamples; ++i)
                    data[i] = blocker.processSample(data[i]);
            }
            return;
        }

        // Pre-shaping HPF
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
                data[i] = preShapeFilter[static_cast<size_t>(ch)].processSample(data[i]);
        }

        // Oversampled nonlinear amp stage
        auto* os = (ctx.oversamplingIndex == 0) ? os2x.get() : os4x.get();
        juce::dsp::AudioBlock<float> block(buffer);
        auto osBlock = os->processSamplesUp(block);

        const size_t osChannels = osBlock.getNumChannels();
        const size_t osSamples  = osBlock.getNumSamples();

        for (size_t ch = 0; ch < osChannels; ++ch)
        {
            float* data = osBlock.getChannelPointer(ch);
            if (modelIndex == JazzChorus)
            {
                for (size_t i = 0; i < osSamples; ++i)
                    data[i] = waveshapeJazzChorus(data[i], gain);
            }
        }

        os->processSamplesDown(block);

        // Tone stack + Master + DC blocker
        const float outMaster = juce::jmap(master, 0.0f, 1.0f, 0.0f, 1.8f);
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            const auto c = static_cast<size_t>(ch);
            for (int i = 0; i < numSamples; ++i)
            {
                float s = data[i];
                s = bassFilter[c].processSample(s);
                s = midFilter[c].processSample(s);
                s = trebleFilter[c].processSample(s);
                s = presenceFilter[c].processSample(s);
                s = dcBlocker[c].processSample(s) * outMaster;
                data[i] = s;
            }
        }

        // Optional built-in Jazz Chorus stereo chorus
        if (modelIndex == JazzChorus && jcChorusEnabled)
        {
            const float phaseInc = juce::MathConstants<float>::twoPi * 0.65f / static_cast<float>(sampleRate);
            for (int i = 0; i < numSamples; ++i)
            {
                jcLfoPhase += phaseInc;
                if (jcLfoPhase >= juce::MathConstants<float>::twoPi)
                    jcLfoPhase -= juce::MathConstants<float>::twoPi;

                for (int ch = 0; ch < numChannels; ++ch)
                {
                    const float lfo = 0.5f * (1.0f + std::sin(jcLfoPhase + (ch == 1 ? juce::MathConstants<float>::pi : 0.0f)));
                    const float delaySamples = (7.5f + 4.5f * lfo) * 0.001f * static_cast<float>(sampleRate);
                    auto& dl = jcDelay[static_cast<size_t>(ch)];
                    const float dry = buffer.getSample(ch, i);
                    dl.pushSample(0, dry);
                    const float wet = dl.popSample(0, delaySamples);
                    buffer.setSample(ch, i, dry * 0.65f + wet * 0.55f);
                }
            }
        }
    }

    bool AmpNode::loadNamModel(const juce::File& file, juce::String& errorOut)
    {
        if (!file.existsAsFile())
        {
            errorOut = "File does not exist: " + file.getFullPathName();
            return false;
        }

        try
        {
            auto newModel = nam::get_dsp(std::filesystem::path(file.getFullPathName().toStdString()));
            if (!newModel)
            {
                errorOut = "Failed to initialize NAM DSP model.";
                return false;
            }

            newModel->Reset(sampleRate, maxBlockSize);

            double loudnessScale = 1.0;
            if (newModel->HasLoudness())
            {
                // Normalize around -18 dB reference loudness
                const double loudnessDb = newModel->GetLoudness();
                loudnessScale = std::pow(10.0, (-18.0 - loudnessDb) / 20.0);
                loudnessScale = juce::jlimit(0.05, 8.0, loudnessScale);
            }

            {
                const juce::SpinLock::ScopedLockType lock(namLock);
                namModel = std::move(newModel);
                namLoudnessGain = loudnessScale;
                loadedNamPath = file.getFullPathName();
            }
            namModelLoaded.store(true, std::memory_order_relaxed);
            return true;
        }
        catch (const std::exception& e)
        {
            errorOut = e.what();
            return false;
        }
    }

    void AmpNode::clearNamModel()
    {
        const juce::SpinLock::ScopedLockType lock(namLock);
        namModel.reset();
        loadedNamPath.clear();
        namLoudnessGain = 1.0;
        namModelLoaded.store(false, std::memory_order_relaxed);
    }

    juce::String AmpNode::getLoadedNamPath() const
    {
        const juce::SpinLock::ScopedLockType lock(namLock);
        return loadedNamPath;
    }

    juce::String AmpNode::getLoadedNamName() const
    {
        const juce::SpinLock::ScopedLockType lock(namLock);
        if (loadedNamPath.isEmpty())
            return "No .nam loaded";
        return juce::File(loadedNamPath).getFileName();
    }
}
