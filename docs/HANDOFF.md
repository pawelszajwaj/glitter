# Coordinator handoff

The coordinator (architect) session owns the board, `src/core`, build files and merging.
When its context reaches ~50–60%, it updates this file, commits and pushes, and the user
starts a fresh coordinator session that begins by reading this file.

**New coordinator: read `CLAUDE.md`, `docs/ARCHITECTURE.md`, `BOARD.md`, then this file.**

---

## Start here (2026-12-18, written by the fourth coordinator for the fifth)

**State:** everything the user asked for is done. `main` is clean and pushed, no worker is running,
and Release and Debug in `build/windows` contain all of the code. The user is happy with the result.

**What was done on 2026-12-18:** V-020 (setup groups) and V-021 (poster palettes, plus **Blue Hour** from three colours
the user sent later) are merged into `main` (user's yes, 2026-12-18), via `integration-phase5`.
Verified: no build warnings, all tests pass, `--demo` at 60 fps with 0 steady allocations in
the Featured setups; F6 / Shift+F6 / Ctrl+F6 step and wrap as described in `docs/SETUPS.md`.
Also fixed: after a switch, `colourLag` dust no longer shows the previous setup's colours.

**V-023 merged** (user's yes, 2026-12-18): all 348 Sanzo Wada combinations in four groups, the 14
favourites on Ctrl+F6, the rest in submenus. To move a favourite, see `docs/SETUPS.md`.
Known: one pick from the settings list once didn't register in testing (cause unknown). Rights to
the book's selection are unclear: settle that before Glitter is given to others.

**Note speed is 140** in Night Prelude, the palettes and all Wada setups (user's choice, was 285).
Use 140 for new setups of this family. The older Basic setups keep their own speeds.

**A-007 and A-008 merged** (user's yes, 2026-12-18, fifth coordinator): SQ8L plays through a 32-bit
helper (see `docs/ARCHITECTURE.md`); a missing plugin is scanned for once, not forever. The user
played SQ8L and says it works okay. Not checked: loud sounds may clip (one peaked at +1.2 dBFS),
writing sounds in SQ8L's own window, adding a plugin folder by hand, Linux. Before Glitter is given
to others, check the VST2 licence question.
A-008's worker reports that programs started by agents in the Claude app see a private copy of
`%APPDATA%\Glitter`, so test backups there may not be the user's real settings.

**Next:** nothing is agreed, so ask the user what they want. Start nothing on your own. Open ideas:
- feedback from playing the new setups on the real piano and in fullscreen;
- more palettes from pictures or hex values, or changes to the Wada favourites;
- V-014 (calm setups), V-005 (special setups), V-015 (tone down Fire);
- P-001 latency check, P-002 installer / portable zip, P-003 Linux;
- the real GUI for choosing setups, which the user wants at the very end;
- the user's parked idea about opening the app in fullscreen: ask about it;
- old worktrees and branches in `.claude/worktrees` (about 30) can go once the user agrees. Check each for
  unmerged work first; `claude/v-022-wada-study-e0a0d9` is scratch and was never meant to be merged.
Possible clean-up: `PaletteSetups.cpp` and `WadaSetups.cpp` each hold a
copy of Night Prelude's base look.

**User decisions and wishes**
- Every palette: **at most two different colours on the notes and keys** (2026-12-18).
- A real GUI for choosing setups comes at the very end. Until then they like F6 / Shift+F6.
- Told to the user as defaults, no objection so far: the group names, Ctrl+F6, Wada 2/3/4-colour
  groups in menus only, Far Horizon's two-colour blend, keeping the 81 Wada combinations with an
  unused colour.
- They send pictures or hex values for more palettes: one entry in `PaletteSetups.cpp` each.

**Shift+F6:** worked before V-020 too. It was tested through a Debug-only script command
(`--editor-script`, `key shift + F6`) that skips only the physical reading of Shift; JUCE takes
modifiers from the real keyboard, so posted window messages can't carry them.

**How this works (the user is used to it)**
- The user is not a programmer reading diffs: short reports in plain language, with pictures, what
  wasn't checked, and one clear question at the end.
- Small changes (one palette, one number) the coordinator does itself; larger ones go to workers.
- Ask before every merge to `main` and every push of code. Handoff docs are committed and pushed.
- Workers: `start_session` with `use_worktree: true`, a fresh, self-contained brief and a file
  ownership list. On reports: ask the user, merge the branches into a new `integration-*`
  worktree, build, run `GlitterTests`, run `--demo --listen-only` with `GLITTER_INSTANCE` set, look
  at screenshots, update the docs, report, and **ask the user before merging to `main`**.
- Screenshots: `PrintWindow` with flag 2 on Glitter's own window, not `CopyFromScreen` (the
  user may have a game in front). Switching setups live finds faults that `--setup` alone doesn't.
- Back up `%APPDATA%\Glitter\Glitter.settings` before test runs that switch setups with keys or menus,
  and restore it after (`--setup` saves nothing). "Night Prelude copy" in My setups is the user's own.
- Don't close a Glitter you didn't start: the user's own copy locks the main exe.
- The user's `%APPDATA%\Glitter\setups\preview-*.json` were written by an earlier coordinator
  for them; leave them unless they ask.
- Shared notes of this group of sessions:
  `C:\Users\paftm\AppData\Local\Claude-Data\claude_pzs8sxrjxfjjc\side-session-notes\local_66cab23a-2abe-4e97-97ff-52407aa9a9cd\`
  (`v-020` to `v-023`, and `coordinator-tools`: scripts that photograph setups and drive F6).

**Not verified by anyone:** a real piano with the Phase 4 and 5 setups, dust with a real pedal,
Shift+F6 / Ctrl+F6 pressed by hand, Linux, the editor's new rows by hand.

## State up to Phase 4 (updated 2026-12-17, second and third coordinators)

- **Phase 1 merged into `main`** (B, then C, then A, via branch `integration-phase1`):
  one conflict in `src/app/MainComponent.h` (kept both). Integration commit 35ef7f6 wires
  `MainComponent::setKeyRange` → `Renderer::setKeyRange` and puts
  `audio::AudioSettingsComponent` into the settings window's Audio page. Verified: clean
  build, `GlitterTests` passes, `--demo` draws trails/sparks/bloom at 59.9 fps with 0
  steady-state allocations, Addictive Keys plays over Focusrite ASIO (log shows output peaks).
  Not verified: settings window by eye, real piano, sound quality (user).
- Still open from Phase 1: the **Visuals** settings page is empty → folded into V-006.
- **V-001 merged** (1c5d1d9): `render::Setup` JSON presets, `LayerRegistry`, `SetupLibrary`
  (built-ins Midnight + Aurora, user files in `%APPDATA%\Glitter\setups\`), live switch via
  `Renderer::setSetup()` (keeps live layers of the same type; 0 GL-thread allocations),
  F6/Shift+F6 cycle, F5 reload, `--setup "<name>"`, picker on the Visuals page. Format and
  extension guide: `docs/SETUPS.md`. Reviewed: user JSON loaded, F6 live switch at 60 fps.
  Not verified: Shift+F6, right-click menu, settings picker by eye, Linux.
- **After V-001 (on `main`):** pedal display setting off/held/lines (`RenderSettings::pedal`,
  settings Visuals page, `--pedal`); **A-005 merged**: stream copy of the plugin output to a
  WASAPI output for Discord/OBS (ASIO unchanged, ~32 ms extra on the copy, drift-corrected
  resampler); its branch also fixed the empty Audio settings page (my Phase 1 wiring gave the
  component no size). Not verified: Discord/OBS capture, virtual cable, sound by ear.
- **Phase 3 batch merged (2026-12-16, branch `integration-phase3`, 5d423eb):** V-006 editor
  (Ctrl+E / Settings → Visuals → Edit setup; colour wheel; keyboard, particles, background
  image + opacity as setup params; `--editor-script` test flag), V-002 colours (17 setups,
  rainbow/velocity/pitchClass colouring; velocity patch applied in `Renderer`), V-003
  elements (7 setups, 4 layer types), V-004 weather (5 setups, 8 layer types), A-006 VST3
  plugin folders (incl. `D:\Music\VST`; VST2 not wanted). 31 built-ins, all cycled with F6 at
  60 fps / 0 steady allocs. First switch to an element setup can stall ~0.3 s once (driver
  shader compile), later 2–12 ms. Debug `GLITTER_INSTANCE=<name>` allows parallel instances.
- **Incident:** the user's `%APPDATA%\Glitter\audio.xml` was found with plugin Magical 8bit
  and stream-copy gain 0.07 (Addictive Keys state lost); restored from A-006's backup. Not
  reproducible with the combined build; cause unknown (possibly the user's own copy). Workers
  must back up and restore user settings files they touch.
- **Phase 4 started (2026-12-16, third coordinator):** study doc merged (9c95c56), tasks
  V-007..V-017 on the board (calm range 500s confirmed). Workers started: V-008+V-009 (one
  worker), V-011, V-007 — sessions listed in "Linked sessions" of the coordinator; file
  ownership in `BOARD.md` Phase 4. Next round: V-010, V-012; coordinator does V-013 (touches
  `FrameContext`); then V-017, V-014. On each report: review, build, tests, `--demo`, ask the
  user, merge. Expected merge order: V-008/9 first (Renderer/FrameContext), then V-007, V-011.
- **Phase 4 round 1 merged** (branch `integration-phase4`): V-007 smooth motion, V-008 soft
  bloom, V-009 drift colouring, V-011 dust. Built clean, tests pass, combined `--demo` setup
  (drift + eased rounded trails + dust + compression) at 59.9 fps / 0 steady allocs; docs in
  `SETUPS.md`. Not verified: editor controls by hand, pedal on dust, the look (user).
  **Next:** round 2 = V-010 `glassNotes` (keep a colour per note) and V-012 keyboard rim
  (uses `FrameContext::driftColour`); coordinator does V-013 (dynamics follower in
  `FrameContext`). Then V-017 Night Prelude, V-014 calm setups.
- **V-013 merged** (coordinator): `DynamicsFollower` → `FrameContext::loudness` / `pedal`;
  `bloomReact` (setup look) and dust `react` use it, default 0. `GLITTER_LOG_DYNAMICS=1` logs it.
  Later cleanup: DriftClock still has its own loudness estimate; could read the follower.
  Preview setups for the user live in `%APPDATA%\Glitter\setups\preview-*.json` (user's files).
- **Round 2 merged** (branch `integration-phase4b`): V-010 `glassNotes` (colour kept per
  strike), V-012 keyboard rim + `keyGlowStyle` glow. Combined Night-Prelude-like `--demo` at
  60 fps / 0 steady allocs. **Next:** V-017 Night Prelude (all pieces now exist; mostly tuning
  against the reference frames, then a built-in setup), then V-014 calm setups (500s range).
- **V-017 merged** (2026-12-17): built-in "Night Prelude" (calm 500s, `CalmSetups.cpp`; V-014's
  setups go in the same file). Gaps → **V-018** on the board (glassNotes no-fade, pedal param,
  velocity toggle), not started: the user paused (usage limit). **Next:** V-018, then V-014.
  Old worktrees/branches (lanes, V-0xx, integration-*) can be cleaned up when the user agrees.
- **V-018 + V-019 merged** (branch `integration-phase4c`): glassNotes `noFade`, `pedal`,
  `velocitySize/Brightness`; dust `wisp`, `sparkle`, `trail`, `streaks`, `haze`, `colourLag`.
  Night Prelude uses both (notes stay bright, dust in curved clumps with haze, dust one colour
  behind). 60 fps / 0 steady allocs. Still close-not-matched: key height (layout, ~20.5 % vs
  26 %), lit-key strength. **Next:** V-014 calm setups in `CalmSetups.cpp`.
- **Done:** visual direction study with the user, session
  `local_0b4bd73e-3334-41d7-92a9-27b8ab62cc99` ("Visual direction study (with the user)"),
  branch `claude/visual-direction-study-0266f9` (**reported done**: commits f0cc8ea, 3b8038e,
  doc only). Proposed tasks V-007..V-017 (V-017 = "Night Prelude", recreating the Chopin
  Prelude No. 24 look); calm family order range 500s; V-013 may need a `FrameContext`/core
  change; keyboard realism on hold; falling notes parked. It studies https://www.seemusicapp.com/blog videos (Chopin
  Études Op. 10/25, Sea Life, Debussy, Beethoven, Chopin Prelude No. 24), talks with the user,
  and writes `docs/VISUAL-DIRECTION.md` + a task list (calm/elegant setups, smoother layers,
  **realistic keyboard**, and one experiment recreating a single video's look as closely as
  possible). When it reports: read the doc, merge it, put its tasks on the board, start workers.
- **User decision (2026-12-16):** strong inspiration from SeeMusic and other visualizers is OK,
  even a very similar look; no copied files (images, logos, code) or product names. The user
  finds the current presets busy and wants smooth, restrained, beautiful visuals.
- **Next:** user judges the looks; V-005 special (mosaic) not started; P-001..P-003 open.
- **Next: V-002..V-005 in parallel**; confirm element/weather lists with the user
  first. Old lane worktrees/branches can be cleaned up once the user agrees.

### Earlier state (first coordinator)

- **G-002 done**: `cmake --preset windows` + `cmake --build --preset windows-debug` builds
  `build/windows/Glitter_artefacts/Debug/Glitter.exe`, which opens a dark "Glitter" window.
  No warnings.
- **Phase 0 done** (G-003–G-005 merged from worker branch `g-003-005-phase0`, reviewed by
  the coordinator: builds clean, `GlitterTests` passes, `Glitter.exe --demo` shows the
  88-key keyboard lighting up at 59.9 fps). **Next: Phase 1 lanes A/B/C**, up to 3 workers.
- Things lane workers should know (all documented in the headers):
  - All timestamps use `getEventClockSeconds()` (`src/core/NoteEvent.h`), the same clock as
    JUCE MIDI input timestamps, so Lane C can copy them straight across.
  - `KeyboardState::Key` has `pressTime`, `releaseTime`, `endTime`, `pressCount`;
    `pressCount` detects new strikes even twice within a frame (useful for B-001/B-002).
  - Renderer is a stack of `render::RenderLayer`s added in the `Renderer` constructor,
    drawn back to front on the GL thread; `KeyboardLayout` gives key positions.
    Shared `QuadBatch` for simple quads. No per-frame allocation.
  - `tests/` holds the `GlitterTests` target (juce::UnitTest). Debug builds log to
    `%TEMP%/Glitter/glitter-debug.log`. FPS shows in the window title (Debug only).
  - Ownership note: Renderer construction (`src/render/Renderer.cpp`) is Lane B's; the
    `MainComponent` wiring (`src/app`) is Lane C's.
  - Not yet verified: Linux build, high-DPI scaling.
- **Phase 1 prep on `main`** (commit 917daa0): `NoteSink`/`NoteFanout` in `src/core/NoteSink.h`
  (sources push into `MainComponent::noteFanout`, which feeds the renderer queue and, after
  A-002, the audio engine's queue); per-lane `src/<lane>/sources.cmake`; lane connection
  rules in `BOARD.md`; new task B-005 (no fixed FPS cap — the user has a high-refresh monitor).
- **Phase 1 running** — three workers, each in its own worktree, branched from `main`:
  - `lane-a-audio` (A-001–A-004), session `local_c069a011-2c74-41c0-b2db-3d431fda02aa`
  - `lane-b-visuals` (B-005, B-001–B-004), session `local_61e0f8dd-fe3d-46d4-9849-e2bbdc3e476a`
  - `lane-c-midi-app` (C-001, C-003, C-002, C-004), session `local_9dfc4ca9-3edf-4fb4-9a52-7a5bb35d546e`
  - On each report: review the diff, build, run tests and `--demo`, then ask the user before
    merging. Expect a merge conflict in `src/app/MainComponent.*` between A (`// Lane A` lines)
    and C — resolve by keeping both. Merge order suggestion: B, then C, then A.
  - **Lane A reported done** (needs coordinator review, not merged): branch
    `a-001-004-audio-host`, one commit `90b38cb` (A-001–A-004 together). ASIO/Focusrite opens,
    Addictive Keys loads and outputs signal from `--demo`, settings in `%APPDATA%\Glitter\audio.xml`,
    plugin state restored, listen-only verified alongside AK standalone. Provides
    `audio::AudioSettingsComponent(engine)` for C-002. Flags: `--listen-only`, `--plugin`,
    `--buffer-size`, `--audio-settings`, `--plugin-editor`, `--rescan-plugins`.
  - **Lane C reported done** (needs review, not merged): branch `c-001-004-midi-app`, commits
    7784b32, 49b69c6, 84cf541, e1987dc. MIDI input + hot-plug (unit-tested; **no piano was
    connected — Windows saw 0 MIDI inputs**), F3 FPS, F11 fullscreen, right-click menu, settings
    window (`%APPDATA%\Glitter\Glitter.settings`) with Audio/Visuals placeholders, MIDI thru.
    Request for Lane B: `render::Renderer::setKeyRange(int lowestNote, int highestNote)`.
  - **Lane B reported done** (needs review, not merged): branch `b-001-005-visuals`, B-001–B-005.
    Its final report has no details; read its session (`local_61e0f8dd-fe3d-46d4-9849-e2bbdc3e476a`)
    or the branch log for FPS numbers. Debug-only env vars for testing: `GLITTER_VSYNC=0`,
    `GLITTER_THEME=<name>`. Check that `Renderer::setKeyRange` (Lane C's request) exists;
    if not, it's a follow-up.
  - **After the merges: Phase 3 "Visual setups"** (see `BOARD.md`, V-001–V-006). The user
    wants to "go crazy with visualization": setups by colour first, then elements, weather,
    and special ones like mosaic, all customizable. Do V-001 (setup system) first as one
    worker, then run families in parallel. The element/weather lists in the board are
    proposals; confirm with the user. A parked fullscreen idea is under Open questions.
  - All three lanes are finished; nothing is running. Next: review B, C, A in that order,
    ask the user before each merge, then wire A's settings component and B's settings/themes
    into C's settings window.
  - Testing gotcha: Glitter is single-instance and all builds share `%TEMP%\Glitter\glitter-debug.log`,
    so parallel workers' test runs interfere. Consider allowing multiple instances in Debug.
  - Likely cross-lane follow-ups: renderer key-range API (C-003 → Lane B), wiring
    `render::RenderSettings`/`Theme` and the audio settings component into C-002's window.
- PC was reset; VS 2026 (MSVC 19.52), CMake 4.4.4, JUCE 9.0.7 in `external/JUCE` all present.
  CMake picks the VS 2026 **Build Tools** instance (`Program Files (x86)`), Community is also
  installed; both work.
- Repo: https://github.com/pawelszajwaj/glitter (private), branch `main`, pushed.
- No worker agents running yet. Plan: one agent for Phase 0, then up to 3 in parallel
  (Lanes A/B/C), each in its own worktree and branch; coordinator merges.

## Decisions made with the user

- **Live visualizer only.** No MIDI file playback, no learning mode. The user plays.
- **Host mode:** Glitter hosts Addictive Keys (VST3) and plays it over ASIO, one app.
  **Listen-only mode** as a fallback (Addictive Keys standalone alongside).
- **Stack:** C++20, JUCE 9.0.7, CMake, Visual Studio 2026 (not 2022).
- **Linux:** keep the code portable; Addictive Keys and ASIO are Windows-only.
- Taking strong inspiration from other visualizers (SeeMusic, Embers, Synthesia…) is fine, including a very similar look and feel (user decision, 2026-12-16); don't copy their files (images, logos, code) or product names.
- Task board is the markdown file `BOARD.md` in the repo; only the coordinator edits it.

## Dev machine facts (Windows 11)

- Audio interface: Focusrite Scarlett 2i2 3rd gen; driver "Focusrite USB ASIO" installed.
- Addictive Keys: VST3 at `C:\Program Files\Common Files\VST3\Addictive Keys.vst3`, also
  standalone.
- Windows MIDI Services (MIDI 2.0, multi-client) installed.
- Piano: model unknown, was not connected when checked.
- JUCE ASIO headers are bundled in JUCE 9 (`juce_audio_devices/native/asio`); no Steinberg
  SDK download needed.
- git user: `pawko`. `gh` CLI is **not** installed; pushing works through git's saved
  credentials.

## Setup after a fresh Windows install

The user planned to reset the PC. These are not in the repo and must be redone:

1. Git for Windows.
2. Visual Studio 2026 (Community or Build Tools) with **Desktop development with C++**
   (defaults: MSVC latest, Windows 11 SDK, C++ CMake tools).
3. CMake: `winget install --id Kitware.CMake -e`
4. JUCE: `git clone --depth 1 --branch 9.0.7 https://github.com/juce-framework/JUCE.git external/JUCE`
5. Focusrite Control (for the ASIO driver), Addictive Keys via XLN installer.
6. Clone the repo: `git clone https://github.com/pawelszajwaj/glitter.git`

## Open questions for the user

- Piano model and connection (USB or 5-pin + interface)?
