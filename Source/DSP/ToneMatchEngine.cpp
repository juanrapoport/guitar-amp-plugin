#include "ToneMatchEngine.h"
#include "../State/ParameterIDs.h"
#include <cmath>
#include <algorithm>

namespace ToneForge
{
    ToneMatchEngine::ToneMatchEngine()
    {
        // Inicializamos el WaveShaper con una función por defecto (se reemplaza en process)
        waveShaper.functionToUse = [](float x) { return std::tanh(x); };
        learnedInputBandDb.fill(0.0f);
        learnedInputSpectrumDb.fill(-36.0f);
        liveInputSpectrumDb.fill(-60.0f);
    }

    void ToneMatchEngine::prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        const size_t channels = std::max<size_t>(1, spec.numChannels);

        compressor.prepare(spec);
        convolution.prepare(spec);

        os2x = std::make_unique<juce::dsp::Oversampling<float>>(
            channels, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        os4x = std::make_unique<juce::dsp::Oversampling<float>>(
            channels, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        os2x->initProcessing(spec.maximumBlockSize);
        os4x->initProcessing(spec.maximumBlockSize);

        for (size_t ch = 0; ch < 2; ++ch)
        {
            dcBlocker[ch].prepare(spec);
            dcBlocker[ch].coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 28.0f);

            for (size_t b = 0; b < ToneMatchProfile::kNumEqBands; ++b)
                eqBank[ch][b].prepare(spec);
        }

        // Si ya había un perfil cargado antes de prepareToPlay, recargamos su IR
        {
            const juce::SpinLock::ScopedLockType sl(dataLock);
            if (profile.valid && !profile.estimatedCabinetIr.empty())
                loadIrIntoConvolution(profile.estimatedCabinetIr, profile.irSampleRate);
        }

        updateMatchingEqCoefficients();
        reset();
    }

    void ToneMatchEngine::reset()
    {
        compressor.reset();
        convolution.reset();
        if (os2x) os2x->reset();
        if (os4x) os4x->reset();

        for (size_t ch = 0; ch < 2; ++ch)
        {
            dcBlocker[ch].reset();
            for (size_t b = 0; b < ToneMatchProfile::kNumEqBands; ++b)
                eqBank[ch][b].reset();
        }
        inputFifo.fill(0.0f);
        fifoWritePos = 0;
    }

    void ToneMatchEngine::updateParameters(juce::AudioProcessorValueTreeState& apvts, int oversamplingIndex)
    {
        currentOsIndex = oversamplingIndex;
        masterEnabled  = apvts.getRawParameterValue(ParamIDs::tmEnabled)->load() > 0.5f;
        matchAmount    = apvts.getRawParameterValue(ParamIDs::tmMatchAmount)->load();
        driveParam     = apvts.getRawParameterValue(ParamIDs::tmGain)->load();
        evenOddParam   = apvts.getRawParameterValue(ParamIDs::tmEvenOdd)->load();
        compAmount     = apvts.getRawParameterValue(ParamIDs::tmCompAmount)->load();

        compBypassed   = apvts.getRawParameterValue(ParamIDs::tmCompBypass)->load() > 0.5f;
        shaperBypassed = apvts.getRawParameterValue(ParamIDs::tmShaperBypass)->load() > 0.5f;
        eqBypassed     = apvts.getRawParameterValue(ParamIDs::tmEqBypass)->load() > 0.5f;
        cabBypassed    = apvts.getRawParameterValue(ParamIDs::tmCabBypass)->load() > 0.5f;

        // Ajustamos el compresor combinando la estimación del archivo con la perilla Comp Amount
        float baseThresh = -20.0f;
        float baseRatio  = 3.0f;
        {
            const juce::SpinLock::ScopedTryLockType sl(dataLock);
            if (sl.isLocked() && profile.valid)
            {
                baseThresh = profile.estimatedCompThreshDb;
                baseRatio  = profile.estimatedCompRatio;
            }
        }

        const float effThresh = juce::jlimit(-48.0f, -2.0f, juce::jmap(compAmount, 0.0f, 1.0f, -4.0f, baseThresh));
        const float effRatio  = juce::jlimit(1.0f, 12.0f,   juce::jmap(compAmount, 0.0f, 1.0f, 1.0f, baseRatio));
        compressor.setThreshold(effThresh);
        compressor.setRatio(effRatio);
        compressor.setAttack(8.0f);
        compressor.setRelease(90.0f);

        const float estReduction = std::max(0.0f, (-effThresh) * (1.0f - 1.0f / effRatio) * 0.22f);
        compMakeupGain = juce::Decibels::decibelsToGain(std::min(estReduction, 10.0f));

        updateMatchingEqCoefficients();
    }

