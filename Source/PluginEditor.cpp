#include "PluginEditor.h"
#include "State/ParameterIDs.h"
#include <algorithm>
#include <cmath>

using namespace ToneForgeUI;

ToneForgeAudioProcessorEditor::ToneForgeAudioProcessorEditor(ToneForgeAudioProcessor& p)
    : AudioProcessorEditor(&p),
      processor(p),
      content(*this),
      signalChainBar(p.getSignalChain(), p.getAPVTS(), [this]() { rebuildPedalRackOrder(); }),
      ampSection(p),
      cabinetEqSection(p),
      toneMatchSection(p)
{
    setLookAndFeel(&lookAndFeel);
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio(1280.0 / 820.0);
    setResizeLimits(640, 410, 1920, 1230);
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto userArea = display->userArea;
        const float scale = std::min({ 1.0f, 0.92f * static_cast<float>(userArea.getWidth()) / 1280.0f,
                                       0.92f * static_cast<float>(userArea.getHeight()) / 820.0f });
        setSize(static_cast<int>(std::round(1280.0f * scale)), static_cast<int>(std::round(820.0f * scale)));
    }
    else
        setSize(1280, 820);
    addAndMakeVisible(content);

    rigTabBtn.onClick       = [this]() { setActiveTab(0); };
    toneMatchTabBtn.onClick = [this]() { setActiveTab(1); };
    content.addAndMakeVisible(rigTabBtn);
    content.addAndMakeVisible(toneMatchTabBtn);

    auto& apvts = processor.getAPVTS();

    // Presets
    auto& pm = processor.getPresetManager();
    for (int i = 0; i < pm.getNumFactoryPresets(); ++i)
        presetBox.addItem(pm.getFactoryPresetName(i), i + 1);
    presetBox.setSelectedId(pm.getCurrentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]() {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0)
        {
            processor.getPresetManager().loadFactoryPreset(idx);
            signalChainBar.refreshFromChain();
            rebuildPedalRackOrder();
            ampSection.refreshAmpSkin();
            cabinetEqSection.refreshState();
        }
    };
    content.addAndMakeVisible(presetBox);

    savePresetBtn.onClick = [this]() { saveUserPreset(); };
    loadPresetBtn.onClick = [this]() { loadUserPreset(); };
    content.addAndMakeVisible(savePresetBtn);
    content.addAndMakeVisible(loadPresetBtn);

    // Input, Gate, Pitch, Output controls
    content.addAndMakeVisible(gateBtn);
    gateAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamIDs::gateEnabled, gateBtn);

    auto initTopKnob = [this](juce::Slider& s, juce::Label& l, const juce::String& txt, juce::Colour col) {
        styleKnob(s, col);
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        l.setText(txt, juce::dontSendNotification);
        l.setFont(juce::FontOptions(9.5f, juce::Font::bold));
        l.setJustificationType(juce::Justification::centred);
        l.setColour(juce::Label::textColourId, Colors::textMuted);
        content.addAndMakeVisible(s);
        content.addAndMakeVisible(l);
    };

    initTopKnob(inputGainSlider,    inLabel,    "IN GAIN", Colors::accentCyan);
    initTopKnob(gateThreshSlider,   gateLabel,  "GATE",    Colors::accentAmber);
    initTopKnob(pitchSlider,        pitchLabel, "PITCH",   Colors::accentPurple);
    initTopKnob(outputMasterSlider, outLabel,   "MASTER",  Colors::accentGreen);

    pitchSlider.setPopupDisplayEnabled(true, true, this);
    pitchSlider.setDoubleClickReturnValue(true, 0.0);
    pitchSlider.setTextValueSuffix(" st");
    pitchSlider.textFromValueFunction = [](double value) {
        const int semitones = static_cast<int>(std::round(value));
        const auto sign = semitones > 0 ? "+" : "";
        return juce::String(sign) + juce::String(semitones) + " st";
    };

    inGainAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::inputGain, inputGainSlider);
    gateThreshAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::gateThreshold, gateThreshSlider);
    pitchAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::pitchSemitones, pitchSlider);
    outMasterAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::outputMaster, outputMasterSlider);
    pitchSlider.onValueChange = [this]() {
        const int semitones = static_cast<int>(std::round(pitchSlider.getValue()));
        const auto sign = semitones > 0 ? "+" : "";
        pitchLabel.setText(juce::String("PITCH ") + sign + juce::String(semitones) + "st", juce::dontSendNotification);
    };
    pitchSlider.onValueChange();

    content.addAndMakeVisible(inputMeter);
    content.addAndMakeVisible(outputMeter);
    content.addAndMakeVisible(tunerView);

    content.addAndMakeVisible(signalChainBar);
    content.addAndMakeVisible(ampSection);
    content.addAndMakeVisible(cabinetEqSection);
    content.addChildComponent(toneMatchSection);

    // Create the stompbox pedals
    auto onPedalToggle = [this]() { signalChainBar.refreshFromChain(); };
    auto& ml = processor.getMidiLearnManager();

    pedalCards.add(new PedalCardComponent(
        ToneForge::NodeId::Compressor, "COMP", juce::Colour(0xff38bdf8), ParamIDs::compBypass,
        { { "THR", ParamIDs::compThreshold }, { "RAT", ParamIDs::compRatio }, { "ATK", ParamIDs::compAttack }, { "REL", ParamIDs::compRelease } },
        apvts, ml, onPedalToggle));

    pedalCards.add(new PedalCardComponent(
        ToneForge::NodeId::Overdrive, "OD-1", juce::Colour(0xfffacc15), ParamIDs::odBypass,
        { { "DRV", ParamIDs::odDrive }, { "TON", ParamIDs::odTone }, { "LVL", ParamIDs::odLevel } },
        apvts, ml, onPedalToggle));

    pedalCards.add(new PedalCardComponent(
        ToneForge::NodeId::TubeScreamer, "TS808", juce::Colour(0xff22c55e), ParamIDs::tsBypass,
        { { "DRV", ParamIDs::tsDrive }, { "TON", ParamIDs::tsTone }, { "LVL", ParamIDs::tsLevel } },
        apvts, ml, onPedalToggle));

    pedalCards.add(new PedalCardComponent(
        ToneForge::NodeId::Distortion, "DIST", juce::Colour(0xffef4444), ParamIDs::distBypass,
        { { "GAIN", ParamIDs::distGain }, { "FILT", ParamIDs::distFilter }, { "LVL", ParamIDs::distLevel } },
        apvts, ml, onPedalToggle));

    auto* wahCard = new PedalCardComponent(
        ToneForge::NodeId::Wah, "AUTO-WAH", juce::Colour(0xfff97316), ParamIDs::wahBypass,
        { { "SENS", ParamIDs::wahSens }, { "BASE", ParamIDs::wahPosition },
          { "Q", ParamIDs::wahQ }, { "MIX", ParamIDs::wahMix } },
        apvts, ml, onPedalToggle);
    wahCard->setExpressionMidiParam(ParamIDs::wahPosition);
    pedalCards.add(wahCard);

    pedalCards.add(new PedalCardComponent(
        ToneForge::NodeId::Chorus, "CHORUS", juce::Colour(0xff818cf8), ParamIDs::chorusBypass,
        { { "RAT", ParamIDs::chorusRate }, { "DEP", ParamIDs::chorusDepth }, { "MIX", ParamIDs::chorusMix } },
        apvts, ml, onPedalToggle));

    auto* delayCard = new PedalCardComponent(
        ToneForge::NodeId::Delay, "DELAY", juce::Colour(0xff06b6d4), ParamIDs::delayBypass,
        { { "TIM", ParamIDs::delayTime }, { "FBK", ParamIDs::delayFeedback }, { "MIX", ParamIDs::delayMix } },
        apvts, ml, onPedalToggle);
    delayCard->addToggleControl("Sync", ParamIDs::delaySync);
    delayCard->addComboControl(ParamIDs::delayDivision, { "1/2", "1/4", "1/8D", "1/8", "1/16" });
    pedalCards.add(delayCard);

    pedalCards.add(new PedalCardComponent(
        ToneForge::NodeId::Reverb, "REVERB", juce::Colour(0xffc084fc), ParamIDs::reverbBypass,
        { { "SIZ", ParamIDs::reverbSize }, { "DMP", ParamIDs::reverbDamping }, { "MIX", ParamIDs::reverbMix } },
        apvts, ml, onPedalToggle));

    auto* freezeCard = new PedalCardComponent(
        ToneForge::NodeId::Freeze, "FREEZE", juce::Colour(0xff67e8f9), ParamIDs::freezeBypass,
        { { "MIX", ParamIDs::freezeMix }, { "DEC", ParamIDs::freezeDecay } },
        apvts, ml, onPedalToggle);
    freezeCard->addToggleControl("HOLD", ParamIDs::freezeHold);
    pedalCards.add(freezeCard);

    auto* dblCard = new PedalCardComponent(
        ToneForge::NodeId::DoublerLooper, "DBL/LOOP", juce::Colour(0xfff43f5e), ParamIDs::doublerBypass,
        { { "SPR", ParamIDs::doublerSpread }, { "MIX", ParamIDs::doublerMix }, { "LVL", ParamIDs::looperLevel } },
        apvts, ml, onPedalToggle);
    dblCard->addComboControl(ParamIDs::looperState, { "Off", "Rec", "Play", "Ovd" });
    dblCard->addActionButton("Clr", [this]() { processor.getSignalChain().getDoublerLooper().clearLoop(); });
    pedalCards.add(dblCard);

    for (auto* card : pedalCards)
        content.addAndMakeVisible(card);

    setActiveTab(0);
    rebuildPedalRackOrder();
    startTimerHz(25);
}

