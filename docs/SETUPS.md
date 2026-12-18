# Visual setups (V-001, editor V-006)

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

In the app, setups come in groups (V-020): **Featured** (built-ins with order 500 and up),
**Wada favourites** (V-023, below), **Basic** (all other built-ins) and **My setups** (your JSON files). **F6** / **Shift+F6** show the
next / previous setup in the current group and wrap around inside it. **Ctrl+F6** goes to the next
group that has setups, back to the setup last shown there in this run (else its first). The choice
is saved, and a pop-up shows the group and position, e.g. `Featured: Night Prelude (1 of 5)`.
**F5** reloads the setups folder. You can also pick a setup from the right-click menu → *Visual
setup* or the settings window → *Visuals*, and `Glitter.exe --setup "<name>"` starts with a setup
(for that run only).

**Sanzo Wada's colour combinations (V-023):** 348 setups named `Wada 1` to `Wada 348`, by their
number in the book, in four groups: **Wada favourites**, **Wada 2 colours**, **Wada 3 colours** and
**Wada 4 colours**. Each is in exactly one group. Ctrl+F6 goes Featured → Wada favourites → Basic →
My setups and skips the three large groups (`SetupLibrary::isInGroupCycle()`). Open those from the
menu or a list; F6 / Shift+F6 then step inside the group.

The colours are a table (`WadaColours.h`); `WadaSetups.cpp` gives each colour its job by rule. The
notes and keys never get more than two colours. Further colours go to the light line and the
background, and some stay unused. Favourites are the list at the top of `WadaSetups.cpp` (keep
`tests/WadaSetupTests.cpp` in step). Data: MIT, see `THIRD-PARTY-NOTICES.md`, which must ship with
any program that is given to others.

Group names: `SetupLibrary::getGroupName()`; keys and their labels: `src/app/SetupShortcuts.h`;
the Featured limit: `BuiltInSetups::firstFeaturedOrder`.

## The setup editor (V-006)

Settings → Visuals → **Edit setup...**, the right-click menu, or **Ctrl+E** open the
*Edit setup* window (`--edit-setup` opens it at start-up). It edits a copy of the setup that
is showing, and every change shows live:

- **General**: note speed, spark amount, glow on/off and amount.
- **Colours**: every `Theme` colour as a swatch (click → colour wheel with brightness,
  opacity and a hex field), note colouring, hands split note, glow threshold / strength.
- **Keyboard**: the setup's `keyboard` entry (see below).
- **Layers**, back to front: each with on/off, *Above keys* (overlay), move up / down,
  remove, and one control per `ParamSpec` (slider / toggle / dropdown / colour / file),
  generated from the layer type, so **a new layer type is editable without UI work**: give
  its specs good labels. *Add layer...* appends any registered type.

