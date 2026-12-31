#pragma once

#include "ToneForgeLookAndFeel.h"
#include "../PluginProcessor.h"

namespace ToneForgeUI
{
    /**
     * Pestaña dedicada de Tone Matching:
     *  - Carga de archivo de referencia (WAV/MP3/FLAC/OGG) en hilo secundario con barra de progreso.
     *  - Calibración de entrada DI ("Learn Input") y visualizador en tiempo real del espectro
     *    objetivo vs. espectro de entrada + delta del EQ matching de 10 bandas.
     *  - Controles de Match Amount, Drive, Even/Odd, Compression y bypass individual por etapa.
     */
    class ToneMatchComponent final : public juce::Component
    {
    public:
        explicit ToneMatchComponent(ToneForgeAudioProcessor& proc);

        void paint(juce::Graphics& g) override;
        void resized() override;
        void refreshVisuals();

    private:
        struct KnobControl
        {
            juce::Slider slider;
            juce::Label label;
            std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        };

        void addBigKnob(const juce::String& name, const juce::String& paramId, juce::Colour accent);
        void openReferenceFileChooser();
        void drawSpectrumVisualizer(juce::Graphics& g, juce::Rectangle<float> area);

        ToneForgeAudioProcessor& processor;

        juce::TextButton loadRefBtn    { "Load Reference..." };
        juce::TextButton learnInputBtn { "Learn Input" };
        juce::TextButton resetInputBtn { "Reset Input" };
        juce::TextButton masterBtn     { "TONE MATCH: OFF" };

        juce::TextButton compBypassBtn   { "COMP: ON" };
        juce::TextButton shaperBypassBtn { "SHAPER: ON" };
        juce::TextButton eqBypassBtn     { "MATCH EQ: ON" };
        juce::TextButton cabBypassBtn    { "CAB IR: ON" };

        juce::OwnedArray<KnobControl> knobs;
        std::unique_ptr<juce::FileChooser> fileChooser;

        // Snapshots para pintar el espectro sin bloquear
        std::array<float, ToneForge::ToneMatchProfile::kNumDisplayBins> targetSpec {};
        std::array<float, ToneForge::ToneMatchProfile::kNumDisplayBins> inputSpec {};
        std::array<float, ToneForge::ToneMatchProfile::kNumDisplayBins> liveSpec {};
        std::array<float, ToneForge::ToneMatchProfile::kNumEqBands>     eqDelta {};

        ToneForge::ToneMatchProfile cachedProfile;
        float analysisProgress = 0.0f;
        bool isAnalyzing = false;
        juce::String statusLine { "Load a processed guitar WAV/MP3/FLAC/OGG file to begin blind tone matching." };
    };
}
