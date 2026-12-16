#include "BloomEffect.h"

namespace glitter::render
{
using namespace juce::gl;

namespace
{
// One triangle that covers the whole viewport; no vertex buffer needed.
const char* const vertexShader = R"(#version 150
out vec2 uv;

void main()
{
    vec2 p = vec2 ((gl_VertexID << 1) & 2, gl_VertexID & 2);
    uv = p;
    gl_Position = vec4 (p * 2.0 - 1.0, 0.0, 1.0);
}
)";

// Bright-pass with a soft knee. Four bilinear taps = a 4x4 box: fewer flickering pixels.
const char* const prefilterShader = R"(#version 150
uniform sampler2D source;
uniform vec2 texel;       // one texel of the source
uniform float threshold;
in vec2 uv;
out vec4 fragColour;

vec3 brightPart (vec3 c)
{
    float knee = threshold * 0.5 + 1e-4;
    float brightness = max (c.r, max (c.g, c.b));
    float soft = clamp (brightness - threshold + knee, 0.0, 2.0 * knee);
    soft = soft * soft / (4.0 * knee);
    return c * (max (soft, brightness - threshold) / max (brightness, 1e-4));
}

void main()
{
    vec3 c = texture (source, uv + texel * vec2 (-1.0, -1.0)).rgb
           + texture (source, uv + texel * vec2 ( 1.0, -1.0)).rgb
           + texture (source, uv + texel * vec2 (-1.0,  1.0)).rgb
           + texture (source, uv + texel * vec2 ( 1.0,  1.0)).rgb;
    fragColour = vec4 (brightPart (c * 0.25), 1.0);
}
)";

const char* const downsampleShader = R"(#version 150
uniform sampler2D source;
uniform vec2 texel;
in vec2 uv;
out vec4 fragColour;

void main()
{
    vec3 sum = texture (source, uv).rgb * 4.0
             + texture (source, uv - texel).rgb
             + texture (source, uv + texel).rgb
             + texture (source, uv + vec2 (texel.x, -texel.y)).rgb
             + texture (source, uv - vec2 (texel.x, -texel.y)).rgb;
    fragColour = vec4 (sum * 0.125, 1.0);
}
)";

const char* const upsampleShader = R"(#version 150
uniform sampler2D source;
uniform vec2 texel;
uniform float spread;     // 1 = the classic tent; more = wider (bloomRadius > 1)
in vec2 uv;
out vec4 fragColour;

void main()
{
    vec2 tx = texel * spread;
    vec3 sum = texture (source, uv + vec2 (-tx.x * 2.0, 0.0)).rgb
             + texture (source, uv + vec2 ( tx.x * 2.0, 0.0)).rgb
             + texture (source, uv + vec2 (0.0, -tx.y * 2.0)).rgb
             + texture (source, uv + vec2 (0.0,  tx.y * 2.0)).rgb
             + texture (source, uv + vec2 (-tx.x,  tx.y)).rgb * 2.0
             + texture (source, uv + vec2 ( tx.x,  tx.y)).rgb * 2.0
             + texture (source, uv + vec2 (-tx.x, -tx.y)).rgb * 2.0
             + texture (source, uv + vec2 ( tx.x, -tx.y)).rgb * 2.0;
    fragColour = vec4 (sum / 12.0, 1.0);
}
)";

const char* const compositeShader = R"(#version 150
uniform sampler2D source;   // scene
uniform sampler2D bloom;
uniform float intensity;
uniform float compression;  // 0 = per-channel shoulder, 1 = hue-keeping
in vec2 uv;
out vec4 fragColour;

// Identity up to 0.8, then rolls off smoothly towards 1.
vec3 shoulder (vec3 c)
{
    vec3 over = max (c - 0.8, 0.0);
    return min (c, 0.8) + 0.2 * (1.0 - exp (-over / 0.2));
}

float shoulder (float x)
{
    float over = max (x - 0.8, 0.0);
    return min (x, 0.8) + 0.2 * (1.0 - exp (-over / 0.2));
}

