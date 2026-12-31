#include "SignalChainBar.h"
#include "../State/ParameterIDs.h"

namespace ToneForgeUI
{
    SignalChainBar::ChainSlotChip::ChainSlotChip(int idx, ToneForge::NodeId id, bool active)
        : slotIndex(idx), nodeId(id), isActive(active)
    {
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    }

    void SignalChainBar::ChainSlotChip::paint(juce::Graphics& g)
    {
        auto b = getLocalBounds().toFloat().reduced(1.5f);
        const bool isCore = !ToneForge::isPedalNode(nodeId);

        juce::Colour accent = Colors::accentCyan;
        if (nodeId == ToneForge::NodeId::Amp)     accent = Colors::accentRed;
        else if (nodeId == ToneForge::NodeId::EQ) accent = Colors::accentPurple;
        else if (nodeId == ToneForge::NodeId::Cabinet) accent = Colors::accentAmber;
        else if (isActive) accent = Colors::accentGreen;

        g.setColour(isCore ? juce::Colour(0xff232836) : Colors::bgCard);
        g.fillRoundedRectangle(b, 5.0f);

        g.setColour(isActive ? accent : Colors::borderSubtle);
        g.drawRoundedRectangle(b, 5.0f, isActive ? 1.6f : 1.0f);

        // Active status dot
        g.setColour(isActive ? accent : Colors::textMuted.withAlpha(0.3f));
        g.fillEllipse(b.getX() + 6.0f, b.getCentreY() - 3.0f, 6.0f, 6.0f);

        g.setColour(isActive ? Colors::textPrimary : Colors::textMuted);
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.drawText(ToneForge::getNodeName(nodeId), b.withTrimmedLeft(14.0f), juce::Justification::centredLeft);
    }

