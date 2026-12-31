#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>

namespace ToneForge
{
    class TubeAmpModel
    {
    public:
        enum Model
        {
            EVH5150,
            MesaDualRec
        };

        void prepare(double sampleRate, size_t channels);
        void reset() noexcept;
        void setParameters(Model model, float gain, float bass, float mid, float treble,
                           float presence, float master) noexcept;
        void process(juce::dsp::AudioBlock<float> block) noexcept;

    private:
        struct Biquad
        {
            void setLowPass(double sampleRate, float frequency, float q = 0.707f) noexcept;
            void setHighPass(double sampleRate, float frequency, float q = 0.707f) noexcept;
            void setLowShelf(double sampleRate, float frequency, float gainDb) noexcept;
            void setHighShelf(double sampleRate, float frequency, float gainDb) noexcept;
            void setPeak(double sampleRate, float frequency, float q, float gainDb) noexcept;
            float process(float input) noexcept;
            void clear() noexcept { z1 = 0.0f; z2 = 0.0f; }

            float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
            float a1 = 0.0f, a2 = 0.0f;
            float z1 = 0.0f, z2 = 0.0f;
        };

        struct OnePole
        {
            float process(float input, float coefficient) noexcept
            {
                state += coefficient * (input - state);
                return state;
            }
            void clear() noexcept { state = 0.0f; }
            float state = 0.0f;
        };

        struct TriodeStage
        {
            float gain = 1.0f;
            float bias = 0.0f;
            std::array<Biquad, 2> coupling;
            std::array<Biquad, 2> miller;
        };

        void configureModel() noexcept;
        void updateToneStack() noexcept;
        void updatePowerAmpFilters() noexcept;

        Model activeModel = EVH5150;
        double sampleRate = 192000.0;
        size_t numChannels = 2;
        int stageCount = 4;
        float sagAmount = 0.12f;
        float outputTrim = 0.55f;
        float lastGain = -1.0f;
        float lastBass = -1.0f;
        float lastMid = -1.0f;
        float lastTreble = -1.0f;
        float lastPresence = -1.0f;
        float lastMaster = -1.0f;
        float stage2Target = 8.0f;
        float paDriveTarget = 2.0f;
        float outLevelTarget = 0.55f;
        float sagAttackCoefficient = 0.0f;
        float sagReleaseCoefficient = 0.0f;
        juce::SmoothedValue<float> stage2Gain;
        juce::SmoothedValue<float> paDrive;
        juce::SmoothedValue<float> outLevel;
        std::array<Biquad, 2> inputHighPass;
        std::array<Biquad, 2> brightShelf;
        std::array<TriodeStage, 4> stages;
        std::array<Biquad, 2> bassShelf;
        std::array<Biquad, 2> midPeak;
        std::array<Biquad, 2> trebleShelf;
        std::array<Biquad, 2> resonanceShelf;
        std::array<Biquad, 2> presenceShelf;
        std::array<Biquad, 2> finalLowPass;
        std::array<OnePole, 2> sagEnvelope;
    };
}