ToneForgeAudioProcessorEditor::~ToneForgeAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void ToneForgeAudioProcessorEditor::setActiveTab(int tabIndex)
{
    activeTab = tabIndex;
    const bool showRig = (activeTab == 0);

    signalChainBar.setVisible(showRig);
    ampSection.setVisible(showRig);
    cabinetEqSection.setVisible(showRig);
    for (auto* card : pedalCards)
        card->setVisible(showRig);

    toneMatchSection.setVisible(!showRig);

    rigTabBtn.setColour(juce::TextButton::buttonColourId,
                        showRig ? Colors::accentCyan.withAlpha(0.32f) : Colors::bgCard);
    toneMatchTabBtn.setColour(juce::TextButton::buttonColourId,
                              !showRig ? Colors::accentAmber.withAlpha(0.35f) : Colors::bgCard);
    resized();
    repaint();
}

void ToneForgeAudioProcessorEditor::timerCallback()
{
    inputMeter.setLevelDb(processor.getInputStage().getInputLevelDb());
    outputMeter.setLevelDb(processor.getOutputStage().getOutputLevelDb());
    tunerView.setReading(processor.getInputStage().getTuner().computeReading());

    if (activeTab == 0)
    {
        for (auto* card : pedalCards)
            card->refreshStatus();
    }
    else
    {
        toneMatchSection.refreshVisuals();
    }
}