void main()
{
    vec3 c = max (texture (source, uv).rgb + texture (bloom, uv).rgb * intensity, 0.0);
    vec3 perChannel = shoulder (c);

    // Same curve on the brightest channel, the others scaled with it: hue and saturation
    // stay, so stacked light rolls off in its own colour instead of burning to white.
    float peak = max (c.r, max (c.g, c.b));
    vec3 hueKept = c * (shoulder (peak) / max (peak, 1e-5));

    fragColour = vec4 (mix (perChannel, hueKept, compression), 1.0);
}
)";
} // namespace

BloomEffect::~BloomEffect()
{
    jassert (! ready);   // release() must run on the GL thread before this
}

bool BloomEffect::create (juce::OpenGLContext& ctx)
{
    context = &ctx;

    ready = makePass (prefilter, prefilterShader)
         && makePass (downsample, downsampleShader)
         && makePass (upsample, upsampleShader)
         && makePass (composite, compositeShader);

    if (! ready)
    {
        release();
        return false;
    }

    glGenVertexArrays (1, &emptyVao);
    return true;
}

bool BloomEffect::makePass (Pass& pass, const char* fragmentSource)
{
    pass.program = std::make_unique<juce::OpenGLShaderProgram> (*context);

    if (! pass.program->addVertexShader (vertexShader)
        || ! pass.program->addFragmentShader (fragmentSource)
        || ! pass.program->link())
    {
        DBG ("BloomEffect shader error: " << pass.program->getLastError());
        jassertfalse;
        pass.program = nullptr;
        return false;
    }

    const auto id = pass.program->getProgramID();
    pass.source = glGetUniformLocation (id, "source");
    pass.texel = glGetUniformLocation (id, "texel");
    pass.threshold = glGetUniformLocation (id, "threshold");
    pass.bloom = glGetUniformLocation (id, "bloom");
    pass.intensity = glGetUniformLocation (id, "intensity");
    pass.spread = glGetUniformLocation (id, "spread");
    pass.compression = glGetUniformLocation (id, "compression");

    pass.program->use();
    glUniform1i (pass.source, 0);

    if (pass.bloom >= 0)
        glUniform1i (pass.bloom, 1);

    glUseProgram (0);
    return true;
}

void BloomEffect::release()
{
    freeTarget (scene);

    for (auto& level : levels)
        freeTarget (level);

    for (auto* pass : { &prefilter, &downsample, &upsample, &composite })
        pass->program = nullptr;

    if (emptyVao != 0)
        glDeleteVertexArrays (1, &emptyVao);

    emptyVao = 0;
    ready = false;
}

