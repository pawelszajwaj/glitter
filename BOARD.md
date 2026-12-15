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
| A-001 | Audio device setup (ASIO/WASAPI, buffer size, save/restore) | in progress | lane-a-audio | G-005 |
| A-002 | Scan VST3s, load a plugin, feed it MIDI | in progress | lane-a-audio | A-001 |
| A-003 | Plugin editor window + plugin state save/restore | in progress | lane-a-audio | A-002 |
| A-004 | Listen-only mode (audio engine fully off) | in progress | lane-a-audio | A-001 |

- **A-001** *Done when:* Focusrite USB ASIO selectable, buffer size choosable, choice survives
  restart.
- **A-002** *Done when:* Addictive Keys loads and plays from the demo source and from the piano.
- **A-003** *Done when:* the Addictive Keys window opens from Glitter; chosen preset is restored
  on next launch.
- **A-004** *Done when:* with listen-only on, Glitter opens no audio device and Addictive Keys
  standalone can play at the same time.

### Lane B — Visuals (`src/render`)

| ID | Task | Status | Owner | Needs |
|---|---|---|---|---|
| B-001 | Rising note trails (velocity → width/brightness, sustain) | in progress | lane-b-visuals | G-005 |
| B-002 | Particle system (sparks on note-on) | in progress | lane-b-visuals | B-001 |
| B-003 | Glow / bloom post-process | in progress | lane-b-visuals | B-001 |
| B-004 | Themes & colour settings (data only, UI in C-002) | in progress | lane-b-visuals | B-001 |
| B-005 | Frame pacing: no fixed FPS cap | in progress | lane-b-visuals | G-005 |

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
| C-001 | MIDI input: list devices, open, hot-plug | in progress | lane-c-midi-app | G-005 |
| C-002 | Settings window (MIDI, audio, plugin, visuals) + config file | in progress | lane-c-midi-app | C-001 |
| C-003 | Borderless fullscreen, key range, FPS counter | in progress | lane-c-midi-app | G-005 |
| C-004 | MIDI thru to a virtual port (optional fallback) | in progress | lane-c-midi-app | C-001 |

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

## Requests to the coordinator

Changes needed in `src/core` or another lane's folder go here (coordinator adds them on
behalf of the worker).

- *(none yet)*

## Open questions

- Piano model and how it connects (USB / 5-pin + interface)? Needed for C-001 testing.
