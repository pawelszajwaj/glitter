#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace glitter
{
/** V-006: a colour wheel. Hue goes around the disc, saturation from the centre (white) to
    the rim; below it sliders for brightness and opacity, and a hex field (#RRGGBB or
    #RRGGBBAA). Calls onChange while the user drags. Message thread. */
class ColourWheel final : public juce::Component
{
public:
    explicit ColourWheel (juce::Colour initial);

    juce::Colour getCurrentColour() const;
    void setCurrentColour (juce::Colour, juce::NotificationType);

    std::function<void (juce::Colour)> onChange;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

    /** Parses "#RRGGBB", "#RRGGBBAA", "RRGGBB"... Returns false if it isn't one. */
    static bool parseHex (const juce::String& text, juce::Colour& out);
    static juce::String toHex (juce::Colour);

private:
    float hue = 0.0f, saturation = 0.0f, brightness = 1.0f, alpha = 1.0f;
    juce::Image disc;
    float discBrightness = -1.0f;   // what `disc` was drawn for
    juce::Rectangle<int> discArea;

    juce::Label brightnessLabel { {}, "Brightness" }, alphaLabel { {}, "Opacity" };
    juce::Slider brightnessSlider, alphaSlider;
    juce::TextEditor hexEditor;

    void pickAt (juce::Point<float>);
    void updateControls();
    void changed();
};
} // namespace glitter