void ToneForgeAudioProcessorEditor::rebuildPedalRackOrder()
{
    resized();
    repaint();
}

void ToneForgeAudioProcessorEditor::saveUserPreset()
{
    presetChooser = std::make_unique<juce::FileChooser>(
        "Save ToneForge Preset",
        processor.getPresetManager().getDefaultUserPresetsFolder(),
        "*.tfpreset");

    presetChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                               [this](const juce::FileChooser& fc) {
                                   auto file = fc.getResult();
                                   if (file != juce::File())
                                   {
                                       if (!file.hasFileExtension(".tfpreset"))
                                           file = file.withFileExtension(".tfpreset");
                                       processor.getPresetManager().saveUserPreset(file);
                                   }
                               });
}

void ToneForgeAudioProcessorEditor::loadUserPreset()
{
    presetChooser = std::make_unique<juce::FileChooser>(
        "Load ToneForge Preset",
        processor.getPresetManager().getDefaultUserPresetsFolder(),
        "*.tfpreset");

    presetChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                               [this](const juce::FileChooser& fc) {
                                   const auto file = fc.getResult();
                                   if (file.existsAsFile())
                                   {
                                       processor.getPresetManager().loadUserPreset(file);
                                       signalChainBar.refreshFromChain();
                                       rebuildPedalRackOrder();
                                       ampSection.refreshAmpSkin();
                                       cabinetEqSection.refreshState();
                                   }
                               });
}

void ToneForgeAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(Colors::bgDark);
}

void ToneForgeAudioProcessorEditor::EditorContent::paint(juce::Graphics& g)
{
    editor.paintContent(g);
}

