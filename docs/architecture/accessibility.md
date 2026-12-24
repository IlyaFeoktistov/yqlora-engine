# Accessibility and subtitles

[Русская версия](accessibility.ru.md)

Making a game playable for more people: subtitles and captions of
sounds, the size of text, colour blind modes, holding or toggling
buttons, less shaking and flashing.

Status marks: see [README](README.md).

## Decisions [planned, after the MVP]

After audio (subtitles follow voices) and post-processing (colour
filters are a pass).

- **Everything is a player choice** in `settings.json`, next to graphics
  and input, shown by the settings menu template in its own tab; the
  engine applies them, a game does not have to read them.
- **Subtitles**: an audio clip may carry lines (`subtitles` in its import
  settings: start, end, speaker, a translation key of `.ytr`), so a voice
  played anywhere shows its lines; the `Subtitles` track of the
  [timeline](cinematics.md) and `subtitles().show(key, seconds, speaker)`
  from code give the rest. The ready `SubtitleView` control draws the
  current lines (speaker colour, a background box of chosen opacity, two
  lines at most, the newest below). Player choices: subtitles on or off,
  speaker names, size, background opacity.
- **Captions of sounds** ("[explosion]", "[footsteps on the left]"): an
  audio clip or source may have a caption key and a minimum loudness;
  captions of sounds heard by the listener show with a direction arrow,
  if the player turned them on.
- **Text size**: a player scale of all text of the game interface (the
  layout grows, nothing is clipped, as themes already measure text), the
  minimum size a project allows in its UI settings.
- **Colour blind modes**: a post-processing pass after tone mapping
  that corrects colours for protanopia, deuteranopia or tritanopia
  (daltonization) with a strength; a simulation mode for developers in the
  editor's view menu, to see the game as a colour blind player does.
- **Holding and toggling**: a player choice per action of kind button
  whether it is held or toggled (sprint, aim, crouch), applied in input
  actions, so game code reads the same `isDown`.
- **Less motion**: player multipliers for camera shake, head bob and
  motion blur (read by those features); a "reduce flashing" switch that
  limits fast changes of brightness of the whole frame in the output
  pass.
- **Navigation of menus** with keys and a gamepad is already done by
  focus in the game interface; a screen reader is not in this plan.

## Where the engine ends and the game begins

The engine applies the choices and gives subtitles, captions and the
filters. Which lines a game has, which sounds get captions and how its
menus look is the game.

## From code

- `subtitles().show/clear`, `accessibility()` with every choice read and
  set (the settings menu writes them through the same calls).

## Phases (a commit per phase)

### AX.1 Subtitles and captions

- Lines in the import settings of audio clips, `subtitles()`, the
  `SubtitleView` control, captions with direction, the player choices.
- Tests: a voice clip shows its lines at their times and hides them after;
  lines are translated by the language of the game; a caption of a sound
  to the left shows a left arrow; turning subtitles off hides them all.

### AX.2 Text size, holding and less motion

- The player text scale in the UI layout, hold or toggle per action, the
  multipliers of shake, bob and blur, reducing flashing.
- Tests: scale 1.5 makes a label's measured size 1.5 times larger and
  nothing clips in a box layout; a toggled action stays down after release
  until pressed again; shake multiplier 0 gives no shake; a white flash
  over one frame is limited to the allowed change.

### AX.3 Colour blind modes

- The correction pass with three modes and strength, the simulation in
  the editor view.
- Tests (on OpenGL): strength 0 leaves the picture unchanged; red and
  green that the deuteranopia simulation makes equal differ after the
  correction.

### AX.4 Documents

This file (marks [done]), ui (choices in the settings menu), audio
(subtitles of clips), the guide "Subtitles and accessibility", README.
