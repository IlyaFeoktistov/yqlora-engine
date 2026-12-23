# Player interface and menus

[Русская версия](ui.ru.md)

Health and score over the game, a main menu, a pause menu and dialogs -
from ready controls, with no drawing of your own. How it works inside is in
[the architecture of the player interface](../architecture/ui.md).

## 1. Canvas

1. Create a "UI canvas" node (`UiCanvas`). Everything under it is drawn
   over the game.
2. `scaleMode` - `ReferenceResolution`, `referenceResolution` - 1920 x
   1080: the interface is made for this screen and takes the same share of
   any other. `match` chooses which side the scale is taken by.
3. Select the canvas: the scene view shows its 2D view. Its size is the
   screen of the Game window; the menu in the corner of the Game window
   sets a resolution (1920 x 1080, 1280 x 720, an upright phone) or keeps
   the window size.

## 2. Placing

- Every control (`Control` and everything built on it) has a
  `RectTransform`: anchors - which fractions of the parent the corners are
  tied to, offsets - how far from them. A right click on a control in the
  2D view opens anchor presets: a corner, an edge, the centre, stretched;
  the control stays where it is.
- Drag a control by its middle, edges and corners: edges catch pixels, the
  edges and the middle of the parent and the edges of siblings. One drag is
  one undo step.
- Rows and grids are placed by containers: `VBox` (top to bottom), `HBox`
  (left to right), `Grid`, `Margin` (a gap inside), `Center`. Children of
  a container need no anchors: they have `horizontalFit`, `verticalFit`
  (take all the place or their own size at the start, middle, end) and
  `expand` with `stretchRatio` (share the free place).

## 3. Text and pictures

- `Label` is a text: `text`, font, size, colour, alignment, `wrap`
  (breaking by width). Tags in the text: `[color=#ff8800]fire[/color]`,
  `[size=48]big[/size]`. With `translate` the text is a translation key.
- A font is a `.ttf` or `.otf` file of the project; drop it onto a label in
  the 2D view. Characters the font lacks (Cyrillic, icons) come from its
  fallback fonts (the font inspector) and then from the built-in Noto Sans.
- `Panel` is a background, `Image` a picture (stretched, keeping the
  aspect or nine-slice). A texture dropped onto the 2D view becomes an
  `Image` by itself.
- Nine-slice: set the slice borders in the texture inspector - the
  corners do not stretch. The built-in sprites `UI Rounded`, `UI Field`,
  `UI Knob` and others are sliced already and tinted by colour.

## 4. Buttons and events

1. Add a `Button` with the text "Play".
2. In its `onPressed` press "Add", drop the node with a script and choose a
   method - it is called by a click and by Enter while the button has the
   focus.
3. From code: `button.onPressed.connect(*this, [this] { startGame(); });`.

`CheckBox` (`onToggled`), `Slider` (`onValueChanged`), `ProgressBar`,
`LineEdit` (`onTextChanged`, `onSubmitted`), `Dropdown` (`onSelected`),
`Tabs` (the pages are children, the titles their names), `Scroll` (the
wheel) work the same way. The game does not see a click on the interface:
`Fire` does not shoot through a button.

## 5. Keyboard and gamepad

While there is no focus, the arrows move the player. Give the focus -
`grabFocus()` on the first button of a menu, or a click - and `UiUp`,
`UiDown`, `UiLeft`, `UiRight` move it to the neighbour on screen,
`UiAccept` presses, `UiCancel` cancels. A neighbour may be set by hand:
`focusUp`, `focusDown` and the others.

## 6. Menus and pause

1. Add `UiScreens` to the canvas - a stack of screens.
2. The pause menu is a `Panel` under the canvas, inactive, with
   `UiScreen`: `pausesGame` and `needsCursor` on.
3. On the action `Pause` a script calls `screens.push(menu)`: the game
   stops, the cursor is visible, the focus is in the menu. Escape closes the
   menu by itself and returns the focus where it was.
4. The question "Quit the game?" is a `Dialog` with `buttons` "Yes" and
   "No": `show()` opens it modal, `onClosed` reports the number of the
   button.

## 7. Looks - themes

A theme (Create > Theme) sets the font, the size and styles of parts of
controls ("Button", "Slider.knob") by state: normal, hovered, pressed,
focused, disabled. A style is a fill, a corner radius and a border, or a
nine-slice texture instead, a text colour and padding. Put a theme into
`theme` of a canvas or a control: it acts on everything under it, and what
it does not set comes from above and from the default theme.

## 8. Interaction prompt

Add an `InteractionPrompt` to the canvas: when the `Interactor` of the
player chose an item, it shows "[E] Open" with the key of the current
binding and a hold circle (see [ready gameplay components](gameplay.md)).
