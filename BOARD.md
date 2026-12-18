# Glitter — Task Board

**How to use this board** (agents: read `CLAUDE.md` first)
- Statuses: `todo` · `in progress` · `review` · `done` · `blocked`
- Only the **coordinator** (the main session) edits this file. Workers read it, take the task
  they were given, and report back; the coordinator updates status and merges.
- A task can start only when everything in **Needs** is `done`.
- A task is done only when its **Done when** is met *and* the app builds.

---

## Phase 0 — Foundation (one agent, in order)

| ID | Task | Status | Owner | Needs |
|---|---|---|---|---|
| G-001 | Repo, docs, board, agent rules | done | coordinator | — |
| G-002 | CMake + JUCE skeleton app | done | coordinator | Visual Studio 2026 installed |
| G-003 | Core types & interfaces (`src/core`) | done | phase0-worker | G-002 |
| G-004 | Demo note source | done | phase0-worker | G-003 |
| G-005 | Minimal OpenGL render loop + keyboard | done | phase0-worker | G-004 |

- **G-002** — `CMakeLists.txt` + `CMakePresets.json` (Windows/VS 2026 preset, Linux preset),
  JUCE from `GLITTER_JUCE_DIR`, ASIO enabled on Windows, `juce_opengl` linked.
  *Done when:* `cmake --preset windows` + build produces `Glitter.exe` that opens an empty
  window titled "Glitter".
- **G-003** — `NoteEvent`, `NoteEventQueue` (AbstractFifo, SPSC), `KeyboardState`,
  `NoteSource` as described in `docs/ARCHITECTURE.md`.
  *Done when:* types compile; a small unit test (JUCE UnitTest or plain asserts) covers queue
  push/pop and KeyboardState note on/off/sustain.
- **G-004** — `DemoNoteSource`: plays chords, runs, and sustained notes with varied velocity,
  on a timer, through the same queue as real MIDI. Toggle with `--demo` flag.
  *Done when:* running with `--demo` produces events visible in a debug log.
- **G-005** — OpenGL context on the main component, render loop, 88-key keyboard drawn,
  keys light up from `KeyboardState`.
  *Done when:* `Glitter.exe --demo` shows keys lighting up in time, at 60 FPS.

---

## Phase 1 — Parallel lanes (start after G-005, up to 3 agents)

