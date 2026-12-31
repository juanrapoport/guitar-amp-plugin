#pragma once

#include "ToneForgeLookAndFeel.h"
#include "../DSP/SignalChain.h"
#include <functional>

namespace ToneForgeUI
{
    class SignalChainBar final : public juce::Component,
                                 public juce::DragAndDropTarget
    {
    public:
        SignalChainBar(ToneForge::SignalChain& chainRef,
                       juce::AudioProcessorValueTreeState& apvtsRef,
                       std::function<void()> onOrderChangedCb);

        void refreshFromChain();
        void paint(juce::Graphics& g) override;
        void resized() override;

        bool isInterestedInDragSource(const SourceDetails& details) override;
        void itemDragMove(const SourceDetails& details) override;
        void itemDragExit(const SourceDetails&) override;
        void itemDropped(const SourceDetails& details) override;

    private:
        class ChainSlotChip final : public juce::Component
        {
        public:
            ChainSlotChip(int idx, ToneForge::NodeId id, bool active);
            void paint(juce::Graphics& g) override;
            void mouseDrag(const juce::MouseEvent& e) override;

            int slotIndex = 0;
            ToneForge::NodeId nodeId = ToneForge::NodeId::Compressor;
            bool isActive = false;
            bool dragStarted = false;
            void mouseUp(const juce::MouseEvent&) override { dragStarted = false; }
        };

        int getDropIndexForX(int x) const;
        bool isNodeActive(ToneForge::NodeId id) const;

        ToneForge::SignalChain& chain;
        juce::AudioProcessorValueTreeState& apvts;
        std::function<void()> onOrderChanged;

        juce::OwnedArray<ChainSlotChip> chips;
        juce::TextButton resetOrderBtn { "Reset Chain" };
        int hoverDropIndex = -1;
    };
}
