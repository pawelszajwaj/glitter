#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace glitter
{
/** V-006: a colour button. Shows its colour (over a checkerboard, so opacity shows) and the
    hex value; a click opens a ColourWheel in a call-out. onChange fires while the user
    drags in the wheel. Message thread. */
class ColourSwatch final : public juce::Component,
                           public juce::SettableTooltipClient
{
public:
    ColourSwatch();

    juce::Colour getColour() const noexcept   { return colour; }
    void setColour (juce::Colour, juce::NotificationType);

    std::function<void (juce::Colour)> onChange;

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;

    /** Opens the colour wheel (what a click does). */
    void openWheel();

private:
    juce::Colour colour { juce::Colours::white };
};
} // namespace glitter
