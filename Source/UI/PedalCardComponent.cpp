#include "PedalCardComponent.h"

namespace ToneForgeUI
{
    PedalCardComponent::PedalCardComponent(ToneForge::NodeId id,
                                           const juce::String& title,
                                           juce::Colour accentColour,
                                           const juce::String& bypassParamId,
                                           const std::vector<PedalKnobSpec>& knobSpecs,
                                           juce::AudioProcessorValueTreeState& apvtsRef,
                                           ToneForge::MidiLearnManager& midiRef,
                                           std::function<void()> onBypassOrStateChanged)
        : nodeId(id),
          titleText(title),
          accent(accentColour),
          bypassId(bypassParamId),
          apvts(apvtsRef),
          midiLearn(midiRef),
          onChanged(std::move(onBypassOrStateChanged))
    {
        for (const auto& spec : knobSpecs)
        {
            auto* unit = new KnobUnit();
            styleKnob(unit->slider, accent);
            unit->slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            unit->label.setText(spec.label, juce::dontSendNotification);
            unit->label.setJustificationType(juce::Justification::centred);
            unit->label.setFont(juce::FontOptions(9.5f, juce::Font::bold));
            unit->label.setColour(juce::Label::textColourId, Colors::textMuted);

            addAndMakeVisible(unit->slider);
            addAndMakeVisible(unit->label);
            unit->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                apvts, spec.paramId, unit->slider);
            knobs.add(unit);
        }

        footswitchBtn.setButtonText("ENGAGE");
        footswitchBtn.onClick = [this]() {
            if (auto* param = apvts.getParameter(bypassId))
            {
                const float cur = param->getValue();
                param->setValueNotifyingHost(cur > 0.5f ? 0.0f : 1.0f);
                refreshStatus();
                if (onChanged)
                    onChanged();
            }
        };
        addAndMakeVisible(footswitchBtn);

