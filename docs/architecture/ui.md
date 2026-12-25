# Game interface

[Русская версия](ui.ru.md)

Step 8 of the MVP: what the player sees over the game and clicks: health
and score, menus, buttons, settings screens. The editor interface (Dear
ImGui) is not this: a game never draws through ImGui.

Status marks: see [README](README.md).

## Decisions [planned, step 8]

The design is the established one for a retained game interface: controls
are nodes with anchors, containers lay them out, a theme styles them, text
is shaped and drawn from distance fields; nothing here is new.

- **Controls are engine nodes** (see [scene](scene.md)): `Control` and the
  nodes derived from it. A control has a rectangle given by anchors (four
  fractions of the parent rectangle) and offsets in pixels from them, a
  pivot, rotation and scale, a minimum size and size flags (fill, expand,
  shrink) for containers. Anchors cover every case of placing: a corner,
  an edge, the centre, stretched over the parent. They live in the
  built-in component `RectTransform`; `setAnchorPreset` puts ready anchors
  and keeps the size **[done]**.
- **`UiCanvas`** is the root of an interface: its controls draw over the
  game in canvas `order`; `scaleMode` makes the interface the same on any
  screen: `ReferenceResolution` (designed for 1920 x 1080, scaled to the
  window by width, height or the smaller of them) or `ConstantPixelSize`.
  A canvas may sit anywhere in the tree, so a prefab of an enemy can hold
  its own interface. Drawn in world space (a health bar over an enemy, a
  screen inside the level) is a mode of the canvas, after the MVP. A
  canvas under a canvas is laid out on its own over the whole screen
  **[done]**.
- **Layout is a pass of `UiSystem`** in `systems.lateUpdate`, after scripts
  changed values: sizes from the leaves up (minimum sizes, text), then
  rectangles from the canvas down. A control changed in code is laid out in
  the same frame. Containers place their children and own their
  rectangles: `VBox`, `HBox`, `Grid`, `Margin`, `Center`, `Scroll`. The
  pass runs again before the frame (`updateTransforms`) if something
  changed since, so the editor without frame steps and nodes removed at
  the end of the frame are laid out too. The screen size in pixels comes
  from the owner of the scene: the window of the game or the "Game" window
  of the editor (`UiSystem::setScreenSize`) **[done]**, `Scroll` in UI.5.
- **Text**: FreeType reads fonts (`.ttf`, `.otf` as resources), HarfBuzz
  shapes them (ligatures, kerning, scripts other than Latin), glyphs go into
  an atlas of multi-channel signed distance fields (msdfgen), so text is
  sharp at any size and scale from one atlas. A font has fallbacks
  (Cyrillic, symbols, emoji) tried in order for a missing glyph. Strings
  may be keys of [localization](localization.md) and change with the
  language. **[done]**:
  - A font is a resource (`FontData`, `FontLoader`); its fallbacks are a
    list in its import settings, edited in the font inspector, and the
    default font `builtin::kDefaultFont` (Noto Sans, embedded in the
    engine library) is always the last one.
  - `FontCache` in `EngineServices` keeps the opened fonts and one glyph
    atlas (MTSDF, 48 pixels per em, a field 6 pixels wide) for all of
    them; the atlas is a runtime texture resource and grows downwards, so
    placed glyphs keep their pixels and glyph quads carry atlas pixels,
    not fractions.
  - `layoutText` splits text into paragraphs at "\n", picks the first font
    of the chain that has each character, shapes the pieces with HarfBuzz
    (the whole text as context) and breaks lines after spaces.
  - `Label`: text, font, size, colour, alignment across and up and down,
    wrapping by the width of its rectangle (the layout runs again when a
    wrapped label gets another width), `richText` tags `[color=#RRGGBB]`
    and `[size=N]`, `translate` - the text is a key of `tr`, and a change
    of language lays the interface out again (`translationRevision`).
