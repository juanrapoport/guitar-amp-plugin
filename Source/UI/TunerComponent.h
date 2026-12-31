#pragma once

#include "ToneForgeLookAndFeel.h"
#include "../DSP/PitchTuner.h"

namespace ToneForgeUI
{
    class TunerComponent final : public juce::Component
    {
    public:
        void setReading(const ToneForge::TunerReading& r)
        {
            reading = r;
            repaint();
        }

        void paint(juce::Graphics& g) override
        {
            auto bounds = getLocalBounds().toFloat().reduced(1.0f);
            g.setColour(juce::Colour(0xff0b0d12));
            g.fillRoundedRectangle(bounds, 6.0f);
            g.setColour(Colors::borderSubtle);
            g.drawRoundedRectangle(bounds, 6.0f, 1.0f);

            const bool inTune = reading.valid && std::abs(reading.cents) < 5.0f;
            const auto noteColor = reading.valid
                                       ? (inTune ? Colors::accentGreen : Colors::accentCyan)
                                       : Colors::textMuted;

            // Note name on left
            auto left = bounds.removeFromLeft(68.0f);
            g.setColour(noteColor);
            g.setFont(juce::FontOptions(20.0f, juce::Font::bold));
            const juce::String noteStr = reading.valid ? ToneForge::PitchTuner::midiNoteToName(reading.midiNote) : "--";
            g.drawText(noteStr, left.reduced(4.0f, 2.0f), juce::Justification::centred);

            // Frequency readout on right
            auto right = bounds.removeFromRight(72.0f);
            g.setColour(Colors::textMuted);
            g.setFont(juce::FontOptions(11.0f));
            const juce::String hzStr = reading.valid ? juce::String(reading.frequencyHz, 1) + " Hz" : "--- Hz";
            g.drawText(hzStr, right.reduced(2.0f), juce::Justification::centred);

            // Center cents needle gauge (-50 .. +50 cents)
            auto gauge = bounds.reduced(8.0f, 6.0f);

            // Tick marks
            for (int c = -50; c <= 50; c += 10)
            {
                const float x = juce::jmap(static_cast<float>(c), -50.0f, 50.0f, gauge.getX(), gauge.getRight());
                const bool center = (c == 0);
                g.setColour(center ? Colors::accentGreen : Colors::borderSubtle.brighter(0.2f));
                const float h = center ? gauge.getHeight() : gauge.getHeight() * 0.45f;
                g.drawLine(x, gauge.getCentreY() - h * 0.5f, x, gauge.getCentreY() + h * 0.5f, center ? 2.0f : 1.0f);
            }

            if (reading.valid)
            {
                const float needleX = juce::jmap(reading.cents, -50.0f, 50.0f, gauge.getX(), gauge.getRight());
                g.setColour(inTune ? Colors::accentGreen : Colors::accentAmber);
                g.fillRoundedRectangle(needleX - 3.0f, gauge.getY() + 1.0f, 6.0f, gauge.getHeight() - 2.0f, 2.5f);
            }
        }

    private:
        ToneForge::TunerReading reading;
    };
}
