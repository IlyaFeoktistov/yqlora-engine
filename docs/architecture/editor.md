# Editor

[Русская версия](editor.ru.md)

The editor is an application on the engine: the project manager, scene
editing and Play. Its logic lives in `editor/src` without ImGui, drawing in
`editor/ui`.

Status marks: see [README](README.md).

## Parts

- `EditorApp` assembles the editor: theme, settings, actions, panels.
- `EditorSession` holds the open project, the scene document, Play, the
  selection, the edit history (undo and redo of the scene and of the project
  settings), `SceneEditing`, `SettingsEditing` and `PrefabEditing` (prefab
  instances: revert, apply, unpack, rebuild, see
  [prefabs](prefabs.md#editor-done)).
- `SceneDocument` is the edited scene or prefab and its file.
- **Unsaved changes** follow one rule for the scene and the project
  settings: a thing is unsaved while it differs from its file, however it
  was changed, through the history or not. The scene document keeps the
  scene as written to its file and compares after every edit, undo and redo,
  twice a second otherwise, and right before asking about unsaved changes;
  the settings compare their sections the same way. The one question is
  `EditorSession::modified()`; the history is only undo and redo **[done]**.
- `PlayMode` is the Play copy of the scene with its own services.
- Panels in `editor/ui` get an `EditorContext` every frame.

## Splitting [done]

- Editing (creating and deleting nodes, components, properties, transforms)
  lives in `SceneEditing` (`session.editing()`), which changes the current
  scene through commands. Project settings are changed by `SettingsEditing`
  (`session.settingsEditing()`); undo and redo are the session's, the history
  is shared.
- The session puts the open project into the engine services itself when it
  opens and closes a project; the window title is built by `windowTitle`,
  without ImGui.
- `EditorContext` gives panels an `EditorHost` instead of the whole
  `Application`: the renderer, the depth range, input, the language, the
  folder dialog. `RenderView` takes only the renderer.
- The scene document owns its scene; the application has none.
- The name of a resource in the inspector (a built-in resource, a path in
  the project) is resolved by `resourceLabel` in `editor/src`, without ImGui.
- The main scene of the project lives in the project settings, section
  General (see [project settings](project-settings.md)) **[done]**.

## Panels and property fields [done]

- Every panel opens its window through `EditorPanel::beginWindow`: one place
  for what all windows share.
- **Maximize**: any panel can fill the whole editor window and go back. A
  square button left of the close button (in the title of a floating window,
  in the tab bar of a docked one), Shift+Space or F11 for the focused panel
  (F11 also during Play, when Shift+Space belongs to the game), a
  right click on the tab or title, a double click on a docked tab, or View ->
  Maximize window. The maximized panel is a separate ImGui window over the
  work area; the dock layout is kept alive but not shown, so it comes back
  unchanged.
- **Property menu**: a right click on a property row in the inspector or the
  settings window. Every menu item says what it acts on:
  - "Reset value to default", "Copy value", "Paste value" act on the whole
    value: three numbers of a position, a colour, a list. The default is the
    value of a new object of the same type (`defaultValue`; a built-in
    component takes it from a new node of the owner's type). Copy puts the
    value on the system clipboard as the same JSON as in the files, so a
    position can be pasted into a scale; a string property takes any text.
  - A right click on one number of a vector (its X, Y, Z or W label or field)
    adds, above the whole value items, "Reset X", "Copy X", "Paste into X"
    for that number alone. "Paste into X" takes only a single number; three
    numbers are pasted with "Paste value".
  - Ctrl+C and Ctrl+V inside a field being edited copy its text, as in any
    text field.
  - Reset and paste are ordinary edits and are undone with Ctrl+Z.
- The label column of a property table fits the longest label, up to half
  the width; a clipped label shows its full text as a tooltip.
- **A record property** (the atmosphere of an environment) is a node that
  opens: its fields are rows of the same table, indented under it, with the
  whole width for values, and the label column fits them too. A property
  without a group after a group stands under a line, so it does not read as
  part of the group.
- **Fields are a file per widget**: `NumberFields` (dragged labels, numbers,
  vectors), `LayerFields`, `ChoiceFields` (enum, node, component type),
  `InputControlField`, `ResourceField`. `PropertyEditor` picks the field by
  the property type and hint and draws the row with its menu.
- **Icons are tables**: of node and component types (`typeIcon`) and of
  resource kinds (`resourceIcon`); a new type or kind is a row. A point of the world on the
  screen of a view is `projectToViewport`, for picking and for the gizmos.

## Descriptions of properties [done]

Every field of the inspector, of the project settings and of resource
editors says what it is for when the mouse rests on its label: what it
changes, in which units, what values are usual and what the ends of the
range do. A person reads the field instead of guessing or opening the
documents.

- **One key per property of a type**: `help.<Type>.<property>` in the
  language files, for the type that declares the property (a property of
  `Collider` is described once for every collider). The type builder
  gives every property the name of its type (`Property::ownerName`), a
  field of a record gets the name of the record without its namespace
  (`YQLORA_RECORD` keeps it), and `Property::helpKey` builds the key from
  it: the key is never written in the code. The `tooltip` attribute stays
  only for a text shared by several properties (the colours of the ambient
  light) and goes first (`propertyHelpSource`). Enum values are described
  inside the text of their property.
- **What a text holds**, in one to three short sentences: what the
  property does, in the words of the person, not of the code; the units;
  usual values with an example ("0.5 a ball, 1 no loss of speed"); what 0
  or the limits mean when it is not obvious ("0 - never breaks").
- **Where it shows**: the tooltip of the label in every property table
  (inspector, project settings, the physics material, records and their
  nested fields), under the full label when the label is clipped.
  `propertyHelp` gives the text in the current language, empty when there
  is none. The widget `helpTooltip` wraps a long text to a readable width.
  Material fields take it from the shader: `//@ tooltip("key or text")`
  in the annotations, so a project's own shader describes its own fields;
  the built-in shaders and the templates of shaders label and describe
  their fields with keys, `shaderField.<shader>.<field>` and
  `help.shader.<shader>.<field>`, so they are in the person's language.
- **Games** describe their script properties with `.tooltip("...")` (a
  key or a text) in the type builder; their properties are not required
  to have one.
- **Kept complete by a test**: every shown engine property, settings field
  and field of a record (nested too, and of the physics material) has a
  description in every language, and the Russian text is its own; so does
  every visible field of a built-in shader. A new property without a text
  fails the tests, so later steps write their descriptions with their
  properties.

### PD.1 Descriptions of properties [done]

- The derived key, the tooltip in property tables and resource editors,
  `//@ tooltip` in shader annotations, the test; the texts of all
  properties, settings and built-in shader fields that exist, in English
  and Russian.
- Tests: every engine property has `help.<Type>.<property>` in every
  language and the Russian text is its own; a property with an explicit
  `tooltip` takes it instead; an inherited property uses the text of its
  declaring type; a shader field with `//@ tooltip` gives it to the
  material inspector, and a wrong argument is a compile error with the
  line.

## Adding components and nodes [done]

"Add component" and "Add node" open one picker, `TypePickerDialog`,
instead of a plain list of type names: a person finds what they need by
what it does, not by knowing its name.

- **Shelves**: types are grouped by category on the left (Logic,
  Rendering, Physics, Physics > Colliders, Physics > Joints, Scripts and
  the folders of scripts); the right side lists the types of the chosen
  shelf, its nested shelves included, in name order, as rows with an icon,
  the name in the person's language with the type name beside it (the
  inspector and code use the type name) and the first line of the
  description. "All" and "Recent" are shelves too. "Recent" keeps the last
  `kRecentTypes` types added in this project, in the user's editor
  settings (`EditorSettings::recentTypesOf`).
- **The category, the guide page and the icon are the type's**:
  `.category("Physics/Joints")` and `.guide("physics")` in the type
  builder, inherited by subtypes without their own (`categoryOf`,
  `guidePageOf`); the engine's paths and pages are constants in
  `TypeCategories.hpp`, a part of a path is labelled by `category.<part>`.
  The icon is a row of the one table of type icons (`TypeIcons.cpp`: nodes
  and components; `typeIcon` takes the nearest base with a row), also
  shown in component headers. A type's name in the person's language is
  `type.<Type>.name`.
- **Scripts of the game** stand on the shelf of the folder of their source
  in the project under "Scripts", unless they set `.category`; their
  description is `.description("...")` or the comment above their class
  (see [scripts](scripting.md)).
- **Details of the selected type** below the list: the full description,
  the reason it does not fit, where it goes (`requiresNode`), what it adds
  with it (`requiresComponent`), and a button that opens its page of the
  guide in the browser (`guideUrl`, the page in the language of the
  interface if it is translated).
- **Types that do not fit** the node are shown greyed with the reason, not
  hidden: `checkAttach` (engine, `ComponentRules.hpp`) gives the problem
  from the same rules that decide whether a component can be added: only
  on a node of a type, already on this node, or a required component that
  cannot be added here.
- **Search** over names, type names, descriptions and shelf labels in the
  current language and in English (`Language::english`), ignoring case of
  any letters (`containsIgnoringCase`); typing goes to the search at once,
  arrows move, Enter adds, a double click adds, Escape closes. A search
  shows matches from all shelves with their shelf.
- **One widget for components and nodes**: the node picker shows the
  inheritance tree as its shelves. The logic (shelves, lists, reasons,
  search, recent types) is `TypeCatalog` in the editor without ImGui,
  built once when the window opens and again when the game module is
  reloaded.

### AC.1 The type picker [done]

- `.category` in the registry and categories of all engine types, icons of
  component types, `TypePicker` with shelves, details, reasons, search and
  recent types, used by "Add component" and "Add node".
- Tests (logic without the interface): every engine component type has a
  category and an icon; a shelf lists its types in name order and "All"
  lists every creatable type; a type that does not fit the node gives its
  reason; a search finds a type by a word of its Russian description and
  by its English name; adding a type puts it first in "Recent", which keeps
  `kRecentTypes` entries; a script of the game is on the shelf of its
  folder.

## Log [done]

- The engine log has subscribers (`log::subscribe`, internal): a listener
  is called outside the lock of the log, and the owning `log::Subscription`
  unsubscribes, waiting for a call already running.
- `LogBuffer` (`editor/`) keeps the last entries with their level and source
  (the engine, the script build). Any thread adds; the main thread takes new
  entries with `collect()` every frame, so the interface never sees the list
  change under it. `LogFilter` picks entries by level and text.
- The Log panel sits as a tab next to Files: level toggles with counters,
  search, clear, copy one entry or everything shown; while scrolled to the
  end it follows new entries. The main menu shows the error and warning
  counters on the right; a click opens the log.
- Build output goes to the same buffer with the source "build"; every line
  gets its level from `CompilerDiagnostics` (GCC, Clang, MSVC, the linker,
  CMake), so compiler errors count as errors. Shader errors are written in
  the GCC form (`file:line: error: text`), so they are read the same way.
- A line of an entry that names a place (`file:line[:column]`) is
  underlined under the cursor, and a click opens it in the code editor. A
  relative path is taken from the folder of the entry (`LogEntry::directory`:
  the build folder for build output, where Ninja runs the compiler) or from
  the project folder; a path that is not a file on disk (a built-in engine
  shader `engine:...`) is not a link.
- **Log file**: every start rewrites `yqlora.log` in the user data folder
  of the application (`SDL_GetPrefPath`: on Windows
  `%APPDATA%\Yqlora\Editor\`, on Linux `~/.local/share/Yqlora/Editor/`;
  the game has its own folder). By default only warnings and errors go
  there; `--debug` writes everything and opens a console. An error that
  stops the program is written as `Fatal: ...`, so after a crash the file
  tells why. Crash dumps are not the engine's: on Windows they come from
  Windows Error Reporting.
- A window added by a new version of the editor docks where the default
  layout would put it, unless `imgui.ini` already knows it
  (`dockNewWindows`).

## Animation panel [done]

- `AnimationEditing` (`editor/`, owned by the session) is the panel
  without ImGui: the player and the animation being edited, the time, the
  selected keys, Rec and the preview. Edits are `AnimationChangeCommand`
  (the animation before and after, merged while dragging) in the shared
  history; the cache gets the new data at once, the file is written by
  Ctrl+S with the scene (`EditorSession::save`), and `modified` includes
  animations. Rec wraps the commands of `SceneEditing` that change
  properties (`setProperty`, `setTransform`, `commitComponentEdit`) in a
  `RecordedCommand`: the properties the edit really changed get keys in
  the same undo step.
- The preview keeps the values it overwrote and gives them back around
  everything that reads the scene as saved (`withoutPreview` around
  `SceneDocument::save` and `refreshModified`) and before Play and a
  reload of the game module.
- Operations on keys and curves are free functions over `AnimationData`
  (`setKey`, `moveKeys`, `copyKeys`, `moveTrackKey`, ...) and the time
  scale is `TimelineView`, so they are tested without a window.
- `AnimationPanel` (`editor/ui`) draws it, a tab next to Files and Log;
  the inspector draws the key diamonds through `PropertyKeys`. The details
  of the panel are in [animation](animation.md#editor-the-animation-panel-done).

## Building scripts [done]

- `ScriptBuild` builds the game module on its own thread, one build at a
  time; requests during a build give exactly one more. Triggers: Scripts >
  Build (Ctrl+B), Play, opening a project and the editor window getting
  focus. All but the first are quiet: when Ninja has nothing to do, the log
  stays empty. Play waits for the build and does not start if it failed;
  pressing it again while waiting cancels Play.
- Play brings the game view forward; if the scene view was shown before,
  Stop brings it back. An opened project starts with the scene view.
- While the game view holds the input, editor shortcuts are silent, so the
  game's keys do not reach the editor; only the keys an action sets as its
  game shortcut work (`Action::gameShortcut`): Play/Stop (Ctrl+P) and
  maximizing the game view (F11). While the game holds the cursor (`Locked`) or
  the scene view camera flies, the mouse and keyboard do not reach the
  editor interface either: under the hidden cursor buttons do not light up
  and are not pressed (`EditorContext::mouseCaptured`, `keyboardCaptured`).
- A successful build whose library changed reloads the module
  (`EditorSession::reloadGameModule`, see [scripts](scripting.md)).
- The main menu shows "Building scripts..." during a build and a red mark
  after a failed one.
- The Scripts menu: Build. Scripts are created in Files: Create resource
  lists `newResourceTypes()` (folder, scene, C++ script, shader, sky
  shader, material; Luau and visual scripts join with their steps). A kind is one row of
  that table: its kind (for the icon), label, default name, the extension
  that shows a name is taken, whether the name is a C++ class name, and the
  function that creates it. Every kind asks for a name
  first (a free one is suggested) and is made by the Create button: Cancel
  leaves nothing behind. A C++ script's name is its class name; it is made
  from `assets/templates/cpp-script/`. A double click on a code file opens
  it in the code editor (below), on another file that is not a scene or a
  prefab with the system (`platform::openWithSystem`).

## Resources in the editor [done]

- **Files** shows every file with the icon of its kind (the kind comes
  from the loader, `ResourceCache::kindOf`, files are not read; scenes and
  prefabs too). Icons by kind are one
  table (`resourceIcon`) shared by Files, the resource field and the
  Create menu. A file whose loader has nested kinds (a model) opens into
  its nested resources (`nestedResources`). Any resource can be dragged.
  A click on an empty place clears the selection, so a new resource is
  made in the project root; a right click there opens the create menu.
  Files reads the folder again when the list of resource files changes
  (`ResourceDatabase::filesRevision`), whoever changed it.
- **The name window** (`NameDialog`): everything made, copied or renamed
  in the editor goes through one window with a name field and a confirm
  button; nothing is made before the button, and a failure (the name is
  taken) is said in the window.
- **Selection**: clicking a resource in Files selects it instead of nodes
  (`Selection::selectResource`), and the inspector shows the
  file; a nested resource is shown under the name of its key, with its
  file, read-only (`isResourceFile` is false). A built-in resource is not
  in Files: a click on a resource field holding one shows it in the
  inspector (`PropertyEditorContext::showResource`), read-only, under its
  name. A field with a project file pings the file in Files.
- **A resource that does not fit a field** is refused while dragged, with
  a hint over the field: what it takes, and for a shader on a material
  field how to make a material from it (a sky shader's settings, such as
  the size of the sun, live in its material). `ResourceInspector` shows
  what every file has (name, kind, the state and the message if the file
  is not loaded, from `inspectResource`)
  and then the inspector of its kind (`ResourceKindInspector`): a model
  (`ModelInspector`, data from `inspectModel`) shows its meshes with
  vertex, triangle and submesh counts, a texture (`TextureInspector`,
  `inspectTexture`) its size and a preview; materials and shaders are in
  [materials](materials.md#editor-done). A new kind is a new inspector
  and one line in the `ResourceInspector` constructor. Import settings
  (model scale; texture colour space, filter, wrap, mipmaps) are edited
  there and written to `.meta` by "Apply" (`applyModelImport`,
  `applyTextureImport`): the file is read again with a new revision. This is not in the edit
  history: the file and its `.meta` are not the scene.
- **Into the scene**: a prefab, a model or a mesh dropped onto a node of
  the scene tree becomes its child, onto the empty place under the tree - a
  child of the root, into the viewport - at the point on the ground under
  the cursor (`placementPoint`). It is an instance
  (`SceneBranches::instantiate`, see [prefabs](prefabs.md#editor-done)): a
  model is a `Node3D` named after the file with the nodes of the model
  under it, a mesh a `Node3D` with a `MeshRenderer`; the slots of a mesh of
  a model get the materials of its file. One undo step
  (`SceneEditing::addResource`, `AddBranchCommand`).
- **A resource field** (`resourceField`): an icon and the name
  of the resource or "None (Mesh)"; clicking the field or the button on its
  right opens a picker with a search: None, built-in resources of the kind
  (from `builtinResourceTable()`), project assets (nested ones under their
  file, textures with a preview). The kind is the `resource(kind)`
  attribute of the property; what fits it is decided by `resourceChoices`.
  A resource dropped onto the field is taken if it is of the kind of the
  field, and a file with nested resources of that kind gives the first of
  them, so a model on a mesh field gives its first mesh
  (`resourceForField`). A nested resource reads
  "models/house.glb / Door".
- **Changes on disk**: when the editor window gets focus, the session walks
  the project folder again and reloads changed files
  (`EditorSession::refreshResources`).

## Snapping while moving [done]

A node is placed exactly on the grid, onto a vertex or onto a
surface, not by eye. It works in the manipulator and when a model is
dragged from Files into the viewport.

- **To the grid**: the magnet button on the viewport toolbar; Ctrl while
  dragging turns snapping on for that drag. Moving puts the node at the
  nearest point of the world grid (`snapToGrid`), rotating and scaling go by
  steps from the start of the drag (ImGuizmo steps). The steps are in the
  list next to the magnet: 1 m, 0.5 m, 0.25 m, 0.1 m or a custom one; the
  rotate and scale steps. The steps and the button states are editor
  settings (`EditorSettings::snap`), not project ones: they are a habit of
  the person.
- **To vertices**: with V held, the manipulator shows the vertex of the
  selected mesh closest to the cursor; it is dragged to a vertex of another
  mesh within 30 pixels of the cursor (`nearestVertex`). While dragging, the
  node changes directly; one edit goes into the history on release.
- **Onto a surface**: with Ctrl+Shift held while moving, the node is put at
  the surface point under the cursor (a ray into mesh triangles, its own
  branch skipped, `raycastSurfaces`); the button next to the magnet also
  turns its local Y axis along the normal (`alignUpTo`).
- A model dropped into the viewport lands on the surface under the cursor or
  on the ground, and on a grid point when the grid is on (`dropPoint`).
- The keys are held, not pressed, so they are constants of the manipulator,
  not menu actions; the button tooltips name them. They become rebindable
  together with the editor key settings.
- A snapped move is one edit in the history, as an unsnapped one.

## External code editor [done]

A code file and a place of an error open in the code editor the person
uses, at the line and column.

- **The setting** (`EditorSettings::codeEditor`, `CodeEditorSetting`; a
  habit of the person, so it is in the editor settings file, not in a
  project): the program and a template of its arguments. The template is
  words separated by spaces, `"..."` keeps spaces inside a word; `{file}`,
  `{line}`, `{column}` and `{project}` are replaced with the place, `{{`
  and `}}` are the braces themselves (`expandCodeEditorArguments`). The
  place is put in after the template is split into words, so a path with
  spaces or quotes stays one argument; a word that is empty after that
  (`{project}` without a project) is dropped, `""` stays an empty
  argument. An unknown placeholder, an unclosed brace or quote and a
  template without `{file}` are errors of the setting, shown under the
  field, never a silent empty string. A line or column that is not named
  is 1.
- **Ready settings** (`codeEditorPresets`) fill the program and the template
  for Visual Studio Code (`{project} --goto {file}:{line}:{column}`), CLion
  (`--line {line} --column {column} {file}`) and Sublime Text
  (`{file}:{line}:{column}`). The program is a name looked up in `PATH`
  (`code`, on Windows `Code.exe`); one installed elsewhere is chosen with
  the file dialog.
- **Opening** (`openInCodeEditor`, the way chosen by `codeEditorOpening`):
  with no program, the system opens the file (`platform::openWithSystem`),
  which knows no line; otherwise the program is started by
  `platform::launchDetached` in the project folder and the editor does not
  wait for it. The arguments go to the process as a list, never through a
  shell; on Windows there is no console window, and batch files (`.bat`,
  `.cmd`) are refused, because `cmd.exe` would parse the arguments by its
  own rules. What fails goes to the log.
- **What opens there**: a click on a place in the log, a double click or
  "Open" on a code file in Files (`isCodeFile`: C++ sources, `.yshader`,
  `.glsl`), "Open" and the error lines in the shader inspector.
- **Edit > Editor settings** (`EditorSettingsPanel`) holds this setting and
  the paths that replace those of the engine SDK for building scripts
  (CMake, the build program, the C and C++ compilers): an empty field shows
  the recorded path, a change applies from the next build. The rows of the
  toolchain come from one table (`kToolchainOverrideFields`) that the
  settings file, the build and the window all read. A change is written to
  the file at once, without the edit history: it is not part of the scene.
- When the Scripts tab comes (see [code editor](code-editor.md)), it is one
  more choice in the same setting.
