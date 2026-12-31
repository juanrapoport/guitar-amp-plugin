#include "PitchTuner.h"
#include <cmath>
#include <algorithm>

namespace ToneForge
{
    void PitchTuner::prepare(double sampleRate)
    {
        currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
        reset();
    }

    void PitchTuner::reset()
    {
        ringBuffer.fill(0.0f);
        writePos.store(0, std::memory_order_relaxed);
    }

    void PitchTuner::pushSamples(const float* monoSamples, int numSamples) noexcept
    {
        int pos = writePos.load(std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            ringBuffer[static_cast<size_t>(pos)] = monoSamples[i];
            pos = (pos + 1) & (kBufferSize - 1);
        }
        writePos.store(pos, std::memory_order_release);
    }

    TunerReading PitchTuner::computeReading()
    {
        TunerReading result;
        const int pos = writePos.load(std::memory_order_acquire);

        // Copy contiguous window
        double energy = 0.0;
        for (int i = 0; i < kBufferSize; ++i)
        {
            const float s = ringBuffer[static_cast<size_t>((pos + i) & (kBufferSize - 1))];
            analysisBuffer[static_cast<size_t>(i)] = s;
            energy += static_cast<double>(s) * static_cast<double>(s);
        }

        const double rms = std::sqrt(energy / static_cast<double>(kBufferSize));
        if (rms < 0.004)
            return result;

        // YIN autocorrelation difference function (covers ~55 Hz to ~1400 Hz for guitar)
        const int halfSize = kBufferSize / 2;
        const int minTau = std::max(16, static_cast<int>(currentSampleRate / 1400.0));
        const int maxTau = std::min(halfSize - 1, static_cast<int>(currentSampleRate / 50.0));

        yinBuffer.fill(0.0f);
        for (int tau = minTau; tau <= maxTau; ++tau)
        {
            float sum = 0.0f;
            for (int i = 0; i < halfSize; ++i)
            {
                const float diff = analysisBuffer[static_cast<size_t>(i)] - analysisBuffer[static_cast<size_t>(i + tau)];
                sum += diff * diff;
            }
            yinBuffer[static_cast<size_t>(tau)] = sum;
        }

        // Cumulative mean normalized difference
        float runningSum = 0.0f;
        for (int tau = 1; tau <= maxTau; ++tau)
        {
            runningSum += yinBuffer[static_cast<size_t>(tau)];
            if (runningSum > 1e-12f)
                yinBuffer[static_cast<size_t>(tau)] = yinBuffer[static_cast<size_t>(tau)] * static_cast<float>(tau) / runningSum;
            else
                yinBuffer[static_cast<size_t>(tau)] = 1.0f;
        }

        // Find first dip below threshold
        constexpr float kThreshold = 0.15f;
        int bestTau = -1;
        for (int tau = minTau; tau < maxTau; ++tau)
        {
            if (yinBuffer[static_cast<size_t>(tau)] < kThreshold)
            {
                while (tau + 1 < maxTau && yinBuffer[static_cast<size_t>(tau + 1)] < yinBuffer[static_cast<size_t>(tau)])
                    ++tau;
                bestTau = tau;
                break;
            }
        }

        if (bestTau < minTau)
            return result;

        // Parabolic interpolation for sub-sample accuracy
        float refinedTau = static_cast<float>(bestTau);
        if (bestTau > minTau && bestTau < maxTau - 1)
        {
            const float s0 = yinBuffer[static_cast<size_t>(bestTau - 1)];
            const float s1 = yinBuffer[static_cast<size_t>(bestTau)];
            const float s2 = yinBuffer[static_cast<size_t>(bestTau + 1)];
            const float denom = 2.0f * (2.0f * s1 - s2 - s0);
            if (std::abs(denom) > 1e-9f)
                refinedTau += (s2 - s0) / denom;
        }

        const float freq = static_cast<float>(currentSampleRate) / refinedTau;
        if (freq < 45.0f || freq > 1500.0f)
            return result;

        const float exactMidi = 69.0f + 12.0f * std::log2(freq / 440.0f);
        const int nearestMidi = static_cast<int>(std::round(exactMidi));
        const float cents = (exactMidi - static_cast<float>(nearestMidi)) * 100.0f;

        result.frequencyHz = freq;
        result.midiNote = nearestMidi;
        result.cents = juce::jlimit(-50.0f, 50.0f, cents);
        result.valid = true;
        return result;
    }

    juce::String PitchTuner::midiNoteToName(int midiNote)
    {
        if (midiNote < 0 || midiNote > 127)
            return "--";
        static constexpr const char* kNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int octave = (midiNote / 12) - 1;
        return juce::String(kNames[midiNote % 12]) + juce::String(octave);
    }
}
