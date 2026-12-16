# Glitter — rules for agents

Live piano visualizer (C++20 / JUCE / CMake). Read these before doing anything:

1. `docs/ARCHITECTURE.md` — modules, data flow, core contracts.
2. `BOARD.md` — tasks, status, what you are allowed to start.

## Roles

- **Coordinator** — the main session. Owns `BOARD.md`, `src/core`, `CMakeLists.txt`,
  `CMakePresets.json`, the docs, and merging. Hands out tasks.
- **Worker** — any other agent. Works on exactly the task(s) it was given.

## Coordinator handoff

At ~50–60% context, the coordinator updates `docs/HANDOFF.md` (current state, decisions,
open questions), commits and pushes, and tells the user to start a fresh coordinator session.
A new coordinator reads `docs/HANDOFF.md` after the files above.

## Worker rules

- Work only in your lane's folder (Lane A `src/audio`, Lane B `src/render`, Lane C
  `src/midi` + `src/app`). Touching another folder, `src/core` or the build files means:
  stop and put a request in your report instead. Exceptions are listed under
  "How the lanes connect" in `BOARD.md`. Add your source files to your lane's
  `src/<lane>/sources.cmake`, never to `CMakeLists.txt`.
- Don't edit `BOARD.md`. Report status in your final message; the coordinator updates it.
- Work in your own git worktree on a branch named `<task-id>-<short-name>`
  (e.g. `b-002-particles`). Commit there. Never merge to `main`, never push.
- JUCE is not in the repo. Configure with
  `-DGLITTER_JUCE_DIR=D:/Programming/glitter/external/JUCE` when in a worktree.
- Before reporting: the project builds with no new warnings, and the task's **Done when**
  is checked. Say exactly what you verified and what you couldn't (e.g. "no piano attached,
  tested with --demo only").

## Testing on the user's desktop

- **No computer use.** Don't request or use desktop control (`mcp__computer-use__*`): no
  clicking or typing in apps, no taking over the screen. The user does not want this.
- Check the app yourself without it: logs, unit tests, and screenshots of Glitter's own
  window (PowerShell `CopyFromScreen` on its window rect). Drive Glitter with command-line
  flags or window messages sent to Glitter's own window only — never SendKeys or keystrokes
  that could land in another app.
- Several agents test at once: in Debug builds, set the environment variable
  `GLITTER_INSTANCE=<your-task-id>` before starting Glitter. Then more than one Glitter may run,
  and yours logs to `%TEMP%\Glitter\glitter-debug-<your-task-id>.log`. Use `--listen-only`
  unless you need sound (only one app can hold the ASIO device), and prefer flags that are not
  saved (`--setup`, `--pedal`) so you don't change the user's saved settings.
- Close every Glitter you start. If something can only be checked by a person (sound,
  how a preset looks), say so in your report instead.

## Final report format

```
Task: <id> — <status: review | blocked>
Branch: <branch>
Changed: <files>
Verified: <what you ran / saw>
Not verified: <anything left>
Requests: <changes needed outside your folder, or none>
```

## Code rules

- C++20, JUCE style (`camelCase` members, `PascalCase` types), one class per file pair.
- Audio thread and MIDI callback: no locks, no allocation, no logging, no UI calls.
- Render thread: no per-frame heap allocation in steady state.
- Windows-only code behind `#if JUCE_WINDOWS`; keep Linux building.
- `--demo` must keep working; it's how visuals are tested without a piano.
- Taking strong inspiration from other visualizers (SeeMusic, Embers, Synthesia…) is fine, including a very similar look and feel (user decision, 2026-12-16); don't copy their files (images, logos, code) or product names.
