#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <functional>
#include <vector>

namespace ToneForge
{
    /**
     * Resultado del análisis ciego (offline) de un archivo de guitarra procesada.
     *
     * Nota pedagógica de DSP:
     * Al no contar con la señal DI seca original ("blind estimation"), no podemos
     * medir una función de transferencia exacta entrada->salida. En su lugar,
     * extraemos estadísticas espectrales, cepstrales y dinámicas que aproximan
     * el carácter tonal del rig de referencia:
     *   1) Espectro promedio (curva de EQ objetivo).
     *   2) Envolvente espectral suave vía cepstrum -> IR aproximada de cabina (2048 taps).
     *   3) Distorsión armónica (THD y balance de armónicos pares/impares).
     *   4) Dinámica (Crest Factor y varianza RMS -> compresión estimada).
     */
    struct ToneMatchProfile
    {
        static constexpr int kNumEqBands     = 10;
        static constexpr int kNumDisplayBins = 64;
        static constexpr int kIrLength       = 2048;

        // Frecuencias centrales (Hz) del banco de 10 bandas del EQ matching
        static constexpr std::array<float, kNumEqBands> kEqBandFreqs {
            63.0f, 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 6000.0f, 8000.0f, 12000.0f
        };

        bool valid = false;
        juce::String referenceFileName;
        double irSampleRate = 44100.0;

        // Curva objetivo en dB (normalizada a media 0 dB) para las 10 bandas de EQ
        std::array<float, kNumEqBands> targetBandDb {};

        // Espectro suavizado de 64 puntos logarítmicos (40 Hz .. 16 kHz) para visualizar en la GUI
        std::array<float, kNumDisplayBins> targetSpectrumDb {};

        // Respuesta al impulso (IR) aproximada de la cabina extraída por deconvolución cepstral
        std::vector<float> estimatedCabinetIr;

        // Métricas medidas y parámetros DSP sugeridos
        float measuredThdPercent    = 0.0f;
        float measuredEvenOddRatio  = 0.5f;   // 0 = puramente impar, 1 = fuerte presencia par
        float measuredCrestFactorDb = 12.0f;

        float estimatedDrive        = 0.35f;  // 0..1 para el WaveShaper
        float estimatedEvenOddMix   = 0.30f;  // 0..1 asimetría polinómica
        float estimatedCompThreshDb = -20.0f; // dB
        float estimatedCompRatio    = 3.0f;   // 1..12
    };

    /**
     * Analizador offline de archivos de audio (WAV, MP3, FLAC, OGG) que corre en
     * un hilo secundario (juce::Thread) para nunca bloquear el hilo de audio ni la UI.
     */
    class ReferenceAnalyzer final : private juce::Thread
    {
    public:
        ReferenceAnalyzer();
        ~ReferenceAnalyzer() override;

        // Inicia el análisis en segundo plano; invoca onComplete en el Message Thread al terminar
        void analyzeFileAsync(const juce::File& file,
                              std::function<void(const ToneMatchProfile&, const juce::String& error)> onComplete);

        // Versión síncrona útil para tests unitarios headless
        static bool analyzeFileSync(const juce::File& file, ToneMatchProfile& outProfile,
                                    juce::String& outError, std::atomic<float>* progressOut = nullptr);

        bool isAnalyzing() const noexcept { return analyzing.load(std::memory_order_relaxed); }
        float getProgress() const noexcept { return progress.load(std::memory_order_relaxed); }
        juce::String getStatusText() const;

    private:
        void run() override;

        static void computeCepstralIr(const std::vector<double>& avgMagSpectrum,
                                      int fftSize,
                                      std::vector<float>& outIr);

        static void estimateDistortion(const std::vector<float>& monoAudio,
                                       double sampleRate,
                                       ToneMatchProfile& profile);

        static void estimateCompression(const std::vector<float>& monoAudio,
                                        double sampleRate,
                                        ToneMatchProfile& profile);

        juce::File pendingFile;
        std::function<void(const ToneMatchProfile&, const juce::String&)> completionCallback;

        std::atomic<bool> analyzing { false };
        std::atomic<float> progress { 0.0f };
        mutable juce::SpinLock statusLock;
        juce::String statusText { "Idle" };
    };
}
