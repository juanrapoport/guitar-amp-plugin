#include "ReferenceAnalyzer.h"
#include <juce_events/juce_events.h>
#include <cmath>
#include <algorithm>
#include <numeric>

namespace ToneForge
{
    namespace
    {
        // FFT de 4096 puntos (orden 12): a 44.1 kHz da resolución de ~10.8 Hz por bin,
        // suficiente para distinguir graves de guitarra (E2 = 82.4 Hz) y calcular cepstrum de 2048 taps.
        constexpr int kFftOrder = 12;
        constexpr int kFftSize  = 1 << kFftOrder; // 4096
        constexpr int kHopSize  = kFftSize / 2;   // 50% overlap (2048)

        inline float binToFreq(int bin, double sampleRate) noexcept
        {
            return static_cast<float>(bin) * static_cast<float>(sampleRate) / static_cast<float>(kFftSize);
        }

        inline int freqToBin(float freqHz, double sampleRate) noexcept
        {
            const int b = static_cast<int>(std::round(freqHz * static_cast<float>(kFftSize) / static_cast<float>(sampleRate)));
            return juce::jlimit(1, kFftSize / 2 - 1, b);
        }
    }

    ReferenceAnalyzer::ReferenceAnalyzer()
        : juce::Thread("ToneForgeReferenceAnalyzer")
    {
    }

    ReferenceAnalyzer::~ReferenceAnalyzer()
    {
        stopThread(3000);
    }

    juce::String ReferenceAnalyzer::getStatusText() const
    {
        const juce::SpinLock::ScopedLockType sl(statusLock);
        return statusText;
    }

    void ReferenceAnalyzer::analyzeFileAsync(const juce::File& file,
                                             std::function<void(const ToneMatchProfile&, const juce::String&)> onComplete)
    {
        // Si ya había un análisis corriendo, lo detenemos de forma limpia
        stopThread(2000);

        pendingFile = file;
        completionCallback = std::move(onComplete);
        progress.store(0.0f, std::memory_order_relaxed);
        analyzing.store(true, std::memory_order_relaxed);
        {
            const juce::SpinLock::ScopedLockType sl(statusLock);
            statusText = "Loading audio...";
        }

        startThread(juce::Thread::Priority::normal);
    }

    void ReferenceAnalyzer::run()
    {
        ToneMatchProfile profile;
        juce::String error;

        auto setStatus = [this](const juce::String& msg) {
            const juce::SpinLock::ScopedLockType sl(statusLock);
            statusText = msg;
        };

        setStatus("Analyzing spectrum, cepstrum & dynamics...");
        const bool ok = analyzeFileSync(pendingFile, profile, error, &progress);

        analyzing.store(false, std::memory_order_relaxed);
        setStatus(ok ? ("Analyzed: " + profile.referenceFileName) : ("Error: " + error));

        if (completionCallback && !threadShouldExit())
        {
            auto cb = completionCallback;
            juce::MessageManager::callAsync([cb = std::move(cb), profile, error]() {
                cb(profile, error);
            });
        }
    }

