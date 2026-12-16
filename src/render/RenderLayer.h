#pragma once

#include <juce_opengl/juce_opengl.h>

#include "LayerParams.h"
#include "RenderSettings.h"

#include <array>

namespace glitter
{
class KeyboardState;
}

namespace glitter::render
{
class KeyboardLayout;
class QuadBatch;

/** Everything a layer needs to draw one frame. Valid only during RenderLayer::render(). */
struct FrameContext
{
    const KeyboardState& keyboard;    // already updated with this frame's events
    const KeyboardLayout& layout;     // key positions, physical pixels
    QuadBatch& quads;                 // shared batch, flushed by the Renderer after each layer
    juce::Rectangle<float> view;      // whole drawable area, physical pixels
    float scale;                      // physical pixels per logical pixel (DPI scale)
    double time;                      // now, getEventClockSeconds() clock
    double deltaTime;                 // seconds since the previous frame (real time, never a frame count)
    const RenderSettings& settings;   // current settings (GL thread's copy), incl. the Theme
    const std::array<Rgba, 128>& noteColours;  // settings.theme.getNoteColour() for every note;
                                               // drift colouring: each note's colour at its latest strike
    Rgba driftColour;                 // V-009: the theme's current colour, for things that belong to no
                                      // one note (keyboard rim, dust, haze): with drift colouring the
                                      // drift colour now; otherwise the colour of the middle visible key
    float loudness;                   // V-013: how loud the playing is, smoothed, 0 (silent) – 1 (loud,
                                      // dense); rises in ~1 s, fades over ~1–3 s (DynamicsFollower)
    float pedal;                      // V-013: sustain pedal eased over ~0.25 s, 0 = up, 1 = down
};

/** One visual layer (background, note trails, particles, keyboard, ...).

    The Renderer draws its layers back to front, each frame, on the GL thread.
    Layers must not allocate in render() in steady state: size buffers in contextCreated()
    or the constructor. A layer may use the shared QuadBatch or its own GL resources.

    Before each layer the Renderer sets normal alpha blending (GL_SRC_ALPHA,
    GL_ONE_MINUS_SRC_ALPHA). A layer may change the blend function in render(); the shared
    QuadBatch is flushed right after render() returns, so its quads use that blend function.
    Animate from FrameContext::time / deltaTime only, so motion is the same at any frame rate.

    Setups (V-001): a layer type is registered in LayerRegistry with its ParamSpecs and is
    created through it, off the GL thread. When a setup is applied, the GL thread calls
    applyParams() at the start of a frame, before render(); a layer may be reused across
    setups (its state, e.g. live trails, carries over), so applyParams() can come at any
    time between frames. See docs/SETUPS.md.
*/
class RenderLayer
{
public:
    virtual ~RenderLayer() = default;

    /** GL context is ready: create shaders, buffers, textures. */
    virtual void contextCreated (juce::OpenGLContext&) {}

    /** New parameter values from a setup. GL thread, between frames. Copy what you need into
        members; must not allocate (the switch should be seamless). Default: no parameters. */
    virtual void applyParams (const LayerParams&) {}

    /** Draw one frame. */
    virtual void render (const FrameContext& frame) = 0;

    /** GL context is about to go away: free GL resources. */
    virtual void contextClosing() {}
};
} // namespace glitter::render
