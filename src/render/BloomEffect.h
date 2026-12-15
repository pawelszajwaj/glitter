#pragma once

#include <juce_opengl/juce_opengl.h>

#include <array>

namespace glitter::render
{
/** Glow / bloom post-process (B-003).

    The scene is drawn into a half-float framebuffer. Then:
      1. prefilter: keep only what is brighter than a soft threshold, at half resolution;
      2. downsample that through a chain of ever smaller buffers (1/4 ... 1/32), each step a
         small blur ("dual filter"), and upsample back up, adding each level onto the next
         larger one. This gives a wide, smooth glow for a handful of cheap passes;
      3. composite: scene + glow * intensity into the target framebuffer, with a soft
         shoulder so stacked additive light rolls off instead of clipping hard.

    GL buffers are (re)made only when the size changes; nothing is allocated per frame.
    GL thread only: create() in newOpenGLContextCreated, release() in openGLContextClosing.
*/
class BloomEffect
{
public:
    BloomEffect() = default;
    ~BloomEffect();

    bool create (juce::OpenGLContext& context);
    void release();

    bool isReady() const noexcept { return ready; }

    /** Binds the scene buffer (sized to width x height physical pixels) and clears it. */
    void beginScene (int width, int height, float r, float g, float b);

    /** Blurs the scene's bright parts and draws scene + glow into `targetFramebuffer`. */
    void finish (GLuint targetFramebuffer, float intensity, float threshold);

private:
    struct Target
    {
        GLuint texture = 0, framebuffer = 0;
        int width = 0, height = 0;
    };

    static constexpr int numLevels = 5;   // 1/2, 1/4, 1/8, 1/16, 1/32

    struct Pass
    {
        std::unique_ptr<juce::OpenGLShaderProgram> program;
        GLint source = -1, texel = -1, threshold = -1, bloom = -1, intensity = -1;
    };

    juce::OpenGLContext* context = nullptr;
    Target scene;
    std::array<Target, numLevels> levels;
    Pass prefilter, downsample, upsample, composite;
    GLuint emptyVao = 0;
    bool ready = false;

    bool makePass (Pass&, const char* fragmentSource);
    void resize (int width, int height);
    static void makeTarget (Target&, int width, int height);
    static void freeTarget (Target&);
    void drawFullscreen (const Target& destination);
};
} // namespace glitter::render
