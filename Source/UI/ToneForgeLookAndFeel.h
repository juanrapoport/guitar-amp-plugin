#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ToneForgeUI
{
    namespace Colors
    {
        inline const juce::Colour bgDark       { 0xff0c0e12 };
        inline const juce::Colour bgPanel      { 0xff151820 };
        inline const juce::Colour bgCard       { 0xff1c202a };
        inline const juce::Colour borderSubtle { 0xff2b3140 };
        inline const juce::Colour textPrimary  { 0xffeef1f7 };
        inline const juce::Colour textMuted    { 0xff8b93a6 };
        inline const juce::Colour accentCyan   { 0xff22d3ee };
        inline const juce::Colour accentAmber  { 0xfff59e0b };
        inline const juce::Colour accentRed    { 0xffef4444 };
        inline const juce::Colour accentGreen  { 0xff10b981 };
        inline const juce::Colour accentPurple { 0xffa855f7 };
    }

    class ToneForgeLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        ToneForgeLookAndFeel();

        void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                              float sliderPosProportional, float rotaryStartAngle,
                              float rotaryEndAngle, juce::Slider& slider) override;

        void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                  const juce::Colour& backgroundColour,
                                  bool shouldDrawButtonAsHighlighted,
                                  bool shouldDrawButtonAsDown) override;

        void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                          int buttonX, int buttonY, int buttonW, int buttonH,
                          juce::ComboBox& box) override;
    };

    inline void styleKnob(juce::Slider& s, juce::Colour accent = Colors::accentCyan)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 52, 15);
        s.setColour(juce::Slider::rotarySliderFillColourId, accent);
        s.setColour(juce::Slider::textBoxTextColourId, Colors::textMuted);
        s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }
}
