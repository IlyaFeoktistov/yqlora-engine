#pragma once

// Иконки из шрифта Lucide (assets/fonts/lucide.ttf, пакет lucide-static 1.54.0).
// Шрифт подмешан к основному, поэтому иконку можно ставить прямо в текст:
// std::string(icons::kFolder) + " Assets". Коды взяты из font/info.json пакета,
// в комментарии - имя иконки на lucide.dev.
namespace yqlora::editor::icons {

// Инструменты окна сцены.
inline constexpr const char* kSelect = "\uE1C3";         // mouse-pointer-2
inline constexpr const char* kMove = "\uE2E5";           // move-3d
inline constexpr const char* kRotate = "\uE2EA";         // rotate-3d
inline constexpr const char* kScale = "\uE2EB";          // scale-3d
inline constexpr const char* kLocal = "\uE061";          // box
inline constexpr const char* kGlobal = "\uE0E8";         // globe
inline constexpr const char* kSnapGrid = "\uE2B5";       // magnet
inline constexpr const char* kAlignToSurface = "\uE44E"; // arrow-up-from-dot
inline constexpr const char* kDropDown = "\uE06D";       // chevron-down
inline constexpr const char* kPick = "\uE345";           // circle-dot: окно выбора ресурса
inline constexpr const char* kShadowCascades = "\uE529"; // layers-3: отладка каскадов теней
inline constexpr const char* kDebugGizmos = "\uE4B3";    // shapes: меню отладочной отрисовки
inline constexpr const char* kShowColliders = "\uE1CB";  // box-select: коллайдеры в окне сцены
inline constexpr const char* kStatistics = "\uE1BF";     // gauge: статистика кадра

// Игра в редакторе.
inline constexpr const char* kPlay = "\uE13C";        // play
inline constexpr const char* kPause = "\uE12E";       // pause
inline constexpr const char* kStop = "\uE167";        // square
inline constexpr const char* kSkipBack = "\uE15F";    // skip-back
inline constexpr const char* kSkipForward = "\uE160"; // skip-forward
inline constexpr const char* kRecord = "\uE345";      // circle-dot
inline constexpr const char* kCurves = "\uE60D";      // chart-spline
inline constexpr const char* kSound = "\uE1AB";       // volume-2
inline constexpr const char* kMuted = "\uE1AC";       // volume-x

// Типы узлов в дереве сцены.
inline constexpr const char* kNode = "\uE345";               // circle-dot
inline constexpr const char* kNode3D = "\uE2FE";             // axis-3d
inline constexpr const char* kCamera3D = "\uE1A5";           // video
inline constexpr const char* kDirectionalLight3D = "\uE178"; // sun
inline constexpr const char* kPointLight3D = "\uE1C2";       // lightbulb
inline constexpr const char* kSpotLight3D = "\uE0D3";        // flashlight
inline constexpr const char* kEnvironment = "\uE216";        // cloud-sun

// Типы компонентов: "Добавить компонент" и заголовки в инспекторе.
inline constexpr const char* kComponent = "\uE257";          // scan
inline constexpr const char* kTimer = "\uE1E0";              // timer
inline constexpr const char* kPrefabPool = "\uE2D0";         // boxes
inline constexpr const char* kMeshRenderer = "\uE524";       // cuboid
inline constexpr const char* kRigidBody = "\uE530";          // weight
inline constexpr const char* kCollider = "\uE1CB";           // box-select
inline constexpr const char* kBoxCollider = "\uE061";        // box
inline constexpr const char* kSphereCollider = "\uE076";     // circle
inline constexpr const char* kCapsuleCollider = "\uE3BD";    // pill
inline constexpr const char* kCylinderCollider = "\uE525";   // cylinder
inline constexpr const char* kConvexCollider = "\uE242";     // gem
inline constexpr const char* kMeshCollider = "\uE192";       // triangle
inline constexpr const char* kCharacter = "\uE21E";          // person-standing
inline constexpr const char* kJoint = "\uE102";              // link
inline constexpr const char* kFixedJoint = "\uE10B";         // lock
inline constexpr const char* kHingeJoint = "\uE3D6";         // door-open
inline constexpr const char* kSliderJoint = "\uE1C6";        // move-horizontal
inline constexpr const char* kDistanceJoint = "\uE14B";      // ruler
inline constexpr const char* kConeJoint = "\uE523";          // cone
inline constexpr const char* kPhysicsChain = "\uE5DA";       // worm
inline constexpr const char* kCloth = "\uE0D1";              // flag
inline constexpr const char* kRope = "\uE4E3";               // cable
inline constexpr const char* kVehicle = "\uE1D5";            // car
inline constexpr const char* kVehicleWheel = "\uE494";       // disc-3
inline constexpr const char* kVehicleController = "\uE4FD";  // car-front
inline constexpr const char* kScript = "\uE093";             // code
inline constexpr const char* kCameraRig = "\uE064";          // camera
inline constexpr const char* kStaticCamera = "\uE57D";       // cctv
inline constexpr const char* kFollowCamera = "\uE1DA";       // locate
inline constexpr const char* kFirstPersonCamera = "\uE0BA";  // eye
inline constexpr const char* kFlyCamera = "\uE676";          // drone
inline constexpr const char* kThirdPersonCamera = "\uE3E7";  // orbit
inline constexpr const char* kPlayerController = "\uE21E";   // person-standing
inline constexpr const char* kPathMover = "\uE53E";          // route
inline constexpr const char* kRotator = "\uE149";            // rotate-cw
inline constexpr const char* kOscillator = "\uE55B";         // audio-waveform
inline constexpr const char* kParticleEmitter = "\uE412";    // sparkles
inline constexpr const char* kPickup = "\uE097";             // coins
inline constexpr const char* kParticleEffectFile = "\uE412"; // sparkles: файл эффекта частиц
inline constexpr const char* kCameraDirector = "\uE0D0";     // film
inline constexpr const char* kAudioSource = "\uE1AB";        // volume-2
inline constexpr const char* kAudioListener = "\uE0F1";      // headphones
inline constexpr const char* kReverbZone = "\uE142";         // radio
inline constexpr const char* kPostProcessVolume = "\uE040";  // aperture
inline constexpr const char* kFogVolume = "\uE214";          // cloud-fog
inline constexpr const char* kWindZone = "\uE1B0";           // wind
inline constexpr const char* kGiVolume = "\uE299";           // sun-dim
inline constexpr const char* kDecal = "\uE302";              // sticker
inline constexpr const char* kSpline = "\uE38B";             // spline
inline constexpr const char* kAmbientZone = "\uE2F5";        // trees
inline constexpr const char* kAcousticProbes = "\uE3B1";     // grip
inline constexpr const char* kImpactSound = "\uE55D";        // drum
inline constexpr const char* kFootstepSounds = "\uE3B9";     // footprints
inline constexpr const char* kAnimationPlayer = "\uE29B";    // clapperboard
inline constexpr const char* kAnimationFile = "\uE0D0";      // film: файл анимации
inline constexpr const char* kMeshSkin = "\uE358";           // bone
inline constexpr const char* kCharacterAnimator = "\uE297";  // accessibility
inline constexpr const char* kTwoBoneIK = "\uE5EB";          // biceps-flexed
inline constexpr const char* kLookAtIK = "\uE536";           // scan-eye
inline constexpr const char* kAimIK = "\uE180";              // target
inline constexpr const char* kChainIK = "\uE4E3";            // cable
inline constexpr const char* kFootIK = "\uE071";             // chevrons-down
inline constexpr const char* kRagdoll = "\uE715";            // bone-fracture
inline constexpr const char* kNavigationRegion = "\uE110";   // map
inline constexpr const char* kNavigationAgent = "\uE53E";    // route
inline constexpr const char* kNavigationSurface = "\uE540";  // signpost
inline constexpr const char* kNavigationLink = "\uE38B";     // spline
inline constexpr const char* kNavigationObstacle = "\uE505"; // traffic-cone
inline constexpr const char* kBehaviorAgent = "\uE3C6";      // brain
inline constexpr const char* kPerception = "\uE0BA";         // eye
inline constexpr const char* kPerceivable = "\uE371";        // scan-face
inline constexpr const char* kBehaviorTreeFile = "\uE425";   // workflow: файл дерева поведения
inline constexpr const char* kBehaviorComposite = "\uE28D";  // git-fork: составной узел дерева
inline constexpr const char* kBehaviorDecorator = "\uE0DC";  // filter: декоратор
inline constexpr const char* kBehaviorLeaf = "\uE2DE";       // leaf: лист
inline constexpr const char* kKey = "\uE2D2";                // diamond: ключ анимации
inline constexpr const char* kInputContext = "\uE0DF";       // gamepad-2
inline constexpr const char* kHealth = "\uE0F2";             // heart
inline constexpr const char* kDamageZone = "\uE0D2";         // flame
inline constexpr const char* kKillZone = "\uE221";           // skull
inline constexpr const char* kRespawner = "\uE148";          // rotate-ccw
inline constexpr const char* kCheckpoint = "\uE0D1";         // flag
inline constexpr const char* kInteractor = "\uE1D7";         // hand
inline constexpr const char* kInteractable = "\uE120";       // mouse-pointer-click
inline constexpr const char* kBlockoutShape = "\uE581";      // brick-wall
inline constexpr const char* kControl = "\uE376";            // rectangle-horizontal
inline constexpr const char* kUiCanvas = "\uE11D";           // monitor
inline constexpr const char* kVBox = "\uE439";               // rows-2
inline constexpr const char* kHBox = "\uE098";               // columns-2
inline constexpr const char* kGrid = "\uE0FF";               // layout-grid
inline constexpr const char* kMargin = "\uE60E";             // square-square
inline constexpr const char* kCenter = "\uE0AC";             // crosshair
inline constexpr const char* kPanel = "\uE167";              // square
inline constexpr const char* kImage = "\uE0F6";              // image
inline constexpr const char* kLabel = "\uE198";              // type
inline constexpr const char* kButton = "\uE1E8";             // pointer
inline constexpr const char* kCheckBox = "\uE16A";           // check-square
inline constexpr const char* kSlider = "\uE29A";             // sliders-horizontal
inline constexpr const char* kProgressBar = "\uE1BF";        // gauge
inline constexpr const char* kLineEdit = "\uE265";           // text-cursor-input
inline constexpr const char* kScroll = "\uE2ED";             // scroll
inline constexpr const char* kUiScreen = "\uE426";           // app-window
inline constexpr const char* kUiScreens = "\uE529";          // layers-3
inline constexpr const char* kMenuActions = "\uE120";        // mouse-pointer-click
inline constexpr const char* kSettingsMenu = "\uE29A";       // sliders-horizontal
inline constexpr const char* kDropdown = "\uE3CF";           // chevron-down-square
inline constexpr const char* kTabs = "\uE435";               // panel-top
inline constexpr const char* kDialog = "\uE117";             // message-square
inline constexpr const char* kInteractionPrompt = "\uE284";  // keyboard

// Инструменты окна сцены: рисование блока и стены блокаута.
inline constexpr const char* kBlockoutBlockTool = "\uE061"; // box
inline constexpr const char* kBlockoutWallTool = "\uE38B";  // spline

// Файлы и действия.
inline constexpr const char* kFolder = "\uE0D7";          // folder
inline constexpr const char* kFolderOpen = "\uE247";      // folder-open
inline constexpr const char* kImport = "\uE334";          // folder-input
inline constexpr const char* kFile = "\uE0C0";            // file
inline constexpr const char* kScene = "\uE29B";           // clapperboard
inline constexpr const char* kPrefab = "\uE129";          // package
inline constexpr const char* kCodeFile = "\uE0C3";        // file-code
inline constexpr const char* kModelFile = "\uE310";       // file-box
inline constexpr const char* kImageFile = "\uE31C";       // file-image
inline constexpr const char* kNoiseFile = "\uE59C";       // blend
inline constexpr const char* kShaderFile = "\uE59C";      // blend
inline constexpr const char* kSkyShader = "\uE179";       // sunrise
inline constexpr const char* kMaterialFile = "\uE1DD";    // palette
inline constexpr const char* kPhysicsMaterial = "\uE581"; // brick-wall
inline constexpr const char* kTerrainFile = "\uE231";     // mountain
inline constexpr const char* kTerrainLayer = "\uE52A";    // layers-2
inline constexpr const char* kFoliage = "\uE2F5";         // trees

// Кисть панели "Растительность".
inline constexpr const char* kFoliagePaint = "\uE2F4"; // tree-pine
inline constexpr const char* kFoliageErase = "\uE050"; // axe

// Кисти панели "Ландшафт".
inline constexpr const char* kTerrainRaise = "\uE1E4";        // arrow-big-up
inline constexpr const char* kTerrainLower = "\uE1E1";        // arrow-big-down
inline constexpr const char* kTerrainSmooth = "\uE283";       // waves
inline constexpr const char* kTerrainFlatten = "\uE1BD";      // equal
inline constexpr const char* kTerrainSetHeight = "\uE14B";    // ruler
inline constexpr const char* kTerrainTerrace = "\uE067";      // chart-column-decreasing
inline constexpr const char* kTerrainThermal = "\uE188";      // thermometer-sun
inline constexpr const char* kTerrainHydraulic = "\uE0B5";    // droplets
inline constexpr const char* kTerrainNoise = "\uE59C";        // blend
inline constexpr const char* kTerrainPaint = "\uE2E7";        // paintbrush
inline constexpr const char* kTerrainCutHoles = "\uE14E";     // scissors
inline constexpr const char* kTerrainFillHoles = "\uE15D";    // shovel
inline constexpr const char* kTerrainPaintDetails = "\uE1EB"; // sprout
inline constexpr const char* kTerrainEraseDetails = "\uE39E"; // wheat

inline constexpr const char* kFontFile = "\uE329";        // file-type
inline constexpr const char* kThemeFile = "\uE59F";       // swatch-book
inline constexpr const char* kTranslationFile = "\uE0FE"; // languages
inline constexpr const char* kColorLutFile = "\uE1DD";    // palette
inline constexpr const char* kAudioFile = "\uE55E";       // file-music
inline constexpr const char* kMesh = "\uE524";            // cuboid
inline constexpr const char* kBuild = "\uE0EC";           // hammer
inline constexpr const char* kMainScene = "\uE176";       // star
inline constexpr const char* kAdd = "\uE13D";             // plus
inline constexpr const char* kAddFolder = "\uE0D9";       // folder-plus
inline constexpr const char* kAddFile = "\uE0C9";         // file-plus
inline constexpr const char* kRefresh = "\uE145";         // refresh-cw
inline constexpr const char* kDelete = "\uE18E";          // trash-2
inline constexpr const char* kRename = "\uE1F9";          // pencil
inline constexpr const char* kSave = "\uE14D";            // save
inline constexpr const char* kSearch = "\uE151";          // search
inline constexpr const char* kClear = "\uE28F";           // eraser
inline constexpr const char* kCopy = "\uE09E";            // copy
inline constexpr const char* kExportArchive = "\uE129";   // package
inline constexpr const char* kImportArchive = "\uE2CC";   // package-open

// Лог: панель и уровни сообщений.
inline constexpr const char* kLog = "\uE45F";     // scroll-text
inline constexpr const char* kInfo = "\uE0F9";    // info
inline constexpr const char* kWarning = "\uE193"; // alert-triangle (triangle-alert)
inline constexpr const char* kError = "\uE084";   // circle-x

} // namespace yqlora::editor::icons