void ToneForgeAudioProcessorEditor::paintContent(juce::Graphics& g)
{
    g.fillAll(Colors::bgDark);

    // Top bar header strip
    auto header = juce::Rectangle<int>(0, 0, 1280, 820).removeFromTop(64).toFloat();
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff181c24), 0.0f, 0.0f,
                                           Colors::bgDark, 0.0f, header.getBottom(), false));
    g.fillRect(header);
    g.setColour(Colors::borderSubtle);
    g.drawHorizontalLine(63, 0.0f, 1280.0f);

    // Brand logo
    g.setColour(Colors::textPrimary);
    g.setFont(juce::FontOptions(20.0f, juce::Font::bold));
    g.drawText("TONEFORGE", 14, 10, 145, 24, juce::Justification::centredLeft);
    g.setColour(Colors::accentCyan);
    g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
    g.drawText("NEURAL GUITAR SUITE", 15, 34, 145, 14, juce::Justification::centredLeft);
}

void ToneForgeAudioProcessorEditor::resized()
{
    content.setBounds(0, 0, 1280, 820);
    content.setTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / 1280.0f));
    auto area = content.getLocalBounds();

    // 1. Top Bar (64px)
    auto topBar = area.removeFromTop(64).reduced(8, 6);
    topBar.removeFromLeft(142); // Brand logo space

    // Navigation Tabs (RIG | TONE MATCH)
    rigTabBtn.setBounds(topBar.removeFromLeft(56).reduced(2, 10));
    toneMatchTabBtn.setBounds(topBar.removeFromLeft(96).reduced(2, 10));

    // Preset controls
    auto presetArea = topBar.removeFromLeft(245);
    presetBox.setBounds(presetArea.removeFromLeft(155).reduced(2, 10));
    savePresetBtn.setBounds(presetArea.removeFromLeft(44).reduced(2, 10));
    loadPresetBtn.setBounds(presetArea.removeFromLeft(44).reduced(2, 10));

    // Meters & Output on right
    outputMeter.setBounds(topBar.removeFromRight(28));
    auto outCol = topBar.removeFromRight(56);
    outLabel.setBounds(outCol.removeFromBottom(12));
    outputMasterSlider.setBounds(outCol);

    auto pitchCol = topBar.removeFromRight(70);
    pitchLabel.setBounds(pitchCol.removeFromBottom(12));
    pitchSlider.setBounds(pitchCol);

    // Input Meter + Gain + Gate on left
    inputMeter.setBounds(topBar.removeFromLeft(28));
    auto inCol = topBar.removeFromLeft(56);
    inLabel.setBounds(inCol.removeFromBottom(12));
    inputGainSlider.setBounds(inCol);

    gateBtn.setBounds(topBar.removeFromLeft(58).reduced(0, 12));
    auto gateCol = topBar.removeFromLeft(56);
    gateLabel.setBounds(gateCol.removeFromBottom(12));
    gateThreshSlider.setBounds(gateCol);

    // Remaining center top bar = live chromatic tuner
    tunerView.setBounds(topBar.reduced(10, 6));

    // 2. Main workspace (either Rig view or Tone Match tab)
    area = area.reduced(8, 4);
    if (activeTab == 1)
    {
        toneMatchSection.setBounds(area);
        return;
    }

    signalChainBar.setBounds(area.removeFromTop(38));
    area.removeFromTop(6);

    // 3. Stompbox Row (ordered dynamically by SignalChain order!)
    auto pedalRow = area.removeFromTop(230);
    const auto order = processor.getSignalChain().getOrder();

    std::vector<PedalCardComponent*> orderedPedals;
    for (int slotIdx = 0; slotIdx < static_cast<int>(order.size()); ++slotIdx)
    {
        const auto nodeId = order[static_cast<size_t>(slotIdx)];
        if (!ToneForge::isPedalNode(nodeId))
            continue;

        for (auto* card : pedalCards)
        {
            if (card->getNodeId() == nodeId)
            {
                card->setChainSlotIndex(slotIdx);
                orderedPedals.push_back(card);
                break;
            }
        }
    }

    if (!orderedPedals.empty())
    {
        const int cardW = pedalRow.getWidth() / static_cast<int>(orderedPedals.size());
        for (auto* card : orderedPedals)
            card->setBounds(pedalRow.removeFromLeft(cardW).reduced(2));
    }

    area.removeFromTop(6);

    // 4. Center Amplifier Head (~240px)
    const int ampH = std::max(185, static_cast<int>(area.getHeight() * 0.54f));
    ampSection.setBounds(area.removeFromTop(ampH));
    area.removeFromTop(6);

    // 5. Bottom EQ + Dual-Mic Cabinet
    cabinetEqSection.setBounds(area);
}
