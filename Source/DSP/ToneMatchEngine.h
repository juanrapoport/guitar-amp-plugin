#pragma once

#include "../ReferenceAnalyzer.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <memory>

namespace ToneForge
{
    /**
     * Motor DSP en tiempo real de Tone Matching.
     *
     * Cadena interna (cada etapa es bypasseable de forma independiente):
     *   [Entrada DI] -> (Analizador FFT / Learn Input)
     *                -> 1. Compresor (juce::dsp::Compressor)
     *                -> 2. WaveShaper con Oversampling 2x/4x (tanh + polinomio par/impar)
     *                -> 3. EQ Matching de 10 bandas (curva_objetivo - espectro_entrada)
     *                -> 4. Convolución particionada con la IR cepstral estimada (~2048 taps)
     */
    class ToneMatchEngine
    {
    public:
        ToneMatchEngine();

        void prepare(const juce::dsp::ProcessSpec& spec);
        void reset();
        void updateParameters(juce::AudioProcessorValueTreeState& apvts, int oversamplingIndex);
        void process(juce::AudioBuffer<float>& buffer);

        // Aplica el perfil analizado por ReferenceAnalyzer (carga IR en convolución y actualiza curvas)
        void applyProfile(const ToneMatchProfile& newProfile, juce::AudioProcessorValueTreeState* apvtsToSync = nullptr);
        ToneMatchProfile getProfile() const;

        // Control del modo "Learn Input" (calibra el espectro promedio de la guitarra DI del usuario)
        void setLearningInput(bool shouldLearn);
        bool isLearningInput() const noexcept { return learningInput.load(std::memory_order_relaxed); }
        void resetLearnedInput();

        // Espectros en dB (64 bins logarítmicos, 40 Hz..16 kHz) para graficar en la UI
        std::array<float, ToneMatchProfile::kNumDisplayBins> getTargetSpectrumDb() const;
        std::array<float, ToneMatchProfile::kNumDisplayBins> getInputSpectrumDb() const;
        std::array<float, ToneMatchProfile::kNumDisplayBins> getLiveInputSpectrumDb() const;
        std::array<float, ToneMatchProfile::kNumEqBands>     getEffectiveEqDeltaDb() const;

        // Latencia total en muestras (Convolución + Oversampling) para reportar vía setLatencySamples()
        int getLatencySamples() const noexcept;

        // Persistencia completa en XML (curvas EQ, espectro aprendido, parámetros y IR en Base64)
        std::unique_ptr<juce::XmlElement> saveToXml() const;
        void loadFromXml(const juce::XmlElement* xml);

    private:
        void pushSamplesToInputAnalyzer(const juce::AudioBuffer<float>& buffer);
        void computeInputFftFrame();
        void updateMatchingEqCoefficients();
        void loadIrIntoConvolution(const std::vector<float>& ir, double irSampleRate);

        double sampleRate = 44100.0;
        int currentOsIndex = 1; // 0 = 2x, 1 = 4x

        // Estado de parámetros en tiempo real
        bool masterEnabled   = false;
        bool compBypassed    = false;
        bool shaperBypassed  = false;
        bool eqBypassed      = false;
        bool cabBypassed     = false;

        float matchAmount    = 0.85f;
        float driveParam     = 0.35f;
        float evenOddParam   = 0.30f;
        float compAmount     = 0.50f;

        // 1. Compresor
        juce::dsp::Compressor<float> compressor;
        float compMakeupGain = 1.0f;

        // 2. WaveShaper (tanh + polinomio asimétrico) + Oversampling 2x/4x + DC blocker
        std::unique_ptr<juce::dsp::Oversampling<float>> os2x;
        std::unique_ptr<juce::dsp::Oversampling<float>> os4x;
        juce::dsp::WaveShaper<float, std::function<float(float)>> waveShaper;
        std::array<juce::dsp::IIR::Filter<float>, 2> dcBlocker;

        // 3. Banco de 10 filtros biquad para el EQ Matching (por canal)
        std::array<std::array<juce::dsp::IIR::Filter<float>, ToneMatchProfile::kNumEqBands>, 2> eqBank;
        std::array<float, ToneMatchProfile::kNumEqBands> currentEqDeltaDb {};

        // 4. Convolución particionada para la IR cepstral (~2048 taps)
        juce::dsp::Convolution convolution;
        std::atomic<bool> irLoaded { false };

        // Analizador FFT en tiempo real de la señal de entrada DI (4096 muestras, ventana Hann)
        static constexpr int kFftOrder = 12;
        static constexpr int kFftSize  = 1 << kFftOrder;
        juce::dsp::FFT inputFft { kFftOrder };
        juce::dsp::WindowingFunction<float> hannWindow { kFftSize, juce::dsp::WindowingFunction<float>::hann };
        std::array<float, kFftSize> inputFifo {};
        int fifoWritePos = 0;
        std::array<float, kFftSize * 2> fftWorkBuf {};

        // Acumulador para "Learn Input"
        std::atomic<bool> learningInput { false };
        std::array<double, kFftSize / 2 + 1> learnedPowerAccum {};
        int learnedFrameCount = 0;

        mutable juce::SpinLock dataLock;
        ToneMatchProfile profile;
        std::array<float, ToneMatchProfile::kNumEqBands>     learnedInputBandDb {};
        std::array<float, ToneMatchProfile::kNumDisplayBins> learnedInputSpectrumDb {};
        std::array<float, ToneMatchProfile::kNumDisplayBins> liveInputSpectrumDb {};
        bool hasLearnedInput = false;
    };
}