- **Drawing**: `UiPass` after the output pass, over the final picture in
  sRGB, so tone mapping and exposure never touch the interface. Controls
  become textured quads and nine-slice panels batched by texture, clipped
  by rectangles (`Scroll`, `clipChildren`) with the scissor of the RHI.
  A control draws itself into a `UiDrawList` in canvas units
  (`Control::draw`, a game control overrides it); the list turns them into
  screen pixels with the canvas scale and the rotation and scale of the
  control and its parents around their pivots. A rotated control clips its
  children by its bounding rectangle on screen. Colours are sRGB and blend
  in sRGB, as people picked them **[done]**.
- **Nine-slice**: a texture carries its slice borders (pixels from each
  edge) in its import settings: corners stay as drawn, edges stretch
  along one axis, the middle along both. `Image` and theme styles read the
  borders from the texture and may override them. In the texture
  inspector they are four numbers next to the sampling **[done]**.
- **Built-in sprites**: the engine ships white pieces of controls, drawn
  in code like the other built-in textures and tinted by colour: a
  rounded background (buttons, panels), a field background, a checkmark,
  a slider knob, a dropdown arrow and a soft round mask. Each already has
  its slice borders, so a new `Button` or `Panel` looks finished with no
  art of the game, and the default theme is built from them. They are
  `builtin::kUiRoundedTexture`, `kUiFieldTexture`, `kUiCheckmarkTexture`,
  `kUiKnobTexture`, `kUiArrowTexture`, `kUiSoftCircleTexture` **[done]**.
- **Input**: the canvas with the highest order under the pointer gets it
  first; a control that handles a click or a key marks it used, and the
  game input actions do not see it (`Input::consumedByUi`). Keyboard and
  gamepad move the focus (`UiUp`, `UiDown`, `UiLeft`, `UiRight`,
  `UiAccept`, `UiCancel` join the default actions in the group `UI`); the neighbour in a
  direction is found by geometry unless set by hand. Text input goes
  through SDL text input, so IME and layouts work. **[done]**:
  - `UiInputSystem` handles input before the steps of the frame: the
    game calls it after its actions are updated and the contexts of input
    applied, Play in the editor - with the pointer counted from the corner
    of the "Game" window (scripts get the mouse from there too, as in the
    window of a built game).
  - `PointerFilter`: `Stop` (panels, images) keeps the click from what is
    beneath and from the game, `Pass` lets it go further, `Ignore` (an
    empty control, containers, labels) lets it through. A control takes a
    click by `onPointerDown`; the button stays its until released, and
    `onPointerUp` says whether it was released over it.
  - Without focus the keyboard and the gamepad belong to the game. With
    focus the directions go to the control and, if it does not take them,
    move the focus: a neighbour set by hand, else the nearest focusable
    control within 45 degrees or straight across, the distance across
    weighing twice. A control that wants text gets the whole keyboard
    (`onKey`, `onText`), and the window turns on text input.
  - The rotation and scale of controls count in hit testing; a clipped
    child is not hit outside its parent.
  - Events of controls for scripts (`onFocusEntered` and others) come in
    UI.5 together with events of nodes.
- **Themes**: a `Theme` resource (`.ytheme`) holds fonts, sizes, colours
  and styles (a colour, a nine-slice texture, borders and corner radius)
  per control type and state (normal, hovered, pressed, focused,
  disabled); a control takes the theme of the nearest canvas or ancestor
  and may override any entry. The engine ships a default theme, so a
  button is usable without a theme. The model of a style and the default
  theme are done (`UiStyle`, `UiTheme`, `defaultUiTheme`, `stateOf`,
  `drawStyle`) **[done]**: a style is a fill, a corner radius and a border
  drawn by a distance field in the UI shader (`UiDrawList::addBox`, sharp at
  any scale), or a nine-slice texture instead, plus a text colour and
  padding; parts of controls have their own names (`Slider.knob`,
  `LineEdit.caret`). The resource, inheritance and overrides are done too
  **[done]**: a theme (`ThemeData`, `.ytheme`, loader and writer, created
  in Files and edited in its inspector) is a font, a size and a list of
  styles by part and state; `UiCanvas::theme` and `Control::themeOverride`
  put a theme on a branch, and `Control::theme` lays the default theme,
  then the themes from the farthest ancestor to the control itself, so
  what a theme does not set comes from above. Resolved themes are cached in
  `UiSystem` by the chain and the revisions of its themes; a changed
  resource lays the interface out again. `Panel` and `Label` keep their own
  colour, texture and font as properties.
