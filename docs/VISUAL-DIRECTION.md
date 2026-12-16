# Visual direction: calm and elegant (study, 2026-12-16)

The user finds the current setups busy ("our Fire one looks kitschy") and wants Glitter to
feel like the calm piano videos in the SeeMusic gallery: *not super colourful, very smooth,
very pretty; it does not do much, but it does that beautifully.* This page says **why** those
videos work, in terms we can build, and turns that into Glitter's own designs.

**Rule (updated by the user, 2026-12-16, see `CLAUDE.md`):** strong inspiration from other
visualizers is fine, including a very similar look and feel. What we never do: use their
files (images, logos, code) or their product names. Everything here is drawn by our own code;
setup names are our own. One setup (below, "Night Prelude") is an open experiment in
recreating a single video's look as closely as we can.

## What was studied

Watched in the built-in browser, frames taken at quiet, dense and held-chord moments:

| Video | What could be seen |
|---|---|
| Chopin Prelude No. 24 (Op. 28) | whole video, 4 frames (0:20, 1:02, 1:52, end) |
| Chopin Études Op. 10 & 25 (Torrent, Thirds, Sixths, Ocean) | 5 frames across the 12 min |
| SeeMusic LIVE: Debussy and Beethoven Waldstein | 2 frames; ads cut in on every seek, so the rest was not seen |
| Debussy, *Jardins sous la pluie* (channel) | could not get a clean frame (ads) |
| "Sea Life" | **not found** on the gallery page or by searching the channel; maybe the user meant the "Ocean" étude |

Frames (for the team only, not to be committed or shipped) are in the shared notes folder,
`visual-direction/ref-*.png|jpg`, next to Glitter screenshots of Midnight, Aurora, Fire, Water
and Rain taken with `--demo --listen-only`.

## Why those videos look beautiful

**Restraint.** At any moment almost all the screen is black. A note is a small object, about
two-thirds of a key wide; a fast run is a scatter of small dots, not a wall of light. Nothing
else moves: no sky, no weather, no background animation. The music *is* the only thing on
screen.

**One colour at a time.** All notes share a single hue (blue, green, gold, teal...). Over the
piece that hue slowly drifts to another (in Prelude 24: blue → green → gold → teal over three
minutes). So each moment is calm, yet the video as a whole has a journey. Colour does **not**
encode pitch or hand; brightness carries the dynamics.

**Notes as glass.** Notes are rounded pills: a bright thin edge, a darker see-through middle,
a small soft halo. In some passages they become cut gems with a light top face and darker
sides (Études, Debussy): it reads as "3D crystal" without any real 3D scene. Short notes are
almost square pills, long notes are tall capsules.

**Light is soft and small.** The glow hugs each note (a few pixels), it never floods the
screen and never burns to white. Many overlapping notes stay coloured, not white.

**Dust, not sparks.** Where a note meets the keys a cloud of very fine glitter appears: tiny
points, a few pixels at most, drifting slowly up and sideways in soft curls and lingering for
seconds, like smoke made of light. It forms trails between notes in a run. Nothing bursts or
shoots.

**The keyboard is the stage.** A thin line of light runs along the top edge of the keys in the
current colour. A pressed key glows softly in that colour (the light spills a little into its
neighbours), and a soft haze rises above it. In those videos the keyboard looks real largely
because it is *filmed* (a real piano with real hands composited under the visuals). We have no
camera on the piano, so we draw ours (see "Realistic keyboard").

**Motion is slow and even.** Notes move at a steady, calm speed and fade gently; nothing pops
in or out. The video follows dynamics through brightness and the amount of dust, not through
flashes.

## Glitter today, compared

Screenshots: `--demo --listen-only --setup Midnight / Aurora / Fire / Water / Rain`.

| | Glitter now | What the calm look needs |
|---|---|---|
| Amount | element/weather setups fill the screen (fire floor, rain, fog, sky) | an almost empty, near-black screen |
| Colour | several hues at once (pitch / hands / rainbow), Fire burns to white | one hue at a time, drifting slowly; never white-out |
| Notes | thin bars with a bright square head (Midnight/Aurora); flames, waves... | rounded glass pills with a bright rim and dark middle |
| Sparks | bursts thrown outward, embers | fine lingering dust that drifts |
| Glow | strong, wide, stacks to white | small, soft, keeps its hue |
| Keyboard | flat keys; a pressed key is painted a flat colour; hard edge between scene and keys | glowing rim on top, soft glow on pressed keys, haze above |
| Motion | notes appear at full size, linear fades | eased appearance and fade-out |

