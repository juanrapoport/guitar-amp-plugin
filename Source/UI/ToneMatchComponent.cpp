#include "ToneMatchComponent.h"
#include "../State/ParameterIDs.h"
#include <cmath>

namespace ToneForgeUI
{
    ToneMatchComponent::ToneMatchComponent(ToneForgeAudioProcessor& proc)
        : processor(proc)
    {
        loadRefBtn.onClick = [this]() { openReferenceFileChooser(); };
        addAndMakeVisible(loadRefBtn);

        learnInputBtn.setClickingTogglesState(true);
        learnInputBtn.onClick = [this]() {
            processor.getToneMatchEngine().setLearningInput(learnInputBtn.getToggleState());
            refreshVisuals();
        };
        addAndMakeVisible(learnInputBtn);

        resetInputBtn.onClick = [this]() {
            learnInputBtn.setToggleState(false, juce::dontSendNotification);
            processor.getToneMatchEngine().resetLearnedInput();
            refreshVisuals();
        };
        addAndMakeVisible(resetInputBtn);

        auto toggleBoolParam = [this](const char* paramId) {
            if (auto* p = processor.getAPVTS().getParameter(paramId))
                p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
            refreshVisuals();
        };

        masterBtn.onClick       = [toggleBoolParam]() { toggleBoolParam(ParamIDs::tmEnabled); };
        compBypassBtn.onClick   = [toggleBoolParam]() { toggleBoolParam(ParamIDs::tmCompBypass); };
        shaperBypassBtn.onClick = [toggleBoolParam]() { toggleBoolParam(ParamIDs::tmShaperBypass); };
        eqBypassBtn.onClick     = [toggleBoolParam]() { toggleBoolParam(ParamIDs::tmEqBypass); };
        cabBypassBtn.onClick    = [toggleBoolParam]() { toggleBoolParam(ParamIDs::tmCabBypass); };

        for (auto* btn : { &masterBtn, &compBypassBtn, &shaperBypassBtn, &eqBypassBtn, &cabBypassBtn })
            addAndMakeVisible(*btn);

        addBigKnob("MATCH AMOUNT", ParamIDs::tmMatchAmount, Colors::accentCyan);
        addBigKnob("DRIVE / GAIN", ParamIDs::tmGain,        Colors::accentRed);
        addBigKnob("EVEN / ODD",   ParamIDs::tmEvenOdd,     Colors::accentAmber);
        addBigKnob("COMPRESSION",  ParamIDs::tmCompAmount,  Colors::accentPurple);

        refreshVisuals();
    }