        midiLearnBtn.setTooltip("MIDI Learn: click then move a MIDI CC controller");
        midiLearnBtn.onClick = [this]() {
            if (expressionParamId.isNotEmpty())
            {
                // For Wah: right-click or menu lets user learn either Footswitch or Wah Expression
                juce::PopupMenu m;
                m.addItem(1, "Learn Bypass Footswitch (CC Toggle)");
                m.addItem(2, "Learn Wah Expression (CC 0-127)");
                m.addItem(3, "Clear MIDI Mappings");
                m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&midiLearnBtn),
                                [this](int res) {
                                    if (res == 1) midiLearn.startLearning(bypassId, true);
                                    else if (res == 2) midiLearn.startLearning(expressionParamId, false);
                                    else if (res == 3) {
                                        midiLearn.clearMappingForParam(bypassId);
                                        midiLearn.clearMappingForParam(expressionParamId);
                                    }
                                    refreshStatus();
                                });
            }
            else
            {
                if (midiLearn.isLearning() && midiLearn.getLearningParamId() == bypassId)
                    midiLearn.cancelLearning();
                else
                    midiLearn.startLearning(bypassId, true);
                refreshStatus();
            }
        };
        addAndMakeVisible(midiLearnBtn);

        refreshStatus();
    }

    void PedalCardComponent::addToggleControl(const juce::String& label, const juce::String& paramId)
    {
        extraToggle = std::make_unique<juce::ToggleButton>(label);
        extraToggle->setColour(juce::ToggleButton::tickColourId, accent);
        addAndMakeVisible(*extraToggle);
        extraToggleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, paramId, *extraToggle);
        resized();
    }

    void PedalCardComponent::addComboControl(const juce::String& paramId, const juce::StringArray& items)
    {
        extraCombo = std::make_unique<juce::ComboBox>();
        extraCombo->addItemList(items, 1);
        addAndMakeVisible(*extraCombo);
        extraComboAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, paramId, *extraCombo);
        resized();
    }

    void PedalCardComponent::addActionButton(const juce::String& label, std::function<void()> cb)
    {
        extraActionBtn = std::make_unique<juce::TextButton>(label);
        extraActionBtn->onClick = std::move(cb);
        addAndMakeVisible(*extraActionBtn);
        resized();
    }

    void PedalCardComponent::refreshStatus()
    {
        isBypassed = apvts.getRawParameterValue(bypassId)->load() > 0.5f;
        footswitchBtn.setButtonText(isBypassed ? "OFF" : "ON");
        footswitchBtn.setColour(juce::TextButton::buttonColourId,
                                isBypassed ? juce::Colour(0xff1b1f29) : accent.withAlpha(0.28f));

        const bool learningThis = midiLearn.isLearning()
            && (midiLearn.getLearningParamId() == bypassId
                || (expressionParamId.isNotEmpty() && midiLearn.getLearningParamId() == expressionParamId));

        const int cc = midiLearn.getCcForParam(bypassId);
        const int exprCc = expressionParamId.isNotEmpty() ? midiLearn.getCcForParam(expressionParamId) : -1;

        if (learningThis)
            midiLearnBtn.setButtonText("LRN..");
        else if (exprCc >= 0)
            midiLearnBtn.setButtonText("CC" + juce::String(exprCc));
        else if (cc >= 0)
            midiLearnBtn.setButtonText("CC" + juce::String(cc));
        else
            midiLearnBtn.setButtonText("MIDI");

        midiLearnBtn.setColour(juce::TextButton::buttonColourId,
                               learningThis ? Colors::accentAmber.withAlpha(0.45f) : Colors::bgDark);
        repaint();
    }

    void PedalCardComponent::paint(juce::Graphics& g)
    {
        auto b = getLocalBounds().toFloat().reduced(2.0f);

        // Stompbox metallic body gradient
        juce::Colour topCol = accent.interpolatedWith(Colors::bgCard, isBypassed ? 0.88f : 0.72f);
        juce::Colour botCol = Colors::bgDark.interpolatedWith(Colors::bgPanel, 0.5f);
        g.setGradientFill(juce::ColourGradient(topCol, b.getX(), b.getY(), botCol, b.getX(), b.getBottom(), false));
        g.fillRoundedRectangle(b, 8.0f);

        g.setColour(isBypassed ? Colors::borderSubtle : accent.withAlpha(0.85f));
        g.drawRoundedRectangle(b, 8.0f, isBypassed ? 1.0f : 1.6f);

        // Top accent header bar (drag handle)
        auto header = b.removeFromTop(24.0f);
        g.setColour(accent.withAlpha(isBypassed ? 0.14f : 0.30f));
        g.fillRoundedRectangle(header.withTrimmedBottom(-4.0f), 7.0f);

        // Glowing LED
        const float ledX = header.getX() + 8.0f;
        const float ledY = header.getCentreY() - 4.0f;
        if (!isBypassed)
        {
            g.setColour(accent.withAlpha(0.35f));
            g.fillEllipse(ledX - 3.0f, ledY - 3.0f, 14.0f, 14.0f);
        }
        g.setColour(isBypassed ? juce::Colour(0xff2a2f3a) : accent.brighter(0.3f));
        g.fillEllipse(ledX, ledY, 8.0f, 8.0f);

        // Title
        g.setColour(Colors::textPrimary);
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(titleText, header.withTrimmedLeft(20.0f).withTrimmedRight(38.0f), juce::Justification::centredLeft);

        // Metallic stompbox footswitch ring visual behind bottom button
        auto footArea = getLocalBounds().toFloat().removeFromBottom(30.0f).reduced(8.0f, 3.0f);
        g.setColour(juce::Colour(0xff0b0d11));
        g.fillRoundedRectangle(footArea, 5.0f);
    }

    void PedalCardComponent::resized()
    {
        auto area = getLocalBounds().reduced(5);
        auto header = area.removeFromTop(22);
        midiLearnBtn.setBounds(header.removeFromRight(36).reduced(1));

        auto bottom = area.removeFromBottom(24);
        footswitchBtn.setBounds(bottom.reduced(4, 1));

        // Optional extra control strip
        if (extraToggle || extraCombo || extraActionBtn)
        {
            auto extraRow = area.removeFromBottom(20);
            int numExtras = (extraToggle ? 1 : 0) + (extraCombo ? 1 : 0) + (extraActionBtn ? 1 : 0);
            int eachW = extraRow.getWidth() / std::max(1, numExtras);
            if (extraToggle)    extraToggle->setBounds(extraRow.removeFromLeft(eachW).reduced(1));
            if (extraCombo)     extraCombo->setBounds(extraRow.removeFromLeft(eachW).reduced(1));
            if (extraActionBtn) extraActionBtn->setBounds(extraRow.reduced(1));
        }

        // Layout knobs in a neat grid (2x2 or 3-across)
        const int n = knobs.size();
        if (n == 0)
            return;

        const int cols = (n <= 2) ? n : (n == 3 ? 3 : 2);
        const int rows = (n + cols - 1) / cols;
        const int cellW = area.getWidth() / cols;
        const int cellH = area.getHeight() / rows;

        for (int i = 0; i < n; ++i)
        {
            const int r = i / cols;
            const int c = i % cols;
            auto cell = juce::Rectangle<int>(area.getX() + c * cellW, area.getY() + r * cellH, cellW, cellH).reduced(1);
            knobs[i]->label.setBounds(cell.removeFromBottom(12));
            knobs[i]->slider.setBounds(cell);
        }
    }

    void PedalCardComponent::mouseDrag(const juce::MouseEvent& e)
    {
        // Drag from header bar to reorder pedal directly in the signal chain
        if (!dragStarted && e.getMouseDownY() <= 26 && e.getDistanceFromDragStart() > 5)
        {
            dragStarted = true;
            if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this))
                container->startDragging("ChainNode:" + juce::String(chainSlotIndex), this);
        }
    }
}