- **Events** (see [events](events.md)): `Button.onPressed`,
  `CheckBox.onToggled`, `Slider.onValueChanged`, `LineEdit.onSubmitted`,
  `Control.onFocusEntered` and others, from code and wired in the
  inspector. Events of nodes are done: `.event` registers them on node
  types too, persistent targets find their scene through the node
  **[done]**.

## Controls [planned, step 8]

`Control` (base), `Panel`, `Label` (wrapping, alignment, autosize, rich
text with colour and size tags), `Image` (a texture, keep aspect, nine
slice), `Button` (text, icon, toggle mode), `CheckBox`, `Slider`,
`ProgressBar`, `LineEdit`, `Dropdown` (a choice from a list: resolution,
language, quality), `Tabs`, `Dialog` (modal, with buttons), `Scroll`, and
the containers above. Every
property is set in the inspector and from code with the same setter.
Done **[done]**: `Panel`, `Label`, `Image`; `Button` (text, toggle mode,
`press()`, `onPressed`, `onToggled`; the icon comes with themes),
`CheckBox`, `Slider` (dragged, keys, `step`), `ProgressBar`, `LineEdit`
(caret by click and keys, Backspace and Delete with key repeat,
Home and End, `maxLength`, `onTextChanged`, `onSubmitted`), `Scroll`
(the wheel bubbles to it from its rows, bars over the content through
`Control::drawOverChildren`, `onScrolled`); `Control::disabled`.
`Dropdown`, `Tabs`, `Dialog` are UI.7.

## Menus [planned, step 8]

Main, pause and settings menus need more than controls; what every game
needs is in the engine, what each game wants is in its prefabs.

- **Screens**: `UiScreens` on a canvas keeps a stack of screens (a screen
  is a prefab of controls). `push` shows a screen over the others and moves
  the focus into it, `pop` (also on `UiCancel`) closes it and gives the
  focus back to where it was; a screen marked `modal` takes all input below
  it. A screen marked `needsCursor` holds an
  [input context](input.md#input-contexts-done) while it is
  open (`Visible`, the group `UI`, `blockLower`), so opening a menu shows
  the cursor and stops the character without code. Opening and closing are events, so a game animates them.
- **Pause**: a screen marked `pausesGame` sets the time scale to 0 while it
  is open and restores it when the last such screen closes; interfaces run
  on real time (`unscaled` timers, `unscaledDelta`), so a pause menu
  animates while the game stands still. Screens and pause are done
  **[done]**: a screen is a branch with `UiScreen` (`modal`,
  `needsCursor`, `pausesGame`, `firstFocus`, `onOpened`, `onClosed`);
  `UiScreens::push` takes a prefab (instantiated, destroyed on pop) or a
  node under the canvas (activated, deactivated on pop); a `UiCancel` that
  no control takes pops the top screen and is taken from the game, so
  Escape does not reopen the pause menu in the same frame. `Dropdown`
  draws its list over everything (`Control::drawOverlay`) and holds the
  pointer as a popup (`UiInputSystem::openPopup`); `Tabs` shows one child
  page under a bar of their names; `Dialog` is a modal screen with a
  title, a text and its own row of buttons.
- **Settings at run time** **[done]**, each a script API kept in the user data folder
  of the platform, so a settings menu only shows and sets values:
  - display: resolution, window mode, vsync (`display()`, see
    [building](build.md));
  - graphics: shadows on or off, shadow quality, the render scale with
    AMD FSR 1 and its sharpness (`graphics()`);
  - input: rebinding an action (`inputBindings().rebind(action, index)`
    waits for the next key or button and refuses one taken by another
    action of the same group), reset to the project defaults;
  - language, with the game's own translations (`.ytr` resources, one per
    language; `language()`, see [localization](localization.md));
  - audio: volumes of the buses, headphones or speakers, the sound of
    places (`audio()`, see [audio](audio.md)).
