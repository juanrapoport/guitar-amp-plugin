#include "AmpSectionComponent.h"
#include "../State/ParameterIDs.h"

namespace ToneForgeUI
{
    AmpSectionComponent::AmpSectionComponent(ToneForgeAudioProcessor& proc)
        : processor(proc)
    {
        auto& apvts = processor.getAPVTS();

        ampModelBox.addItemList({ "NAM Neural Engine", "Jazz Chorus 120", "EVH 5150", "Mesa Dual Rectifier" }, 1);
        ampModelBox.onChange = [this]() { refreshAmpSkin(); };
        addAndMakeVisible(ampModelBox);
        ampModelAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamIDs::ampModel, ampModelBox);

        oversamplingBox.addItemList({ "OS 2x", "OS 4x" }, 1);
        addAndMakeVisible(oversamplingBox);
        oversamplingAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamIDs::oversampling, oversamplingBox);

        addAndMakeVisible(jcChorusBtn);
        jcChorusAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamIDs::ampJcChorus, jcChorusBtn);

        bypassBtn.onClick = [this]() {
            if (auto* p = processor.getAPVTS().getParameter(ParamIDs::ampBypass))
                p->setValueNotifyingHost(p->getValue() > 0.5f ? 0.0f : 1.0f);
            refreshAmpSkin();
        };
        addAndMakeVisible(bypassBtn);

        loadNamBtn.onClick = [this]() { openNamFileChooser(); };
        addAndMakeVisible(loadNamBtn);

        namFileLabel.setFont(juce::FontOptions(11.0f));
        namFileLabel.setColour(juce::Label::textColourId, Colors::accentCyan);
        namFileLabel.setJustificationType(juce::Justification::centredLeft);
        addAndMakeVisible(namFileLabel);

        addBigKnob("GAIN",     ParamIDs::ampGain);
        addBigKnob("BASS",     ParamIDs::ampBass);
        addBigKnob("MID",      ParamIDs::ampMid);
        addBigKnob("TREBLE",   ParamIDs::ampTreble);
        addBigKnob("PRESENCE", ParamIDs::ampPresence);
        addBigKnob("MASTER",   ParamIDs::ampMaster);

        refreshAmpSkin();
    }

    void AmpSectionComponent::addBigKnob(const juce::String& name, const juce::String& paramId)
    {
        auto* k = new BigKnob();
        styleKnob(k->slider, Colors::accentAmber);
        k->label.setText(name, juce::dontSendNotification);
        k->label.setJustificationType(juce::Justification::centred);
        k->label.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        addAndMakeVisible(k->slider);
        addAndMakeVisible(k->label);
        k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            processor.getAPVTS(), paramId, k->slider);
        knobs.add(k);
    }

    void AmpSectionComponent::openNamFileChooser()
    {
        fileChooser = std::make_unique<juce::FileChooser>(
            "Select Neural Amp Modeler (.nam) file",
            juce::File::getSpecialLocation(juce::File::userHomeDirectory),
            "*.nam");

        fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                 [this](const juce::FileChooser& fc) {
                                     const auto file = fc.getResult();
                                     if (file.existsAsFile())
                                     {
                                         juce::String err;
                                         if (!processor.loadNamFile(file, err))
                                             namFileLabel.setText("Error: " + err, juce::dontSendNotification);
                                         else
                                             refreshAmpSkin();
                                     }
                                 });
    }

    void AmpSectionComponent::refreshAmpSkin()
    {
        auto& apvts = processor.getAPVTS();
        currentModel = static_cast<int>(apvts.getRawParameterValue(ParamIDs::ampModel)->load());
        isBypassed   = apvts.getRawParameterValue(ParamIDs::ampBypass)->load() > 0.5f;

        bypassBtn.setButtonText(isBypassed ? "AMP OFF" : "AMP ON");
        bypassBtn.setColour(juce::TextButton::buttonColourId,
                            isBypassed ? Colors::bgDark : Colors::accentRed.withAlpha(0.32f));

        juce::Colour accent = Colors::accentCyan;
        if (currentModel == 0)      accent = Colors::accentCyan;
        else if (currentModel == 1) accent = juce::Colour(0xff60a5fa); // Jazz Chorus ice blue
        else if (currentModel == 2) accent = Colors::accentRed;        // EVH 5150 crimson
        else                        accent = Colors::accentAmber;      // Mesa Dual Rec amber

        for (auto* k : knobs)
            k->slider.setColour(juce::Slider::rotarySliderFillColourId, accent);

        const bool isNam = (currentModel == 0);
        const bool isJc  = (currentModel == 1);
        loadNamBtn.setVisible(isNam);
        namFileLabel.setVisible(isNam);
        namFileLabel.setText(processor.getSignalChain().getAmpNode().getLoadedNamName(), juce::dontSendNotification);
        jcChorusBtn.setVisible(isJc);

        repaint();
    }

    void AmpSectionComponent::paint(juce::Graphics& g)
    {
        auto b = getLocalBounds().toFloat().reduced(2.0f);

        // Dynamic amp head chassis skin based on model
        juce::Colour primary = juce::Colour(0xff181c24);
        juce::Colour accent  = Colors::accentCyan;
        juce::String badge   = "NAM NEURAL ENGINE";
        juce::String sub     = "NEURAL AMP MODELER CORE";

        if (currentModel == 1)
        {
            primary = juce::Colour(0xff19202b);
            accent  = juce::Colour(0xff60a5fa);
            badge   = "JAZZ CHORUS 120";
            sub     = "STEREO SOLID-STATE CLEAN";
        }
        else if (currentModel == 2)
        {
            primary = juce::Colour(0xff1f1518);
            accent  = Colors::accentRed;
            badge   = "EVH 5150";
            sub     = "CASCADED HIGH-GAIN TUBE";
        }
        else if (currentModel == 3)
        {
            primary = juce::Colour(0xff1e1a14);
            accent  = Colors::accentAmber;
            badge   = "MESA DUAL RECTIFIER";
            sub     = "MODERN RECTIFIED HIGH-GAIN";
        }

        // Tolex outer frame
        g.setGradientFill(juce::ColourGradient(primary.brighter(0.08f), b.getX(), b.getY(),
                                               Colors::bgDark, b.getX(), b.getBottom(), false));
        g.fillRoundedRectangle(b, 10.0f);

        // Subtle texture lines (grille / diamond-plate / stripes)
        g.setColour(accent.withAlpha(0.06f));
        if (currentModel == 2) // 5150 diagonal stripes
        {
            for (float x = b.getX() - 40.0f; x < b.getRight(); x += 28.0f)
                g.drawLine(x, b.getY(), x + 40.0f, b.getBottom(), 2.0f);
        }
        else if (currentModel == 3) // Mesa diamond-plate crosshatch
        {
            for (float x = b.getX(); x < b.getRight(); x += 18.0f)
            {
                g.drawLine(x, b.getY(), x + 18.0f, b.getY() + 18.0f, 1.0f);
                g.drawLine(x, b.getBottom(), x + 18.0f, b.getBottom() - 18.0f, 1.0f);
            }
        }
        else
        {
            for (float y = b.getY() + 36.0f; y < b.getBottom() - 8.0f; y += 6.0f)
                g.drawHorizontalLine(static_cast<int>(y), b.getX() + 10.0f, b.getRight() - 10.0f);
        }

        // Outer border
        g.setColour(isBypassed ? Colors::borderSubtle : accent.withAlpha(0.65f));
        g.drawRoundedRectangle(b, 10.0f, 1.5f);

        // Glowing power jewel lamp
        const float lampX = b.getX() + 18.0f;
        const float lampY = b.getY() + 16.0f;
        if (!isBypassed)
        {
            g.setColour(accent.withAlpha(0.32f));
            g.fillEllipse(lampX - 5.0f, lampY - 5.0f, 22.0f, 22.0f);
        }
        g.setColour(isBypassed ? juce::Colour(0xff2c303a) : accent.brighter(0.3f));
        g.fillEllipse(lampX, lampY, 12.0f, 12.0f);

        // Amp model nameplate logo
        g.setColour(Colors::textPrimary);
        g.setFont(juce::FontOptions(19.0f, juce::Font::bold));
        g.drawText(badge, static_cast<int>(b.getX() + 40), static_cast<int>(b.getY() + 8), 260, 22, juce::Justification::centredLeft);

        g.setColour(accent.withAlpha(0.85f));
        g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        g.drawText(sub, static_cast<int>(b.getX() + 40), static_cast<int>(b.getY() + 28), 260, 14, juce::Justification::centredLeft);
    }

    void AmpSectionComponent::resized()
    {
        auto area = getLocalBounds().reduced(12, 8);
        auto topBar = area.removeFromTop(34);

        bypassBtn.setBounds(topBar.removeFromRight(76).reduced(2));
        oversamplingBox.setBounds(topBar.removeFromRight(74).reduced(2));
        ampModelBox.setBounds(topBar.removeFromRight(170).reduced(2));

        // Contextual controls (NAM chooser or JC Chorus)
        if (currentModel == 0)
        {
            loadNamBtn.setBounds(topBar.removeFromRight(104).reduced(2));
            namFileLabel.setBounds(topBar.removeFromRight(220).reduced(4, 2));
        }
        else if (currentModel == 1)
        {
            jcChorusBtn.setBounds(topBar.removeFromRight(105).reduced(2));
        }

        // Large amp knobs across center
        area.removeFromTop(6);
        const int n = knobs.size();
        const int knobW = area.getWidth() / std::max(1, n);
        for (int i = 0; i < n; ++i)
        {
            auto col = area.removeFromLeft(knobW).reduced(6, 2);
            knobs[i]->label.setBounds(col.removeFromTop(16));
            knobs[i]->slider.setBounds(col);
        }
    }
}
