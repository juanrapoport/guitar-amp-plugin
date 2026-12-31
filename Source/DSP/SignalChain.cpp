#include "SignalChain.h"
#include <algorithm>
#include <bitset>
#include <vector>

namespace ToneForge
{
    SignalChain::SignalChain()
    {
        auto make = [&](NodeId id, std::unique_ptr<ChainNode> node) {
            nodes[static_cast<size_t>(id)] = std::move(node);
        };

        make(NodeId::Compressor,   std::make_unique<CompressorPedal>());
        make(NodeId::Overdrive,    std::make_unique<OverdrivePedal>());
        make(NodeId::TubeScreamer, std::make_unique<TubeScreamerPedal>());
        make(NodeId::Distortion,   std::make_unique<DistortionPedal>());
        make(NodeId::Wah,          std::make_unique<WahPedal>());

        auto amp = std::make_unique<AmpNode>();
        ampNode = amp.get();
        make(NodeId::Amp, std::move(amp));

        make(NodeId::EQ, std::make_unique<EqNode>());

        auto cab = std::make_unique<CabinetNode>();
        cabinetNode = cab.get();
        make(NodeId::Cabinet, std::move(cab));

        make(NodeId::Chorus, std::make_unique<ChorusPedal>());
        make(NodeId::Delay,  std::make_unique<DelayPedal>());
        make(NodeId::Reverb, std::make_unique<ReverbPedal>());
        make(NodeId::Freeze, std::make_unique<FreezePedal>());

        auto dbl = std::make_unique<DoublerLooperPedal>();
        doublerLooper = dbl.get();
        make(NodeId::DoublerLooper, std::move(dbl));
    }

    void SignalChain::prepare(const juce::dsp::ProcessSpec& spec)
    {
        for (auto& node : nodes)
        {
            if (node)
                node->prepare(spec);
        }
    }

    void SignalChain::reset()
    {
        for (auto& node : nodes)
        {
            if (node)
                node->reset();
        }
    }

    void SignalChain::process(juce::AudioBuffer<float>& buffer,
                              juce::AudioProcessorValueTreeState& apvts,
                              const ProcessContextInfo& ctx)
    {
        std::array<NodeId, kNumChainNodes> localOrder;
        {
            const juce::SpinLock::ScopedLockType lock(orderLock);
            localOrder = activeOrder;
        }

        for (NodeId id : localOrder)
        {
            auto& node = nodes[static_cast<size_t>(id)];
            if (node)
            {
                node->updateParameters(apvts, ctx);
                node->process(buffer, ctx);
            }
        }
    }

    std::array<NodeId, kNumChainNodes> SignalChain::getOrder() const
    {
        const juce::SpinLock::ScopedLockType lock(orderLock);
        return activeOrder;
    }

    void SignalChain::setOrder(const std::array<NodeId, kNumChainNodes>& newOrder)
    {
        // Validate permutation (all nodes present exactly once)
        std::bitset<kNumChainNodes> seen;
        for (NodeId id : newOrder)
        {
            const auto idx = static_cast<size_t>(id);
            if (idx >= kNumChainNodes || seen.test(idx))
                return;
            seen.set(idx);
        }

        const juce::SpinLock::ScopedLockType lock(orderLock);
        activeOrder = newOrder;
    }

    void SignalChain::moveNode(int fromIndex, int toIndex)
    {
        if (fromIndex == toIndex)
            return;
        if (fromIndex < 0 || fromIndex >= static_cast<int>(kNumChainNodes)
            || toIndex < 0 || toIndex >= static_cast<int>(kNumChainNodes))
            return;

        const juce::SpinLock::ScopedLockType lock(orderLock);
        const NodeId moving = activeOrder[static_cast<size_t>(fromIndex)];
        if (fromIndex < toIndex)
        {
            for (int i = fromIndex; i < toIndex; ++i)
                activeOrder[static_cast<size_t>(i)] = activeOrder[static_cast<size_t>(i + 1)];
        }
        else
        {
            for (int i = fromIndex; i > toIndex; --i)
                activeOrder[static_cast<size_t>(i)] = activeOrder[static_cast<size_t>(i - 1)];
        }
        activeOrder[static_cast<size_t>(toIndex)] = moving;
    }

    void SignalChain::resetOrderToDefault()
    {
        const juce::SpinLock::ScopedLockType lock(orderLock);
        activeOrder = getDefaultChainOrder();
    }

    juce::String SignalChain::serializeOrder() const
    {
        const auto ord = getOrder();
        juce::StringArray parts;
        for (NodeId id : ord)
            parts.add(juce::String(static_cast<int>(id)));
        return parts.joinIntoString(",");
    }

    void SignalChain::deserializeOrder(const juce::String& csv)
    {
        auto tokens = juce::StringArray::fromTokens(csv, ",", "");
        std::vector<NodeId> parsed;
        std::bitset<kNumChainNodes> seen;
        for (const auto& token : tokens)
        {
            const auto trimmed = token.trim();
            if (trimmed.isEmpty() || !trimmed.containsOnly("0123456789"))
                continue;
            const int v = trimmed.getIntValue();
            if (v < 0 || v >= static_cast<int>(kNumChainNodes))
                continue;
            const auto index = static_cast<size_t>(v);
            if (seen.test(index))
                continue;
            parsed.push_back(static_cast<NodeId>(v));
            seen.set(index);
        }

        const auto defaultOrder = getDefaultChainOrder();
        for (const auto id : defaultOrder)
        {
            const auto index = static_cast<size_t>(id);
            if (seen.test(index))
                continue;

            auto predecessor = std::find(defaultOrder.begin(), defaultOrder.end(), id);
            if (predecessor == defaultOrder.begin())
                parsed.insert(parsed.begin(), id);
            else
            {
                const auto previous = *(predecessor - 1);
                const auto previousPosition = std::find(parsed.begin(), parsed.end(), previous);
                if (previousPosition == parsed.end())
                    parsed.insert(parsed.begin(), id);
                else
                    parsed.insert(previousPosition + 1, id);
            }
            seen.set(index);
        }

        std::array<NodeId, kNumChainNodes> completed {};
        std::copy(parsed.begin(), parsed.end(), completed.begin());
        setOrder(completed);
    }
}
