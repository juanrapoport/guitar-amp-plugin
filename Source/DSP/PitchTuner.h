#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>

namespace ToneForge
{
    struct TunerReading
    {
        float frequencyHz = 0.0f;
        int midiNote      = -1;
        float cents       = 0.0f;
        bool valid        = false;
    };

    class PitchTuner
    {
    public:
        static constexpr int kBufferSize = 4096;

        PitchTuner() = default;

        void prepare(double sampleRate);
        void reset();

        // Called on audio thread (lock-free)
        void pushSamples(const float* monoSamples, int numSamples) noexcept;

        // Called on UI/timer thread to compute pitch from latest window
        TunerReading computeReading();

        static juce::String midiNoteToName(int midiNote);

    private:
        double currentSampleRate = 44100.0;
        std::array<float, kBufferSize> ringBuffer {};
        std::atomic<int> writePos { 0 };
        std::array<float, kBufferSize> analysisBuffer {};
        std::array<float, kBufferSize / 2> yinBuffer {};
    };
}
