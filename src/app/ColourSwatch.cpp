#include "ColourSwatch.h"

#include "app/ColourWheel.h"

namespace glitter
{
ColourSwatch::ColourSwatch()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (false);
    setTitle ("Colour");
}

void ColourSwatch::setColour (juce::Colour c, juce::NotificationType notification)
{
    if (c == colour)
        return;

    colour = c;
    setTooltip (ColourWheel::toHex (c));
    repaint();

    if (notification != juce::dontSendNotification && onChange)
        onChange (c);
}

void ColourSwatch::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    auto swatch = r.removeFromLeft (juce::jmin (r.getWidth(), 56.0f));

    g.saveState();
    juce::Path clip;
    clip.addRoundedRectangle (swatch, 4.0f);
    g.reduceClipRegion (clip);
    g.fillCheckerBoard (swatch, 6.0f, 6.0f, juce::Colour (0xff3a3f4a), juce::Colour (0xff23262e));
    g.setColour (colour);
    g.fillRect (swatch);
    g.restoreState();

    g.setColour (isMouseOver() ? juce::Colours::white : juce::Colour (0xff59606e));
    g.drawRoundedRectangle (swatch, 4.0f, 1.0f);

    g.setColour (juce::Colour (0xffb8c0cc));
    g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain));
    g.drawText (ColourWheel::toHex (colour), r.withTrimmedLeft (8.0f), juce::Justification::centredLeft);
}

void ColourSwatch::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasClicked() && isEnabled())
        openWheel();
}

void ColourSwatch::openWheel()
{
    auto wheel = std::make_unique<ColourWheel> (colour);
    wheel->onChange = [safeThis = juce::Component::SafePointer<ColourSwatch> (this)] (juce::Colour c)
    {
        if (safeThis != nullptr)
            safeThis->setColour (c, juce::sendNotificationSync);
    };

    juce::CallOutBox::launchAsynchronously (std::move (wheel), getScreenBounds(), nullptr);
}
} // namespace glitter