- **Templates** **[done]**: Create in Files offers "Main menu", "Pause menu" and
  "Settings menu": prefabs from `assets/templates/ui/` wired to the APIs
  above, ready to restyle with a theme. They are game content made with
  the engine, not code of the engine.

## Where the engine ends and the game begins

The engine gives controls that lay out, draw, take input and focus,
style through themes and speak every language. The game decides which
screens exist and when they show, what a button does, where the numbers of
the HUD come from and how menus animate.

## Editor [done]

- The viewport switches to a 2D view of the canvas of the selected control
  (the size of the reference resolution, or the Game window size): the
  rectangles with their anchors, handles to move and resize, presets of
  anchors (corners, edges, centre, full) in a menu, snapping to the pixel
  grid and to the edges of siblings. The wheel zooms to the cursor, the
  middle button moves the view, Home or the "Fit" button fits it again;
  the interface is drawn at the zoom, not stretched, so text and borders
  stay sharp (`CanvasViewport`, `placeUiFrame`).
- "Add node" offers the controls; a texture dropped onto the canvas makes
  an `Image`, a font onto a `Label` sets its font.
- The Game window shows the interface as the player sees it, at the
  chosen resolution.

How it is done: `UiCanvasView` (editor/ui) draws the interface at the size
of the screen of the interface (the Game window) fitted into the viewport
while a canvas or a control on it is selected; the logic is in
`editor/UiEditing` without ImGui: `rectEditFor` and
`setAnchorPresetKeepingRect` (anchors of a preset, the rectangle stays),
`draggedRect` (a handle with snapping to the pixel grid, to the edges and
the middle of the parent and to the edges of siblings), a drag is one
undo step through `ComponentSnapshot`; `dropTexture` builds the `Image`
whole before inserting it, so undo and redo keep its texture. A control
in a container has no handles: the container places it. The Game window
resolution is an editor setting (`gameResolution`: the window size or
1920 x 1080, 1280 x 720, 2560 x 1440, 1080 x 1920).

## Phases (a commit per phase)

### UI.1 Controls and layout [done]

- `Control` with anchors, offsets, pivot, size flags; `UiCanvas` with its
  scale modes; `UiSystem` with the layout pass; the containers.
- Tests: anchors at each preset over three window sizes; a `VBox` of three
  children with expand flags; minimum sizes go up the tree; a control
  changed in `onUpdate` is laid out the same frame; the reference
  resolution scales 1920 x 1080 to 1280 x 720 by height.

### UI.2 Drawing [done]

- `UiPass` after the output pass, batching by texture, nine-slice,
  clipping by scissor; draw order by canvas order and tree order.
- Slice borders of textures in their import settings; the built-in
  sprites with their borders.
- `Panel` (a tinted texture, the rounded sprite by default) and `Image`
  (stretched, keeping the aspect or nine-slice) are here, not in UI.5:
  without them there is nothing to draw.
- Tests on the test RHI: a canvas of 100 panels with one texture is one
  draw; a clipped child is cut by the scissor; the interface is not
  affected by the exposure of the camera; a nine-slice panel twice the
  size of its texture keeps the corners at the size of the texture.

### UI.3 Text [done]

- FreeType, HarfBuzz and msdfgen in the build; the font loader; the glyph
  atlas with fallbacks; `Label` with wrapping, alignment and rich text
  tags; localization keys.
- Tests: a line in Russian and in Latin shapes with kerning; a missing
  glyph comes from the fallback font; wrapping at a width; the atlas grows
  without breaking existing glyphs; a key changes with the language.

### UI.4 Input and focus [done]

- Hit testing, hover and press states, consumed input, focus and its
  navigation, the UI default actions, text input.
- Tests: a click on a button over the game does not reach the `Fire`
  action; the higher canvas gets the click; arrow keys move the focus to
  the geometric neighbour; text typed into a `LineEdit` (in UI.4 - into
  a test control that wants text; `LineEdit` itself is UI.5).

### UI.5 Controls and events [done]

- Events of nodes (until now only components have them), so a control
  has its own: `Button.onPressed`, `Control.onFocusEntered` and others.
