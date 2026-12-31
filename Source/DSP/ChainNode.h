#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>

namespace ToneForge
{
    enum class NodeId : int
    {
        Compressor = 0,
        Overdrive,
        TubeScreamer,
        Wah,
        Amp,
        EQ,
        Cabinet,
        Chorus,
        Delay,
        Reverb,
        Freeze,
        DoublerLooper,
        Distortion,
        Count
    };

    inline constexpr size_t kNumChainNodes = static_cast<size_t>(NodeId::Count);

    inline constexpr std::array<NodeId, kNumChainNodes> getDefaultChainOrder()
    {
        return {
            NodeId::Compressor,
            NodeId::Overdrive,
            NodeId::TubeScreamer,
            NodeId::Distortion,
            NodeId::Wah,
            NodeId::Amp,
            NodeId::EQ,
            NodeId::Cabinet,
            NodeId::Chorus,
            NodeId::Delay,
            NodeId::Reverb,
            NodeId::Freeze,
            NodeId::DoublerLooper
        };
    }

    inline juce::String getNodeName(NodeId id)
    {
        switch (id)
        {
            case NodeId::Compressor:    return "COMP";
            case NodeId::Overdrive:     return "OD-1";
            case NodeId::TubeScreamer:  return "TS808";
            case NodeId::Distortion:    return "DIST";
            case NodeId::Wah:           return "A-WAH";
            case NodeId::Amp:           return "AMP";
            case NodeId::EQ:            return "EQ";
            case NodeId::Cabinet:       return "CAB";
            case NodeId::Chorus:        return "CHORUS";
            case NodeId::Delay:         return "DELAY";
            case NodeId::Reverb:        return "REVERB";
            case NodeId::Freeze:        return "FREEZE";
            case NodeId::DoublerLooper: return "DBL/LOOP";
            case NodeId::Count:
            default:                    return "NODE";
        }
    }

    inline bool isPedalNode(NodeId id)
    {
        return id != NodeId::Amp && id != NodeId::EQ && id != NodeId::Cabinet;
    }

    struct ProcessContextInfo
    {
        double sampleRate = 44100.0;
        double bpm        = 120.0;
        int oversamplingIndex = 1; // 0 = 2x, 1 = 4x
    };

    class ChainNode
    {
    public:
        explicit ChainNode(NodeId id) : nodeId(id) {}
        virtual ~ChainNode() = default;

        NodeId getId() const noexcept { return nodeId; }

        virtual void prepare(const juce::dsp::ProcessSpec& spec) = 0;
        virtual void reset() = 0;
        virtual void updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo& ctx) = 0;
        virtual void process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx) = 0;

    protected:
        NodeId nodeId;
    };
}
