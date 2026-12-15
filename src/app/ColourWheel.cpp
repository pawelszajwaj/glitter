#include "ColourWheel.h"

namespace glitter
{
ColourWheel::ColourWheel (juce::Colour initial)
{
    for (auto* s : { &brightnessSlider, &alphaSlider })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
        s->setRange (0.0, 1.0, 0.01);
        addAndMakeVisible (*s);
    }

    brightnessSlider.setTitle ("Brightness");
    alphaSlider.setTitle ("Opacity");
    brightnessSlider.onValueChange = [this] { brightness = (float) brightnessSlider.getValue(); changed(); };
    alphaSlider.onValueChange = [this] { alpha = (float) alphaSlider.getValue(); changed(); };

    for (auto* l : { &brightnessLabel, &alphaLabel })
    {
        l->setFont (juce::FontOptions (13.0f));
        addAndMakeVisible (*l);
    }

    hexEditor.setTitle ("Colour as hex");
    hexEditor.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 14.0f, juce::Font::plain));
    hexEditor.setJustification (juce::Justification::centred);
    const auto commitHex = [this]
    {
        juce::Colour c;

        if (parseHex (hexEditor.getText(), c))
            setCurrentColour (c, juce::sendNotificationSync);
        else
            updateControls();
    };
    hexEditor.onReturnKey = commitHex;
    hexEditor.onFocusLost = commitHex;
    addAndMakeVisible (hexEditor);

    setCurrentColour (initial, juce::dontSendNotification);
    setSize (240, 330);
}

juce::Colour ColourWheel::getCurrentColour() const
{
    return juce::Colour::fromHSV (hue, saturation, brightness, alpha);
}

void ColourWheel::setCurrentColour (juce::Colour c, juce::NotificationType notification)
{
    c.getHSB (hue, saturation, brightness);
    alpha = c.getFloatAlpha();
    updateControls();
    repaint();

    if (notification != juce::dontSendNotification && onChange)
        onChange (getCurrentColour());
}

bool ColourWheel::parseHex (const juce::String& text, juce::Colour& out)
{
    auto t = text.trim();

    if (t.startsWithChar ('#'))
        t = t.substring (1);

    if ((t.length() != 6 && t.length() != 8) || ! t.containsOnly ("0123456789abcdefABCDEF"))
        return false;

    const auto rgb = (juce::uint32) t.substring (0, 6).getHexValue32();
    const auto a = t.length() == 8 ? (juce::uint8) t.substring (6, 8).getHexValue32() : (juce::uint8) 0xff;
    out = juce::Colour ((juce::uint8) (rgb >> 16), (juce::uint8) (rgb >> 8), (juce::uint8) rgb, a);
    return true;
}

juce::String ColourWheel::toHex (juce::Colour c)
{
    auto s = "#" + juce::String::toHexString ((int) (c.getARGB() & 0xffffff)).paddedLeft ('0', 6);

    if (c.getAlpha() != 0xff)
        s << juce::String::toHexString ((int) c.getAlpha()).paddedLeft ('0', 2);

    return s.toUpperCase();
}

void ColourWheel::updateControls()
{
    brightnessSlider.setValue (brightness, juce::dontSendNotification);
    alphaSlider.setValue (alpha, juce::dontSendNotification);

    if (! hexEditor.hasKeyboardFocus (true))
        hexEditor.setText (toHex (getCurrentColour()), false);
}

void ColourWheel::changed()
{
    updateControls();
    repaint();

    if (onChange)
        onChange (getCurrentColour());
}

void ColourWheel::resized()
{
    auto r = getLocalBounds().reduced (8);
    const auto size = juce::jmin (r.getWidth(), 200);
    discArea = r.removeFromTop (size).withSizeKeepingCentre (size, size);
    r.removeFromTop (8);

    for (auto [label, slider] : { std::pair { &brightnessLabel, &brightnessSlider }, std::pair { &alphaLabel, &alphaSlider } })
    {
        auto row = r.removeFromTop (24);
        label->setBounds (row.removeFromLeft (72));
        slider->setBounds (row);
        r.removeFromTop (4);
    }

    hexEditor.setBounds (r.removeFromTop (26).withSizeKeepingCentre (120, 26));
    discBrightness = -1.0f;
}

void ColourWheel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1b1f29));

    const auto size = discArea.getWidth();

    if (size <= 0)
        return;

    // Redraw the disc only when the brightness changed (hue / saturation are fixed per pixel).
    if (discBrightness != brightness || disc.getWidth() != size)
    {
        disc = juce::Image (juce::Image::ARGB, size, size, true);
        const juce::Image::BitmapData px (disc, juce::Image::BitmapData::writeOnly);
        const float radius = (float) size * 0.5f;

        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                const float dx = (float) x + 0.5f - radius, dy = (float) y + 0.5f - radius;
                const float d = std::sqrt (dx * dx + dy * dy) / radius;

                if (d > 1.0f)
                    continue;

                float h = std::atan2 (dy, dx) / juce::MathConstants<float>::twoPi;
                if (h < 0.0f)
                    h += 1.0f;

                const float edge = juce::jlimit (0.0f, 1.0f, (1.0f - d) * radius);   // anti-aliased rim
                px.setPixelColour (x, y, juce::Colour::fromHSV (h, d, brightness, edge));
            }
        }

        discBrightness = brightness;
    }

    g.drawImageAt (disc, discArea.getX(), discArea.getY());

    // Marker at the current hue / saturation.
    const float radius = (float) size * 0.5f;
    const float angle = hue * juce::MathConstants<float>::twoPi;
    const auto centre = discArea.toFloat().getCentre();
    const juce::Point<float> p (centre.x + std::cos (angle) * saturation * radius,
                                centre.y + std::sin (angle) * saturation * radius);
    g.setColour (juce::Colours::black);
    g.drawEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (p), 2.5f);
    g.setColour (juce::Colours::white);
    g.drawEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (p), 1.2f);
}

void ColourWheel::pickAt (juce::Point<float> pos)
{
    const auto centre = discArea.toFloat().getCentre();
    const float radius = (float) discArea.getWidth() * 0.5f;

    if (radius <= 0.0f)
        return;

    const auto d = pos - centre;
    float h = std::atan2 (d.y, d.x) / juce::MathConstants<float>::twoPi;
    if (h < 0.0f)
        h += 1.0f;

    hue = h;
    saturation = juce::jlimit (0.0f, 1.0f, d.getDistanceFromOrigin() / radius);

    if (brightness < 0.05f)
        brightness = 1.0f;   // picking on a black disc would change nothing visible

    changed();
}

void ColourWheel::mouseDown (const juce::MouseEvent& e)
{
    if (discArea.expanded (6).contains (e.getPosition()))
        pickAt (e.position);
}

void ColourWheel::mouseDrag (const juce::MouseEvent& e)
{
    if (discArea.expanded (6).contains (e.getMouseDownPosition()))
        pickAt (e.position);
}
} // namespace glitter