- `Button`, `CheckBox`, `Slider`, `ProgressBar`,
  `LineEdit`, `Scroll`; their events.
- The model of a style and the default theme in code (moved here from
  UI.6: controls are drawn by it from the start); rounded boxes with
  borders in the UI shader.
- Tests: `onPressed` once per click and on `UiAccept` with focus; a
  slider dragged and moved by keys reports its value; scrolling clips and
  reports its offset.

### UI.6 Themes [done]

- The `Theme` resource and loader, inheritance from the nearest canvas or
  ancestor (`Control::theme`) and overrides of a control; the icon of a
  button.
- Tests: a hovered button takes the hovered style; a child canvas inherits
  the theme; an override wins over the theme.

### UI.7 Menus [done]

- `UiScreens` with push, pop, focus return and modal screens; pausing
  screens; `Dropdown`, `Tabs`, `Dialog`.
- Tests: `UiCancel` pops the top screen and the focus returns to the
  button that opened it; a pausing screen stops game time and timers of
  the game, not `unscaled` ones.
- Run-time settings and the three templates moved to UI.10: they stand on
  `display()` and the user data folder of step 9.

### UI.8 Editor [done]

- The 2D view of a canvas, handles, anchor presets, snapping, drops of
  textures and fonts; the Game window resolution.
- Tests (logic without the interface): an anchor preset keeps the visible
  rectangle; a resize by handle is one undo step.

### UI.9 Documents [done]

This file, scene (control nodes), rendering (`UiPass`), input (UI actions,
consumed input, rebinding), resources (fonts, themes), the guide "Game
interface and menus", README.

### UI.10 Settings and templates [done]

Six commits. Every choice of the player is a service with a script API
and a revision, written by the owner of the window to one file
(`settings.json` in the user data folder of the game) when the revision
changes; the editor and Play keep theirs in `.build/` of the project, so
testing never touches the choices of a released game.

#### UI.10a Player choices and graphics [done]

- `settings.json` holds the choices by section (`display`, `graphics`,
  `input`, `language`); each service writes and reads its own part
  (`display.json` of B.1 moves into it, `PlayerChoices`). An unknown or
  wrong value is not chosen, an unknown key is kept. Play in the editor
  reads and writes `.build/settings.json` of the project.
- `graphics()` (`GraphicsChoice`, like `Display`): shadows on or off,
  shadow quality (`Low`, `Medium`, `High`, `Ultra`: the map sizes, the
  cascades and the samples of the Graphics section scaled down for the
  lower ones, the section itself for `High`), render scale (0.5 to 1) and
  sharpness (0 to 1); `reset()` returns to the project. Applied in Extract
  (shadows) and in the renderer (scale), at once, in Play too.
- Render scale below 1: the views render into a smaller HDR target, the
  output pass tone maps into a target of that size, and AMD FSR 1 (EASU
  upscaling, then RCAS sharpening, MIT) brings it to the window; the
  player interface is drawn after it at full size. At 1 the path is the
  same as now.
- Tests: a choice goes to the file and back, a wrong value is not chosen;
  the shadows off take the shadows from the frame; `Low` gives smaller
  maps than `High`; at a scale of 0.5 the scene target has half the size
  and the window target the full one; an upscaled flat colour stays the
  same colour.

#### UI.10b Rebinding input [done]

- `inputBindings()`: the bindings of an action as the game sees them (the
  project with the choice of the player over it), `rebind(action, index)`
  waits for the next key, mouse button or gamepad control of the kind the
  binding has (a key for a key binding, a gamepad control for a gamepad
  one; Escape cancels) and refuses one taken by another action of the
  same group, telling which; `clear`, `reset(action)`, `resetAll()`.
- The choices are written by action name and binding index, so a project
  that adds an action keeps them; one for an action that no longer exists
  is kept but does nothing (the file is read before the project opens).
  The actions of the frame are computed from `InputBindings::actions()`;
  the caught control is taken from the game until it is released, so
  binding a key never fires its action.
- `controlLabel(control)` gives the name of a control for a menu in the
  current language ("Space", "Left mouse button", "A" or "Cross" by the
  connected gamepad: `Input::gamepadStyle()` from the type SDL reports);
  the interaction prompt uses it too.
