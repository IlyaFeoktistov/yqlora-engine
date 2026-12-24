# Input

[Русская версия](input.ru.md)

Keyboard, mouse and gamepads, and the input actions that games read instead
of keys.

Status marks: see [README](README.md).

## Raw input [done]

- `Input` is the state of one frame: keys and mouse buttons down, pressed and
  released in this frame, the mouse position, its movement and the wheel.
  Games only read it.
- Only `InputFeeder` writes it: the window passes the events of the system
  there. A frame begins with `beginFrame` (what lasted one frame is cleared);
  when the window loses focus everything is released, so a key let go in
  another window does not stay down.
- Keys are physical: `W` stays `W` in any keyboard layout. The list of keys
  and mouse buttons is written once (`YQLORA_KEYS`, `YQLORA_MOUSE_BUTTONS` in
  `Key.hpp`); the enums and the names (`kKeyNames`, `kMouseButtonNames`) are
  made from it.
- Mouse wrapping: while the editor camera flies, a cursor that reaches the
  edge of the window moves to the opposite edge and the movement has no jump
  (`Window::setMouseWrapping`).
- In the editor the Play copy has its own `Input`; it sees the input of the
  application only while the Game window is focused (see [frame](frame.md)).

## Input actions [done]

- The Input section of the project settings (`InputSettings`) lists the
  actions. An action has a name, a kind and bindings:
  - a **button** is down while any binding is down; pressed and released
    come from the change of that against the previous frame, so a second key
    holding the action does not make it released;
  - an **axis** is the sum of the values of the bindings times their scales,
    clamped to -1..1: `D` with 1 and `A` with -1 make a horizontal axis, a
    stick adds its own deflection. Mouse movement is a delta, not a
    deflection, so an axis with a mouse binding is not clamped and the scale
    is the sensitivity.
- A binding names a control: a key (`"Space"`), a mouse button
  (`"MouseLeft"`), a mouse axis (`"MouseX"`, `"MouseY"`, `"MouseWheel"`), a
  gamepad button (`"GamepadSouth"`) or a gamepad axis (`"GamepadLeftStickX"`,
  `"GamepadRightTrigger"`). Names, not numbers, are written to the file, so
  the order in code can change. An unknown name is ignored.
- Games ask for actions, not keys: `input.isActionDown("Jump")`,
  `wasActionPressed`, `wasActionReleased`, `actionValue("MoveX")`. An
  unknown action is not down and gives 0. Rebinding never touches game code.
- An axis adds up controls of two kinds, and each has its own part:
  `actionRate` is the deflection of keys, sticks and triggers (-1 to 1, it
  lasts while held: it is multiplied by the frame time), `actionDelta` is
  the mouse movement per frame. `actionValue` is their sum. Looking takes
  the parts apart: otherwise a stick would turn faster at a higher frame
  rate.
- A component property holding an action name
  (`PropertyHint::InputActionName`) is picked in the inspector from the
  project's actions.
- The actions are computed in the input stage of the frame, right after the
  window events, from the settings of the open project
  (`InputFeeder::updateActions`); an edit of the settings applies from the
  next frame.
- In the settings window a binding is set by pressing: the button of the
  binding waits for the next key, mouse or gamepad button or a stick pushed
  past half way; Escape cancels. A list next to it holds every control,
  mouse axes included, which cannot be set by pressing.

## Cursor [done]