**Aurora** (teal/violet, small square heads) is already the closest; **Fire** is the furthest.

## What the user decided (2026-12-16)

- **Wants all four qualities:** one slowly drifting colour, glass/outlined notes, soft drifting
  dust, the glowing keyboard edge. "It just feels right."
- **Realistic keyboard: not now.** If we come back to it, the *shaded flat* version (option B
  below), not a full 3D piano.
- **Note direction:** keep notes **rising** (Glitter is live only for now). A falling mode
  "would be nice" later if it is not too hard; parked (see the end).
- **Recreation experiment:** try recreating one video's look as closely as possible; the user
  picked **Chopin Prelude No. 24** (setup "Night Prelude", task V-017).

## Principles for Glitter's calm setups

1. **One hue on screen**, drifting slowly (a full change takes 30–120 s), picked up by each
   note when it is struck and kept for its life.
2. **Black is the canvas.** Background a flat near-black with a very faint vignette and, at
   most, a barely visible tinted haze just above the keys.
3. **Small, soft light.** Glow radius about one key width; highlights compressed so stacked
   notes never turn white.
4. **Glass, not neon.** Rim bright, middle at 20–35 % brightness, halo soft.
5. **Dust lingers, never bursts.** Particles start almost still and drift up 30–80 px/s with a
   slow curl; life 2–5 s; size 1–3 px; twinkle.
6. **Everything eases.** Notes grow in over ~80 ms, fade out over ~0.8–1.5 s with an ease-out
   curve; nothing changes in a single frame.
7. **Dynamics = brightness and amount**, not colour or flashes. A slow "loudness" follower
   (1–2 s smoothing) lifts glow, dust and rim in loud passages and dims them in quiet ones.
   The pedal makes dust linger longer.

## Proposed new setups (Glitter's own)

All use the new layers below; built-in order 500s ("calm" family, new range, coordinator to
confirm). Colours are starting points to tune by eye.

### 1. Moonlit
The most restrained one: almost monochrome, for slow pieces.
- **Colour:** drift between silver-blue `#BFD3FF` and pale lilac `#D9C8FF`, 90 s per change.
- **Layers:** `background` flat `#04050A`, vignette 0.35 → `glassNotes` (width 0.6 key, rim 1.0,
  fill 0.2, halo 0.6) → `dust` amount 0.4, life 3 s → keyboard rim 0.6, key glow 0.6.
- **Look:** cool pale pills on black; a faint silver line on the keys. Bloom small (radius 0.7,
  intensity 0.6).

### 2. Candlelight
Warm and intimate; the calm answer to Fire.
- **Colour:** drift amber `#FFB25A` → rose gold `#FF8A6B` → honey `#FFD27A`, 60 s per step.
- **Layers:** `background` flat `#070403` with a warm haze above the keys (opacity 0.08) →
  `glassNotes` (rounder: corner 1.0, fill 0.3) → `dust` amount 0.8, rise 40 px/s, slight
  flicker in the twinkle → keyboard rim 0.8.
- **Look:** like candle light on dark wood; no flames, no white core.

### 3. Tidepool
Sea-like, for flowing pieces (the "Ocean" étude, Debussy).
- **Colour:** drift sea-green `#3FE0C0` → deep teal `#1FA7C9` → aqua `#7FF0FF`, 45 s.
- **Layers:** `background` flat `#020608`, vignette 0.4 → `glassNotes` (fill 0.25, halo 0.8)
  → `dust` amount 1.0, sideways sway 1.5 (slow wave, as if under water), life 4 s → keyboard
  rim 1.0.
- **Look:** dust drifts in slow side-to-side waves; nothing else moves.

### 4. Quartz
Cut-crystal notes for brilliant pieces.
- **Colour:** drift violet `#9C7BFF` → ice blue `#7FC8FF` → magenta `#E07BFF`, 40 s.
- **Layers:** `background` flat `#030208` → `glassNotes` with `facets` on (light top face,
  darker sides, small moving highlight that glints as the note rises) → `dust` amount 0.6,
  size 0.7 (finer) → keyboard rim 0.9.
