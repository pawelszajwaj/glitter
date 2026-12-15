# Visual setups (V-001)

A **setup** is a named visual preset: which layers are drawn, in what order, each layer's
parameters, the colours (`Theme`) and the look fields of `RenderSettings` (note speed,
particle amount, bloom on/off and amount; VSync is *not* part of a setup).

| Piece | File | What it does |
|---|---|---|
| `Setup`, `SetupLayer` | `src/render/Setup.h` | the preset, JSON read/write |
| `ParamSpec`, `LayerParams` | `src/render/LayerParams.h` | a layer's declared parameters / resolved values |
| `LayerRegistry`, `LayerType` | `src/render/LayerRegistry.h` | layer type id → factory + parameters |
| `BuiltInSetups` | `src/render/BuiltInSetups.h` | compiled-in setups (Midnight, Aurora, …) |
| `SetupLibrary` | `src/render/SetupLibrary.h` | built-ins + user files, names, cycling |
| `Renderer::setSetup()` | `src/render/Renderer.h` | live switch, any thread |

In the app: **F6** / **Shift+F6** next / previous setup (saved), **F5** reloads the setups
folder, right-click menu → *Visual setup*, settings window → *Visuals*, and
`Glitter.exe --setup "<name>"` starts with a setup (for that run only).

## How a live switch works

`Renderer::setSetup()` runs on the caller's thread: it resolves each layer's parameters
against its type's `ParamSpecs` and creates a fresh layer for every entry. The GL thread
picks the prepared setup up at the start of the next frame and, for each entry, **keeps the
live layer of the same type if there is one** (its trails and sparks carry on) or takes the
fresh one (then calls `contextCreated()`); every layer then gets `applyParams()`. Layers
that went out get `contextClosing()` and are freed on the message thread. So switching
between setups that use the same layer types allocates nothing on the GL thread; a new
layer type costs its `contextCreated()` once (shader compile). The keyboard is always drawn.

Log lines (`%TEMP%\Glitter\glitter-debug.log`): `setup 'X' queued`, `setup 'X' now showing
(… ms to swap in on the GL thread)`, unknown layer types, skipped files.

## JSON format

User setups are `*.json` files in `%APPDATA%\Glitter\setups\` (Linux:
`~/.config/Glitter/setups/`). Reading is forgiving: unknown keys are ignored, missing keys
take defaults, wrong types fall back to the default, numbers are clamped, and a file that
isn't a JSON object is logged and skipped. A setup without `name` is named after its file.

```json
{
  "glitterSetup": 1,
  "name": "Ember",
  "description": "optional",
  "noteSpeed": 320,              // logical px/s, default 190
  "particleAmount": 2,           // 0–2, default 1
  "bloom": true,
  "bloomAmount": 1.6,            // 0–2, default 1
  "theme": { "base": "Dusk", "backgroundTop": "#120404" },
  "layers": [
    { "type": "background", "params": { "style": "flat", "tint": "#ff9a70" } },
    { "type": "trails", "params": { "width": 1.8, "head": false } },
    "particles",
    { "type": "particles", "overlay": true, "enabled": false }
  ]
}
```
(Comments are for this page only; JSON files can't have them.)

- **theme**: a built-in theme's name (`"Aurora"`), or an object whose optional `base` names
  the built-in theme that missing fields come from (default Midnight). Fields: see
  `Theme.h` — colours, `colouring` (`single` / `gradient` / `hands`), `palette` (4 colours),
  `splitNote`, `bloomThreshold`, `bloomIntensity`.
- **colours**: `"#RRGGBB"`, `"#RRGGBBAA"`, or `[r, g, b]` / `[r, g, b, a]` floats 0–1.
  Glitter writes the float form (exact round trip).
- **layers**: back to front. Missing → background, trails, particles. An entry is a type id
  string, or an object: `type`, `enabled` (default true), `overlay` (default false: drawn in
  the scene under the keyboard, with glow; true: drawn sharp above the keyboard), `params`
  (only what differs from the defaults). Unknown types are skipped when applied (logged).

Layer types so far:

| type | parameters (defaults = the original look) |
|---|---|
| `background` | `style` gradient / flat / inverted, `brightness` 0–4 (1), `tint` colour (white) |
| `trails` | `width` 0.1–3 (1), `brightness` 0–3 (1), `halo` 0–4 (1), `head` (true), `fadeZone` 0–1 (0.4) |
| `particles` | `bursts` 0–4, `embers` 0–4, `speed` 0.1–3, `spread` 0.1–3, `gravity` -2–3, `size` 0.2–4 (all 1), `flare` (true) |

## Adding a layer type

1. Add `src/render/MyLayer.h/.cpp` (a `RenderLayer` subclass) and list the .cpp in
   `src/render/sources.cmake`.
2. Give it `static ParamSpecs getParamSpecs()` and override `applyParams()`: copy values
   into members there (`p.getNumber ("speed")`, `getColour`, `getToggle`, `getChoice`); it
   runs on the GL thread between frames and must not allocate. Defaults must be in the
   specs, not only in the members.
3. Register it with one line in the .cpp, inside an anonymous namespace:
   ```cpp
   const LayerRegistration registration { LayerType::of<MyLayer> ("myLayer", "My layer") };
   ```
   The id is what setups write in `"type"`: lower camelCase, never renamed later.
4. The usual layer rules apply (`RenderLayer.h`): no per-frame allocation, animate from
   `FrameContext::time` / `deltaTime`, GL resources in `contextCreated()` /
   `contextClosing()`. The constructor runs off the GL thread (no GL calls there).

No change to `Renderer` is needed.

## Adding a built-in setup

In your family's own .cpp (e.g. `src/render/ColourSetups.cpp`), one static registration per
setup, inside an anonymous namespace:

```cpp
Setup neon()
{
    Setup s;                       // starts as the Midnight look with default layers
    s.name = "Neon";
    s.description = "...";
    s.theme = Theme::fromVar (juce::JSON::parse (R"({ "base": "Aurora", "hot": "#ffffff" })"));
    s.layers[1].params.set ("width", 0.7);           // layers: 0 background, 1 trails, 2 particles
    s.layers.push_back ({ "myLayer", true, false, {} });
    return s;
}

const BuiltInSetupRegistration neonRegistration { 110, neon };
```

`order` sorts the F6 cycle: 0–99 core (Midnight 0, Aurora 1), 100s colour, 200s elements,
300s weather, 400s special. Names must be unique (a unit test checks the built-ins).
A quick way to design one: write it as a JSON file in the setups folder, tweak, press F5.
