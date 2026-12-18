#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace glitter
{
/** A small heavyweight overlay drawn on top of the OpenGL view.

    The renderer draws with component painting off, so ordinary child components of
    MainComponent are hidden under the GL surface. Instead each overlay gets its own native
    child window of the main window (embed()), kept above the GL window with toFront().

    Two kinds, both tiny and opaque so they cost nothing per frame:
    - text (FPS readout): setText()
    - gear button: onClick
*/
class OverlayComponent final : public juce::Component
{
public:
    enum class Kind { text, gearButton };

    explicit OverlayComponent (Kind kind);

    /** Puts this overlay into `host`'s top-level window as a native child window. Call when
        `host` is on screen; safe to call again (re-embeds if the window changed). */
    void embed (juce::Component& host);

    /** Removes it from the window. */
    void unembed();

    bool isEmbedded() const noexcept { return isOnDesktop(); }

    /** Positions the overlay at `area`, given in `host` coordinates, and raises it. */
    void place (juce::Component& host, juce::Rectangle<int> area);

    void setText (const juce::String& newText);

    /** Text overlays: the width that shows the whole text. V-020 */
    int getIdealWidth() const;

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    const Kind kind;
    juce::String text;
    bool hover = false;
    void* embeddedIn = nullptr;

    static void drawGear (juce::Graphics&, juce::Rectangle<float> area, juce::Colour);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OverlayComponent)
};
} // namespace glitter