- Tests: a rebound action fires on the new key and not on the old one; a
  key taken by another action of the group is refused, one of another
  group is accepted; after a restart of the player the new key still
  works; reset returns to the project.

#### UI.10c Translations of a game [done]

- The translation resource (`.ytr`, JSON: `version`, `language`, `texts`
  by key), created in Files ("Translation") and lying anywhere in the
  project; General > Translations lists them, so they go into the package.
  The keys of the game win over the keys of the engine; a key missing in
  the current language takes the English text of the game, then the key.
- `language()`: the languages a game has (the codes of its translations,
  English always), the current one, `set(code)`; the first start picks the
  first language of the system the game has. Texts with `translate` and
  `tr` in scripts change at once (`translationRevision`). Play uses the
  language of the editor unless the Game window picks another.
- Tests: a label with a key shows the text of the current language and
  changes with it; a key missing in a language falls back to English; the
  translation of the game wins over the engine; the choice survives a
  restart; a translation is packed by its reference from General.

#### UI.10d1 Menu components [done]

- Ready components (the "Interface" shelf), which the templates use and a
  game may use without them. `MenuActions`: methods for buttons -
  `loadScene` (`targetScene`, in the background with `inBackground`),
  `openScreen` (a prefab or a node under the canvas), `closeScreen`,
  `closeAllScreens`, `quitGame`; with `openOnAction` it opens its screen
  by an input action when no screen is open (Pause). `SettingsMenu`: the
  controls of resolution, window mode, vsync, shadows, shadow quality,
  render scale and language given by references are filled and show the
  choices of the player; a change applies and is kept at once; a
  container gets a row per action (UI actions left out) with a button per
  binding that waits for a new key, a status label tells "press a key" and
  "taken by"; `resetAll` returns everything to the project. A `volumes`
  container gets a row per bus (its name by the key `bus.<name>` and a
  slider) of `volumeBuses`, empty means every bus of the Audio section;
  a slider sets the player's volume of the bus (see
  [audio](audio.md)); a `headphones` check box chooses HRTF or speakers
  **[done]**.
- `scenes().quit()`: a built game closes, Play in the editor stops.
- `Button::translate`: the text of a button is a key of the translations
  of the game, like `Label::translate`.
- Tests: the pause action opens its screen once, a button closes it, quit
  and load are asked from the scene; the settings menu shows the values
  without choosing them, each control changes its choice, a binding
  button waits for a key, a taken key is reported, reset returns to the
  project.

#### UI.10d2 Templates [done]

- Create in Files: "Main Menu", "Pause Menu", "Settings Menu": prefabs
  from `assets/templates/ui/` copied into the project
  (`createPrefabFromTemplate`), built on the components above and drawn
  by the default theme, ready to restyle with a theme of the game. A copy
  gets its own resource ID; the IDs of nodes inside a prefab belong to its
  file, so the references between its nodes stay intact.
  - Main Menu: a canvas with a background, the title and Play
    (`loadScene`, the scene is set by the game), Settings (opens the
    settings screen inside the prefab), Quit.
  - Pause Menu: a canvas that opens its pause screen on `Pause` (it pauses
    the game and shows the cursor): Resume, Settings, Main menu
    (`loadScene`), Quit.
  - Settings Menu: the settings screen alone, for `MenuActions::screen`:
    resolution, window mode, vsync, shadows, shadow quality, render
    scale, language, the volumes of the buses, headphones or speakers,
    the sound of places, the controls in a scroll,
    Reset and Back.
  - Their texts are keys (`menu.play`, `menu.settings`) with English and
    Russian among the texts of the engine; a translation of the game may
    give them its own text.
- Tests: each template opens in a game; the settings template changes the
  resolution through `display()` and the shadows through `graphics()`; a
  button of the main menu loads its scene.

#### UI.10e Documents [done]

This file, input (rebinding), localization (translations of a game),
rendering (render scale and FSR 1), project settings (General >
Translations), scripting (`graphics()`, `inputBindings()`, `language()`),
the guide "Game interface and menus" (settings menu, translations),
README.
