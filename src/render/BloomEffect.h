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

    V-008: `radius` sets how far the glow reaches by weighting the levels added back up
    (1 = all of them, as before; lower fades the coarse ones out; above 1 also widens the
    upsample filter). `compression` blends the per-channel shoulder (0, as before) with one
    that rolls off the brightest channel and scales the others with it (1), so stacked light
    keeps its hue instead of turning white.

    GL buffers are (re)made only when the size changes; nothing is allocated per frame.
    GL thread only: create() in newOpenGLContextCreated, release() in openGLContextClosing.
*/
class BloomEffect
{
public:
    static constexpr int numLevels = 5;   // 1/2, 1/4, 1/8, 1/16, 1/32

    BloomEffect() = default;
    ~BloomEffect();

    bool create (juce::OpenGLContext& context);
    void release();

    bool isReady() const noexcept { return ready; }

    /** Binds the scene buffer (sized to width x height physical pixels) and clears it. */
    void beginScene (int width, int height, float r, float g, float b);

    /** Blurs the scene's bright parts and draws scene + glow into `targetFramebuffer`.
        radius 0–2 (1 = classic), compression 0–1 (0 = classic), see above. */
    void finish (GLuint targetFramebuffer, float intensity, float threshold, float radius = 1.0f, float compression = 0.0f);

    /** How much blurred level `level` (1 = finest added back, numLevels - 1 = coarsest)
        adds to the glow at this radius, 0–1. Logic only. */
    static float getLevelWeight (float radius, int level) noexcept;

private:
    struct Target
    {
        GLuint texture = 0, framebuffer = 0;
        int width = 0, height = 0;
    };

    struct Pass
    {
        std::unique_ptr<juce::OpenGLShaderProgram> program;
        GLint source = -1, texel = -1, threshold = -1, bloom = -1, intensity = -1, spread = -1, compression = -1;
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
