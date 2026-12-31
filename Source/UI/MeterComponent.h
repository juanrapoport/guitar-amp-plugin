#pragma once

#include "ToneForgeLookAndFeel.h"

namespace ToneForgeUI
{
    class MeterComponent final : public juce::Component
    {
    public:
        explicit MeterComponent(const juce::String& labelText) : label(labelText) {}

        void setLevelDb(float db)
        {
            const float clamped = juce::jlimit(-60.0f, 6.0f, db);
            // Smooth falloff
            if (clamped >= currentDb)
                currentDb = clamped;
            else
                currentDb = currentDb * 0.82f + clamped * 0.18f;

            if (currentDb > peakDb)
            {
                peakDb = currentDb;
                peakHoldFrames = 30;
            }
            else if (peakHoldFrames > 0)
            {
                --peakHoldFrames;
            }
            else
            {
                peakDb = std::max(currentDb, peakDb - 0.8f);
            }
            repaint();
        }

        void paint(juce::Graphics& g) override
        {
            auto area = getLocalBounds().toFloat();
            g.setColour(Colors::textMuted);
            g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
            g.drawText(label, area.removeFromBottom(12.0f), juce::Justification::centred);

            area = area.reduced(2.0f, 1.0f);
            g.setColour(juce::Colour(0xff090b0f));
            g.fillRoundedRectangle(area, 3.0f);
            g.setColour(Colors::borderSubtle);
            g.drawRoundedRectangle(area, 3.0f, 0.8f);

            const float norm = juce::jmap(currentDb, -60.0f, 6.0f, 0.0f, 1.0f);
            const int numSegs = 16;
            const float segGap = 1.5f;
            const float segH = (area.getHeight() - 4.0f - segGap * (numSegs - 1)) / static_cast<float>(numSegs);
            const int litSegs = static_cast<int>(std::round(norm * static_cast<float>(numSegs)));

            for (int i = 0; i < numSegs; ++i)
            {
                const float y = area.getBottom() - 2.0f - static_cast<float>(i + 1) * segH - static_cast<float>(i) * segGap;
                juce::Colour col = Colors::accentGreen;
                if (i >= numSegs - 2)
                    col = Colors::accentRed;
                else if (i >= numSegs - 5)
                    col = Colors::accentAmber;

                g.setColour(i < litSegs ? col : col.withAlpha(0.12f));
                g.fillRoundedRectangle(area.getX() + 2.5f, y, area.getWidth() - 5.0f, segH, 1.2f);
            }
        }

    private:
        juce::String label;
        float currentDb = -60.0f;
        float peakDb = -60.0f;
        int peakHoldFrames = 0;
    };
}