- **Look:** small gems rising; light catches their edges.

### 5. Long Evening
The "colour journey" setup: one hue at a time but it travels around the whole colour wheel.
- **Colour:** drift through the full wheel in ~4 min, saturation 0.65, brightness 0.9.
- **Layers:** as Moonlit, with dust 0.8 and a slightly larger halo.
- **Look:** a different single colour every minute; ideal for long improvisation.

### 6. Paper Lantern (optional)
Soft, almost matte look for very quiet playing.
- **Colour:** fixed warm white `#FFF1DC`, drift off.
- **Layers:** `glassNotes` with fill 0.6 and rim 0.4 (soft solid pills, little edge),
  no dust, bloom radius 1.2 intensity 0.4, keyboard rim 0.4.

## New and changed layers

### New: `glassNotes` (note shape)
A rounded pill per note, drawn in one shader:
- shape: rounded rectangle (`corner` 0–1, 1 = full capsule), width a fraction of the key;
- `rim` brightness and `rimWidth`, `fill` brightness for the see-through middle, `halo` size;
- `facets` on/off: fake bevel (top face lighter, side faces darker, a soft highlight that slides
  as the note rises); no real 3D geometry needed;
- velocity → width (±15 %) and brightness, never colour;
- eased grow-in at strike, eased fade-out after the sound ends, smooth fade near the top;
- pedal-held part drawn at lower brightness (same as the trails' pedal modes).

### New: `dust` (particles)
Fine lingering glitter:
- spawned along the bottom of held notes (a few per second while held) and a small puff at
  strike (amount × velocity); `amount`, `size` (1–3 px), `life` (2–5 s), `rise`, `curl`
  (slow swirl), `sway` (side-to-side wave), `twinkle`;
- colour from the note (its struck drift colour), slightly lighter;
- pedal down → life × 1.5;
- fixed-size pool (no per-frame allocation), drawn as additive points.

### Theme: `drift` colouring
A new `colouring` mode: every note takes the *current* drift colour at its strike and keeps it.
- `palette` 2–4 stops (or the full wheel with `hueSpan`), `driftSeconds` per step, eased
  (smooth, not linear) between stops;
- `driftReact` 0–1: playing louder nudges the drift a little faster (the colour moves with the
  music, but never jumps);
- the background haze, keyboard rim and dust read the same current colour.

### Changed: keyboard
- `rim` on/off, `rimStrength`, `rimColour` (drift / theme / custom): a thin glowing line along
  the top edge of the keys, brightened locally above pressed keys;
- pressed keys: a soft coloured glow that spills ~half a key into the neighbours, instead of
  painting the key a flat colour (`keyGlowStyle` paint / glow; default stays *paint* for old
  setups);
- eased release fade.

### Changed: bloom
- `bloomRadius` and a soft highlight compression (tone map) so overlapping light keeps its
  hue instead of turning white; calm setups use a small radius and low intensity.
  Fixes the Fire white-out too.

### Changed: trails (existing)
- optional ease-in at strike and ease-out on fade (`easing` on/off, default off so old setups
  keep their look);
- rounded ends option.

### New: dynamics follower (render infrastructure)
A smoothed loudness value (recent velocities × note density, 1–2 s smoothing) and the pedal
state available to every layer each frame, so glow, dust and rim can follow the music.
Probably lives in `FrameContext` (render) and reads `KeyboardState` (core, read only).

## Experiment: recreate the Prelude No. 24 look ("Night Prelude")

The user asked to try copying one video's look as closely as possible, to see if we can; they
picked **Chopin Prelude No. 24** (the simplest look). Our own code and drawings only, no
frames or files from the video in Glitter, and the setup gets our own name: **Night Prelude**.
Reference frames for comparing: `visual-direction/ref-prelude24-green.png` and
`ref-prelude24-gold.png` in the shared notes folder (team use only, not committed).

### What the video shows, measured from the frames (854×480 video)

- **Screen:** pure black (`#000000`) everywhere above the keys; no vignette, no haze except
  right above lit keys. Keys take the bottom ~20 % of the frame; the visuals use the ~55 %
  above them.
- **Notes:** about **0.7 of a white-key width** wide. A short note is an almost square pill
  (corner radius ≈ 35 % of the width); long notes are tall capsules. Each pill: a bright
  ~1.5 px rim in the current colour, a middle at ≈ 35–45 % brightness in the same hue, a
  tight halo (≈ 3–4 px). Notes travel at a steady speed (roughly a screen-height in 3–4 s;
  check with a stopwatch on the video); no easing in mid-flight.
- **Colour:** one hue for everything, changing slowly through the piece. Seen: violet-blue
  (start, about `#6B63FF`) → green (0:20, about `#6CFF8A`) → gold (1:02, about `#FFCC4A`) →
  aqua-teal (1:52, about `#5FF2D8`). Roughly one change every 40–50 s, smooth, no jumps.
- **Dust:** very fine points (1–2 px) in the current colour, slightly lighter; they rise in
  thin wisps from where notes hit the keys and swirl slowly; a held note gets a faint vertical
  column of dust above it. Dust lasts a few seconds and fades, never bursts.
- **Keyboard:** a thin (~2 px) bright line in the current colour along the top of the keys
  with a soft ~10 px glow above it. White keys light grey with a faint cool tint, darker toward
  the front; black keys near-black. A pressed key does **not** turn a flat colour: it gets a
  pale, almost white glow tinted with the current colour, brightest at the top of the key, plus
  a soft light column rising from it.
- **Glow:** small; many notes together never wash out to white.

### The setup (Glitter terms)

Rising notes instead of falling (Glitter is live); everything else as close as we can.

```json
{
  "glitterSetup": 1,
  "name": "Night Prelude",
  "noteSpeed": 150,
  "particleAmount": 1,
  "bloom": true, "bloomAmount": 0.6,
  "theme": { "base": "Midnight", "colouring": "drift",
             "palette": ["#6B63FF", "#6CFF8A", "#FFCC4A", "#5FF2D8"], "driftSeconds": 45,
             "backgroundTop": "#000000", "backgroundBottom": "#000000",
             "whiteKeyTop": "#E4E8F0", "whiteKeyBottom": "#B8BECB",
             "blackKeyTop": "#1A1A1E", "blackKeyBottom": "#050506" },
  "layers": [
    { "type": "background", "params": { "style": "flat" } },
    { "type": "glassNotes", "params": { "width": 0.7, "corner": 0.35, "rim": 1.2,
                                        "rimWidth": 1.5, "fill": 0.4, "halo": 0.5 } },
    { "type": "dust", "params": { "amount": 1.0, "size": 0.6, "life": 3.0, "rise": 50,
                                  "curl": 1.0, "heldColumn": true } },
    { "type": "keyboard", "params": { "rim": true, "rimStrength": 1.0, "rimColour": "drift",
                                      "keyGlowStyle": "glow", "glowStrength": 0.8 } }
  ]
}
```
(`glassNotes`, `dust`, `drift`, `rim`, `keyGlowStyle` and `heldColumn` are the new features
from this page; `noteSpeed` and colours are starting points to tune against the frames.)

### What it needs

| Part of the look | Glitter feature | Status |
|---|---|---|
| black screen | `background` flat | exists |
| pill notes with rim and dim middle | `glassNotes` | new (V-010) |
| one drifting colour, kept per note | Theme `drift` | new (V-009) |
| fine rising, swirling dust; column over held notes | `dust` (+ `heldColumn`) | new (V-011) |
| top-of-keys light line, pale glow on pressed keys | keyboard `rim`, `keyGlowStyle` | new (V-012) |
| small glow that keeps colour | bloom radius + compression | new (V-008) |
| grey-blue keys with darker front | theme key colours | exists; option B keyboard would get closer |
| real hands, filmed piano | — | not possible (no camera) |

## Realistic keyboard (deferred; option B chosen for later)

All feasible in real-time OpenGL with no photos:

- **A. Small polish** (≈ half a day): soft shadow under black keys, slightly rounded front
  edge highlight, gap lines, felt strip on top. Flat view.
- **B. Shaded keyboard — the user's choice when we come back** (≈ 2–4 days): keys drawn by a
  shader with a light direction: subtle top-to-front gradient, a bevelled front lip, black
  keys with a glossy top highlight and side faces, ambient-occlusion shadows between keys, a
  thin glossy rail with a soft reflection of lit notes, pressed keys dip (shift + darken the
  front lip over ~40 ms) and take light from their own note. Still a flat, straight-on view.
- **C. Tilted 3D** (≈ 1–2 weeks): real perspective tilt, key geometry, reflections in a glossy
  case; needs the note area to match the perspective; most risk for 60 fps on 4K.

## Parked: falling notes

Falling notes need to know a note *before* it is played, so they only make sense when Glitter
can play MIDI files (not planned). The drawing side is moderate (notes travel down to the key
and land at their start time; the same layers with the direction flipped). Revisit if file
playback is ever added.

## Tasks for the board

Lane B (render) unless said. Each keeps `--demo` working, 0 per-frame allocations in steady
state, and 60+ fps at 1080p.

| ID (proposed) | Task | Needs | Done when |
|---|---|---|---|
| V-007 | **Smooth motion**: eased grow-in / fade-out and rounded ends for `trails`, eased key-light release | — | new params work in the editor; with them on, no note pops in or cuts out in `--demo` (checked frame by frame on a recording or screenshots at 30 ms steps); with defaults, existing setups look unchanged |
| V-008 | **Soft bloom**: `bloomRadius` + highlight compression that keeps hue | — | stacked notes in Fire/Neon stay coloured instead of white with compression on; radius changes live; fps unchanged within 5 % |
| V-009 | **Drift colouring** in `Theme` (`colouring: drift`, palette stops, `driftSeconds`, `driftReact`), colour taken at strike; current drift colour available to layers | — | in `--demo` a setup with 3 stops visibly passes through all 3 in order, smoothly; a held note keeps its strike colour; JSON round-trips; unit test for the colour-at-time function |
| V-010 | **`glassNotes` layer** (pill shape, rim, fill, halo, facets, velocity → width/brightness, eased in/out, pedal modes) | V-007 ideas | layer is registered and editable; screenshots in `--demo` show rounded glass pills with and without facets; 0 allocations |
| V-011 | **`dust` layer** (fine lingering glitter, curl, sway, twinkle, pedal → longer life) | — | in `--demo` dust drifts slowly and lingers 2–5 s, never bursts; particle pool is fixed size; 0 allocations; fps within 5 % with amount at max |
| V-012 | **Keyboard rim + soft key glow** (`rim`, `rimStrength`, `rimColour`, `keyGlowStyle`) | V-009 for drift colour | rim line follows the current colour and brightens above pressed keys; glow style spills softly into neighbours; old setups unchanged by default |
| V-013 | **Dynamics follower**: smoothed loudness + pedal for layers | coordinator (may touch `FrameContext` / core) | value rises in loud demo passages and falls in quiet ones over ~1–2 s (logged in Debug); bloom, dust and rim can use it |
| V-014 | **Calm setups**: Moonlit, Candlelight, Tidepool, Quartz, Long Evening (+ Paper Lantern) in a new "calm" order range | V-008 – V-013 | all load by `--setup`, names unique (unit test), screenshots of each in `--demo`; the user picks favourites and tunes by eye |
| V-015 | *(optional)* **Tone down Fire**: less white-out, smaller floor glow | V-008 | user agrees Fire looks less kitschy |
| V-016 | *(deferred)* **Shaded keyboard, option B** | user says go | see "Realistic keyboard" B; key-down dip and note light on keys; fps unchanged within 5 % |
| V-017 | **Night Prelude experiment**: recreate the Prelude No. 24 look as closely as possible (see the experiment section) | V-008 – V-012 | a side-by-side screenshot of Glitter's `--demo` with Night Prelude and a frame of the video looks close (same black screen, pill size and rim, single drifting colour, dust wisps, keyboard rim line); the user agrees |
| — | *(parked)* falling-notes mode | MIDI file playback | — |

Order suggestion: V-009 and V-008 first (they change the feel most for the least work), then
V-010 + V-011 in parallel (separate files), then V-012/V-013, then V-017 (Night Prelude: the quickest way to
see all the new pieces working together and judge them against a real reference) and V-014.
