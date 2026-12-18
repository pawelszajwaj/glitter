# Glitter — Architecture

Live piano visualizer. You play a MIDI piano; Glitter draws it (keyboard, rising notes,
particles) and, optionally, plays the sound through a hosted VST3 instrument
(Addictive Keys) over ASIO. No MIDI file playback, no learning mode — live only.

## Stack

- **C++20, JUCE 9.0.7, CMake 4.x**
- Windows: Visual Studio 2026 (MSVC), ASIO via JUCE's bundled headers (Focusrite USB ASIO),
  WASAPI fallback.
- Linux (later): GCC/Clang, ALSA MIDI, ALSA/JACK audio. Addictive Keys does not exist on
  Linux; listen-only mode and Linux-native VST3s do. Windows-only code stays behind
  `#if JUCE_WINDOWS` / CMake options.
- JUCE lives in `external/JUCE` (not committed). CMake option `GLITTER_JUCE_DIR` points at it;
  agents working in a git worktree pass `-DGLITTER_JUCE_DIR=D:/Programming/glitter/external/JUCE`.

## Two run modes

1. **Host mode (default):** Glitter opens the piano, sends notes to the hosted plugin, plays
   audio over ASIO, draws visuals. One app, lowest latency.
2. **Listen-only mode:** Glitter only reads MIDI and draws. Sound comes from Addictive Keys
   standalone (or anything else). Relies on Windows MIDI Services multi-client (installed on
   the dev machine), so both apps can open the piano at once.

## Modules (one folder each = one ownership area)

```
src/
  core/    shared types & interfaces — owned by the coordinator, changed only on request
  midi/    MIDI device input, hot-plug, optional MIDI thru            (Lane C)
  audio/   audio device (ASIO/WASAPI), VST3 hosting, plugin editor     (Lane A)
  bridge/  GlitterBridge32.exe, the 32-bit helper that runs SQ8L       (Lane A)
  render/  OpenGL renderer: keyboard, note trails, particles, themes   (Lane B)
  app/     main window, settings UI, config persistence, fullscreen    (Lane C)
  Main.cpp
```

### Data flow

```
 piano ──MIDI──► midi/MidiInput ──► core/NoteEventQueue ──┬─► audio/PluginHost ──► ASIO out
                                                           │
 (demo)  core/DemoNoteSource ─────────────────────────────┘
                                                           └─► core/KeyboardState ──► render/*
```

- MIDI arrives on a MIDI thread. It is pushed into a **lock-free queue** (`juce::AbstractFifo`).
- The audio thread reads MIDI for the plugin directly (JUCE `MidiMessageCollector`), never
  waiting on the UI.
- The render thread drains the queue once per frame into `KeyboardState` and draws.
- **No locks, allocations or logging on the audio thread.**

### SQ8L and the 32-bit helper (Windows only)

SQ8L is an old 32-bit (VST 2.3) plugin, which 64-bit Glitter cannot load. It runs in its own
process, `GlitterBridge32.exe` (`src/bridge`, built as Win32 and placed beside `Glitter.exe`).

- `audio/Sq8lFormat` finds `SQ8L.dll` in the plugin folders; `audio/Sq8lPlugin` is an ordinary
  `juce::AudioPluginInstance` to the rest of Glitter; `audio/BridgeProcess` starts and stops the helper.
- Notes and audio go through lock-free shared memory (`bridge/BridgeProtocol.h`; bump
  `protocolVersion` when it changes). It adds one buffer of latency. A late or dead helper means
  silence, never a stuck audio thread: the only wait is capped at 1 ms.
- Only SQ8L is supported (checked by plugin ID). General VST2 hosting is not wanted. The binary
  interface in `LegacyPluginAbi.h` was written for Glitter; don't add Steinberg's VST2 SDK files or
  third-party replacement headers.

### Core contracts (`src/core`)

- `NoteEvent` — `{ type: NoteOn | NoteOff | Sustain, note 0–127, velocity 0–1, timestamp }`
- `NoteEventQueue` — single-producer/single-consumer FIFO of `NoteEvent`.
- `KeyboardState` — per key: down?, velocity, time pressed/released, sustained?; pedal state.
  Owned and updated by the render thread only.
- `NoteSource` — interface anything that produces `NoteEvent`s implements
  (`MidiInput`, `DemoNoteSource`).
- `DemoNoteSource` — generates fake playing so visuals can be built and tested with no piano.

Lanes code against these contracts, never against each other's internals. That is what lets
up to three agents work at once without stepping on each other.

## Visual direction (strong inspiration from other visualizers is fine; no copied files or names)

- 88-key keyboard at the bottom (range configurable: 88 / 76 / 61).
- Notes **rise** from the key while held; width/brightness from velocity; trail continues
  while sustained.
- Particles / sparks at note-on, glow/bloom.
- Dark background, theme colours configurable. Clean borderless fullscreen for OBS capture.
- Target: 60+ FPS, visual latency under one frame from MIDI arrival.