    void ToneMatchComponent::addBigKnob(const juce::String& name, const juce::String& paramId, juce::Colour accent)
    {
        auto* k = new KnobControl();
        styleKnob(k->slider, accent);
        k->label.setText(name, juce::dontSendNotification);
        k->label.setJustificationType(juce::Justification::centred);
        k->label.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        addAndMakeVisible(k->slider);
        addAndMakeVisible(k->label);
        k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            processor.getAPVTS(), paramId, k->slider);
        knobs.add(k);
    }

    void ToneMatchComponent::openReferenceFileChooser()
    {
        fileChooser = std::make_unique<juce::FileChooser>(
            "Select Reference Guitar Audio (WAV / MP3 / FLAC / OGG)",
            juce::File::getSpecialLocation(juce::File::userHomeDirectory),
            "*.wav;*.mp3;*.flac;*.ogg");

        fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                 [this](const juce::FileChooser& fc) {
                                     const auto file = fc.getResult();
                                     if (!file.existsAsFile())
                                         return;

                                     processor.getReferenceAnalyzer().analyzeFileAsync(
                                         file,
                                         [this](const ToneForge::ToneMatchProfile& prof, const juce::String& err) {
                                             if (err.isEmpty() && prof.valid)
                                             {
                                                 processor.getToneMatchEngine().applyProfile(prof, &processor.getAPVTS());
                                                 statusLine = "Matched: " + prof.referenceFileName;
                                             }
                                             else
                                             {
                                                 statusLine = "Analysis failed: " + err;
                                             }
                                             refreshVisuals();
                                         });
                                 });
    }

    void ToneMatchComponent::refreshVisuals()
    {
        auto& tm = processor.getToneMatchEngine();
        auto& an = processor.getReferenceAnalyzer();
        auto& apvts = processor.getAPVTS();

        isAnalyzing      = an.isAnalyzing();
        analysisProgress = an.getProgress();
        if (isAnalyzing)
            statusLine = an.getStatusText();

        cachedProfile = tm.getProfile();
        targetSpec    = tm.getTargetSpectrumDb();
        inputSpec     = tm.getInputSpectrumDb();
        liveSpec      = tm.getLiveInputSpectrumDb();
        eqDelta       = tm.getEffectiveEqDeltaDb();

        const bool enabled   = apvts.getRawParameterValue(ParamIDs::tmEnabled)->load() > 0.5f;
        const bool compByp   = apvts.getRawParameterValue(ParamIDs::tmCompBypass)->load() > 0.5f;
        const bool shaperByp = apvts.getRawParameterValue(ParamIDs::tmShaperBypass)->load() > 0.5f;
        const bool eqByp     = apvts.getRawParameterValue(ParamIDs::tmEqBypass)->load() > 0.5f;
        const bool cabByp    = apvts.getRawParameterValue(ParamIDs::tmCabBypass)->load() > 0.5f;

        masterBtn.setButtonText(enabled ? "TONE MATCH: ON" : "TONE MATCH: OFF");
        masterBtn.setColour(juce::TextButton::buttonColourId,
                            enabled ? Colors::accentCyan.withAlpha(0.35f) : Colors::bgCard);

        learnInputBtn.setToggleState(tm.isLearningInput(), juce::dontSendNotification);
        learnInputBtn.setButtonText(tm.isLearningInput() ? "Learning DI..." : "Learn Input");
        learnInputBtn.setColour(juce::TextButton::buttonColourId,
                                tm.isLearningInput() ? Colors::accentGreen.withAlpha(0.4f) : Colors::bgCard);

        auto styleStageBtn = [](juce::TextButton& b, const juce::String& name, bool bypassed, juce::Colour col) {
            b.setButtonText(name + (bypassed ? ": OFF" : ": ON"));
            b.setColour(juce::TextButton::buttonColourId, bypassed ? Colors::bgDark : col.withAlpha(0.30f));
        };

        styleStageBtn(compBypassBtn,   "COMP",     compByp,   Colors::accentPurple);
        styleStageBtn(shaperBypassBtn, "SHAPER",   shaperByp, Colors::accentRed);
        styleStageBtn(eqBypassBtn,     "MATCH EQ", eqByp,     Colors::accentCyan);
        styleStageBtn(cabBypassBtn,    "CAB IR",   cabByp,    Colors::accentAmber);

        repaint();
    }

    void ToneMatchComponent::drawSpectrumVisualizer(juce::Graphics& g, juce::Rectangle<float> area)
    {
        g.setColour(juce::Colour(0xff090b10));
        g.fillRoundedRectangle(area, 8.0f);
        g.setColour(Colors::borderSubtle);
        g.drawRoundedRectangle(area, 8.0f, 1.2f);

        auto plot = area.reduced(36.0f, 22.0f);

        // Cuadrícula de dB (-30 .. +18 dB)
        constexpr float minDb = -30.0f;
        constexpr float maxDb =  18.0f;
        auto dbToY = [&](float db) {
            const float clamped = juce::jlimit(minDb, maxDb, db);
            return juce::jmap(clamped, minDb, maxDb, plot.getBottom(), plot.getY());
        };

        g.setFont(juce::FontOptions(9.5f));
        for (float db : { -24.0f, -12.0f, 0.0f, 12.0f })
        {
            const float y = dbToY(db);
            g.setColour(std::abs(db) < 0.01f ? Colors::borderSubtle.brighter(0.3f) : Colors::borderSubtle.withAlpha(0.45f));
            g.drawHorizontalLine(static_cast<int>(y), plot.getX(), plot.getRight());
            g.setColour(Colors::textMuted);
            g.drawText(juce::String(static_cast<int>(db)) + "dB",
                       static_cast<int>(area.getX() + 2), static_cast<int>(y - 6), 32, 12,
                       juce::Justification::centredRight);
        }

        // Cuadrícula logarítmica de frecuencias (40 Hz .. 16 kHz)
        constexpr float fMin = 40.0f, fMax = 16000.0f;
        auto freqToX = [&](float hz) {
            const float norm = std::log(hz / fMin) / std::log(fMax / fMin);
            return plot.getX() + norm * plot.getWidth();
        };

        for (float f : { 63.0f, 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f, 12000.0f })
        {
            const float x = freqToX(f);
            g.setColour(Colors::borderSubtle.withAlpha(0.45f));
            g.drawVerticalLine(static_cast<int>(x), plot.getY(), plot.getBottom());
            g.setColour(Colors::textMuted);
            const juce::String lbl = (f >= 1000.0f) ? (juce::String(f / 1000.0f, 0) + "k") : juce::String(static_cast<int>(f));
            g.drawText(lbl, static_cast<int>(x - 16), static_cast<int>(plot.getBottom() + 3), 32, 12, juce::Justification::centred);
        }

        // Barras tenues del delta de EQ matching (10 bandas)
        const float zeroY = dbToY(0.0f);
        for (size_t b = 0; b < ToneForge::ToneMatchProfile::kNumEqBands; ++b)
        {
            const float x = freqToX(ToneForge::ToneMatchProfile::kEqBandFreqs[b]);
            const float y = dbToY(eqDelta[b]);
            g.setColour(Colors::accentPurple.withAlpha(0.28f));
            g.fillRect(x - 6.0f, std::min(y, zeroY), 12.0f, std::abs(y - zeroY));
        }

        auto drawCurve = [&](const std::array<float, ToneForge::ToneMatchProfile::kNumDisplayBins>& bins,
                             juce::Colour col, float strokeWidth, bool fillUnder) {
            juce::Path path;
            for (size_t i = 0; i < bins.size(); ++i)
            {
                const float norm = static_cast<float>(i) / static_cast<float>(bins.size() - 1);
                const float x = plot.getX() + norm * plot.getWidth();
                const float y = dbToY(bins[i]);
                if (i == 0) path.startNewSubPath(x, y);
                else        path.lineTo(x, y);
            }

            if (fillUnder)
            {
                juce::Path fill = path;
                fill.lineTo(plot.getRight(), plot.getBottom());
                fill.lineTo(plot.getX(), plot.getBottom());
                fill.closeSubPath();
                g.setColour(col.withAlpha(0.10f));
                g.fillPath(fill);
            }

            g.setColour(col);
            g.strokePath(path, juce::PathStrokeType(strokeWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };

        // 1. Espectro de entrada en vivo (verde translúcido)
        drawCurve(liveSpec, Colors::accentGreen.withAlpha(0.55f), 1.4f, true);
        // 2. Espectro de entrada calibrado/aprendido (cyan)
        drawCurve(inputSpec, Colors::accentCyan, 2.0f, false);
        // 3. Espectro objetivo del archivo de referencia (ámbar brillante)
        if (cachedProfile.valid)
            drawCurve(targetSpec, Colors::accentAmber, 2.4f, true);

        // Leyenda superior derecha
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.setColour(Colors::accentAmber);
        g.drawText("TARGET REF", static_cast<int>(area.getRight() - 320), static_cast<int>(area.getY() + 4), 90, 14, juce::Justification::centredLeft);
        g.setColour(Colors::accentCyan);
        g.drawText("INPUT DI", static_cast<int>(area.getRight() - 220), static_cast<int>(area.getY() + 4), 80, 14, juce::Justification::centredLeft);
        g.setColour(Colors::accentPurple);
        g.drawText("EQ DELTA", static_cast<int>(area.getRight() - 130), static_cast<int>(area.getY() + 4), 90, 14, juce::Justification::centredLeft);
    }

    void ToneMatchComponent::paint(juce::Graphics& g)
    {
        auto b = getLocalBounds().toFloat().reduced(4.0f);
        g.setColour(Colors::bgPanel);
        g.fillRoundedRectangle(b, 8.0f);
        g.setColour(Colors::borderSubtle);
        g.drawRoundedRectangle(b, 8.0f, 1.0f);

        // Barra de estado y métricas debajo del header
        auto infoArea = getLocalBounds().reduced(14, 10);
        infoArea.removeFromTop(42);
        auto statusBar = infoArea.removeFromTop(26).toFloat();

        g.setColour(Colors::bgCard);
        g.fillRoundedRectangle(statusBar, 5.0f);

        if (isAnalyzing)
        {
            auto progFill = statusBar.withWidth(statusBar.getWidth() * juce::jlimit(0.0f, 1.0f, analysisProgress));
            g.setColour(Colors::accentCyan.withAlpha(0.32f));
            g.fillRoundedRectangle(progFill, 5.0f);
        }

        g.setColour(Colors::textPrimary);
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(statusLine, statusBar.reduced(10.0f, 0.0f), juce::Justification::centredLeft);

        if (cachedProfile.valid && !isAnalyzing)
        {
            const juce::String metrics =
                "THD: " + juce::String(cachedProfile.measuredThdPercent, 1) + "%   |   "
                "Even/Odd: " + juce::String(cachedProfile.measuredEvenOddRatio * 100.0f, 0) + "%   |   "
                "Crest: " + juce::String(cachedProfile.measuredCrestFactorDb, 1) + " dB   |   "
                "Latency: " + juce::String(processor.getToneMatchEngine().getLatencySamples()) + " smp";
            g.setColour(Colors::accentCyan);
            g.setFont(juce::FontOptions(10.5f));
            g.drawText(metrics, statusBar.reduced(10.0f, 0.0f), juce::Justification::centredRight);
        }

        // Visualizador de espectro en el centro
        infoArea.removeFromTop(8);
        auto specArea = infoArea.removeFromTop(std::max(180, infoArea.getHeight() - 195)).toFloat();
        drawSpectrumVisualizer(g, specArea);
    }

    void ToneMatchComponent::resized()
    {
        auto area = getLocalBounds().reduced(14, 10);

        // 1. Fila de acciones superior
        auto topRow = area.removeFromTop(36);
        loadRefBtn.setBounds(topRow.removeFromLeft(155).reduced(2));
        learnInputBtn.setBounds(topRow.removeFromLeft(125).reduced(2));
        resetInputBtn.setBounds(topRow.removeFromLeft(105).reduced(2));
        masterBtn.setBounds(topRow.removeFromRight(175).reduced(2));

        // 2. Espacio inferior para bypasses y perillas
        auto bottomArea = area.removeFromBottom(185);
        auto stageRow = bottomArea.removeFromTop(34);
        const int stW = stageRow.getWidth() / 4;
        compBypassBtn.setBounds(stageRow.removeFromLeft(stW).reduced(4, 2));
        shaperBypassBtn.setBounds(stageRow.removeFromLeft(stW).reduced(4, 2));
        eqBypassBtn.setBounds(stageRow.removeFromLeft(stW).reduced(4, 2));
        cabBypassBtn.setBounds(stageRow.reduced(4, 2));

        bottomArea.removeFromTop(8);
        const int kw = bottomArea.getWidth() / std::max(1, knobs.size());
        for (int i = 0; i < knobs.size(); ++i)
        {
            auto col = bottomArea.removeFromLeft(kw).reduced(12, 4);
            knobs[i]->label.setBounds(col.removeFromTop(18));
            knobs[i]->slider.setBounds(col);
        }
    }
}
