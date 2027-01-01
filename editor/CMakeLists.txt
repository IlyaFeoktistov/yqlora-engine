# Логика редактора без интерфейса: проекты, сессия, история правок, выделение,
# камера, выбор объектов. ImGui сюда не подключается, поэтому интерфейс в логику не попадёт.
# Шейдеры редактора (сетка, контур выделения) вшиваются в его библиотеку,
# как шейдеры движка в свою.
set(YQLORA_EDITOR_SHADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/background.vert
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/background.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/grid.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/grid.vert
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/grid.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/outline_mask.vert
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/outline_mask.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/outline.frag
)
set(YQLORA_EDITOR_SHADERS_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/EmbeddedEditorShaders.hpp)
set(YQLORA_EDITOR_SHADERS_LIST ${CMAKE_CURRENT_BINARY_DIR}/generated/EmbeddedEditorShaders.cmake)
file(GENERATE OUTPUT ${YQLORA_EDITOR_SHADERS_LIST} CONTENT "set(SHADERS \"${YQLORA_EDITOR_SHADERS}\")\n")
add_custom_command(
    OUTPUT ${YQLORA_EDITOR_SHADERS_HEADER}
    COMMAND ${CMAKE_COMMAND}
        -DOUTPUT=${YQLORA_EDITOR_SHADERS_HEADER}
        -DROOT=${CMAKE_CURRENT_SOURCE_DIR}/shaders
        -DNAMESPACE=yqlora::editor::shaders
        -DLIST=${YQLORA_EDITOR_SHADERS_LIST}
        -P ${PROJECT_SOURCE_DIR}/cmake/EmbedShaders.cmake
    DEPENDS ${YQLORA_EDITOR_SHADERS} ${YQLORA_EDITOR_SHADERS_LIST} ${PROJECT_SOURCE_DIR}/cmake/EmbedShaders.cmake
    COMMENT "Embedding editor shaders"
    VERBATIM
)

add_library(yqlora_editor STATIC
    ${YQLORA_EDITOR_SHADERS_HEADER}
    src/AnimationEditing.cpp
    src/BehaviorEditing.cpp
    src/AnimationTimeline.cpp
    src/ArchiveImport.cpp
    src/BodyChainBuilder.cpp
    src/BlockoutCreation.cpp
    src/CanvasViewport.cpp
    src/BlockoutEditing.cpp
    src/ModelExport.cpp
    src/ChainBuilder.cpp
    src/ClothEditing.cpp
    src/RopeBuilder.cpp
    src/VehicleBuilder.cpp
    src/ColliderEditing.cpp
    src/ComponentSetup.cpp
    src/ComponentSnapshot.cpp
    src/CameraPreview.cpp
    src/CodeEditor.cpp
    src/EditorCamera.cpp
    src/JointEditing.cpp
    src/Picking.cpp
    src/PointPick.cpp
    src/GuideLink.cpp
    src/PropertyHelp.cpp
    src/ScriptComment.cpp
    src/TypeCatalog.cpp
    src/TypeTexts.cpp
    src/PropertyValues.cpp
    src/PostProcessEditing.cpp
    src/DecalEditing.cpp
    src/MeshCreation.cpp
    src/SplineEditing.cpp
    src/TerrainBrushes.cpp
    src/TerrainErosion.cpp
    src/TerrainImages.cpp
    src/TerrainEditing.cpp
    src/FoliageEditing.cpp
    src/CurveEditing.cpp
    src/ParticleEffectEditing.cpp
    src/ParticlePreview.cpp
    src/EditorSession.cpp
    src/EditorSettings.cpp
    src/EventTargets.cpp
    src/ExecutableIcon.cpp
    src/GameBuild.cpp
    src/GameLibrary.cpp
    src/Inspection.cpp
    src/LayerUsage.cpp
    src/ResourceEditing.cpp
    src/NoiseTextureEditing.cpp
    src/NavigationBaking.cpp
    src/ProbeBaking.cpp
    src/ImpostorBaking.cpp
    src/AudioClipInspection.cpp
    src/AudioGizmoLines.cpp
    src/ShapeGizmoLines.cpp
    src/AudioBusTree.cpp
    src/MaterialPreview.cpp
    src/PlayMode.cpp
    src/ReferenceFields.cpp
    src/ResourceChoices.cpp
    src/ModelInspection.cpp
    src/ResourceInspection.cpp
    src/TextureInspection.cpp
    src/UiEditing.cpp
    src/FontInspection.cpp
    src/ViewportProjection.cpp
    src/PrefabEditing.cpp
    src/PreviewLighting.cpp
    src/ResourceLabel.cpp
    src/SceneDocument.cpp
    src/SceneEditing.cpp
    src/ShapeHandles.cpp
    src/Snapping.cpp
    src/SettingsCommands.cpp
    src/SettingsEditing.cpp
    src/NewScene.cpp
    src/ProjectSetup.cpp
    src/ProjectArchive.cpp
    src/ProjectFiles.cpp
    src/ProjectList.cpp
    src/ProjectManager.cpp
    src/SceneCommands.cpp
    src/EditHistory.cpp
    src/LogBuffer.cpp
    src/CompilerDiagnostics.cpp
    src/ScriptToolchain.cpp
    src/ScriptBuild.cpp
    src/ModuleCopies.cpp
    src/render/EditorShaders.cpp
    src/render/BackgroundPass.cpp
    src/render/GridPass.cpp
    src/render/OutlinePass.cpp
)
add_library(yqlora::editor ALIAS yqlora_editor)

