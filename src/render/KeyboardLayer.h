#pragma once

#include "RenderLayer.h"
#include "QuadBatch.h"

namespace glitter::render
{
/** Draws the piano keyboard from KeyboardState: white and black keys, pressed keys lit
    with brightness from velocity (a pedal-held key lights exactly like a held one), a short
    fade after a note ends, and a soft glow above every lit key, in the note's Theme colour.

    The Renderer always has one keyboard, drawn sharp between the scene and the overlay
    layers. Layer type "keyboard" (V-006): a setup may hold one "keyboard" entry; its params
    go to this layer and `enabled: false` hides the keyboard. Its place in the layer list
    does not matter. Without an entry the keyboard uses the defaults (the original look).
    Parameters:
      lightKeys      on/off, keys light up when pressed
      lightStrength  0–1.5, how strongly a pressed key takes the light colour
      colourSource   note (the Theme's note colour) | custom (customColour)
      customColour   light colour for colourSource custom
      glow           on/off, the soft glow above lit keys
      glowStrength   0–3, glow brightness      glowHeight  0.2–4, glow height
      releaseFade    0.05–3 s (0.18), how long a key's light takes to fade after the note ends
      releaseEasing  on/off (V-007, default off = linear fade): smoothstep fade instead
      keyColours     theme (the Theme's key colours) | custom (whiteKeys / blackKeys)
      whiteKeys, blackKeys   key colours for keyColours custom
*/
class KeyboardLayer final : public RenderLayer
{
public:
    static ParamSpecs getParamSpecs();

    void applyParams (const LayerParams&) override;
    void render (const FrameContext& frame) override;

    static constexpr const char* typeId = "keyboard";

private:
    struct Light
    {
        float amount = 0.0f;   // 0 = unlit, 1 = full
        Rgba colour;
    };

    enum ColourSource { noteColour, customColour };
    enum KeyColours { themeKeys, customKeys };

    bool lightKeys = true;
    float lightStrength = 1.0f;
    int colourSource = noteColour;
    Rgba lightColour { 1.0f, 0.82f, 0.45f, 1.0f };
    bool glow = true;
    float glowStrength = 1.0f, glowHeight = 1.0f;
    float releaseFade = 0.18f;
    bool releaseEasing = false;
    int keyColours = themeKeys;
    Rgba whiteKeys { 0.93f, 0.94f, 0.96f, 1.0f }, blackKeys { 0.08f, 0.09f, 0.11f, 1.0f };

    Light getLight (int note, const FrameContext& frame) const noexcept;
};
} // namespace glitter::render
