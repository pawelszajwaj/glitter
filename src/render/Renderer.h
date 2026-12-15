#pragma once

#include <juce_opengl/juce_opengl.h>

#include "core/KeyboardState.h"
#include "KeyboardLayout.h"
#include "QuadBatch.h"
#include "RenderLayer.h"

#include <atomic>
#include <vector>

namespace glitter
{
class NoteEventQueue;
}

namespace glitter::render
{
/** Owns the OpenGL context and draws Glitter, continuously, on JUCE's GL thread.

    Each frame: drain the NoteEventQueue into KeyboardState (the GL thread is the queue's
    consumer and KeyboardState's only user), lay out the keyboard along the bottom, then
    draw the layers back to front. The default stack is just KeyboardLayer; note trails,
    particles, etc. (B-001+) are added as further RenderLayers in the constructor.

    attachTo()/detach() on the message thread. Detach before the queue is destroyed.
*/
class Renderer final : private juce::OpenGLRenderer
{
public:
    explicit Renderer (NoteEventQueue& queue);
    ~Renderer() override;

    void attachTo (juce::Component& target);
    void detach();

    /** Frames per second, measured over the last half second. Any thread. */
    float getFramesPerSecond() const noexcept { return framesPerSecond.load (std::memory_order_relaxed); }

private:
    void newOpenGLContextCreated() override;
    void renderOpenGL() override;
    void openGLContextClosing() override;

    void updateLayout (float width, float height, float scale);
    void updateFrameRate (double now);

    juce::OpenGLContext context;
    NoteEventQueue& queue;

    // GL thread only:
    KeyboardState keyboard;
    KeyboardLayout layout;
    QuadBatch quads;
    std::vector<std::unique_ptr<RenderLayer>> layers;   // back to front; fixed after construction
    float lastWidth = 0.0f, lastHeight = 0.0f, lastScale = 0.0f;
    double lastFrameTime = 0.0;
    double fpsWindowStart = 0.0;
    int fpsFrameCount = 0;

    std::atomic<float> framesPerSecond { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Renderer)
};
} // namespace glitter::render