Buttons: **Duplicate** (asks for a name, saves the copy with your changes), **Save** (a
user setup is saved over its file; a built-in asks for a new name: built-ins never change),
**Rename** and **Delete** (user setups only; the file follows the name; delete asks first and
moves the file to the recycle bin), **Revert**. Switching setups drops unsaved changes (the
editor asks first; F6 doesn't). Saving goes through `SetupLibrary::saveUserSetup()` /
`renameUserSetup()` / `deleteUserSetup()`, which write the JSON files below.

Live editing calls `Renderer::setSetup()` with the edited copy (at most ~30 times a second);
layers of the same type are kept, so the GL thread allocates nothing for it. Once editing
stops the frames are back to 0 allocations.

**Testing without clicks:** `Glitter.exe --editor-script <file>` runs editor commands from
a text file, a few per second, and logs each with its result (`app/EditorScript.h`):
`open`, `close`, `wait <s>`, `quit`, `select <name>`, `duplicate <name>`, `save [name]`,
`rename <name>`, `delete`, `revert`, `add <type>`, `scroll <y>`, `wheel <id>` and
`set <id> <value>`, where `<id>` is `look.<field>`, `theme.<field>` (`palette0`–`palette3`),
`keyboard.<param>` / `keyboard.enabled`, `layer<N>.<param>` / `.enabled` / `.overlay`, or
`<layer type>.<param>` for the first layer of that type. Values: numbers, `on` / `off`,
choice names, `#RRGGBB(AA)`, paths. Example:

```
open
select Midnight
duplicate My test
set theme.palette0 #FF3080
set keyboard.lightKeys off
set particles.burstsOn off
set background.image C:\Users\me\Pictures\sky.jpg
set background.imageOpacity 0.5
save
```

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
  "bloomRadius": 1,              // V-008: 0–2, default 1 (glow size)
  "bloomCompression": 0,         // V-008: 0–1, default 0; 1 = stacked light keeps its hue, never white
  "bloomReact": 0,               // V-013: 0–1, default 0; 1 = glow x0.5 when quiet .. x1.5 when loud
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
  `Theme.h` — colours, `colouring` (`single` / `gradient` / `hands` / `rainbow` / `velocity` /
  `pitchClass`; V-002; `drift`, V-009), `hueStart` −1–1 (turns), `hueSpan` −1–1 (rainbow), `hueSaturation` and
  `hueBrightness` 0–1, `palette` (4 colours),
  `splitNote`, `bloomThreshold`, `bloomIntensity`. Drift (V-009): `driftStops` 2–4 (how many
  palette colours it loops through; missing → the palette array's length), `driftWheel`
  (true = move around the hue wheel by `hueSpan` instead), `driftSeconds` 1–600 (60, per
  step), `driftReact` 0–1 (0.3, louder playing drifts a little faster). Each note keeps the
  colour of its strike; layers get the current colour as `FrameContext::driftColour`.
- **colours**: `"#RRGGBB"`, `"#RRGGBBAA"`, or `[r, g, b]` / `[r, g, b, a]` floats 0–1.
  Glitter writes the float form (exact round trip).
- **layers**: back to front. Missing → background, trails, particles. An entry is a type id
  string, or an object: `type`, `enabled` (default true), `overlay` (default false: drawn in
  the scene under the keyboard, with glow; true: drawn sharp above the keyboard), `params`
  (only what differs from the defaults). Unknown types are skipped when applied (logged).
- **parameter values**: number, `true` / `false`, a choice's name (or its index), a colour,
  or for *file* parameters a path string (`""` = none). An absolute path is safest.

Layer types so far:

| type | parameters (defaults = the original look) |
|---|---|
| `background` | `style` gradient / flat / inverted, `brightness` 0–4 (1), `tint` colour (white); V-006: `image` file (PNG / JPG path, none), `imageFit` cover / contain / stretch, `imageOpacity` 0–1 (1) |
| `trails` | `width` 0.1–3 (1), `brightness` 0–3 (1), `halo` 0–4 (1), `head` (true), `fadeZone` 0–1 (0.4); V-007: `easing` (false), `growTime` 0–0.5 s (0.08), `fadeTime` 0.2–4 s (1.2), `roundedEnds` (false) |
| `particles` | `bursts` 0–4, `embers` 0–4, `speed` 0.1–3, `spread` 0.1–3, `gravity` -2–3, `size` 0.2–4 (all 1), `flare` (true); V-006: `burstsOn` (true), `embersOn` (true), `colourSource` note / custom, `customColour` colour |
| `keyboard` | V-006, see below: `lightKeys` (true), `lightStrength` 0–1.5 (1), `colourSource` note / custom, `customColour`, `glow` (true), `glowStrength` 0–3 (1), `glowHeight` 0.2–4 (1), `keyColours` theme / custom, `whiteKeys`, `blackKeys`; V-007: `releaseFade` 0.05–3 s (0.18), `releaseEasing` (false); V-012: `rim` (false), `rimStrength` 0–2 (1), `rimColour` drift / theme / custom (drift; theme = each key's note colour), `rimCustomColour` (#BFD9FF), `rimReact` 0–2 (0, x0.4 quiet .. x1.6 loud), `keyGlowStyle` paint / glow (paint; glow = pale light tinted with the note colour, brightest at the top, spilling ~half a key into the neighbours, and `glow` / `glowStrength` / `glowHeight` then set soft light columns above the key). Rim: ~2 px line + ~10 px glow at 1080p |
| `elementSky` | V-003: `style` heat / caustics / strata / wind / frost / storm, `low` `high` `accent` colours, `brightness` 0–3 (1), `speed` 0–3 (1), `scale` 0.25–4 (1), `react` 0–2 (1) |
| `elementTrails` | V-003: `shape` flame / wave / rock / wisp / crystal / bolt, `width` 0.2–3, `brightness` 0–3, `motion` 0–3, `speed` 0–3, `glow` 0–3 (all 1), `lean` -3–3 (1, wisp), `tint` colour + `tintAmount` 0–1 (0), `edge` colour, `fadeZone` 0–1 (0.4) |
| `elementStrike` | V-003: `style` flare / ripple / quake / swirl / frost / bolt, `size` 0.2–3, `duration` 0.2–3, `brightness` 0–3 (all 1), `tint` + `tintAmount`, `accent` colour, `flash` (on), `flashThreshold` 0–1 (0.7), `afterglow` 0–2 (1), `minVelocity` 0–1 (0), `wind` -3–3 (1) |
| `elementSparks` | V-003: `style` embers / bubbles / dust / gust / glints / arcs, `amount` 0–4, `size` 0.2–4, `speed` 0.1–3, `gravity` -2–3, `wind` -3–3, `life` 0.2–3 (all 1), `held` (on), `tint` + `tintAmount` |
| `sky` | V-004: `top` `horizon` (quiet) and `topLit` `horizonLit` (full intensity) colours, `react` 0–2, `stars` 0–2, `sun` on/off, `sunColour`, `sunX` 0–1, `sunHeight` 0–1, `sunRise` 0–1, `sunSize` 0.2–3, `rays` 0–2 |
| `clouds` | V-004: `cover` 0–1, `height` 0.1–1, `speed` 0–3, `size` 0.3–3, `colour`, `lit` colour, `flash` 0–2, `threshold` 0–1 |
| `rain` | V-004: `density` 0–3, `react` 0–3, `speed` 0.3–3, `wind` -2–2, `length` 0.2–3, `colour`, `tint` 0–1, `splashes` on/off, `ripples` on/off |
| `snow` | V-004: `density` 0–3, `react` 0–2, `size` 0.3–3, `speed` 0.2–3, `wind` -2–2, `sway` 0–3, `gust` 0–3, `glow` 0–2, `colour` |
| `snowCap` | V-004, use with `"overlay": true`: `settle` 0–3, `melt` 0–3, `thickness` 0.02–0.5, `start` 0–1, `puffs` on/off, `glints` 0–2, `colour` |
| `lightning` | V-004: `threshold` 0–1, `flash` 0–2, `forks` 0–6, `width` 0.3–3, `jagged` 0.05–0.6, `colour`, `noteColour` 0–1, `ambient` 0–2, `top` 0–0.8 |
| `fog` | V-004, put after the trails: `density` 0–2, `height` 0.2–1, `speed` 0–3, `wind` -2–2, `colour`, `light` 0–3, `push` 0–3 |
| `motes` | V-004: `density` 0–3, `stir` 0–3, `size` 0.3–3, `speed` 0–3, `rise` -1–2, `colour`, `glow` 0–2 |
| `glassNotes` | V-010, rising notes as glass pills: `width` 0.3–1.2 (0.7, part of a key), `corner` 0–1 (0.35, radius as a part of the width; 0.5 and up = full capsule), `rim` 0–3 (1), `rimWidth` 0.5–4 px (1.5), `fill` 0–1 (0.3), `halo` 0–3 (0.6, 1 ≈ 7 px), `facets` (false), `react` 0–2 (0), `fadeZone` 0–1 (0.4), `growTime` 0–0.5 s (0.08), `fadeTime` 0.2–4 s (1.2); V-018: `noFade` (false: released notes keep full brightness until the top `fadeZone`, removed off-screen), `pedal` app / held / full / lines / off (app = follow the app's pedal display; held = pedal part at 60 %, full = as bright as a held key, off = note ends at finger release), `velocitySize` 0–1 (1, ±15 % width at 1), `velocityBrightness` 0–1 (1, 45–100 % at 1). Each note keeps the colour it was struck with; the pedal-held part is drawn at 60 % (pedal `held`) or as a half-bright stem in its own colour (`lines`) |
| `dust` | V-011: fine lingering glitter: `amount` 0–3 (1), `size` 0.3–3 (1, multiplier: grains ≈ 1–3 px), `life` 0.5–8 s (3), `rise` 0–150 px/s (50), `curl` 0–3 (1), `sway` 0–3 (0.5), `twinkle` 0–1 (0.5), `brightness` 0–3 (1), `heldColumn` (false); V-013: `react` 0–2 (0, follows the music: react 1 = x0.4 quiet .. x1.6 loud, amount and brightness); V-019, all 0 by default: `wisp` 0–1 (grains of a strike follow a shared curving path → strands), `sparkle` 0–1 (a few bright grains, the rest dimmer), `trail` 0–1 (short tails on bright grains), `streaks` 0–1 (occasional fast bright grain with a curved tail), `haze` 0–1 (faint soft glow where dust is dense), `colourLag` 0–20 s (dust takes the drift colour from this long ago instead of the note colour). Colour from the note's strike; pedal → life × 1.5; also scaled by `particleAmount` |

**The keyboard** is always drawn (sharp, between the scene and the overlay layers), so the
`keyboard` entry is special: at most one counts, its place in the list doesn't matter,
its `params` set the keyboard's look and `"enabled": false` hides the keyboard. A setup
without one gets the defaults, i.e. the original keyboard. Key colours come from the theme
(`whiteKeyTop`...) unless `keyColours` is `custom`.

**The background picture** is drawn over the colours with `imageOpacity`, multiplied by
`brightness` and `tint`. It is decoded on a background thread when the path changes
(pictures over 4096 px are scaled down) and uploaded to the GPU once; a missing or
unreadable file is logged (`Background: picture ...`) and the colours show instead. Being a
scene layer, bright parts of the picture glow with bloom on; lower `imageOpacity` or the
theme's `bloomThreshold` if that is too much.

**Following the music (V-013):** every layer gets `FrameContext::loudness` (0 silent – 1 loud,
dense playing; rises in ~1 s, fades over ~1–3 s) and `FrameContext::pedal` (0–1, eased) from
`DynamicsFollower`. Give a layer a `react` param (default 0 = unchanged) to use them. Debug:
`GLITTER_LOG_DYNAMICS=1` logs the values every second.

## Adding a layer type

1. Add `src/render/MyLayer.h/.cpp` (a `RenderLayer` subclass) and list the .cpp in
   `src/render/sources.cmake`.
2. Give it `static ParamSpecs getParamSpecs()` and override `applyParams()`: copy values
   into members there (`p.getNumber ("speed")`, `getColour`, `getToggle`, `getChoice`,
   `getFile`); it runs on the GL thread between frames and must not allocate. Defaults must
   be in the specs, not only in the members. The labels are what the setup editor shows:
   write them for the user ("Sparks per strike", not "bursts"). For something that needs
   loading (a picture), compare the path in `applyParams()` and load on another thread, as
   `BackgroundLayer` does.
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
300s weather, 400s special, 500s calm (500 Night Prelude) and palettes (510 and up). 500 and up
land in the Featured group. Names must be unique (a unit test checks the built-ins).
A quick way to design one: write it as a JSON file in the setups folder, tweak, press F5.

**A palette from a picture (V-021)** is one short entry in `src/render/PaletteSetups.cpp`: name,
description, light / middle / dark colour, colouring and a few overrides over a shared Night
Prelude base. The steps are at the top of that file; add its line to `tests/PaletteSetupTests.cpp`
too. **User rule:** at most two different colours on the notes and keys, never 3 or 4 keyboard
sections; further colours go to the background and the light line.
