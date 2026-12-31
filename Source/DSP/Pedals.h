#pragma once

#include "ChainNode.h"
#include <array>
#include <vector>

namespace ToneForge
{
    // 1. Compressor
    class CompressorPedal final : public ChainNode
    {
    public:
        CompressorPedal() : ChainNode(NodeId::Compressor) {}
        void prepare(const juce::dsp::ProcessSpec& spec) override;
        void reset() override;
        void updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo& ctx) override;
        void process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx) override;

    private:
        bool bypassed = true;
        float makeupGain = 1.0f;
        juce::dsp::Compressor<float> comp;
    };

    // 2. Overdrive / Boost (OD-1 style, oversampled)
    class OverdrivePedal final : public ChainNode
    {
    public:
        OverdrivePedal() : ChainNode(NodeId::Overdrive) {}
        void prepare(const juce::dsp::ProcessSpec& spec) override;
        void reset() override;
        void updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo& ctx) override;
        void process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx) override;

    private:
        bool bypassed = true;
        float drive = 0.5f;
        float tone = 0.55f;
        float level = 0.65f;
        double sampleRate = 44100.0;

        std::unique_ptr<juce::dsp::Oversampling<float>> os2x;
        std::unique_ptr<juce::dsp::Oversampling<float>> os4x;
        std::array<juce::dsp::IIR::Filter<float>, 2> preHp;
        std::array<juce::dsp::IIR::Filter<float>, 2> postLp;
    };

    // 3. Tube Screamer (TS808 style: HPF + symmetric soft clipping, oversampled)
    class TubeScreamerPedal final : public ChainNode
    {
    public:
        TubeScreamerPedal() : ChainNode(NodeId::TubeScreamer) {}
        void prepare(const juce::dsp::ProcessSpec& spec) override;
        void reset() override;
        void updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo& ctx) override;
        void process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx) override;

    private:
        bool bypassed = true;
        float drive = 0.35f;
        float tone = 0.6f;
        float level = 0.7f;
        double sampleRate = 44100.0;

        std::unique_ptr<juce::dsp::Oversampling<float>> os2x;
        std::unique_ptr<juce::dsp::Oversampling<float>> os4x;
        std::array<juce::dsp::IIR::Filter<float>, 2> midHumpHp;
        std::array<juce::dsp::IIR::Filter<float>, 2> toneLp;
    };

    class DistortionPedal final : public ChainNode
    {
    public:
        DistortionPedal() : ChainNode(NodeId::Distortion) {}
        void prepare(const juce::dsp::ProcessSpec& spec) override;
        void reset() override;
        void updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo& ctx) override;
        void process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx) override;

    private:
        bool bypassed = true;
        double sampleRate = 44100.0;
        juce::SmoothedValue<float> smoothedGain;
        juce::SmoothedValue<float> smoothedLevel;
        float filter = 0.5f;
        std::array<float, 2> hpInput {};
        std::array<float, 2> hpOutput {};
        std::array<float, 2> gainLpState {};
        std::array<float, 2> toneLpState {};
        std::unique_ptr<juce::dsp::Oversampling<float>> os2x;
        std::unique_ptr<juce::dsp::Oversampling<float>> os4x;
    };

    // 4. Wah / Expression Pedal (MIDI CC controllable)
    class WahPedal final : public ChainNode
    {
    public:
        WahPedal() : ChainNode(NodeId::Wah) {}
        void prepare(const juce::dsp::ProcessSpec& spec) override;
        void reset() override;
        void updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo& ctx) override;
        void process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx) override;
        float getCurrentCenterFrequency() const noexcept { return currentCenterFrequency.load(std::memory_order_relaxed); }

    private:
        bool bypassed = true;
        float position = 0.5f;
        float sensitivity = 0.6f;
        float qVal = 4.5f;
        float mix = 1.0f;
        double sampleRate = 44100.0;
        float envelope = 0.0f;
        float attackCoefficient = 0.0f;
        float releaseCoefficient = 0.0f;
        std::atomic<float> currentCenterFrequency { 300.0f };
        std::array<juce::dsp::StateVariableTPTFilter<float>, 2> bpFilter;
    };

    // 5. Chorus (LFO + modulated fractional delay)
    class ChorusPedal final : public ChainNode
    {
    public:
        ChorusPedal() : ChainNode(NodeId::Chorus) {}
        void prepare(const juce::dsp::ProcessSpec& spec) override;
        void reset() override;
        void updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo& ctx) override;
        void process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx) override;

    private:
        bool bypassed = true;
        float rate = 1.2f;
        float depth = 0.45f;
        float mix = 0.4f;
        double sampleRate = 44100.0;
        float lfoPhase = 0.0f;
        std::array<juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd>, 2> delayLines;
    };

    // 6. Delay (feedback delay with host tempo sync)
    class DelayPedal final : public ChainNode
    {
    public:
        DelayPedal() : ChainNode(NodeId::Delay) {}
        void prepare(const juce::dsp::ProcessSpec& spec) override;
        void reset() override;
        void updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo& ctx) override;
        void process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx) override;

    private:
        bool bypassed = true;
        float timeMs = 380.0f;
        float feedback = 0.35f;
        float mix = 0.3f;
        bool sync = false;
        int division = 1;
        double sampleRate = 44100.0;
        juce::SmoothedValue<float> smoothedDelaySamples;
        std::array<juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear>, 2> delayLines;
        std::array<juce::dsp::IIR::Filter<float>, 2> feedbackLp;
    };

    // 7. Reverb (juce::dsp::Reverb)
    class ReverbPedal final : public ChainNode
    {
    public:
        ReverbPedal() : ChainNode(NodeId::Reverb) {}
        void prepare(const juce::dsp::ProcessSpec& spec) override;
        void reset() override;
        void updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo& ctx) override;
        void process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx) override;

    private:
        bool bypassed = true;
        juce::dsp::Reverb reverb;
        juce::dsp::Reverb::Parameters params;
    };

    // 8. Freeze / Sustain (granular crossfaded loop freezer)
    class FreezePedal final : public ChainNode
    {
    public:
        FreezePedal() : ChainNode(NodeId::Freeze) {}
        void prepare(const juce::dsp::ProcessSpec& spec) override;
        void reset() override;
        void updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo& ctx) override;
        void process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx) override;

    private:
        bool bypassed = true;
        bool hold = false;
        bool wasHolding = false;
        float mix = 0.5f;
        float decay = 0.7f;
        double sampleRate = 44100.0;

        int grainLen = 8192;
        std::array<std::vector<float>, 2> captureRing;
        std::array<std::vector<float>, 2> frozenGrain;
        int ringWritePos = 0;
        int grainReadPos = 0;
        float freezeEnv = 0.0f;
    };

    // 9. Doubler / Looper
    class DoublerLooperPedal final : public ChainNode
    {
    public:
        DoublerLooperPedal() : ChainNode(NodeId::DoublerLooper) {}
        void prepare(const juce::dsp::ProcessSpec& spec) override;
        void reset() override;
        void updateParameters(juce::AudioProcessorValueTreeState& apvts, const ProcessContextInfo& ctx) override;
        void process(juce::AudioBuffer<float>& buffer, const ProcessContextInfo& ctx) override;

        void clearLoop() noexcept { clearRequested.store(true, std::memory_order_relaxed); }

    private:
        bool bypassed = true;
        float spreadMs = 16.0f;
        float doublerMix = 0.5f;
        int looperMode = 0; // 0=Off, 1=Record, 2=Play, 3=Overdub
        int prevLooperMode = 0;
        float looperLevel = 0.8f;
        double sampleRate = 44100.0;

        // Doubler state
        float modPhase = 0.0f;
        juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> rightDelay;

        // Looper state (up to 30 seconds stereo)
        std::array<std::vector<float>, 2> loopBuffer;
        int maxLoopSamples = 0;
        int loopLength = 0;
        int loopPos = 0;
        std::atomic<bool> clearRequested { false };
    };
}