- How the game wants to see the cursor is the scene's `Cursor` service
  (`services().cursor()`, a script's `cursor()`): `Visible`, `Hidden`
  (hidden over the window, but moving) and `Locked` (hidden and still, only
  the mouse movement comes through, no wrapping at the edge is needed).
  It is not set by hand: it is the result of the stack of
  [input contexts](#input-contexts-done), read only.
- It is a request: a game without the editor applies it to its window every
  frame, and the system itself releases the cursor while the window is not
  focused. The Play copy of a scene has its own cursor; the editor's game
  view gives it to the game while focused and releases it on Escape (the
  game sees Escape too and may open its pause menu on it), and a click on
  the game image takes it back.

## Input contexts [done]

A game switches between states that want the mouse and the keys
differently: in play the mouse turns the camera and the cursor is captured,
in a pause menu the cursor is visible and the character stands still, in a
strategy view the camera turns only while a button is held. One stack of
contexts decides both the cursor and which actions work, so a menu that
opens and closes needs no code about either.

- **An action has a group**: `InputAction::group`, a name. An action
  without a group (an empty name) is never muted. The groups are not listed
  anywhere else: the list offered in the inspector
  (`PropertyHint::InputActionGroup`) is made from the groups of the
  project's actions, and a new group is typed into an action's field by its
  own name. An action read from a file without `group` takes
  `Gameplay`. The default actions get:

  | Group | Actions |
  |---|---|
  | `Gameplay` | MoveX, MoveY, Jump, Sprint, Crouch, Fire, Aim, Interact |
  | `Camera` | LookX, LookY, Zoom |
  | none | Pause (opens and closes the pause menu, so it works in both) |
  | `UI` | UiUp, UiDown, UiLeft, UiRight, UiAccept, UiCancel ([player interface](ui.md)) |

- **Consumed by the interface** **[done]**: what a control of the player
  interface took in this frame (a click, the wheel, keys, text) is hidden
  from `Input` and from the actions (`Input::consumedByUi`), so a click on
  a menu button does not fire in the game. `Input::text` is the text typed
  in the frame (layouts, IME) while the window takes text input;
  `Input::wasKeyTyped` is a press or a repeat of the system while a key is
  held (a text field erases and moves the caret while Backspace or an
  arrow is held).
- **`InputContext`** is a component; while it is enabled and its node is
  in the scene, it is in the stack. Its properties:
  - `priority` (an integer): a higher context is above; among equal ones
    the one enabled later is above;
  - `cursor`: `Visible`, `Hidden` or `Locked`;
  - `cursorHoldAction`: an action name; when set, the context asks for
    `cursor` only while this action is down and for `Visible` otherwise
    (the camera turns while the right button is held). The action is read
    before muting: the context needs it itself;
  - `groups`: the groups this context lets work;
  - `blockLower`: contexts below this one add nothing.

  A new component is a player context: `Locked`, the groups `Gameplay` and
  `Camera`, priority 0, so putting it on the player is enough.
- **The stack** (`InputContexts`) lives in the scene's services next to
  `Cursor`; the Play copy has its own. A context joins it in `onEnable` and
  leaves in `onDisable`; a context whose node was destroyed without being
  disabled is skipped by the component's lifetime mark.
- **The result** is computed in the input stage of the frame, from the
  stack as the previous frame left it:
  - the cursor is the one of the top context;
  - the working groups are the union of `groups` from the top context down
    to the first one with `blockLower`, that one included;
  - no contexts at all: every action works and the cursor is `Visible`,
    so a scene without contexts behaves as before.
- **A muted action** is not down and gives 0. A button muted while held is
  released once in that frame, so a component that reacts to the release
  (sprint stops) sees it. A button that comes back while still held stays
  not down until it is released and pressed again: the `Jump` that closed
  a menu does not make the character jump. An axis comes back at once.
- **`Cursor`** stops being a request set by hand: it is the result of the
  stack, read only (`cursor().mode()`). The window applies it as now, and
  the editor's game view still releases it on Escape and on losing focus
  and takes it back on a click; that is the editor above the game, not a
  context.
- **Rigs and ready components do not change**: a muted `LookX` gives 0, so
  a camera does not turn under an open menu; whether the right stick is
  muted together with the mouse the game decides by the groups of its
  actions.

### API

- `InputContext`: `priority`, `cursor`, `cursorHoldAction`, `groups`,
  `blockLower`, each with a getter and a setter, the same as in the
  inspector; it is switched as any component (`setEnabled`).
- `input().isActionMuted(name)`, `input().isGroupActive(group)`: what the
  stack lets work in this frame.
- `cursor().mode()`: the cursor the stack asks for.

## Where the engine ends and the game begins

The engine gives actions, their groups, the stack of contexts with the
cursor, and muting with the rules of releasing and pressing again. The game
decides which groups exist and which actions are in them, which contexts
its states have and when they are switched (a menu, a cutscene, a dialogue,
a vehicle).

## Default actions [done]

A new project starts with the actions almost every game needs; they are the
default value of the Input section, so "Reset value to default" brings them
back (`defaultInputActions`).

| Action | Kind | Keyboard and mouse | Gamepad |
|---|---|---|---|
| MoveX | axis | D / A, Right / Left | left stick X |
| MoveY | axis | W / S, Up / Down | left stick Y |
| LookX, LookY | axis | mouse movement, scale 0.1 | right stick |
| Zoom | axis | mouse wheel | d-pad up / down |
| Jump | button | Space | South |
| Sprint | button | LeftShift | left stick press |
| Crouch | button | LeftCtrl, C | East |
| Fire | button | MouseLeft | right trigger |
| Aim | button | MouseRight | left trigger |
| Interact | button | E | West |
| Pause | button | Escape | Start |

## Gamepads [done]

- `Gamepads` (platform) opens gamepads through SDL as they connect. There is
  one player: the first connected gamepad is theirs; when it is
  disconnected its buttons are released and the next connected one takes
  its place. `Gamepads` belongs to the application, not to the window, so a
  window rebuilt for another graphics API keeps them.
- Buttons are named by position, not by letter: `South` is the bottom button
  (A on Xbox, cross on PlayStation).
- Sticks give -1..1 with up and right positive (like `W` and `D`), triggers
  0..1. A dead zone (0.2 for sticks, 0.1 for triggers) gives exactly 0 at
  rest; past it the value grows from 0 without a jump.
- `Input::gamepadStyle()`: how the buttons of the connected gamepad are
  labelled (Xbox, PlayStation, Nintendo), for prompts and menus
  (`controlLabel`).

## Gamepad vibration [planned]

In the MVP, before checking it (see [order of work](README.md#order-of-work-planned)).

- **A service of the engine, not of `Input`**: `Input` only reads, so
  vibration is `EngineServices::haptics()` - the game asks, the owner of
  the window does it through SDL (`SDL_GameControllerRumble`,
  `SDL_GameControllerRumbleTriggers`), the same way as the cursor. A copy
  of Play has its own: stopping Play stops its vibration.
- **Motors by meaning**: `low` (the heavy motor: an explosion, a landing)
  and `high` (the light one: an engine, footsteps), 0..1, and the trigger
  motors where the gamepad has them. Requests overlap: each motor runs at
  the largest of the running requests, so a long engine rumble and a
  short hit do not cancel each other.
- **A request has a shape**: a constant strength for `seconds`, or a
  `Curve` of strength over its time (a hit fades out); a request may run
  on game time (stops on pause, slows with time scale) or real time
  (menus). A request has a handle to stop it early.
- **The player decides**: vibration on or off and its strength are player
  choices in `settings.json` (as graphics and input), shown by the
  settings menu template; `haptics()` multiplies by them.
- **A ready component** `Rumble`: strength of both motors, length or
  curve, `play()` and `stop()` as methods for events (a hit through
  `Health.onDamaged`, a landing through `onCollisionEnter`).
- Without a gamepad or a gamepad without motors the requests do nothing.

## Rebinding by the player [done]

The project sets the bindings, a player may change them in a settings menu
of the game: `inputBindings()` keeps the choice of the player over the
Input section, catches the next control for `rebind(action, index)`,
refuses a control taken in the same group and stores the choice between
runs. The actions of every frame are computed from these bindings. See
[game interface](ui.md#ui10b-rebinding-input-done).

## Phases (a commit per phase)

### IC.1 Input contexts (before GM.3) [done]

- `InputAction::group` with the inspector list from the project's groups,
  the groups of the default actions, `InputContext`, the stack and muting
  in the input stage, `Cursor` as the result of the stack, the API above;
  the input and cameras guides and the scene of the ready components get a
  context on the player.
- Tests: no contexts - every action works and the cursor is `Visible`; a
  context with `Locked` captures the cursor and the mouse movement comes
  through; a higher context with `blockLower`, `Visible` and `UI` makes
  the cursor visible, `MoveX` 0 and `Jump` not down, while `Pause` without
  a group works; disabling it brings back `Locked` and the actions; a
  `Jump` held through closing is not down until pressed again, and `MoveX`
  held through it comes back at once; a button muted while held is
  released once; with `cursorHoldAction` the cursor is `Visible`, `Locked`
  while the action is down and `Visible` after; of two equal priorities
  the one enabled later is above; a context whose node leaves the scene
  gives up its part; an action read without `group` is in `Gameplay`; the
  editor's game view releases the cursor on Escape over a context and a
  click takes it back; a context switched from code acts as one switched
  in the inspector.

### HP.1 Gamepad vibration

- `Haptics` in `EngineServices`, the SDL motors in the window owner,
  requests with a curve and a handle, the player choices of vibration,
  the settings menu template field, the `Rumble` component; the input
  guide.
- Tests: two requests give each motor the larger value; a curve request
  follows its curve over time and ends; a game time request stops on
  pause and a real time one does not; vibration off in the player choices
  sends 0 to the motors; stopping Play stops the requests of its copy;
  `Rumble.play()` from an event starts a request (on a test motor sink,
  without a gamepad).