    bool ReferenceAnalyzer::analyzeFileSync(const juce::File& file,
                                            ToneMatchProfile& outProfile,
                                            juce::String& outError,
                                            std::atomic<float>* progressOut)
    {
        outProfile = ToneMatchProfile {};
        if (!file.existsAsFile())
        {
            outError = "File does not exist.";
            return false;
        }

        // ---------------------------------------------------------------------
        // PASO 1: Decodificar el archivo (WAV, MP3, FLAC, OGG) a mono float
        // ---------------------------------------------------------------------
        juce::AudioFormatManager formatManager;
        formatManager.registerFormat(new juce::WavAudioFormat(), true);
       #if JUCE_USE_MP3AUDIOFORMAT
        formatManager.registerFormat(new juce::MP3AudioFormat(), false);
       #endif
        formatManager.registerFormat(new juce::FlacAudioFormat(), false);
        formatManager.registerFormat(new juce::OggVorbisAudioFormat(), false);

        std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
        if (!reader)
        {
            outError = "Unsupported or unreadable audio format (supported: WAV, MP3, FLAC, OGG).";
            return false;
        }

        const double sr = reader->sampleRate > 0.0 ? reader->sampleRate : 44100.0;
        // Analizamos hasta 45 segundos máximo para mantener el análisis rápido y acotado en RAM
        const int64_t maxSamples = std::min<int64_t>(reader->lengthInSamples, static_cast<int64_t>(sr * 45.0));
        if (maxSamples < kFftSize)
        {
            outError = "Audio file is too short for spectral analysis (minimum ~0.1s).";
            return false;
        }

        const int numSamples = static_cast<int>(maxSamples);
        const int numCh = static_cast<int>(reader->numChannels);
        juce::AudioBuffer<float> rawBuf(numCh, numSamples);
        reader->read(&rawBuf, 0, numSamples, 0, true, true);

        // Mezclamos a mono (promedio de canales) para analizar el timbre global
        std::vector<float> mono(static_cast<size_t>(numSamples), 0.0f);
        const float chScale = 1.0f / static_cast<float>(std::max(1, numCh));
        for (int ch = 0; ch < numCh; ++ch)
        {
            const float* src = rawBuf.getReadPointer(ch);
            for (int i = 0; i < numSamples; ++i)
                mono[static_cast<size_t>(i)] += src[i] * chScale;
        }

        if (progressOut) progressOut->store(0.20f, std::memory_order_relaxed);

        // ---------------------------------------------------------------------
        // PASO 2: FFT acumulada con ventana Hann y solapamiento (hop) del 50%
        //
        // ¿Por qué Hann + 50% hop?
        // La ventana Hann reduce el "spectral leakage" (fugas de energía entre bins)
        // al llevar los bordes de cada bloque suavemente a 0. Con un salto del 50%,
        // la suma de ventanas solapadas es constante (propiedad COLA), garantizando
        // que todas las muestras del audio pesen por igual en el promedio espectral.
        // ---------------------------------------------------------------------
        juce::dsp::FFT fft(kFftOrder);
        juce::dsp::WindowingFunction<float> hannWindow(kFftSize, juce::dsp::WindowingFunction<float>::hann);

        std::vector<float> fftBuf(static_cast<size_t>(kFftSize * 2), 0.0f);
        std::vector<double> avgPower(static_cast<size_t>(kFftSize / 2 + 1), 0.0);
        int activeFrames = 0;

        const int totalFrames = std::max(1, (numSamples - kFftSize) / kHopSize + 1);
        for (int f = 0; f < totalFrames; ++f)
        {
            const int offset = f * kHopSize;
            if (offset + kFftSize > numSamples)
                break;

            // Calculamos la energía RMS del frame para ignorar silencios/pausas
            double frameEnergy = 0.0;
            for (int i = 0; i < kFftSize; ++i)
            {
                const float s = mono[static_cast<size_t>(offset + i)];
                fftBuf[static_cast<size_t>(i)] = s;
                frameEnergy += static_cast<double>(s) * static_cast<double>(s);
            }
            const double frameRms = std::sqrt(frameEnergy / static_cast<double>(kFftSize));
            if (frameRms < 0.003) // ~ -50 dBFS: descartamos silencio
                continue;

            std::fill(fftBuf.begin() + kFftSize, fftBuf.end(), 0.0f);
            hannWindow.multiplyWithWindowingTable(fftBuf.data(), kFftSize);
            fft.performFrequencyOnlyForwardTransform(fftBuf.data());

            for (int b = 0; b <= kFftSize / 2; ++b)
            {
                const double mag = static_cast<double>(fftBuf[static_cast<size_t>(b)]);
                avgPower[static_cast<size_t>(b)] += mag * mag;
            }
            ++activeFrames;

            if (progressOut && (f % 16 == 0))
                progressOut->store(0.20f + 0.45f * static_cast<float>(f) / static_cast<float>(totalFrames),
                                   std::memory_order_relaxed);
        }

        if (activeFrames == 0)
        {
            outError = "Audio file appears to be silent.";
            return false;
        }

        // Convertimos energía promedio a magnitud RMS por bin
        std::vector<double> avgMag(static_cast<size_t>(kFftSize / 2 + 1), 0.0);
        for (size_t b = 0; b < avgMag.size(); ++b)
            avgMag[b] = std::sqrt(avgPower[b] / static_cast<double>(activeFrames));

        // Extraemos curva objetivo para las 10 bandas de EQ (promedio en octava/tercio alrededor de cada fc)
        double meanBandDb = 0.0;
        for (int i = 0; i < ToneMatchProfile::kNumEqBands; ++i)
        {
            const float fc = ToneMatchProfile::kEqBandFreqs[static_cast<size_t>(i)];
            const int bLow  = freqToBin(fc * 0.78f, sr);
            const int bHigh = std::max(bLow, freqToBin(fc * 1.28f, sr));

            double sumPow = 0.0;
            for (int b = bLow; b <= bHigh; ++b)
                sumPow += avgMag[static_cast<size_t>(b)] * avgMag[static_cast<size_t>(b)];
            const double rmsMag = std::sqrt(sumPow / static_cast<double>(bHigh - bLow + 1));
            const float db = static_cast<float>(20.0 * std::log10(std::max(rmsMag, 1e-9)));
            outProfile.targetBandDb[static_cast<size_t>(i)] = db;
            meanBandDb += db;
        }
        meanBandDb /= static_cast<double>(ToneMatchProfile::kNumEqBands);
        // Normalizamos la curva alrededor de 0 dB para que el EQ no altere la ganancia global
        for (float& v : outProfile.targetBandDb)
            v -= static_cast<float>(meanBandDb);

        // Extraemos los 64 puntos logarítmicos (40 Hz .. 16 kHz) para el gráfico de espectro
        constexpr float fMin = 40.0f;
        constexpr float fMax = 16000.0f;
        for (int i = 0; i < ToneMatchProfile::kNumDisplayBins; ++i)
        {
            const float t0 = static_cast<float>(i) / static_cast<float>(ToneMatchProfile::kNumDisplayBins);
            const float t1 = static_cast<float>(i + 1) / static_cast<float>(ToneMatchProfile::kNumDisplayBins);
            const int b0 = freqToBin(fMin * std::pow(fMax / fMin, t0), sr);
            const int b1 = std::max(b0, freqToBin(fMin * std::pow(fMax / fMin, t1), sr));

            double sumPow = 0.0;
            for (int b = b0; b <= b1; ++b)
                sumPow += avgMag[static_cast<size_t>(b)] * avgMag[static_cast<size_t>(b)];
            const double rmsMag = std::sqrt(sumPow / static_cast<double>(b1 - b0 + 1));
            outProfile.targetSpectrumDb[static_cast<size_t>(i)] =
                static_cast<float>(20.0 * std::log10(std::max(rmsMag, 1e-9)) - meanBandDb);
        }

        if (progressOut) progressOut->store(0.70f, std::memory_order_relaxed);

        // ---------------------------------------------------------------------
        // PASO 3: Deconvolución cepstral -> IR aproximada de cabina (2048 taps)
        // ---------------------------------------------------------------------
        computeCepstralIr(avgMag, kFftSize, outProfile.estimatedCabinetIr);
        outProfile.irSampleRate = sr;

        if (progressOut) progressOut->store(0.82f, std::memory_order_relaxed);

        // ---------------------------------------------------------------------
        // PASO 4: Estimación de distorsión (THD y ratio armónicos pares/impares)
        // ---------------------------------------------------------------------
        estimateDistortion(mono, sr, outProfile);

        // ---------------------------------------------------------------------
        // PASO 5: Estimación de compresión (Crest Factor y envolvente RMS)
        // ---------------------------------------------------------------------
        estimateCompression(mono, sr, outProfile);

        outProfile.referenceFileName = file.getFileName();
        outProfile.valid = true;

        if (progressOut) progressOut->store(1.0f, std::memory_order_relaxed);
        return true;
    }