target_include_directories(yqlora_editor PUBLIC include PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
# Редактор разбирает исходники проекта и компилирует шейдеры: библиотека импорта.
target_link_libraries(yqlora_editor
    PUBLIC yqlora::internal yqlora::import
    PRIVATE nlohmann_json::nlohmann_json miniz xxhash_headers
)
yqlora_set_warnings(yqlora_editor)
# Сборка игры копирует проигрыватель, библиотеку движка и Steam Audio из
# папки редактора: имена их файлов на этой системе и у этого компилятора
# знает только CMake.
target_compile_definitions(yqlora_editor PRIVATE
    YQLORA_PLAYER_FILE="$<TARGET_FILE_NAME:yqlora_player>"
    YQLORA_ENGINE_LIBRARY_FILE="$<TARGET_FILE_NAME:yqlora>"
    YQLORA_STEAM_AUDIO_FILE="${YQLORA_STEAM_AUDIO_FILE}"
)

# Интерфейс редактора на ImGui: панели, диалоги, гизмо, тема. Только вызывает
# логику выше. Программа с main лежит в apps/editor.
add_library(yqlora_editor_ui STATIC
    ui/src/EditorApp.cpp
    ui/src/core/Actions.cpp
    ui/src/core/DefaultLayout.cpp
    ui/src/core/EditorPanel.cpp
    ui/src/core/EditorActions.cpp
    ui/src/core/EditorHost.cpp
    ui/src/dialogs/TypePickerDialog.cpp
    ui/src/dialogs/BodyChainDialog.cpp
    ui/src/gizmos/ClothGizmo.cpp
    ui/src/dialogs/RopeDialog.cpp
    ui/src/dialogs/VehicleDialog.cpp
    ui/src/dialogs/ChainDialog.cpp
    ui/src/dialogs/GameBuildDialog.cpp
    ui/src/dialogs/ImportArchiveDialog.cpp
    ui/src/dialogs/UnsavedChangesDialog.cpp
    ui/src/gizmos/AxisGizmo.cpp
    ui/src/gizmos/CameraGizmo.cpp
    ui/src/gizmos/GizmoDrawing.cpp
    ui/src/gizmos/GizmoLayer.cpp
    ui/src/gizmos/ColliderGizmo.cpp
    ui/src/gizmos/JointGizmo.cpp
    ui/src/gizmos/VehicleGizmo.cpp
    ui/src/gizmos/LightGizmo.cpp
    ui/src/gizmos/AudioGizmo.cpp
    ui/src/gizmos/VolumeGizmo.cpp
    ui/src/gizmos/WindGizmo.cpp
    ui/src/gizmos/BlockoutGizmo.cpp
    ui/src/gizmos/SplineGizmo.cpp
    ui/src/gizmos/BlockoutToolGizmo.cpp
    ui/src/gizmos/TerrainBrushGizmo.cpp
    ui/src/gizmos/FoliageBrushGizmo.cpp
    ui/src/gizmos/InteractionGizmo.cpp
    ui/src/gizmos/MotionGizmo.cpp
    ui/src/gizmos/ParticleGizmo.cpp
    ui/src/gizmos/PointPickGizmo.cpp
    ui/src/gizmos/GridGizmo.cpp
    ui/src/gizmos/ManipulatorGizmo.cpp
    ui/src/gizmos/SelectionGizmo.cpp
    ui/src/inspectors/MaterialInspector.cpp
    ui/src/inspectors/ParticleEffectInspector.cpp
    ui/src/inspectors/TranslationInspector.cpp
    ui/src/inspectors/ThemeInspector.cpp
    ui/src/inspectors/ModelInspector.cpp
    ui/src/inspectors/RecordResourceInspector.cpp
    ui/src/inspectors/TerrainInspector.cpp
    ui/src/inspectors/FoliageInspector.cpp
    ui/src/inspectors/ResourceKindInspector.cpp
    ui/src/inspectors/ShaderInspector.cpp
    ui/src/inspectors/TextureInspector.cpp
    ui/src/inspectors/NoiseInspectors.cpp
    ui/src/inspectors/AudioClipInspector.cpp
    ui/src/inspectors/FontInspector.cpp
    ui/src/menu/MainMenu.cpp
    ui/src/panels/FileSystemPanel.cpp
    ui/src/panels/GamePanel.cpp
    ui/src/panels/InspectorPanel.cpp
    ui/src/panels/AnimationPanel.cpp
    ui/src/panels/BehaviorTreePanel.cpp
    ui/src/panels/LogPanel.cpp
    ui/src/panels/TerrainPanel.cpp
    ui/src/panels/FoliagePanel.cpp
    ui/src/panels/ProfilerPanel.cpp
    ui/src/panels/ProjectManagerPanel.cpp
    ui/src/panels/ProjectSettingsPanel.cpp
    ui/src/panels/AudioBusTreeView.cpp
    ui/src/panels/EditorSettingsPanel.cpp
    ui/src/panels/ResourceInspector.cpp
    ui/src/panels/SceneTreePanel.cpp
    ui/src/panels/UiCanvasView.cpp
    ui/src/panels/ViewportPanel.cpp
    ui/src/style/TypeIcons.cpp
    ui/src/style/ResourceIcons.cpp
    ui/src/style/Theme.cpp
    ui/src/widgets/Checkbox.cpp
    ui/src/widgets/CurveFields.cpp
    ui/src/widgets/ChoiceFields.cpp
    ui/src/widgets/EventTargetsField.cpp
    ui/src/widgets/IconButton.cpp
    ui/src/widgets/InputControlField.cpp
    ui/src/widgets/LayerFields.cpp
    ui/src/widgets/NameDialog.cpp
    ui/src/widgets/NumberFields.cpp
    ui/src/widgets/PingFlash.cpp
    ui/src/widgets/DebugChannelsMenu.cpp
    ui/src/widgets/PlayFrame.cpp
    ui/src/widgets/PropertyContext.cpp
    ui/src/widgets/PropertyEditor.cpp
    ui/src/widgets/PropertyTable.cpp
    ui/src/widgets/HelpTooltip.cpp
    ui/src/widgets/ReferenceButton.cpp
    ui/src/widgets/ReleaseClick.cpp
    ui/src/widgets/ReferenceField.cpp
    ui/src/widgets/RenderView.cpp
    ui/src/widgets/ResourceField.cpp
    ui/src/widgets/DragDrop.cpp
    ui/src/widgets/TitleBarButton.cpp
    ui/src/widgets/WorldPointField.cpp
)
add_library(yqlora::editor_ui ALIAS yqlora_editor_ui)

target_include_directories(yqlora_editor_ui PUBLIC ui/include)
target_link_libraries(yqlora_editor_ui
    PUBLIC yqlora::editor
    PRIVATE nlohmann_json::nlohmann_json
)
yqlora_set_warnings(yqlora_editor_ui)
