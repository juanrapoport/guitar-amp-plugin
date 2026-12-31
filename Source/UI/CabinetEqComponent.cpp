#include "CabinetEqComponent.h"
#include "../State/ParameterIDs.h"

namespace ToneForgeUI
{
    CabinetEqComponent::CabinetEqComponent(ToneForgeAudioProcessor& proc)
        : processor(proc)
    {
        auto& apvts = processor.getAPVTS();

        eqBypassBtn.onClick = [this]() {
            if (auto* p = processor.getAPVTS().getParameter(ParamIDs::eqBypass))
                p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
            refreshState();
        };
        addAndMakeVisible(eqBypassBtn);

        addEqKnob("BASS",     ParamIDs::eqBass);
        addEqKnob("MID",      ParamIDs::eqMid);
        addEqKnob("TREBLE",   ParamIDs::eqTreble);
        addEqKnob("PRESENCE", ParamIDs::eqPresence);

        // Cabinet controls
        cabBypassBtn.onClick = [this]() {
            if (auto* p = processor.getAPVTS().getParameter(ParamIDs::cabBypass))
                p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
            refreshState();
        };
        addAndMakeVisible(cabBypassBtn);

        const juce::StringArray irChoices { "4x12 V30 (SM57)", "4x12 Greenback (U87)", "2x12 Jazz (R121)", "Custom WAV" };
        micABox.addItemList(irChoices, 1);
        micBBox.addItemList(irChoices, 1);
        addAndMakeVisible(micABox);
        addAndMakeVisible(micBBox);
        micAAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamIDs::cabIrA, micABox);
        micBAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamIDs::cabIrB, micBBox);

        loadIrABtn.onClick = [this]() { openIrChooser(0); };
        loadIrBBtn.onClick = [this]() { openIrChooser(1); };
        addAndMakeVisible(loadIrABtn);
        addAndMakeVisible(loadIrBBtn);

        for (auto* lbl : { &irALabel, &irBLabel })
        {
            lbl->setFont(juce::FontOptions(10.5f));
            lbl->setColour(juce::Label::textColourId, Colors::accentAmber);
            lbl->setJustificationType(juce::Justification::centredLeft);
            addAndMakeVisible(*lbl);
        }

        styleKnob(micMixSlider, Colors::accentAmber);
        micMixLabel.setText("MIC A / B MIX", juce::dontSendNotification);
        micMixLabel.setJustificationType(juce::Justification::centred);
        micMixLabel.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        addAndMakeVisible(micMixSlider);
        addAndMakeVisible(micMixLabel);
        micMixAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::cabMicMix, micMixSlider);

        styleKnob(micPosSlider, Colors::accentAmber);
        micPosLabel.setText("MIC POS / TONE", juce::dontSendNotification);
        micPosLabel.setJustificationType(juce::Justification::centred);
        micPosLabel.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        addAndMakeVisible(micPosSlider);
        addAndMakeVisible(micPosLabel);
        micPosAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::cabMicPosition, micPosSlider);

        refreshState();
    }

    void CabinetEqComponent::addEqKnob(const juce::String& name, const juce::String& paramId)
    {
        auto* k = new KnobControl();
        styleKnob(k->slider, Colors::accentPurple);
        k->label.setText(name, juce::dontSendNotification);
        k->label.setJustificationType(juce::Justification::centred);
        k->label.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        addAndMakeVisible(k->slider);
        addAndMakeVisible(k->label);
        k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            processor.getAPVTS(), paramId, k->slider);
        eqKnobs.add(k);
    }

    void CabinetEqComponent::openIrChooser(int slot)
    {
        fileChooser = std::make_unique<juce::FileChooser>(
            slot == 0 ? "Select Mic A Impulse Response (.wav)" : "Select Mic B Impulse Response (.wav)",
            juce::File::getSpecialLocation(juce::File::userHomeDirectory),
            "*.wav");

        fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                 [this, slot](const juce::FileChooser& fc) {
                                     const auto file = fc.getResult();
                                     if (file.existsAsFile())
                                     {
                                         juce::String err;
                                         processor.loadCabIrFile(slot, file, err);
                                         refreshState();
                                     }
                                 });
    }

    void CabinetEqComponent::refreshState()
    {
        auto& apvts = processor.getAPVTS();
        eqBypassed  = apvts.getRawParameterValue(ParamIDs::eqBypass)->load() > 0.5f;
        cabBypassed = apvts.getRawParameterValue(ParamIDs::cabBypass)->load() > 0.5f;

        eqBypassBtn.setButtonText(eqBypassed ? "EQ OFF" : "EQ ON");
        eqBypassBtn.setColour(juce::TextButton::buttonColourId,
                              eqBypassed ? Colors::bgDark : Colors::accentPurple.withAlpha(0.32f));

        cabBypassBtn.setButtonText(cabBypassed ? "CAB OFF" : "CAB ON");
        cabBypassBtn.setColour(juce::TextButton::buttonColourId,
                               cabBypassed ? Colors::bgDark : Colors::accentAmber.withAlpha(0.32f));

        auto& cab = processor.getSignalChain().getCabinetNode();
        irALabel.setText("A: " + cab.getCustomIrName(0), juce::dontSendNotification);
        irBLabel.setText("B: " + cab.getCustomIrName(1), juce::dontSendNotification);
        repaint();
    }

    void CabinetEqComponent::paint(juce::Graphics& g)
    {
        auto b = getLocalBounds().toFloat();
        auto eqBox = b.removeFromLeft(b.getWidth() * 0.36f).reduced(2.0f);
        auto cabBox = b.reduced(2.0f);

        // EQ Panel
        g.setColour(Colors::bgPanel);
        g.fillRoundedRectangle(eqBox, 8.0f);
        g.setColour(eqBypassed ? Colors::borderSubtle : Colors::accentPurple.withAlpha(0.6f));
        g.drawRoundedRectangle(eqBox, 8.0f, 1.2f);
        g.setColour(Colors::textPrimary);
        g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
        g.drawText("4-BAND POST EQ", eqBox.getX() + 12.0f, eqBox.getY() + 8.0f, 160.0f, 18.0f, juce::Justification::centredLeft);

        // Cabinet Panel
        g.setColour(Colors::bgPanel);
        g.fillRoundedRectangle(cabBox, 8.0f);
        g.setColour(cabBypassed ? Colors::borderSubtle : Colors::accentAmber.withAlpha(0.6f));
        g.drawRoundedRectangle(cabBox, 8.0f, 1.2f);
        g.setColour(Colors::textPrimary);
        g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
        g.drawText("DUAL-MIC CABINET IR", cabBox.getX() + 12.0f, cabBox.getY() + 8.0f, 220.0f, 18.0f, juce::Justification::centredLeft);

        // Procedural speaker cone + dual-mic visual indicator on far right of Cab panel
        auto speakerRect = juce::Rectangle<float>(cabBox.getRight() - 122.0f, cabBox.getY() + 34.0f, 110.0f, cabBox.getHeight() - 44.0f);
        if (speakerRect.getHeight() > 40.0f)
        {
            const float r = std::min(speakerRect.getWidth(), speakerRect.getHeight()) * 0.46f;
            const float cx = speakerRect.getCentreX();
            const float cy = speakerRect.getCentreY();

            g.setColour(juce::Colour(0xff0d0f14));
            g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
            g.setColour(Colors::borderSubtle);
            g.drawEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f, 2.0f);
            g.drawEllipse(cx - r * 0.65f, cy - r * 0.65f, r * 1.3f, r * 1.3f, 1.0f);
            g.setColour(juce::Colour(0xff232834));
            g.fillEllipse(cx - r * 0.28f, cy - r * 0.28f, r * 0.56f, r * 0.56f);

            // Mic A & B dots moving with micPosition
            const float pos = static_cast<float>(micPosSlider.getValue());
            const float micOffset = pos * r * 0.65f;
            g.setColour(Colors::accentCyan);
            g.fillEllipse(cx + micOffset - 4.0f, cy - 8.0f, 8.0f, 8.0f);
            g.setColour(Colors::accentAmber);
            g.fillEllipse(cx - micOffset - 4.0f, cy + 4.0f, 8.0f, 8.0f);
        }
    }

    void CabinetEqComponent::resized()
    {
        auto b = getLocalBounds();
        auto eqArea = b.removeFromLeft(static_cast<int>(b.getWidth() * 0.36f)).reduced(10, 8);
        auto cabArea = b.reduced(10, 8);

        // EQ layout
        auto eqTop = eqArea.removeFromTop(24);
        eqBypassBtn.setBounds(eqTop.removeFromRight(68));
        eqArea.removeFromTop(4);
        const int eqW = eqArea.getWidth() / std::max(1, eqKnobs.size());
        for (int i = 0; i < eqKnobs.size(); ++i)
        {
            auto col = eqArea.removeFromLeft(eqW).reduced(2);
            eqKnobs[i]->label.setBounds(col.removeFromTop(14));
            eqKnobs[i]->slider.setBounds(col);
        }

        // Cabinet layout
        auto cabTop = cabArea.removeFromTop(24);
        cabBypassBtn.setBounds(cabTop.removeFromRight(74));

        // Reserve right space for speaker cone visual
        cabArea.removeFromRight(124);
        cabArea.removeFromTop(6);

        auto knobsCol = cabArea.removeFromRight(200);
        auto mixCol = knobsCol.removeFromLeft(100).reduced(2);
        micMixLabel.setBounds(mixCol.removeFromTop(14));
        micMixSlider.setBounds(mixCol);

        auto posCol = knobsCol.reduced(2);
        micPosLabel.setBounds(posCol.removeFromTop(14));
        micPosSlider.setBounds(posCol);

        // Mic A & B rows on left
        auto rowA = cabArea.removeFromTop(cabArea.getHeight() / 2).reduced(2, 4);
        auto rowB = cabArea.reduced(2, 4);

        auto rowATop = rowA.removeFromTop(26);
        micABox.setBounds(rowATop.removeFromLeft(175));
        rowATop.removeFromLeft(6);
        loadIrABtn.setBounds(rowATop.removeFromLeft(78));
        irALabel.setBounds(rowA);

        auto rowBTop = rowB.removeFromTop(26);
        micBBox.setBounds(rowBTop.removeFromLeft(175));
        rowBTop.removeFromLeft(6);
        loadIrBBtn.setBounds(rowBTop.removeFromLeft(78));
        irBLabel.setBounds(rowB);
    }
}