    void ReferenceAnalyzer::computeCepstralIr(const std::vector<double>& avgMagSpectrum,
                                              int fftSize,
                                              std::vector<float>& outIr)
    {
        // =====================================================================
        // DECONVOLUCIÓN CEPSTRAL Y FASE MÍNIMA (Explicación DSP):
        //
        // El modelo de una guitarra procesada es:  Y(w) = X(w) * H_cab(w)
        // En escala logarítmica, el producto se vuelve una suma:
        //   log|Y(w)| = log|X(w)| + log|H_cab(w)|
        //
        // Al aplicar una IFFT sobre log|Y(w)| obtenemos el "cepstrum real" c[q]
        // (dominio de la "quefrency" q):
        //   - Las quefrencies BAJAS (q pequeño) representan variaciones LENTAS
        //     en frecuencia = la envolvente resonante del altavoz/cabina H_cab(w).
        //   - Las quefrencies ALTAS representan variaciones RÁPIDAS = las notas/
        //     armónicos de la guitarra X(w).
        //
        // Al aplicar un "lifter" pasa-bajos en quefrency (y duplicar q > 0 para
        // reconstruir la fase mínima por transformada de Hilbert), luego hacer
        // FFT -> exp() -> IFFT, recuperamos una IR causal de fase mínima (~2048 taps)
        // que captura la coloración de cabina sin las notas tocadas!
        // =====================================================================
        juce::dsp::FFT fft(kFftOrder);
        std::vector<std::complex<float>> complexBuf(static_cast<size_t>(fftSize));
        std::vector<std::complex<float>> cepstrum(static_cast<size_t>(fftSize));

        // 1. Construimos espectro log-magnitud simétrico (hermítico)
        for (int k = 0; k <= fftSize / 2; ++k)
        {
            const float logMag = static_cast<float>(std::log(std::max(avgMagSpectrum[static_cast<size_t>(k)], 1e-6)));
            complexBuf[static_cast<size_t>(k)] = { logMag, 0.0f };
            if (k > 0 && k < fftSize / 2)
                complexBuf[static_cast<size_t>(fftSize - k)] = { logMag, 0.0f };
        }

        // 2. IFFT -> Cepstrum real
        fft.perform(complexBuf.data(), cepstrum.data(), true);

        // 3. Liftering causal de fase mínima:
        //    - Conservamos las primeras ~120 quefrencies (envolvente suave de cabina)
        //      con transición cosenoidal suave para evitar "ringing" brusco.
        //    - Multiplicamos por 2 los índices positivos (fase mínima).
        //    - Ponemos en 0 los índices negativos (causalidad).
        constexpr int kLifterCutoff = 96;
        constexpr int kLifterTaper  = 48;

        for (int q = 0; q < fftSize; ++q)
        {
            if (q == 0)
            {
                // DC del cepstrum se deja intacto (ganancia)
                cepstrum[0] = { cepstrum[0].real(), 0.0f };
            }
            else if (q < kLifterCutoff)
            {
                cepstrum[static_cast<size_t>(q)] = { cepstrum[static_cast<size_t>(q)].real() * 2.0f, 0.0f };
            }
            else if (q < kLifterCutoff + kLifterTaper)
            {
                const float t = static_cast<float>(q - kLifterCutoff) / static_cast<float>(kLifterTaper);
                const float w = 0.5f * (1.0f + std::cos(juce::MathConstants<float>::pi * t));
                cepstrum[static_cast<size_t>(q)] = { cepstrum[static_cast<size_t>(q)].real() * 2.0f * w, 0.0f };
            }
            else
            {
                cepstrum[static_cast<size_t>(q)] = { 0.0f, 0.0f };
            }
        }

        // 4. FFT del cepstrum liftered -> log H_min(w) complejo (magnitud + fase mínima)
        fft.perform(cepstrum.data(), complexBuf.data(), false);

        // 5. Exponencial compleja -> H_min(w)
        for (int k = 0; k < fftSize; ++k)
        {
            // Limitamos el exponente real para estabilidad numérica
            const float re = juce::jlimit(-10.0f, 10.0f, complexBuf[static_cast<size_t>(k)].real());
            const float im = complexBuf[static_cast<size_t>(k)].imag();
            const float mag = std::exp(re);
            complexBuf[static_cast<size_t>(k)] = { mag * std::cos(im), mag * std::sin(im) };
        }

        // 6. IFFT -> Respuesta al impulso h_min[n] en el dominio del tiempo
        fft.perform(complexBuf.data(), cepstrum.data(), true);

        // 7. Truncamos a 2048 taps con ventana exponencial suave en la cola y normalizamos energía RMS
        outIr.assign(ToneMatchProfile::kIrLength, 0.0f);
        double energy = 0.0;
        for (int n = 0; n < ToneMatchProfile::kIrLength; ++n)
        {
            float sample = cepstrum[static_cast<size_t>(n)].real();
            // Fade-out suave en los últimos 256 taps para evitar clics de truncado
            if (n > ToneMatchProfile::kIrLength - 256)
            {
                const float t = static_cast<float>(ToneMatchProfile::kIrLength - n) / 256.0f;
                sample *= 0.5f * (1.0f - std::cos(juce::MathConstants<float>::pi * t));
            }
            outIr[static_cast<size_t>(n)] = sample;
            energy += static_cast<double>(sample) * static_cast<double>(sample);
        }

        const float norm = (energy > 1e-12) ? static_cast<float>(1.0 / std::sqrt(energy)) : 1.0f;
        for (float& s : outIr)
            s *= norm * 0.5f; // Nivel nominal cómodo para convolución
    }

