# Testing a game

[Русская версия](game-testing.ru.md)

Automatic checks of a game's own logic: a test opens a scene of the game,
runs frames with simulated input and checks what happened, in the editor
and from the command line, so a change that breaks a door or a pickup is
seen without playing.

Status marks: see [README](README.md).

## Decisions [planned, after the MVP]

- **Tests are scripts of the game**, in C++ and later Luau, in a `tests`
  folder of the project, built with the game module; a test is a function
  registered with `YQLORA_GAME_TEST("name")` (doctest is not linked into a
  game: the runner is the engine's own, small, with the same idea).
- **A test drives a real scene**: `GameTest` gives `load(scene)`,
  `advance(seconds)` and `advanceUntil(condition, timeout)` on game time
  with a fixed step (the same frames on every machine), `press(action)`,
  `hold(action, seconds)`, `setAxis(action, value)` through the input
  contexts as a player would, `find(path)`, `get<T>(node)` and the scene
  access of scripts, and checks `expect(...)` with messages; a failed
  check records the node path and the frame.
- **Deterministic by default**: random seeds fixed for the test, physics on
  its fixed step, no rendering unless the test asks for a screenshot
  (`captureFrame()` with the software path of the test device, compared to
  a stored picture with a tolerance).
- **Running**: a "Tests" panel in the editor lists the tests, runs one or
  all in a separate Play copy and shows failures with a click to the node;
  `yqlora-player --test [filter]` runs them headless with an exit code
  and a JUnit XML report for CI. A test has a timeout; a crash is a
  failure with the crash report (see performance).
- **Recording**: playing in the editor with "Record test" writes the input
  timeline into a test with the checks left for the author to add.

## Where the engine ends and the game begins

The engine runs tests and gives the test API, the panel and the command
line. What a game checks is the game.

## Phases (a commit per phase)

### GT.1 The runner and the API

- `YQLORA_GAME_TEST`, the registry of tests in the game module, `GameTest`
  with loading, advancing, input and checks, fixed seeds and steps.
- Tests (of the engine, with a test game module): a test that presses
  `Jump` sees the player leave the ground; a failing `expect` reports its
  node and frame; `advanceUntil` with a timeout fails at the timeout; two
  runs give the same frames.

### GT.2 The command line and reports

- `--test` in the player, the exit code, the JUnit report, timeouts and
  crashes.
- Tests: a failing test makes the exit code non-zero; the report lists
  every test with its time and failure text.

### GT.3 Editor, recording and screenshots

- The "Tests" panel, recording input into a test, `captureFrame` with
  comparison.
- Tests (logic without the interface): a recorded run replays the same
  input frames; a picture within the tolerance passes and a changed one
  fails.

### GT.4 Documents

This file (marks [done]), scripting (the test API), build (the player's
`--test`), the guide "Testing a game", README.