**How the lanes connect** (coordinator's rules, to keep merges clean):
- Note flow: the active `NoteSource` pushes into `MainComponent::noteFanout` (`NoteFanout`,
  `src/core/NoteSink.h`), which feeds the renderer's `noteQueue` and — once A-002 lands —
  the audio engine's own `NoteEventQueue` (consumed on the audio thread).
- Each lane lists its files in its own `src/<lane>/sources.cmake`; don't edit `CMakeLists.txt`.
- `src/app/MainComponent.*` belongs to Lane C. Lane A may add only the few lines needed to
  own and start its `AudioEngine`, each marked `// Lane A`; Lane B touches nothing in
  `src/app` (layers are added in `Renderer`'s constructor). Settings UI for every lane is C-002.

### Lane A — Audio & plugin host (`src/audio`)

| ID | Task | Status | Owner | Needs |
|---|---|---|---|---|
| A-001 | Audio device setup (ASIO/WASAPI, buffer size, save/restore) | done | lane-a-audio | G-005 |
| A-002 | Scan VST3s, load a plugin, feed it MIDI | done | lane-a-audio | A-001 |
| A-003 | Plugin editor window + plugin state save/restore | done | lane-a-audio | A-002 |
| A-004 | Listen-only mode (audio engine fully off) | done | lane-a-audio | A-001 |
| A-005 | Stream copy: second audio output for Discord/OBS | done | a-005-worker | A-002 |
| A-006 | Plugin folders: pick any VST3 instrument (VST3 only) | done | a-006-worker | A-002 |
| A-007 | Play SQ8L (32-bit, old VST) through a helper process | done | a-007-sq8l | A-006 |
| A-008 | Scan once for a missing plugin, not forever | done | a-008-rescan | A-007 |

- **A-001** *Done when:* Focusrite USB ASIO selectable, buffer size choosable, choice survives
  restart.
- **A-002** *Done when:* Addictive Keys loads and plays from the demo source and from the piano.
- **A-003** *Done when:* the Addictive Keys window opens from Glitter; chosen preset is restored
  on next launch.
- **A-004** *Done when:* with listen-only on, Glitter opens no audio device and Addictive Keys
  standalone can play at the same time.
- **A-006** — user-editable list of VST3 plugin folders (defaults: the standard VST3 folder,
  `D:\Music\VST`, `D:\Music\Ample Sound`), Rescan searches them all, the Instrument dropdown
  lists every VST3 instrument found. VST2 is **not** wanted (user decision).
- **A-007** — SQ8L only; general VST2 support is still **not** wanted (user decision, 2026-12-18).
  `SQ8L.dll` is 32-bit and takes notes the VST2 way, so a small 32-bit helper hosts it. No Steinberg
  VST2 SDK files; check the licence question before Glitter is given to others.
  *Done when:* SQ8L plays in Glitter like Addictive Keys (sound, its window, saved state), added
  latency is measured, and a crash of the helper leaves Glitter running.
  *Result:* one buffer of added latency (2.9 ms at 128 samples / 44.1 kHz). The user played it: "works okay".
- **A-008** — if the chosen plugin is missing, Glitter scans once and shows "not found"; Rescan, adding a
  folder or picking the plugin again makes it look once more.
- **A-005** — ASIO bypasses the Windows audio engine, so Discord/OBS can't capture
  Glitter's sound (the Scarlett 2i2 3rd gen has no loopback). Keep playing to the user over
  ASIO (low latency) and also send a copy of the plugin output to a normal Windows output
  (WASAPI: default device or a virtual cable) for streaming. A setting to turn it on and pick
  the device; nothing changes when off; no locks/allocation on the audio thread (lock-free
  ring buffer between the two devices, drift handled without clicks).
  *Done when:* with it on, Discord screen share / OBS picks up the piano while the user still
  hears it over ASIO with unchanged latency.

### Lane B — Visuals (`src/render`)

| ID | Task | Status | Owner | Needs |
|---|---|---|---|---|
| B-001 | Rising note trails (velocity → width/brightness, sustain) | done | lane-b-visuals | G-005 |
| B-002 | Particle system (sparks on note-on) | done | lane-b-visuals | B-001 |
| B-003 | Glow / bloom post-process | done | lane-b-visuals | B-001 |
| B-004 | Themes & colour settings (data only, UI in C-002) | done | lane-b-visuals | B-001 |
| B-005 | Frame pacing: no fixed FPS cap | done | lane-b-visuals | G-005 |

- **B-005** — VSync stays on by default and follows the monitor's refresh rate (60, 144,
  240 Hz…), never a hard-coded 60. Add a setting to turn VSync off (uncapped). Animation
  must use real frame time (`deltaTime`), so it looks the same at any rate.
  *Done when:* with VSync off, the FPS readout goes well above the monitor's refresh rate;
  with it on, it matches the refresh rate; demo looks the same speed either way.

- Develop against `--demo`; no piano needed.
- *Done when (all):* 60+ FPS at 1080p with a dense demo passage; nothing allocates per frame
  in steady state.

### Lane C — MIDI input & app shell (`src/midi`, `src/app`)

| ID | Task | Status | Owner | Needs |
|---|---|---|---|---|
| C-001 | MIDI input: list devices, open, hot-plug | done | lane-c-midi-app | G-005 |
| C-002 | Settings window (MIDI, audio, plugin, visuals) + config file | done | lane-c-midi-app | C-001 |
| C-003 | Borderless fullscreen, key range, FPS counter | done | lane-c-midi-app | G-005 |
| C-004 | MIDI thru to a virtual port (optional fallback) | done | lane-c-midi-app | C-001 |

- **C-001** *Done when:* the piano shows up, notes reach `KeyboardState`, unplug/replug
  recovers without restart.
- **C-002** owns the settings UI for all lanes; A and B expose plain settings structs, C
  draws the controls.

---

## Phase 2 — Integration & polish

| ID | Task | Status | Owner | Needs |
|---|---|---|---|---|
| P-001 | End-to-end latency check (key → sound, key → pixels) | todo | — | A-002, B-001, C-001 |
| P-002 | Windows installer / portable zip | todo | — | Phase 1 |
| P-003 | Linux build check (listen-only + native VST3) | todo | — | Phase 1 |

---

## Phase 3 — Visual setups ("go crazy with visualization")

Starts after Phase 1 lanes A/B/C are merged. A **setup** is a named, saveable preset that
picks which layers are on (trails, particles, glow, backgrounds, weather…), their parameters
and the colours. The user wants many built-in setups *and* full customization.

| ID | Task | Status | Owner | Needs |
|---|---|---|---|---|
| V-001 | Setup system: preset format, load/save, switch live | done | v-001-worker | Phase 1 merged |
| V-002 | Colour setups | done | v-002-worker | V-001 |
| V-003 | Element setups | done | v-003-worker | V-001 |
| V-004 | Weather setups | done | v-004-worker | V-001 |
| V-005 | Special setups (mosaic, …) | todo | — | V-001 |
| V-006 | Customization UI (edit, duplicate, save your own) | done | v-006-worker | V-001, C-002 |

- **V-001** — `render::Setup`: layer list + per-layer parameters + `Theme`, stored as JSON
  (built-ins compiled in, user setups in `%APPDATA%\Glitter\setups\`). Switch setups while
  playing without a hitch; a hotkey to cycle. *Done when:* two setups switch live at full FPS
  and a user JSON file loads.
- **V-002** — several colour-only setups on the same layers (e.g. classic, neon, warm,
  monochrome, rainbow across the keyboard, velocity → colour).
- **V-003** — elements (proposed: fire, water, earth, air/wind, maybe ice and lightning):
  each with its own particle behaviour, trail shape and background.
- **V-004** — weather (proposed: rain, snow, thunderstorm, fog, sunny/sunrise): ambient
  background layer, plus notes interacting with it (e.g. keys as lightning strikes, snow
  settling on keys).
- **V-005** — special/custom looks, starting with **mosaic** (tile-based notes/background);
  more ideas collected here as the user brings them.
- **User wishes for V-006 (2026-12-16):** everything on/off and colour-customizable; a
  colour wheel; key lighting on press (on/off, colours); particles on key press (on/off,
  amount, colours); a background (colour, gradient or the user's own image) with adjustable
  opacity. Start with element presets, then weather, then basic colours.
- **Parallel rules for V-002..V-006:** V-006 owns the shared render infrastructure
  (`Renderer`, `Setup`, `LayerParams`, `LayerRegistry`, `KeyboardLayer`, existing layers) and
  `src/app`; V-002 owns `Theme`; V-003/V-004 only add their own files + registration lines and
  put anything else in Requests.
- **V-006** — also covers the still-empty **Visuals** page of the settings window: controls for
  `render::RenderSettings` (VSync, note speed, particles, bloom) and the theme picker.
- **V-006** — settings-window page to pick a setup, tweak its parameters live, save as a
  new user setup.
- How to add a layer type or a built-in setup: `docs/SETUPS.md` (one registration line each;
  built-in order ranges: core 0–99, colour 100s, elements 200s, weather 300s, special 400s).
- Parallel split once V-001 is done: one worker per family (colour, elements, weather,
  special); each adds layers in its own files under `src/render/` and registers its setups.
- Rules: strong inspiration from other visualizers is fine (no copied files or names), no per-frame allocation,
  stay above the monitor's refresh rate at 1080p.

---

## Phase 4 — Calm & elegant (from `docs/VISUAL-DIRECTION.md`)

The user wants smooth, restrained, beautiful visuals: one slowly drifting colour, glass pill
notes, fine lingering dust, a glowing rim on the keys. **Read `docs/VISUAL-DIRECTION.md`
first** — it has the principles, the parameters and each task's *Done when*. Calm setups use
built-in order range **500s**. Old setups must look unchanged with default params.

| ID | Task | Status | Owner | Needs |
|---|---|---|---|---|
| V-007 | Smooth motion: eased trails in/out, rounded ends, eased key-light release | done | v-007-worker | — |
| V-008 | Soft bloom: `bloomRadius` + hue-keeping highlight compression | done | v-008-009-worker | — |
| V-009 | Drift colouring in `Theme` (colour taken at strike, current colour for layers) | done | v-008-009-worker | — |
| V-010 | `glassNotes` layer | done | v-010-worker | V-007 |
| V-011 | `dust` layer | done | v-011-worker | — |
| V-012 | Keyboard rim + soft key glow | done | v-012-worker | V-007, V-009 |
| V-013 | Dynamics follower (smoothed loudness + pedal for layers) | done | coordinator | — |
| V-014 | Calm setups: Moonlit, Candlelight, Tidepool, Quartz, Long Evening (+ Paper Lantern) | todo | — | V-008..V-013 |
| V-015 | *(optional)* Tone down Fire | todo | — | V-008 |
| V-016 | *(deferred)* Shaded keyboard, option B | blocked | — | user says go |
| V-017 | Night Prelude experiment (Prelude No. 24 look) | done | v-017-worker | V-008..V-012 |
| V-018 | glassNotes follow-up for Night Prelude: `noFade`, own pedal param, velocity toggle; retune Night Prelude | done | v-018-worker | V-017 |
| V-019 | Dust closer to the Prelude video: wisps/streaks, soft haze, density, colour lag | done | v-019-worker | V-011 |

- **File ownership for the first round** (to keep merges clean):
  - **V-008 + V-009** (one worker): `BloomEffect.*`, `Theme.*`, `Renderer.*`, `RenderLayer.h`
    (`FrameContext`), `RenderSettings.h`, `Setup.*`, and the setup editor in `src/app` for the
    new theme/bloom controls. Drift works through `frame.noteColours[note]` (set at strike,
    like velocity colouring) so every existing layer picks it up; also expose the current drift
    colour in `FrameContext` for rim/dust/haze.
  - **V-007**: `NoteTrailLayer.*`, `NoteTrailTracker.*`, `KeyboardLayer.*`.
  - **V-011**: new `DustLayer.*` (+ helpers in its own files), one registration line in
    `LayerRegistry.cpp`, its lines in `sources.cmake`. Colour from `frame.noteColours`.
  - Anything else → Requests in the report.
- **Round 1 merged** (2026-12-16, `integration-phase4`): V-007, V-008, V-009, V-011. Known:
  re-striking a key recolours that key's still-rising trail (colours are per key, like velocity
  colouring) — V-010 `glassNotes` should keep a colour per note. Dust at max amount is costly
  with VSync off in Debug (~0.2 ms CPU in Release).
- **Round 2 file ownership:** **V-010** owns new `GlassNotesLayer.*` (+ helpers in its own new
  files), its `sources.cmake` lines; may read `NoteTrailTracker` but not change it. Each glass
  note keeps its own strike colour (fixes the re-strike recolouring). **V-012** owns
  `KeyboardLayer.*`. Both read `FrameContext::driftColour`, `loudness`, `pedal` (V-013).
- **V-017 result** (built-in "Night Prelude", order 500, `src/render/CalmSetups.cpp`): matched
  black screen, pill size/corner, halo, drift, keyboard rim, speed; close: key height (20.5 % vs
  ~26 %, not settable per setup), dust density, lit-key strength. Measured pill middle ≈ 80 % of
  rim brightness (not 35–45 % as the doc guessed). **V-018** (in `GlassNotesLayer.*`):
  1. `noFade` — released notes keep full brightness until they leave the top (large gap);
  2. a glassNotes pedal param so a setup decides pedal dimming (today the app-wide pedal
     display draws pedal-held parts at 60 %);
  3. optional toggle to stop velocity changing pill width/brightness.
  Then set them in Night Prelude. Side-by-side evidence: session notes folder `v-017/`.
- **V-018 / V-019 run in parallel.** V-018 owns `GlassNotesLayer.*`, `GlassNoteShape.*`,
  `StrikeColours.*`, `CalmSetups.cpp`. V-019 owns `DustLayer.*`, `DustField.*`, dust tests; it
  doesn't edit `CalmSetups.cpp` but reports the Night Prelude dust params, which the
  coordinator applies after merging V-018.
- Falling notes: parked until MIDI file playback exists (not planned).

---

## Phase 5 — Setup groups and palettes (user, 2026-12-18)

| ID | Task | Status | Owner | Needs |
|---|---|---|---|---|
| V-020 | Setup groups: new, pretty setups apart from the older ones; quick switching | done | v-020-groups | — |
| V-021 | Palette setups from the user's four posters: Afterglow, Far Horizon, Foxglove, Night Swell; plus Blue Hour from colours the user sent | done | v-021-palettes | — |
| V-022 | Sanzo Wada's colour combinations: study and prototype (scratch branch, never merge) | done | v-022-wada-study | — |
| V-023 | Sanzo Wada section in Glitter: all combinations, the user's favourites first | done | v-023-wada | V-020, V-021 |

**File ownership (they can run in parallel):** V-020 owns `SetupLibrary.*`, `BuiltInSetups.*`,
`tests/SetupTests.cpp` and `src/app`. V-021 owns a new `src/render/PaletteSetups.cpp`, a new
`tests/PaletteSetupTests.cpp` and their lines in `sources.cmake`. Neither changes layers,
`Theme.*`, `Renderer.*` or `CalmSetups.cpp`.

- **V-020** — the user finds the new setups "very, very pretty" and the older ones "not so
  pretty" and wants them separated. The full GUI comes much later; this is the quick version.
  Coordinator's proposal (names and the Ctrl+F6 key are not confirmed by the user):
  - Three groups: **Featured** (built-ins with order 500 and up: calm, palettes), **Basic** (all
    older built-ins, Midnight to Sunrise), **My setups** (the user's JSON files).
  - F6 / Shift+F6 step through the current group only and wrap inside it. Ctrl+F6 goes to the
    next non-empty group, back to the setup last shown there (else its first).
  - The name pop-up shows group and position, e.g. "Featured: Night Prelude (1 of 5)".
  - The right-click menu, the settings picker and the editor's list show the groups, Featured first.
  - Keep Midnight at library index 0 (the default; existing tests rely on it).
  - *Done when:* F6, Shift+F6 and Ctrl+F6 are checked in the running app (messages to Glitter's
    own window only) and the report says plainly whether Shift+F6 worked before the change;
    unit tests cover groups, wrapping and an empty "My setups"; the shortcut texts are updated.
- **V-021** — four setups in Night Prelude's style (glassNotes, dust, keyboard rim and key glow),
  orders 510–513, each built from one poster's three colours. The user sent only small
  screenshots; the colours were read from the labels on them:

  | Poster's look | Light | Middle | Dark |
  |---|---|---|---|
  | Sunset gradient: pale yellow, orange, pink, then a dark band | butter `#F7D37B` | raspberry `#CF386D` | eggplant `#3D1C4F` |
  | Thin glowing horizon line on near-black blue | aqua `#8CEAEF` | ultramarine `#2E4AD1` | black `#090D16` |
  | Dark green falling diagonally through pink to lime; strong contrast | lime `#CFF367` | fuchsia `#D72F92` | forest green `#04321E` |
  | Dark sea with a glowing breaking wave | ice blue `#CBEAFB` | violet `#703DC6` | midnight `#16112B` |

  - Dark colour → background and key bed; light and middle → notes, dust, rim. Use our own setup
    names, not the posters' titles.
  - Ideas, to be judged by eye: sunset = `drift` between butter and raspberry (the hue blend
    passes through orange, as on the poster); horizon = `gradient` from ultramarine (low) to aqua
    (high) with a strong rim as the horizon; lime/fuchsia = `hands`, because drifting between them
    would pass through yellow and red, which aren't in the palette; sea = `velocity`, soft
    violet to hard ice blue, so loud notes flash.
  - Dust `colourLag` reads `driftColour`: keep it 0 unless the theme uses `drift`.
  - Keep the calm principles of `docs/VISUAL-DIRECTION.md` (dark screen, small soft light, never
    white-out). Make a further palette cheap to add: one short entry per palette.
  - *Done when:* all four load with `--setup`, screenshots of each in `--demo` clearly show the
    palette's three colours, 60 fps with VSync on and 0 steady-state allocations, names are
    unique, tests pass. The user picks favourites by eye.
- **V-022 / V-023, Sanzo Wada's "A Dictionary of Color Combinations"** (348 combinations,
  https://colors.elwyn.co/). Study, contact sheet and tools: shared notes folder, `v-022/`
  (see `docs/HANDOFF.md`); scratch branch `claude/v-022-wada-study-e0a0d9`.
  - **User decisions (2026-12-18):** all combinations go in, as their own section: favourites, then
    2, 3 and 4 colours. Favourites (14): 1, 2, 117, 128, 139, 147, 181, 183, 189, 193, 202, 218,
    309, 337. **At most two colours on the notes and keys**, because Glitter can't know which hand
    plays; further colours go to the background and the light line.
  - **As built (the user approved the merge with this):** "Wada favourites" is a fourth Ctrl+F6 group. The 2, 3
    and 4-colour groups are in the menu and the lists only: Ctrl+F6 skips them, F6 steps inside one
    once a setup from it is picked. Keep the 81 combinations with an unused colour.
  - Build it as a compact colour table plus the mapping rules (`tools/model.js`), not as 348 JSON
    blocks. Each combination sits in exactly one group. Include the colour data's MIT licence notice;
    the rights to the book's selection are unclear, see the study's README.

---

## Requests to the coordinator

Changes needed in `src/core` or another lane's folder go here (coordinator adds them on
behalf of the worker).

- *(none yet)*

## Open questions

- Piano model and how it connects (USB / 5-pin + interface)? Needed for C-001 testing.
- **Parked idea from the user:** something about opening the app full screen — the user
  started describing it, then said to skip it for now and come back later. Ask when Phase 3
  is underway.
