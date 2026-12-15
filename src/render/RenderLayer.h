#pragma once

#include <juce_opengl/juce_opengl.h>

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
    const std::array<Rgba, 128>& noteColours;  // settings.theme.getNoteColour() for every note
};

/** One visual layer (background, note trails, particles, keyboard, ...).

    The Renderer draws its layers back to front, each frame, on the GL thread.
    Layers must not allocate in render() in steady state: size buffers in contextCreated()
    or the constructor. A layer may use the shared QuadBatch or its own GL resources.

    Before each layer the Renderer sets normal alpha blending (GL_SRC_ALPHA,
    GL_ONE_MINUS_SRC_ALPHA). A layer may change the blend function in render(); the shared
    QuadBatch is flushed right after render() returns, so its quads use that blend function.
    Animate from FrameContext::time / deltaTime only, so motion is the same at any frame rate.
*/
class RenderLayer
{
public:
    virtual ~RenderLayer() = default;

    /** GL context is ready: create shaders, buffers, textures. */
    virtual void contextCreated (juce::OpenGLContext&) {}

    /** Draw one frame. */
    virtual void render (const FrameContext& frame) = 0;

    /** GL context is about to go away: free GL resources. */
    virtual void contextClosing() {}
};
} // namespace glitter::render