void BloomEffect::makeTarget (Target& t, int width, int height)
{
    freeTarget (t);
    t.width = juce::jmax (1, width);
    t.height = juce::jmax (1, height);

    glGenTextures (1, &t.texture);
    glBindTexture (GL_TEXTURE_2D, t.texture);
    glTexImage2D (GL_TEXTURE_2D, 0, GL_RGBA16F, t.width, t.height, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
    glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture (GL_TEXTURE_2D, 0);

    glGenFramebuffers (1, &t.framebuffer);
    glBindFramebuffer (GL_FRAMEBUFFER, t.framebuffer);
    glFramebufferTexture2D (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.texture, 0);
    jassert (glCheckFramebufferStatus (GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
}

void BloomEffect::freeTarget (Target& t)
{
    if (t.framebuffer != 0)  glDeleteFramebuffers (1, &t.framebuffer);
    if (t.texture != 0)      glDeleteTextures (1, &t.texture);
    t = {};
}

void BloomEffect::resize (int width, int height)
{
    if (width == scene.width && height == scene.height)
        return;

    makeTarget (scene, width, height);

    for (int i = 0; i < numLevels; ++i)
        makeTarget (levels[static_cast<size_t> (i)], width >> (i + 1), height >> (i + 1));
}

void BloomEffect::beginScene (int width, int height, float r, float g, float b)
{
    jassert (ready);
    resize (width, height);

    glBindFramebuffer (GL_FRAMEBUFFER, scene.framebuffer);
    glViewport (0, 0, scene.width, scene.height);
    glClearColor (r, g, b, 1.0f);
    glClear (GL_COLOR_BUFFER_BIT);
}

void BloomEffect::drawFullscreen (const Target& destination)
{
    glBindFramebuffer (GL_FRAMEBUFFER, destination.framebuffer);
    glViewport (0, 0, destination.width, destination.height);
    glDrawArrays (GL_TRIANGLES, 0, 3);
}

float BloomEffect::getLevelWeight (float radius, int level) noexcept
{
    // Level 1 is the finest blurred level added back up, numLevels - 1 the coarsest. At
    // radius 1 every level counts fully (the classic wide glow); lower radii fade the
    // coarse levels out first, then the fine ones, so the glow shrinks smoothly.
    return juce::jlimit (0.0f, 1.0f, radius * (float) (numLevels - 1) - (float) (level - 1));
}

void BloomEffect::finish (GLuint targetFramebuffer, float intensity, float threshold, float radius, float compression)
{
    jassert (ready);

    glBindVertexArray (emptyVao);
    glActiveTexture (GL_TEXTURE0);
    glDisable (GL_BLEND);

    // 1. Bright parts of the scene, at half resolution.
    prefilter.program->use();
    glUniform2f (prefilter.texel, 1.0f / (float) scene.width, 1.0f / (float) scene.height);
    glUniform1f (prefilter.threshold, threshold);
    glBindTexture (GL_TEXTURE_2D, scene.texture);
    drawFullscreen (levels[0]);

    // 2. Down the chain...
    downsample.program->use();

    for (size_t i = 1; i < levels.size(); ++i)
    {
        const auto& src = levels[i - 1];
        glUniform2f (downsample.texel, 1.0f / (float) src.width, 1.0f / (float) src.height);
        glBindTexture (GL_TEXTURE_2D, src.texture);
        drawFullscreen (levels[i]);
    }

    // ...and back up, adding each blurred level onto the next larger one.
    // Each level is weighted by the radius (constant blend colour): w * glow + what is there.
    upsample.program->use();
    glUniform1f (upsample.spread, juce::jmax (1.0f, radius));
    glEnable (GL_BLEND);
    glBlendFunc (GL_CONSTANT_COLOR, GL_ONE);

    for (size_t i = levels.size() - 1; i > 0; --i)
    {
        const auto weight = getLevelWeight (radius, (int) i);

        if (weight <= 0.0f)
            continue;   // too coarse for this radius: skip the pass

        const auto& src = levels[i];
        glBlendColor (weight, weight, weight, 1.0f);
        glUniform2f (upsample.texel, 1.0f / (float) src.width, 1.0f / (float) src.height);
        glBindTexture (GL_TEXTURE_2D, src.texture);
        drawFullscreen (levels[i - 1]);
    }

    glBlendColor (0.0f, 0.0f, 0.0f, 0.0f);
    glDisable (GL_BLEND);

    // 3. Scene + glow into the real target.
    composite.program->use();
    glUniform1f (composite.intensity, intensity);
    glUniform1f (composite.compression, juce::jlimit (0.0f, 1.0f, compression));
    glActiveTexture (GL_TEXTURE1);
    glBindTexture (GL_TEXTURE_2D, levels[0].texture);
    glActiveTexture (GL_TEXTURE0);
    glBindTexture (GL_TEXTURE_2D, scene.texture);

    glBindFramebuffer (GL_FRAMEBUFFER, targetFramebuffer);
    glViewport (0, 0, scene.width, scene.height);
    glDrawArrays (GL_TRIANGLES, 0, 3);

    // Leave things as the layers expect them.
    glActiveTexture (GL_TEXTURE1);
    glBindTexture (GL_TEXTURE_2D, 0);
    glActiveTexture (GL_TEXTURE0);
    glBindTexture (GL_TEXTURE_2D, 0);
    glBindVertexArray (0);
    glUseProgram (0);
    glEnable (GL_BLEND);
}
} // namespace glitter::render
