# Building a game

[Русская версия](build.ru.md)

A game that runs without the editor: one folder with the program, the
engine and a package of resources, which a player copies and starts. Here
are the settings of the build, the build itself, scenes that change while
the game runs, saves, the game window and moving a project or a scene to
another project. How it works inside is in the
[building architecture](../architecture/build.md).

## 1. Before the first build

Open **Project > Project Settings**.

1. **General**: the game name (the program is named after it, by its latin
   letters and digits), the version, the company, the **Startup scene** (a
   game without it does not build) and the **Icon**: the game window and,
   on Windows, the program take it.
2. **Build**:
   - **Target systems**: the game module is C++ code, so the game for
     Windows is built on Windows and the game for Linux on Linux; the
     other systems in the list are skipped with a note.
   - **Compiler**: how the game module is compiled for players. By default
     it is optimized, without debug information and `assert` checks: fast
     code. Turn on debug information to see lines in the crash stacks of
     testers, checks to catch mistakes in a test build; own flags go last.
   - **Output folder**: empty puts the games into `.build/game/` of the
     project, a folder per system; a path from the project folder or a
     full path puts them there.
   - **Scenes**: scenes no field refers to, because a script computes their
     ID. The startup scene and every scene, prefab, model or texture a
     field refers to go into the game by themselves.
   - **Always include**: folders that go into the game whole, for
     resources a script finds by name.
3. **Display**: the size and the mode of the game window at its first
   start (windowed, borderless over the whole screen, full screen) and
   whether it can be resized.

## 2. The build

1. **Project > Build Game**, or **Project > Build and Run**
   (Ctrl+Shift+B), which starts the game when it is built. Unsaved scenes
   are offered to be saved first: the build reads files from disk.
2. A window shows the step: the scripts, packing the resources, the
   folder. **Cancel** stops the build; the editor keeps working.
3. A failed build names the reason in the log: a resource that is
   missing, and who refers to it, or a compiler error. The previous game
   in the folder stays as it was, a half built one never replaces it.

The folder holds:

```
MyGame/                 (.build/game/Linux or Windows)
|-- MyGame(.exe)        the program of the game
|-- MyGame.ypak         every resource of the game, cooked and packed
|-- libgame.so          the scripts of the game, if it has any (game.dll)
|-- libyqlora.so        the engine (libyqlora.dll and the MinGW runtime)
|-- assets/             the shaders and the translations of the engine
`-- licenses.txt        the licenses of the engine and its libraries
```

Copy or move it as a whole and start the program: it needs neither the
editor nor the project. The second build is faster: resources are cooked
once into `.build/cache/` and taken from there.

## 3. The splash screen

A built game starts with the animated logo of the engine over a dark
background, while the startup scene loads in the background; the game
starts when both are done. A key, a click or a gamepad button skips it
after the first second.

- **General > Engine splash** turns it off.
- **General > Splash screens**: the game's own pictures (the studio, the
  publisher) with their seconds, shown after it in order.
- Play in the editor never shows splashes. To see them without a build,
  start the player with the project: `yqlora-player --project <folder>
  --splash` (the player lies next to the editor).

## 4. Changing scenes

A game has one tree: the root from the engine, the global nodes and the
current level. Changing the scene replaces only the level, so time, the
player interface, physics and input stay with the game.

- **General > Global nodes**: prefabs placed once when the game starts and
  kept through every change of scene: a game manager, music, a pause menu.
- A script asks for another level:

`LevelExit.hpp`:

```cpp
#pragma once

#include <yqlora/scene/SceneRequests.hpp>
#include <yqlora/scripting/Script.hpp>
#include <yqlora/ui/ProgressBar.hpp>

class LevelExit : public yqlora::Script {
public:
    YQLORA_SCRIPT(LevelExit)

    yqlora::Ref<yqlora::SceneFile> nextLevel;  // drop a scene from Files here
    yqlora::NodeRef progress;                  // a progress bar of the HUD

    YQLORA_FIELDS(
        field("nextLevel", &LevelExit::nextLevel),
        field("progress", &LevelExit::progress).node<yqlora::ProgressBar>()
    )

    void go();
    void onUpdate(float deltaSeconds) override;
};
```

`LevelExit.cpp`:

```cpp
#include "LevelExit.hpp"

#include <yqlora/scene/Scene.hpp>
#include <yqlora/scripting/ModuleScripts.hpp>

YQLORA_REGISTER_SCRIPT(LevelExit).method("go", &LevelExit::go);

void LevelExit::go()
{
    scenes().loadAsync(nextLevel);
}

void LevelExit::onUpdate(float /*deltaSeconds*/)
{
    yqlora::ProgressBar* bar = scene().find<yqlora::ProgressBar>(progress);
    if (bar && scenes().loading()) {
        bar->setValue(scenes().loadProgress());
    }
}
```

- `scenes().load(scene)` changes the level after the current frame: the
  whole frame runs with the old level, then its components get `onStop`.
  A big level read this way freezes the game while its files are read.
- `scenes().loadAsync(scene)` reads the files on other threads while the
  old level keeps running; `loading()` and `loadProgress()` (0 to 1) feed
  a loading screen, and the level changes when everything is read.
- `scenes().reload()` starts the same level again, `scenes().current()`
  is the node of the current level.
- Wire `go` to the event of a trigger or a button in the inspector, as in
  the [first script](first-script.md).

## 5. Saves

A save is a record of named fields, written to a slot:

```cpp
#include <yqlora/core/SaveData.hpp>

struct Progress {
    int level = 1;
    float health = 100.0f;
};

YQLORA_RECORD(Progress, field("level", &Progress::level), field("health", &Progress::health))

// In a script:
saveData().write("slot1", Progress{.level = 3, .health = 40.0f});
if (const std::optional<Progress> saved = saveData().read<Progress>("slot1")) {
    // saved->level, saved->health
}
```

- A field missing in an old save gets its default, an extra one is
  skipped, so adding a field to the record keeps the saves of players.
- A slot name has latin letters, digits, `_` and `-`. `slots()` lists the
  slots, `exists` and `remove` check and delete one; `writeText` and
  `readText` keep a text in the game's own format.
- A write never leaves half a file: an interrupted one keeps the previous
  save.
- A built game keeps saves in the user data folder (`%APPDATA%\Yqlora\<game>`
  on Windows, `~/.local/share/Yqlora/<game>` on Linux), next to its log;
  the editor and Play keep them in `.build/saves/` of the project, so
  testing never touches the saves of a released game.

## 6. The game window

The Display section is the window at the first start; a settings menu of
the game changes it through `display()`:

```cpp
#include <yqlora/core/Display.hpp>

display().setResolution({1920, 1080});
display().setWindowMode(yqlora::WindowMode::Borderless);
display().setVsync(true);
// display().resolutions() - the sizes the screen offers, for a list
```

The choice of the player is kept in the user data folder and wins over the
project at the next start; `display().reset()` returns to the project. The
editor window does not follow the section.

## 7. Moving a project or a scene

- **Project > Export Project...** packs the whole project into a
  `.yexport` archive without its cache; **Open Archive** in the list of
  projects unpacks it into a new folder and opens it.
- **Export...** in the menu of a scene or a prefab in Files packs it with
  everything it uses (models, materials, textures, nested prefabs) and the
  scripts of its components with their headers.
- **Import Archive** on the toolbar of Files, or **Import Archive Here...**
  in the menu of a folder, shows what happens to every file before
  anything is written: added, skipped (the same file is already there), a
  new ID (the ID is taken by another file; references to it are rewritten)
  or a new name (another file lies at its place). Importing the same
  archive again changes nothing.
