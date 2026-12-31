#include "ToneForgeLookAndFeel.h"

namespace ToneForgeUI
{
    ToneForgeLookAndFeel::ToneForgeLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, Colors::bgDark);
        setColour(juce::Label::textColourId, Colors::textPrimary);
        setColour(juce::ComboBox::backgroundColourId, Colors::bgCard);
        setColour(juce::ComboBox::textColourId, Colors::textPrimary);
        setColour(juce::ComboBox::outlineColourId, Colors::borderSubtle);
        setColour(juce::PopupMenu::backgroundColourId, Colors::bgPanel);
        setColour(juce::PopupMenu::textColourId, Colors::textPrimary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, Colors::accentCyan.withAlpha(0.25f));
        setColour(juce::TextButton::buttonColourId, Colors::bgCard);
        setColour(juce::TextButton::textColourOffId, Colors::textPrimary);
        setColour(juce::TextButton::textColourOnId, Colors::bgDark);
    }

    void ToneForgeLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                                float sliderPos, float startAngle, float endAngle,
                                                juce::Slider& slider)
    {
        const float radius = std::min(static_cast<float>(width), static_cast<float>(height)) * 0.42f;
        const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const float angle = startAngle + sliderPos * (endAngle - startAngle);

        const auto accent = slider.findColour(juce::Slider::rotarySliderFillColourId);

        // Background track arc
        juce::Path bgArc;
        bgArc.addCentredArc(cx, cy, radius + 3.0f, radius + 3.0f, 0.0f, startAngle, endAngle, true);
        g.setColour(Colors::borderSubtle);
        g.strokePath(bgArc, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Active value arc
        juce::Path valArc;
        valArc.addCentredArc(cx, cy, radius + 3.0f, radius + 3.0f, 0.0f, startAngle, angle, true);
        g.setColour(accent);
        g.strokePath(valArc, juce::PathStrokeType(2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Machined aluminum knob cap
        juce::ColourGradient grad(juce::Colour(0xff343a48), cx - radius * 0.5f, cy - radius * 0.5f,
                                  juce::Colour(0xff14171f), cx + radius * 0.6f, cy + radius * 0.6f, false);
        g.setGradientFill(grad);
        g.fillEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

        g.setColour(juce::Colour(0xff4a5266));
        g.drawEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 1.2f);

        // Inner bevel ring
        const float innerR = radius * 0.78f;
        g.setColour(juce::Colour(0xff0d0f14).withAlpha(0.6f));
        g.drawEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f, 1.0f);

        // Pointer notch
        juce::Path pointer;
        const float pLen = radius * 0.62f;
        const float pThick = std::max(2.0f, radius * 0.11f);
        pointer.addRoundedRectangle(-pThick * 0.5f, -radius * 0.86f, pThick, pLen, 1.0f);
        pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(cx, cy));
        g.setColour(accent.brighter(0.35f));
        g.fillPath(pointer);
    }

    void ToneForgeLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                                    const juce::Colour& bgColour,
                                                    bool highlighted, bool down)
    {
        auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
        auto col = bgColour;
        if (button.getToggleState())
            col = button.findColour(juce::TextButton::buttonOnColourId);
        if (down)
            col = col.darker(0.15f);
        else if (highlighted)
            col = col.brighter(0.12f);

        g.setColour(col);
        g.fillRoundedRectangle(bounds, 5.0f);
        g.setColour(Colors::borderSubtle.brighter(highlighted ? 0.25f : 0.0f));
        g.drawRoundedRectangle(bounds, 5.0f, 1.0f);
    }

    void ToneForgeLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool,
                                            int, int, int, int, juce::ComboBox& box)
    {
        auto bounds = juce::Rectangle<float>(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
        g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle(bounds, 4.0f);
        g.setColour(box.findColour(juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle(bounds, 4.0f, 1.0f);

        // Down chevron
        const float cx = static_cast<float>(width) - 12.0f;
        const float cy = static_cast<float>(height) * 0.5f;
        juce::Path arrow;
        arrow.startNewSubPath(cx - 4.0f, cy - 2.0f);
        arrow.lineTo(cx, cy + 2.5f);
        arrow.lineTo(cx + 4.0f, cy - 2.0f);
        g.setColour(Colors::textMuted);
        g.strokePath(arrow, juce::PathStrokeType(1.5f));
    }
}