    void SignalChainBar::ChainSlotChip::mouseDrag(const juce::MouseEvent& e)
    {
        if (!dragStarted && e.getDistanceFromDragStart() > 4)
        {
            dragStarted = true;
            if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this))
                container->startDragging("ChainNode:" + juce::String(slotIndex), this);
        }
    }

    SignalChainBar::SignalChainBar(ToneForge::SignalChain& chainRef,
                                   juce::AudioProcessorValueTreeState& apvtsRef,
                                   std::function<void()> onOrderChangedCb)
        : chain(chainRef), apvts(apvtsRef), onOrderChanged(std::move(onOrderChangedCb))
    {
        addAndMakeVisible(resetOrderBtn);
        resetOrderBtn.onClick = [this]() {
            chain.resetOrderToDefault();
            refreshFromChain();
            if (onOrderChanged)
                onOrderChanged();
        };

        refreshFromChain();
    }

    bool SignalChainBar::isNodeActive(ToneForge::NodeId id) const
    {
        const char* bypassParam = nullptr;
        switch (id)
        {
            case ToneForge::NodeId::Compressor:    bypassParam = ParamIDs::compBypass; break;
            case ToneForge::NodeId::Overdrive:     bypassParam = ParamIDs::odBypass; break;
            case ToneForge::NodeId::TubeScreamer:  bypassParam = ParamIDs::tsBypass; break;
            case ToneForge::NodeId::Distortion:    bypassParam = ParamIDs::distBypass; break;
            case ToneForge::NodeId::Wah:           bypassParam = ParamIDs::wahBypass; break;
            case ToneForge::NodeId::Amp:           bypassParam = ParamIDs::ampBypass; break;
            case ToneForge::NodeId::EQ:            bypassParam = ParamIDs::eqBypass; break;
            case ToneForge::NodeId::Cabinet:       bypassParam = ParamIDs::cabBypass; break;
            case ToneForge::NodeId::Chorus:        bypassParam = ParamIDs::chorusBypass; break;
            case ToneForge::NodeId::Delay:         bypassParam = ParamIDs::delayBypass; break;
            case ToneForge::NodeId::Reverb:        bypassParam = ParamIDs::reverbBypass; break;
            case ToneForge::NodeId::Freeze:        bypassParam = ParamIDs::freezeBypass; break;
            case ToneForge::NodeId::DoublerLooper: bypassParam = ParamIDs::doublerBypass; break;
            case ToneForge::NodeId::Count:
            default: return false;
        }
        return apvts.getRawParameterValue(bypassParam)->load() < 0.5f;
    }

    void SignalChainBar::refreshFromChain()
    {
        chips.clear(true);
        const auto order = chain.getOrder();
        for (int i = 0; i < static_cast<int>(order.size()); ++i)
        {
            auto* chip = new ChainSlotChip(i, order[static_cast<size_t>(i)], isNodeActive(order[static_cast<size_t>(i)]));
            addAndMakeVisible(chip);
            chips.add(chip);
        }
        resized();
        repaint();
    }

    void SignalChainBar::paint(juce::Graphics& g)
    {
        auto bounds = getLocalBounds().toFloat();
        g.setColour(Colors::bgPanel);
        g.fillRoundedRectangle(bounds, 6.0f);
        g.setColour(Colors::borderSubtle);
        g.drawRoundedRectangle(bounds.reduced(0.5f), 6.0f, 1.0f);

        // Fixed IN badge on left
        auto inRect = juce::Rectangle<float>(6.0f, 6.0f, 54.0f, bounds.getHeight() - 12.0f);
        g.setColour(juce::Colour(0xff10222b));
        g.fillRoundedRectangle(inRect, 4.0f);
        g.setColour(Colors::accentCyan);
        g.drawRoundedRectangle(inRect, 4.0f, 1.0f);
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.drawText("IN/GATE", inRect, juce::Justification::centred);

        // Fixed OUT badge on right (before Reset button)
        auto outRect = juce::Rectangle<float>(bounds.getWidth() - 150.0f, 6.0f, 58.0f, bounds.getHeight() - 12.0f);
        g.setColour(juce::Colour(0xff10222b));
        g.fillRoundedRectangle(outRect, 4.0f);
        g.setColour(Colors::accentCyan);
        g.drawRoundedRectangle(outRect, 4.0f, 1.0f);
        g.drawText("OUT/PIT", outRect, juce::Justification::centred);

        // Drop insertion indicator
        if (hoverDropIndex >= 0 && hoverDropIndex <= chips.size())
        {
            float indicatorX = 66.0f;
            if (hoverDropIndex < chips.size())
                indicatorX = static_cast<float>(chips[hoverDropIndex]->getX()) - 2.0f;
            else if (!chips.isEmpty())
                indicatorX = static_cast<float>(chips.getLast()->getRight()) + 2.0f;

            g.setColour(Colors::accentCyan);
            g.fillRect(indicatorX, 4.0f, 3.0f, bounds.getHeight() - 8.0f);
        }
    }

    void SignalChainBar::resized()
    {
        const int w = getWidth();
        const int h = getHeight();
        resetOrderBtn.setBounds(w - 86, 6, 80, h - 12);

        const int startX = 66;
        const int endX   = w - 156;
        const int availW = std::max(100, endX - startX);
        const int count  = std::max(1, chips.size());
        const int chipW  = availW / count;

        for (int i = 0; i < chips.size(); ++i)
            chips[i]->setBounds(startX + i * chipW, 5, chipW - 2, h - 10);
    }

    bool SignalChainBar::isInterestedInDragSource(const SourceDetails& details)
    {
        return details.description.toString().startsWith("ChainNode:");
    }

    int SignalChainBar::getDropIndexForX(int x) const
    {
        for (int i = 0; i < chips.size(); ++i)
        {
            if (x < chips[i]->getBounds().getCentreX())
                return i;
        }
        return std::max(0, chips.size() - 1);
    }

    void SignalChainBar::itemDragMove(const SourceDetails& details)
    {
        hoverDropIndex = getDropIndexForX(details.localPosition.x);
        repaint();
    }

    void SignalChainBar::itemDragExit(const SourceDetails&)
    {
        hoverDropIndex = -1;
        repaint();
    }

    void SignalChainBar::itemDropped(const SourceDetails& details)
    {
        hoverDropIndex = -1;
        const auto desc = details.description.toString();
        if (!desc.startsWith("ChainNode:"))
            return;

        const int fromIdx = desc.fromFirstOccurrenceOf(":", false, false).getIntValue();
        const int toIdx   = getDropIndexForX(details.localPosition.x);

        chain.moveNode(fromIdx, toIdx);
        refreshFromChain();
        if (onOrderChanged)
            onOrderChanged();
    }
}