    void ToneMatchEngine::process(juce::AudioBuffer<float>& buffer)
    {
        // Siempre alimentamos el analizador de entrada para que "Learn Input" y el espectro
        // en vivo funcionen incluso antes de activar el Tone Match!
        pushSamplesToInputAnalyzer(buffer);

        if (!masterEnabled)
            return;

        const int numChannels = std::min(2, buffer.getNumChannels());
        const int numSamples  = buffer.getNumSamples();
        if (numChannels == 0 || numSamples == 0)
            return;

        // ---------------------------------------------------------------------
        // ETAPA 1: Compresor (dinámica estimada por Crest Factor)
        // ---------------------------------------------------------------------
        if (!compBypassed && compAmount > 0.01f)
        {
            juce::dsp::AudioBlock<float> block(buffer);
            juce::dsp::ProcessContextReplacing<float> ctx(block);
            compressor.process(ctx);
            buffer.applyGain(compMakeupGain);
        }

        // ---------------------------------------------------------------------
        // ETAPA 2: WaveShaper con Oversampling 2x/4x (distorsión armónica)
        //
        // Combinamos:
        //   - tanh(g * x): genera armónicos IMPARES (clipping simétrico)
        //   - término cuadrático asimétrico (x^2): genera armónicos PARES
        // El oversampling sube la frecuencia de muestreo antes de la no-linealidad
        // para que los armónicos altos no reboten por encima de Nyquist (aliasing).
        // ---------------------------------------------------------------------
        if (!shaperBypassed && driveParam > 0.01f)
        {
            const float preGain = juce::jmap(driveParam, 0.0f, 1.0f, 1.0f, 18.0f);
            const float asym    = evenOddParam * 0.35f;

            waveShaper.functionToUse = [preGain, asym](float x) noexcept {
                const float driven = x * preGain;
                // Mezcla de saturación simétrica (tanh) + asimetría polinómica para armónicos pares
                const float sym  = std::tanh(driven);
                const float poly = std::tanh(driven + asym * driven * driven - 0.08f * driven * driven * driven);
                return (sym * (1.0f - asym) + poly * asym) * 0.85f;
            };

            auto* os = (currentOsIndex == 0) ? os2x.get() : os4x.get();
            juce::dsp::AudioBlock<float> block(buffer);
            auto osBlock = os->processSamplesUp(block);
            juce::dsp::ProcessContextReplacing<float> osCtx(osBlock);
            waveShaper.process(osCtx);
            os->processSamplesDown(block);

            // El término cuadrático (x^2) introduce un pequeño offset DC; lo eliminamos con HPF a 28 Hz
            for (int ch = 0; ch < numChannels; ++ch)
            {
                float* data = buffer.getWritePointer(ch);
                auto& dc = dcBlocker[static_cast<size_t>(ch)];
                for (int i = 0; i < numSamples; ++i)
                    data[i] = dc.processSample(data[i]);
            }
        }

        // ---------------------------------------------------------------------
        // ETAPA 3: EQ Matching de 10 bandas (curva_objetivo - espectro_entrada)
        // ---------------------------------------------------------------------
        if (!eqBypassed && matchAmount > 0.005f)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                float* data = buffer.getWritePointer(ch);
                auto& filters = eqBank[static_cast<size_t>(ch)];
                for (int i = 0; i < numSamples; ++i)
                {
                    float s = data[i];
                    for (size_t b = 0; b < ToneMatchProfile::kNumEqBands; ++b)
                        s = filters[b].processSample(s);
                    data[i] = s;
                }
            }
        }

        // ---------------------------------------------------------------------
        // ETAPA 4: Convolución particionada con la IR cepstral estimada (~2048 taps)
        // ---------------------------------------------------------------------
        if (!cabBypassed && irLoaded.load(std::memory_order_relaxed))
        {
            juce::dsp::AudioBlock<float> block(buffer);
            juce::dsp::ProcessContextReplacing<float> ctx(block);
            convolution.process(ctx);
        }
    }

    void ToneMatchEngine::pushSamplesToInputAnalyzer(const juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples  = buffer.getNumSamples();
        if (numChannels == 0 || numSamples == 0)
            return;

        for (int i = 0; i < numSamples; ++i)
        {
            float mono = buffer.getSample(0, i);
            if (numChannels > 1)
                mono = 0.5f * (mono + buffer.getSample(1, i));

            inputFifo[static_cast<size_t>(fifoWritePos++)] = mono;
            if (fifoWritePos >= kFftSize)
            {
                fifoWritePos = 0;
                computeInputFftFrame();
            }
        }
    }

    void ToneMatchEngine::computeInputFftFrame()
    {
        // Copiamos la ventana al buffer de FFT y calculamos RMS para ignorar silencio
        double energy = 0.0;
        for (int i = 0; i < kFftSize; ++i)
        {
            const float s = inputFifo[static_cast<size_t>(i)];
            fftWorkBuf[static_cast<size_t>(i)] = s;
            energy += static_cast<double>(s) * static_cast<double>(s);
        }
        std::fill(fftWorkBuf.begin() + kFftSize, fftWorkBuf.end(), 0.0f);

        const double rms = std::sqrt(energy / static_cast<double>(kFftSize));
        hannWindow.multiplyWithWindowingTable(fftWorkBuf.data(), kFftSize);
        inputFft.performFrequencyOnlyForwardTransform(fftWorkBuf.data());

        auto freqToBin = [this](float hz) {
            const int b = static_cast<int>(std::round(hz * static_cast<float>(kFftSize) / static_cast<float>(sampleRate)));
            return juce::jlimit(1, kFftSize / 2 - 1, b);
        };

        // 1. Actualizamos el espectro en vivo (suavizado exponencial para una gráfica fluida)
        std::array<float, ToneMatchProfile::kNumDisplayBins> frameDisplay {};
        constexpr float fMin = 40.0f, fMax = 16000.0f;
        double liveMean = 0.0;
        for (int i = 0; i < ToneMatchProfile::kNumDisplayBins; ++i)
        {
            const float t0 = static_cast<float>(i) / static_cast<float>(ToneMatchProfile::kNumDisplayBins);
            const float t1 = static_cast<float>(i + 1) / static_cast<float>(ToneMatchProfile::kNumDisplayBins);
            const int b0 = freqToBin(fMin * std::pow(fMax / fMin, t0));
            const int b1 = std::max(b0, freqToBin(fMin * std::pow(fMax / fMin, t1)));

            double sumPow = 0.0;
            for (int b = b0; b <= b1; ++b)
            {
                const double m = static_cast<double>(fftWorkBuf[static_cast<size_t>(b)]);
                sumPow += m * m;
            }
            const double mag = std::sqrt(sumPow / static_cast<double>(b1 - b0 + 1));
            const float db = static_cast<float>(20.0 * std::log10(std::max(mag, 1e-9)));
            frameDisplay[static_cast<size_t>(i)] = db;
            liveMean += db;
        }
        liveMean /= static_cast<double>(ToneMatchProfile::kNumDisplayBins);

        const bool isLearning = learningInput.load(std::memory_order_relaxed);
        const bool activeSignal = (rms > 0.004);

        const juce::SpinLock::ScopedTryLockType sl(dataLock);
        if (!sl.isLocked())
            return;

        for (size_t i = 0; i < ToneMatchProfile::kNumDisplayBins; ++i)
        {
            const float targetVal = activeSignal ? (frameDisplay[i] - static_cast<float>(liveMean)) : -48.0f;
            liveInputSpectrumDb[i] = liveInputSpectrumDb[i] * 0.7f + targetVal * 0.3f;
        }

        // 2. Si "Learn Input" está activo y hay señal real de guitarra, acumulamos promedio
        if (isLearning && activeSignal)
        {
            for (int b = 0; b <= kFftSize / 2; ++b)
            {
                const double m = static_cast<double>(fftWorkBuf[static_cast<size_t>(b)]);
                learnedPowerAccum[static_cast<size_t>(b)] += m * m;
            }
            ++learnedFrameCount;

            // Recalculamos las 10 bandas de entrada promedio (normalizadas a media 0 dB)
            double meanDb = 0.0;
            for (int i = 0; i < ToneMatchProfile::kNumEqBands; ++i)
            {
                const float fc = ToneMatchProfile::kEqBandFreqs[static_cast<size_t>(i)];
                const int bLow  = freqToBin(fc * 0.78f);
                const int bHigh = std::max(bLow, freqToBin(fc * 1.28f));

                double sumPow = 0.0;
                for (int b = bLow; b <= bHigh; ++b)
                    sumPow += learnedPowerAccum[static_cast<size_t>(b)] / static_cast<double>(learnedFrameCount);
                const double mag = std::sqrt(sumPow / static_cast<double>(bHigh - bLow + 1));
                const float db = static_cast<float>(20.0 * std::log10(std::max(mag, 1e-9)));
                learnedInputBandDb[static_cast<size_t>(i)] = db;
                meanDb += db;
            }
            meanDb /= static_cast<double>(ToneMatchProfile::kNumEqBands);
            for (float& v : learnedInputBandDb)
                v -= static_cast<float>(meanDb);

            // Actualizamos también los 64 bins de visualización del espectro aprendido
            for (int i = 0; i < ToneMatchProfile::kNumDisplayBins; ++i)
            {
                const float t0 = static_cast<float>(i) / static_cast<float>(ToneMatchProfile::kNumDisplayBins);
                const float t1 = static_cast<float>(i + 1) / static_cast<float>(ToneMatchProfile::kNumDisplayBins);
                const int b0 = freqToBin(fMin * std::pow(fMax / fMin, t0));
                const int b1 = std::max(b0, freqToBin(fMin * std::pow(fMax / fMin, t1)));

                double sumPow = 0.0;
                for (int b = b0; b <= b1; ++b)
                    sumPow += learnedPowerAccum[static_cast<size_t>(b)] / static_cast<double>(learnedFrameCount);
                const double mag = std::sqrt(sumPow / static_cast<double>(b1 - b0 + 1));
                learnedInputSpectrumDb[static_cast<size_t>(i)] =
                    static_cast<float>(20.0 * std::log10(std::max(mag, 1e-9)) - meanDb);
            }
            hasLearnedInput = true;
        }
    }

    void ToneMatchEngine::updateMatchingEqCoefficients()
    {
        std::array<float, ToneMatchProfile::kNumEqBands> targetDb {};
        std::array<float, ToneMatchProfile::kNumEqBands> inputDb {};
        bool validProfile = false;
        bool useLearned = false;

        {
            const juce::SpinLock::ScopedTryLockType sl(dataLock);
            if (!sl.isLocked())
                return;
            validProfile = profile.valid;
            targetDb = profile.targetBandDb;
            inputDb  = learnedInputBandDb;
            useLearned = hasLearnedInput;
        }

        // EQ Matching = (Curva_Objetivo - Espectro_Entrada) * MatchAmount
        // Si aún no se calibró "Learn Input", usamos la curva objetivo relativa a 0 dB.
        for (size_t b = 0; b < ToneMatchProfile::kNumEqBands; ++b)
        {
            float deltaDb = 0.0f;
            if (validProfile)
            {
                const float diff = targetDb[b] - (useLearned ? inputDb[b] : 0.0f);
                deltaDb = juce::jlimit(-15.0f, 15.0f, diff * matchAmount);
            }
            currentEqDeltaDb[b] = deltaDb;

            const float fc = ToneMatchProfile::kEqBandFreqs[b];
            const float gainLin = juce::Decibels::decibelsToGain(deltaDb);
            juce::dsp::IIR::Coefficients<float>::Ptr coeffs;

            if (b == 0)
                coeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(sampleRate, fc, 0.8f, gainLin);
            else if (b == ToneMatchProfile::kNumEqBands - 1)
                coeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sampleRate, fc, 0.8f, gainLin);
            else
                coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, fc, 1.4f, gainLin);

            eqBank[0][b].coefficients = coeffs;
            eqBank[1][b].coefficients = coeffs;
        }
    }

    void ToneMatchEngine::loadIrIntoConvolution(const std::vector<float>& ir, double irSampleRate)
    {
        if (ir.empty())
        {
            irLoaded.store(false, std::memory_order_relaxed);
            return;
        }

        const int len = static_cast<int>(ir.size());
        juce::AudioBuffer<float> irBuf(2, len);
        for (int i = 0; i < len; ++i)
        {
            irBuf.setSample(0, i, ir[static_cast<size_t>(i)]);
            irBuf.setSample(1, i, ir[static_cast<size_t>(i)]);
        }

        convolution.loadImpulseResponse(std::move(irBuf),
                                        irSampleRate > 0.0 ? irSampleRate : sampleRate,
                                        juce::dsp::Convolution::Stereo::yes,
                                        juce::dsp::Convolution::Trim::no,
                                        juce::dsp::Convolution::Normalise::yes);
        irLoaded.store(true, std::memory_order_relaxed);
    }

    void ToneMatchEngine::applyProfile(const ToneMatchProfile& newProfile,
                                       juce::AudioProcessorValueTreeState* apvtsToSync)
    {
        {
            const juce::SpinLock::ScopedLockType sl(dataLock);
            profile = newProfile;
        }

        if (newProfile.valid && !newProfile.estimatedCabinetIr.empty())
            loadIrIntoConvolution(newProfile.estimatedCabinetIr, newProfile.irSampleRate);

        if (apvtsToSync != nullptr && newProfile.valid)
        {
            auto setParam = [apvtsToSync](const char* id, float val) {
                if (auto* p = apvtsToSync->getParameter(id))
                    p->setValueNotifyingHost(p->convertTo0to1(val));
            };
            setParam(ParamIDs::tmEnabled, 1.0f);
            setParam(ParamIDs::tmGain, newProfile.estimatedDrive);
            setParam(ParamIDs::tmEvenOdd, newProfile.estimatedEvenOddMix);
            // Escalamos compAmount en función de cuán comprimido estaba el archivo
            const float compAmt = juce::jlimit(0.0f, 1.0f, juce::jmap(newProfile.measuredCrestFactorDb, 18.0f, 6.0f, 0.1f, 0.9f));
            setParam(ParamIDs::tmCompAmount, compAmt);
        }

        updateMatchingEqCoefficients();
    }

    ToneMatchProfile ToneMatchEngine::getProfile() const
    {
        const juce::SpinLock::ScopedLockType sl(dataLock);
        return profile;
    }

    void ToneMatchEngine::setLearningInput(bool shouldLearn)
    {
        if (shouldLearn)
        {
            const juce::SpinLock::ScopedLockType sl(dataLock);
            learnedPowerAccum.fill(0.0);
            learnedFrameCount = 0;
        }
        learningInput.store(shouldLearn, std::memory_order_relaxed);
    }

    void ToneMatchEngine::resetLearnedInput()
    {
        learningInput.store(false, std::memory_order_relaxed);
        const juce::SpinLock::ScopedLockType sl(dataLock);
        learnedPowerAccum.fill(0.0);
        learnedFrameCount = 0;
        learnedInputBandDb.fill(0.0f);
        learnedInputSpectrumDb.fill(-36.0f);
        hasLearnedInput = false;
    }

    std::array<float, ToneMatchProfile::kNumDisplayBins> ToneMatchEngine::getTargetSpectrumDb() const
    {
        const juce::SpinLock::ScopedLockType sl(dataLock);
        return profile.targetSpectrumDb;
    }

    std::array<float, ToneMatchProfile::kNumDisplayBins> ToneMatchEngine::getInputSpectrumDb() const
    {
        const juce::SpinLock::ScopedLockType sl(dataLock);
        return hasLearnedInput ? learnedInputSpectrumDb : liveInputSpectrumDb;
    }

    std::array<float, ToneMatchProfile::kNumDisplayBins> ToneMatchEngine::getLiveInputSpectrumDb() const
    {
        const juce::SpinLock::ScopedLockType sl(dataLock);
        return liveInputSpectrumDb;
    }

    std::array<float, ToneMatchProfile::kNumEqBands> ToneMatchEngine::getEffectiveEqDeltaDb() const
    {
        return currentEqDeltaDb;
    }

    int ToneMatchEngine::getLatencySamples() const noexcept
    {
        if (!masterEnabled)
            return 0;

        int lat = 0;
        if (!shaperBypassed && driveParam > 0.01f)
        {
            auto* os = (currentOsIndex == 0) ? os2x.get() : os4x.get();
            if (os != nullptr)
                lat += static_cast<int>(std::round(os->getLatencyInSamples()));
        }
        if (!cabBypassed && irLoaded.load(std::memory_order_relaxed))
            lat += convolution.getLatency();
        return lat;
    }

    std::unique_ptr<juce::XmlElement> ToneMatchEngine::saveToXml() const
    {
        auto root = std::make_unique<juce::XmlElement>("ToneMatchData");
        const juce::SpinLock::ScopedLockType sl(dataLock);

        root->setAttribute("valid", profile.valid ? 1 : 0);
        root->setAttribute("refFile", profile.referenceFileName);
        root->setAttribute("irSampleRate", profile.irSampleRate);
        root->setAttribute("thd", profile.measuredThdPercent);
        root->setAttribute("evenOdd", profile.measuredEvenOddRatio);
        root->setAttribute("crestDb", profile.measuredCrestFactorDb);
        root->setAttribute("estDrive", profile.estimatedDrive);
        root->setAttribute("estEvenOdd", profile.estimatedEvenOddMix);
        root->setAttribute("estCompThresh", profile.estimatedCompThreshDb);
        root->setAttribute("estCompRatio", profile.estimatedCompRatio);
        root->setAttribute("hasLearnedInput", hasLearnedInput ? 1 : 0);

        auto joinFloats = [](const auto& arr) {
            juce::StringArray s;
            for (float v : arr) s.add(juce::String(v, 4));
            return s.joinIntoString(",");
        };

        root->setAttribute("targetBands", joinFloats(profile.targetBandDb));
        root->setAttribute("targetSpec",  joinFloats(profile.targetSpectrumDb));
        root->setAttribute("inputBands",  joinFloats(learnedInputBandDb));
        root->setAttribute("inputSpec",   joinFloats(learnedInputSpectrumDb));

        if (!profile.estimatedCabinetIr.empty())
        {
            juce::MemoryBlock mb(profile.estimatedCabinetIr.data(),
                                 profile.estimatedCabinetIr.size() * sizeof(float));
            root->setAttribute("irBase64", mb.toBase64Encoding());
        }

        return root;
    }

    void ToneMatchEngine::loadFromXml(const juce::XmlElement* xml)
    {
        if (xml == nullptr || !xml->hasTagName("ToneMatchData"))
            return;

        auto parseFloats = [](const juce::String& csv, auto& arr) {
            auto tokens = juce::StringArray::fromTokens(csv, ",", "");
            if (tokens.size() != static_cast<int>(arr.size()))
                return;
            for (size_t i = 0; i < arr.size(); ++i)
                arr[i] = tokens[static_cast<int>(i)].getFloatValue();
        };

        ToneMatchProfile loaded;
        loaded.valid                 = xml->getIntAttribute("valid", 0) != 0;
        loaded.referenceFileName     = xml->getStringAttribute("refFile");
        loaded.irSampleRate          = xml->getDoubleAttribute("irSampleRate", 44100.0);
        loaded.measuredThdPercent    = static_cast<float>(xml->getDoubleAttribute("thd", 0.0));
        loaded.measuredEvenOddRatio  = static_cast<float>(xml->getDoubleAttribute("evenOdd", 0.5));
        loaded.measuredCrestFactorDb = static_cast<float>(xml->getDoubleAttribute("crestDb", 12.0));
        loaded.estimatedDrive        = static_cast<float>(xml->getDoubleAttribute("estDrive", 0.35));
        loaded.estimatedEvenOddMix   = static_cast<float>(xml->getDoubleAttribute("estEvenOdd", 0.30));
        loaded.estimatedCompThreshDb = static_cast<float>(xml->getDoubleAttribute("estCompThresh", -20.0));
        loaded.estimatedCompRatio    = static_cast<float>(xml->getDoubleAttribute("estCompRatio", 3.0));

        parseFloats(xml->getStringAttribute("targetBands"), loaded.targetBandDb);
        parseFloats(xml->getStringAttribute("targetSpec"),  loaded.targetSpectrumDb);

        const auto b64 = xml->getStringAttribute("irBase64");
        if (b64.isNotEmpty())
        {
            juce::MemoryBlock mb;
            if (mb.fromBase64Encoding(b64) && mb.getSize() >= sizeof(float))
            {
                const size_t count = mb.getSize() / sizeof(float);
                loaded.estimatedCabinetIr.resize(count);
                std::memcpy(loaded.estimatedCabinetIr.data(), mb.getData(), count * sizeof(float));
            }
        }

        {
            const juce::SpinLock::ScopedLockType sl(dataLock);
            profile = loaded;
            hasLearnedInput = xml->getIntAttribute("hasLearnedInput", 0) != 0;
            parseFloats(xml->getStringAttribute("inputBands"), learnedInputBandDb);
            parseFloats(xml->getStringAttribute("inputSpec"),  learnedInputSpectrumDb);
        }

        if (loaded.valid && !loaded.estimatedCabinetIr.empty())
            loadIrIntoConvolution(loaded.estimatedCabinetIr, loaded.irSampleRate);

        updateMatchingEqCoefficients();
    }
}
