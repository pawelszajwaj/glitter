#include "OverlayComponent.h"

namespace glitter
{
namespace
{
const juce::Colour backgroundColour { 0xff0b0d12 }; // same as the renderer's clear colour
const juce::Colour textColour { 0xffb8c4d8 };
const juce::Colour hoverColour { 0xffffffff };
constexpr int textMargin = 6;

juce::Font getTextFont()
{
    return juce::Font (juce::FontOptions (14.0f));
}
} // namespace

OverlayComponent::OverlayComponent (Kind k)
    : kind (k)
{
    setOpaque (true);
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);

    if (kind == Kind::gearButton)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTitle ("Settings");
    }
}

void OverlayComponent::embed (juce::Component& host)
{
    auto* top = host.getTopLevelComponent();
    auto* parentHandle = top != nullptr ? top->getWindowHandle() : nullptr;

    if (parentHandle == nullptr || (isOnDesktop() && embeddedIn == parentHandle))
        return;

    unembed();
    embeddedIn = parentHandle;
    addToDesktop (juce::ComponentPeer::windowIgnoresKeyPresses, parentHandle);
}

void OverlayComponent::unembed()
{
    if (isOnDesktop())
        removeFromDesktop();

    embeddedIn = nullptr;
}

void OverlayComponent::place (juce::Component& host, juce::Rectangle<int> area)
{
    // A native child window is positioned relative to its parent window, i.e. the top-level
    // component's top-left corner.
    if (auto* top = host.getTopLevelComponent())
        area = top->getLocalArea (&host, area);

    if (getBounds() != area)
        setBounds (area);

    toFront (false); // stay above the GL child window
}

void OverlayComponent::setText (const juce::String& newText)
{
    if (newText != text)
    {
        text = newText;
        repaint();
    }
}

int OverlayComponent::getIdealWidth() const
{
    return juce::GlyphArrangement::getStringWidthInt (getTextFont(), text) + 2 * textMargin + 2;
}

void OverlayComponent::paint (juce::Graphics& g)
{
    g.fillAll (backgroundColour);

    const auto colour = hover ? hoverColour : textColour;

    if (kind == Kind::text)
    {
        g.setColour (colour);
        g.setFont (getTextFont());
        g.drawText (text, getLocalBounds().reduced (textMargin, 0), juce::Justification::centredLeft, true);
    }
    else
    {
        drawGear (g, getLocalBounds().toFloat().reduced (5.0f), colour);
    }
}

void OverlayComponent::drawGear (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour)
{
    const auto centre = area.getCentre();
    const auto outer = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto body = outer * 0.72f;
    constexpr int numTeeth = 8;

    juce::Path gear;
    gear.addEllipse (centre.x - body, centre.y - body, body * 2.0f, body * 2.0f);

    for (int i = 0; i < numTeeth; ++i)
    {
        juce::Path tooth;
        tooth.addRectangle (-outer * 0.16f, -outer, outer * 0.32f, outer * 0.4f);
        tooth.applyTransform (juce::AffineTransform::rotation ((float) i * juce::MathConstants<float>::twoPi / (float) numTeeth)
                                  .translated (centre));
        gear.addPath (tooth);
    }

    g.setColour (colour);
    g.fillPath (gear);

    const auto hole = outer * 0.32f;
    g.setColour (backgroundColour);
    g.fillEllipse (centre.x - hole, centre.y - hole, hole * 2.0f, hole * 2.0f);
}

void OverlayComponent::mouseEnter (const juce::MouseEvent&)
{
    hover = true;
    repaint();
}

void OverlayComponent::mouseExit (const juce::MouseEvent&)
{
    hover = false;
    repaint();
}

void OverlayComponent::mouseUp (const juce::MouseEvent& e)
{
    if (kind == Kind::gearButton && getLocalBounds().contains (e.getPosition()) && onClick)
        onClick();
}
} // namespace glitter
