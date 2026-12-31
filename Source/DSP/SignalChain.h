#pragma once

#include "ChainNode.h"
#include "Pedals.h"
#include "AmpNode.h"
#include "EqNode.h"
#include "CabinetNode.h"
#include <array>
#include <memory>

namespace ToneForge
{
    class SignalChain
    {
    public:
        SignalChain();

        void prepare(const juce::dsp::ProcessSpec& spec);
        void reset();
        void process(juce::AudioBuffer<float>& buffer,
                     juce::AudioProcessorValueTreeState& apvts,
                     const ProcessContextInfo& ctx);

        // Thread-safe dynamic chain reordering
        std::array<NodeId, kNumChainNodes> getOrder() const;
        void setOrder(const std::array<NodeId, kNumChainNodes>& newOrder);
        void moveNode(int fromIndex, int toIndex);
        void resetOrderToDefault();

        juce::String serializeOrder() const;
        void deserializeOrder(const juce::String& csv);

        AmpNode& getAmpNode() noexcept { return *ampNode; }
        const AmpNode& getAmpNode() const noexcept { return *ampNode; }
        CabinetNode& getCabinetNode() noexcept { return *cabinetNode; }
        const CabinetNode& getCabinetNode() const noexcept { return *cabinetNode; }
        DoublerLooperPedal& getDoublerLooper() noexcept { return *doublerLooper; }

    private:
        std::array<std::unique_ptr<ChainNode>, kNumChainNodes> nodes;

        // Non-owning typed pointers into `nodes`
        AmpNode* ampNode = nullptr;
        CabinetNode* cabinetNode = nullptr;
        DoublerLooperPedal* doublerLooper = nullptr;

        mutable juce::SpinLock orderLock;
        std::array<NodeId, kNumChainNodes> activeOrder = getDefaultChainOrder();
    };
}