    void ReferenceAnalyzer::estimateDistortion(const std::vector<float>& monoAudio,
                                               double sampleRate,
                                               ToneMatchProfile& profile)
    {
        // =====================================================================
        // ESTIMACIÓN DE DISTORSIÓN (THD y balance Pares/Impares):
        //
        // En segmentos estables con nota clara, buscamos el pico espectral
        // fundamental f0 (entre 80 Hz y 600 Hz, rango típico de guitarra) y
        // sumamos la energía de sus armónicos 2*f0 .. 7*f0:
        //   - THD alto -> mayor saturación/drive en el waveshaper.
        //   - Armónicos PARES (2f0, 4f0, 6f0) -> clipping asimétrico (válvulas/triodos).
        //   - Armónicos IMPARES (3f0, 5f0, 7f0) -> clipping simétrico (tanh/diodos).
        // =====================================================================
        juce::dsp::FFT fft(kFftOrder);
        juce::dsp::WindowingFunction<float> hann(kFftSize, juce::dsp::WindowingFunction<float>::hann);
        std::vector<float> buf(static_cast<size_t>(kFftSize * 2), 0.0f);

        const int minF0Bin = freqToBin(80.0f, sampleRate);
        const int maxF0Bin = freqToBin(600.0f, sampleRate);

        double thdSum = 0.0;
        double evenRatioSum = 0.0;
        int tonalFrames = 0;

        const int step = kFftSize; // Analizamos ventanas no solapadas de segmentos estables
        for (int offset = 0; offset + kFftSize <= static_cast<int>(monoAudio.size()); offset += step)
        {
            double energy = 0.0;
            for (int i = 0; i < kFftSize; ++i)
            {
                const float s = monoAudio[static_cast<size_t>(offset + i)];
                buf[static_cast<size_t>(i)] = s;
                energy += static_cast<double>(s) * static_cast<double>(s);
            }
            if (std::sqrt(energy / static_cast<double>(kFftSize)) < 0.02)
                continue;

            std::fill(buf.begin() + kFftSize, buf.end(), 0.0f);
            hann.multiplyWithWindowingTable(buf.data(), kFftSize);
            fft.performFrequencyOnlyForwardTransform(buf.data());

            // Buscar pico fundamental dominante en [80 Hz .. 600 Hz]
            int f0Bin = minF0Bin;
            float f0Mag = 0.0f;
            for (int b = minF0Bin; b <= maxF0Bin; ++b)
            {
                if (buf[static_cast<size_t>(b)] > f0Mag)
                {
                    f0Mag = buf[static_cast<size_t>(b)];
                    f0Bin = b;
                }
            }
            if (f0Mag < 1e-4f)
                continue;

            double evenPow = 0.0;
            double oddPow  = 0.0;
            for (int h = 2; h <= 7; ++h)
            {
                const int targetBin = f0Bin * h;
                if (targetBin >= kFftSize / 2 - 2)
                    break;

                // Pico local en +/- 2 bins para tolerar leve inarmonicidad de cuerdas
                float hMag = 0.0f;
                for (int d = -2; d <= 2; ++d)
                    hMag = std::max(hMag, buf[static_cast<size_t>(targetBin + d)]);

                const double p = static_cast<double>(hMag) * static_cast<double>(hMag);
                if (h % 2 == 0) evenPow += p;
                else            oddPow  += p;
            }

            const double f0Pow = static_cast<double>(f0Mag) * static_cast<double>(f0Mag);
            const double harmPow = evenPow + oddPow;
            const double thd = std::sqrt(harmPow / std::max(f0Pow, 1e-12));

            thdSum += std::min(thd, 3.0);
            if (harmPow > 1e-12)
                evenRatioSum += evenPow / harmPow;
            ++tonalFrames;
        }

        if (tonalFrames > 0)
        {
            const float avgThd = static_cast<float>(thdSum / static_cast<double>(tonalFrames));
            const float avgEven = static_cast<float>(evenRatioSum / static_cast<double>(tonalFrames));

            profile.measuredThdPercent   = juce::jlimit(0.0f, 150.0f, avgThd * 100.0f);
            profile.measuredEvenOddRatio = juce::jlimit(0.0f, 1.0f, avgEven);

            // Mapeo heurístico de THD (0..1.5) -> drive del WaveShaper (0.05..0.95)
            profile.estimatedDrive      = juce::jlimit(0.05f, 0.95f, avgThd * 0.65f);
            profile.estimatedEvenOddMix = juce::jlimit(0.0f, 1.0f, avgEven);
        }
    }

    void ReferenceAnalyzer::estimateCompression(const std::vector<float>& monoAudio,
                                                double sampleRate,
                                                ToneMatchProfile& profile)
    {
        // =====================================================================
        // ESTIMACIÓN DE COMPRESIÓN (Crest Factor + Varianza de Envolvente RMS):
        //
        // El Crest Factor (Pico / RMS en dB) mide cuán aplastados están los
        // transitorios de púa:
        //   - Guitarra limpia dinámica: ~14 - 20 dB de Crest Factor.
        //   - Guitarra muy comprimida / high-gain saturado: ~5 - 10 dB.
        // Combinado con la desviación estándar de la envolvente RMS en ventanas
        // de 50 ms, estimamos un Threshold y Ratio razonables para el compresor.
        // =====================================================================
        const int winSize = std::max(256, static_cast<int>(sampleRate * 0.05)); // 50 ms
        std::vector<float> rmsDbValues;
        float globalPeak = 0.0f;
        double globalSqSum = 0.0;
        size_t activeCount = 0;

        for (size_t offset = 0; offset + static_cast<size_t>(winSize) <= monoAudio.size(); offset += static_cast<size_t>(winSize))
        {
            double winSq = 0.0;
            float winPeak = 0.0f;
            for (int i = 0; i < winSize; ++i)
            {
                const float s = std::abs(monoAudio[offset + static_cast<size_t>(i)]);
                winSq += static_cast<double>(s) * static_cast<double>(s);
                winPeak = std::max(winPeak, s);
            }
            const float winRms = static_cast<float>(std::sqrt(winSq / static_cast<double>(winSize)));
            if (winRms > 0.005f) // Solo segmentos activos
            {
                globalPeak = std::max(globalPeak, winPeak);
                globalSqSum += winSq;
                activeCount += static_cast<size_t>(winSize);
                rmsDbValues.push_back(juce::Decibels::gainToDecibels(winRms, -60.0f));
            }
        }

        if (activeCount == 0)
            return;

        const float activeRms = static_cast<float>(std::sqrt(globalSqSum / static_cast<double>(activeCount)));
        const float crestDb = juce::Decibels::gainToDecibels(globalPeak / std::max(activeRms, 1e-6f));
        profile.measuredCrestFactorDb = juce::jlimit(3.0f, 24.0f, crestDb);

        // Menor crest factor -> compresión más agresiva (threshold más bajo y mayor ratio)
        const float compNorm = juce::jlimit(0.0f, 1.0f, juce::jmap(crestDb, 18.0f, 6.0f, 0.0f, 1.0f));
        profile.estimatedCompThreshDb = juce::jmap(compNorm, 0.0f, 1.0f, -12.0f, -34.0f);
        profile.estimatedCompRatio    = juce::jmap(compNorm, 0.0f, 1.0f, 1.5f, 8.0f);
    }
}
