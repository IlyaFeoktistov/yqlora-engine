# Библиотека движка yqlora (.so или .dll): ядро, Application, рендереры,
# ImGui. Её подключают редактор, запуск игры и dll со скриптами, так что
# состояние движка (лог, локализация, контекст ImGui) у всех одно.

# Заголовки и настройки для кода, который собирается внутрь библиотеки:
# сам движок и статические бэкенды.
add_library(yqlora_engine_code INTERFACE)
target_include_directories(yqlora_engine_code INTERFACE include internal)
target_link_libraries(yqlora_engine_code INTERFACE glm::glm imgui_headers)
target_compile_definitions(yqlora_engine_code INTERFACE
    ${YQLORA_PUBLIC_DEFINITIONS}
    YQLORA_BUILDING_ENGINE
    "IMGUI_API=${YQLORA_DLL_EXPORT}"
)

# Шейдеры движка лежат файлами в shaders/ и вшиваются в библиотеку при сборке.
set(YQLORA_ENGINE_SHADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/atmosphere.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/brdf.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/color.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/noise.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/wind.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/zone.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/cube.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/exposure.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/harmonics.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/instance.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/shadows.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/lighting.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/output.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/particles.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/sky.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/standard.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/uniforms.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/vertex.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/velocity.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/post.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/occlusion.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/fog_grid.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/fog.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/clouds.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/cloud_shadow.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/gi.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/screen_gi.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/toon.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/decal.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/decals.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/terrain.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/yqlora/impostor.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/standard.yshader
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/error.yshader
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/physical_sky.yshader
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/panoramic_sky.yshader
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/gradient_sky.yshader
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/blockout.yshader
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/toon.yshader
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/decal.yshader
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/terrain.yshader
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/impostor.yshader
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/particle_unlit.yshader
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/particle_lit.yshader
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/atmosphere/march.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/atmosphere/transmittance.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/atmosphere/multiple_scattering.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/atmosphere/sky_view.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/atmosphere/aerial_perspective.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/environment/harmonics.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/environment/prefilter.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/shadow/depth.vert
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/shadow/depth.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/environment/brdf.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/output.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/fullscreen.vert
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/debug/line.vert
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/debug/line.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui/ui.vert
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui/ui.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/upscale/upscale.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/upscale/easu.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/upscale/rcas.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/downsample.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/luminance.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/adapt.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/upsample.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/taa.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/fxaa.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/dof.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/dof_coc.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/dof_blur.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/dof_composite.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/motion_blur.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/motion_tile.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/motion_neighbors.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/motion_blur.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/look.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/outline.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/flare.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/shafts.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/gtao.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/gtao.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/gtao_denoise.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/fog.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/fog_inject.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/fog_integrate.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/cloud_noise.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/clouds_resolve.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/gi_integrate.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/ssgi.glsl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/ssgi_trace.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/ssgi_denoise.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/surface_distance.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/post/copy.frag
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/terrain/layer.frag
)
# Шейдеры библиотек вшиваются под путями рядом с шейдерами движка: заголовки
# FSR 1 шейдеры подключают как <ffx/...>, шумы FastNoiseLite - через
# <yqlora/noise.glsl>.
set(YQLORA_FASTNOISELITE_GLSL ${fastnoiselite_SOURCE_DIR}/GLSL/FastNoiseLite.glsl)
set(YQLORA_LIBRARY_SHADERS
    "include/ffx/ffx_a.h|${YQLORA_FFX_FSR_DIR}/ffx-fsr/ffx_a.h"
    "include/ffx/ffx_fsr1.h|${YQLORA_FFX_FSR_DIR}/ffx-fsr/ffx_fsr1.h"
    "include/yqlora/FastNoiseLite.glsl|${YQLORA_FASTNOISELITE_GLSL}"
)
set(YQLORA_LIBRARY_SHADER_FILES
    ${YQLORA_FFX_FSR_DIR}/ffx-fsr/ffx_a.h
    ${YQLORA_FFX_FSR_DIR}/ffx-fsr/ffx_fsr1.h
    ${YQLORA_FASTNOISELITE_GLSL}
)
set(YQLORA_ENGINE_SHADERS_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/EmbeddedShaders.hpp)
# У чужих - путь и файл через ">": "|" в списке пар занят под их разделитель.
string(REPLACE "|" ">" YQLORA_LIBRARY_SHADERS_PAIRS "${YQLORA_LIBRARY_SHADERS}")
set(YQLORA_ENGINE_SHADERS_LIST ${CMAKE_CURRENT_BINARY_DIR}/generated/EmbeddedShaders.cmake)
file(GENERATE OUTPUT ${YQLORA_ENGINE_SHADERS_LIST} CONTENT
    "set(SHADERS \"${YQLORA_ENGINE_SHADERS}\")\nset(NAMED_SHADERS \"${YQLORA_LIBRARY_SHADERS_PAIRS}\")\n")
add_custom_command(
    OUTPUT ${YQLORA_ENGINE_SHADERS_HEADER}
    COMMAND ${CMAKE_COMMAND}
        -DOUTPUT=${YQLORA_ENGINE_SHADERS_HEADER}
        -DROOT=${CMAKE_CURRENT_SOURCE_DIR}/shaders
        -DNAMESPACE=yqlora::shaders
        -DLIST=${YQLORA_ENGINE_SHADERS_LIST}
        -P ${PROJECT_SOURCE_DIR}/cmake/EmbedShaders.cmake
    DEPENDS ${YQLORA_ENGINE_SHADERS} ${YQLORA_LIBRARY_SHADER_FILES} ${YQLORA_ENGINE_SHADERS_LIST}
        ${PROJECT_SOURCE_DIR}/cmake/EmbedShaders.cmake
    COMMENT "Embedding engine shaders"
    VERBATIM
)

# Шрифт по умолчанию интерфейса игрока (builtin::kDefaultFont) вшит в библиотеку.
set(YQLORA_DEFAULT_FONT ${PROJECT_SOURCE_DIR}/assets/fonts/NotoSans-Regular.ttf)
set(YQLORA_DEFAULT_FONT_HEADER ${CMAKE_CURRENT_BINARY_DIR}/generated/EmbeddedFont.hpp)
add_custom_command(
    OUTPUT ${YQLORA_DEFAULT_FONT_HEADER}
    COMMAND ${CMAKE_COMMAND}
        -DINPUT=${YQLORA_DEFAULT_FONT}
        -DOUTPUT=${YQLORA_DEFAULT_FONT_HEADER}
        -DNAME=kDefaultFontBytes
        -DNAMESPACE=yqlora::fonts
        -P ${PROJECT_SOURCE_DIR}/cmake/EmbedBinary.cmake
    DEPENDS ${YQLORA_DEFAULT_FONT} ${PROJECT_SOURCE_DIR}/cmake/EmbedBinary.cmake
    COMMENT "Embedding the default font"
    VERBATIM
)

add_library(yqlora SHARED
    ${YQLORA_ENGINE_SHADERS_HEADER}
    ${YQLORA_DEFAULT_FONT_HEADER}
    src/blockout/BlockoutMeshes.cpp
    src/blockout/BlockoutShape.cpp
    src/blockout/BlockoutTypes.cpp
    src/camera/CameraDirector.cpp
    src/camera/CameraPose.cpp
    src/camera/CameraRig.cpp
    src/camera/CameraSystem.cpp
    src/camera/CameraTypes.cpp
    src/camera/FirstPersonCamera.cpp
    src/camera/FlyCamera.cpp
    src/camera/FollowCamera.cpp
    src/camera/LookCamera.cpp
    src/camera/StaticCamera.cpp
    src/camera/ThirdPersonCamera.cpp
    src/gameplay/Checkpoint.cpp
    src/gameplay/DamageZone.cpp
    src/gameplay/GameplayTypes.cpp
    src/gameplay/Health.cpp
    src/gameplay/Interactable.cpp
    src/gameplay/Interactor.cpp
    src/gameplay/KillZone.cpp
    src/gameplay/Oscillator.cpp
    src/gameplay/PathMover.cpp
    src/gameplay/Pickup.cpp
    src/gameplay/PlayerController.cpp
    src/gameplay/VehicleController.cpp
    src/gameplay/Respawner.cpp
    src/gameplay/Rotator.cpp
    src/gameplay/TriggerWatch.cpp
    src/core/Application.cpp
    src/core/AppPaths.cpp
    src/core/EngineServices.cpp
    src/core/Display.cpp
    src/core/SaveData.cpp
    src/core/PlayerChoices.cpp
    src/core/EngineTypes.cpp
    src/core/FileFormat.cpp
    src/core/FrameClock.cpp
    src/core/FrameLoop.cpp
    src/core/Log.cpp
    src/core/Text.cpp
    src/core/Settings.cpp
    src/core/Version.cpp
    src/core/WorkerPool.cpp
    src/debug/DebugDraw.cpp
    src/debug/DebugLines.cpp
    src/debug/DebugTypes.cpp
    src/debug/DebugSettings.cpp
    src/debug/FrameStats.cpp
    src/debug/ProfileTable.cpp
    src/debug/StatsReport.cpp
    src/debug/Profiler.cpp
    src/debug/StatsOverlay.cpp
    src/i18n/Language.cpp
    src/i18n/Localization.cpp
    src/i18n/GameLanguage.cpp
    src/i18n/TranslationFile.cpp
    src/platform/FileDialogs.cpp
    src/platform/Files.cpp
    src/platform/Gamepads.cpp
    src/platform/MappedFile.cpp
    src/platform/Platform.cpp
    src/platform/Window.cpp
    src/platform/InputFeeder.cpp
    src/platform/MouseWrap.cpp
    src/platform/SharedLibrary.cpp
    src/platform/Process.cpp
    src/resource/EngineLoaders.cpp
    src/model/ModelCooked.cpp
    src/material/MaterialLoader.cpp
    src/physics/PhysicsMaterialLoader.cpp
    src/model/ModelPrefab.cpp
    src/scene/SceneFileLoader.cpp
    src/input/Input.cpp
    src/input/InputControl.cpp
    src/input/InputContext.cpp
    src/input/InputContexts.cpp
    src/input/InputSettings.cpp
    src/input/InputBindings.cpp
    src/input/InputTypes.cpp
    src/audio/AcousticMaterial.cpp
    src/audio/AcousticProbeData.cpp
    src/audio/AcousticProbes.cpp
    src/audio/AcousticScene.cpp
    src/audio/AcousticSimulation.cpp
    src/audio/Acoustics.cpp
    src/audio/AmbientZone.cpp
    src/audio/AudioBus.cpp
    src/audio/AudioChoice.cpp
    src/audio/AudioClip.cpp
    src/audio/AudioClipLoader.cpp
    src/audio/AudioClipReader.cpp
    src/audio/AudioDelayLine.cpp
    src/audio/AudioEffectNode.cpp
    src/audio/AudioListener.cpp
    src/audio/AudioMixer.cpp
    src/audio/AudioOcclusion.cpp
    src/audio/AudioPlacement.cpp
    src/audio/AudioReverbNode.cpp
    src/audio/AudioSettings.cpp
    src/audio/AudioSource.cpp
    src/audio/AudioSpatial.cpp
    src/audio/AudioSpatialNode.cpp
    src/audio/AudioVoice.cpp
    src/audio/ProbeBake.cpp
    src/audio/ReverbZone.cpp
    src/audio/SpatialSound.cpp
    src/audio/AudioRuntime.cpp
    src/audio/AudioTypes.cpp
    src/audio/AudioWorld.cpp
    src/audio/Decibels.cpp
    src/audio/FootstepSounds.cpp
    src/audio/ImpactSound.cpp
    src/audio/SurfaceSound.cpp
    src/audio/Miniaudio.cpp
    src/math/Curve.cpp
    src/math/Euler.cpp
    src/math/Gradient.cpp
    src/math/Noise.cpp
    src/noise/NoiseFile.cpp
    src/noise/NoiseResource.cpp
    src/noise/NoiseTexture.cpp
    src/wind/WindSystem.cpp
    src/render/ExtractWind.cpp
    src/wind/WindTypes.cpp
    src/wind/WindZone.cpp
    src/math/Pose.cpp
    src/math/Random.cpp
    src/math/Triangle.cpp
    src/animation/Animation.cpp
    src/animation/AnimationBinding.cpp
    src/animation/AnimationCooked.cpp
    src/animation/AnimationFile.cpp
    src/animation/AnimationPlayer.cpp
    src/animation/AnimationPose.cpp
    src/animation/AnimationTypes.cpp
    src/animation/CharacterAnimator.cpp
    src/animation/InverseKinematics.cpp
    src/animation/Ragdoll.cpp
    src/animation/RagdollControl.cpp
    src/animation/TrackSampler.cpp
    src/particles/MeshSurfaces.cpp
    src/ai/AiSettings.cpp
    src/ai/AiTypes.cpp
    src/ai/AiWorld.cpp
    src/ai/BehaviorAgent.cpp
    src/ai/BehaviorLeaves.cpp
    src/ai/BehaviorNode.cpp
    src/ai/BehaviorNodes.cpp
    src/ai/BehaviorSystem.cpp
    src/ai/BehaviorTree.cpp
    src/ai/BehaviorTreeFile.cpp
    src/ai/Blackboard.cpp
    src/ai/Perception.cpp
    src/navigation/NavigationAgent.cpp
    src/navigation/NavigationLink3D.cpp
    src/navigation/NavigationMeshData.cpp
    src/navigation/NavigationObstacle.cpp
    src/navigation/NavigationRegion3D.cpp
    src/navigation/NavigationSettings.cpp
    src/navigation/NavigationTypes.cpp
    src/navigation/NavigationWorld.cpp
    src/particles/ParticleBuffer.cpp
    src/particles/ParticleCollision.cpp
    src/particles/ParticleEffect.cpp
    src/particles/ParticleEffectFile.cpp
    src/particles/ParticleEmission.cpp
    src/particles/ParticleEmitter.cpp
    src/particles/ParticleModuleTypes.cpp
    src/particles/ParticleOverLifetime.cpp
    src/particles/ParticleNoise.cpp
    src/particles/ParticleShapes.cpp
    src/particles/ParticleSimulation.cpp
    src/particles/ParticleStart.cpp
    src/particles/ParticleSystem.cpp
    src/particles/ParticleTypes.cpp
    src/particles/ParticleValues.cpp
    src/scene/ExecutionOrder.cpp
    src/scene/ExecutionOrderSettings.cpp
    src/scene/Event.cpp
    src/scene/GameTime.cpp
    src/scene/LayerSettings.cpp
    src/scene/MissingComponent.cpp
    src/scene/Node.cpp
    src/scene/NodeTree.cpp
    src/scene/Component.cpp
    src/scene/ComponentIndex.cpp
    src/scene/NodeIndex.cpp
    src/scene/ObjectId.cpp
    src/scene/ComponentLifecycle.cpp
    src/scene/Transform3D.cpp
    src/scene/Node3D.cpp
    src/scene/PhaseList.cpp
    src/scene/PrefabBases.cpp
    src/scene/PrefabExpansion.cpp
    src/scene/PrefabPool.cpp
    src/scene/Scene.cpp
    src/scene/SceneSystem.cpp
    src/scene/SceneSystems.cpp
    src/scene/SceneReferences.cpp
    src/scene/ScenePreload.cpp
    src/scene/SceneRequests.cpp
    src/scene/SceneCooked.cpp
    src/scene/TransformSystem3D.cpp
    src/scene/TreeChangeQueue.cpp
    src/scene/SceneSerializer.cpp
    src/scene/SceneTypes.cpp
    src/scene/TimeSettings.cpp
    src/scene/Timer.cpp
    src/scene/TimerSystem.cpp
    src/scene/UnknownProperties.cpp
    src/scene/ZoneShape.cpp
    src/text/FontCache.cpp
    src/text/FontFace.cpp
    src/text/FontLoader.cpp
    src/text/GlyphAtlas.cpp
    src/text/TextLayout.cpp
    src/text/TextMarkup.cpp
    src/ui/BoxContainer.cpp
    src/ui/Button.cpp
    src/ui/CheckBox.cpp
    src/ui/BuiltinSprites.cpp
    src/ui/Center.cpp
    src/ui/Control.cpp
    src/ui/Dialog.cpp
    src/ui/Dropdown.cpp
    src/ui/Grid.cpp
    src/ui/Image.cpp
    src/ui/InteractionPrompt.cpp
    src/ui/Label.cpp
    src/ui/LineEdit.cpp
    src/ui/Margin.cpp
    src/ui/Panel.cpp
    src/ui/ProgressBar.cpp
    src/ui/RectTransform.cpp
    src/ui/RowLayout.cpp
    src/ui/Scroll.cpp
    src/ui/Slider.cpp
    src/ui/Tabs.cpp
    src/ui/TextBlock.cpp
    src/ui/Theme.cpp
    src/ui/ThemeFile.cpp
    src/ui/UiCanvas.cpp
    src/ui/UiDrawList.cpp
    src/ui/UiDrawing.cpp
    src/ui/UiInputSystem.cpp
    src/ui/UiScreens.cpp
    src/ui/UiStyle.cpp
    src/ui/UiSystem.cpp
    src/ui/UiTextures.cpp
    src/ui/MenuActions.cpp
    src/ui/SettingsMenu.cpp
    src/ui/UiTypes.cpp
    src/project/GeneralSettings.cpp
    src/project/Project.cpp
    src/project/ProjectSettings.cpp
    src/project/ProjectTypes.cpp
    src/project/ProjectUpgrade.cpp
    src/project/SettingsSection.cpp
    src/reflection/ComponentLookup.cpp
    src/reflection/ObjectAccess.cpp
    src/reflection/ComponentRules.cpp
    src/reflection/Method.cpp
    src/reflection/Property.cpp
    src/reflection/PropertyBlend.cpp
    src/reflection/PropertyJson.cpp
    src/reflection/TypeBuilder.cpp
    src/reflection/TypeInfo.cpp
    src/reflection/TypeRegistry.cpp
    src/render/AtmospherePass.cpp
    src/render/Camera3D.cpp
    src/render/DebugLinePass.cpp
    src/render/DirectionalLight3D.cpp
    src/render/Light3D.cpp
    src/render/Environment.cpp
    src/render/OutputPass.cpp
    src/render/UiPass.cpp
    src/render/UpscalePass.cpp
    src/render/PointLight3D.cpp
    src/render/PostProcess.cpp
    src/render/PostProcessSystem.cpp
    src/render/ExposurePass.cpp
    src/render/DownsamplePass.cpp
    src/render/DrawBatches.cpp
    src/render/ImpostorData.cpp
    src/render/ImpostorBaker.cpp
    src/render/ImpostorIndex.cpp
    src/render/FullscreenProgram.cpp
    src/render/BloomPass.cpp
    src/render/MotionHistory.cpp
    src/render/DepthPrepass.cpp
    src/render/ErrorMaterial.cpp
    src/render/AmbientOcclusionPass.cpp
    src/render/VolumetricFogPass.cpp
    src/render/ExtractFogVolumes.cpp
    src/render/CloudsPass.cpp
    src/render/ExtractGi.cpp
    src/render/ExtractDecals.cpp
    src/render/ExtractTerrains.cpp
    src/splines/Spline.cpp
    src/splines/SplineMesh.cpp
    src/splines/SplineScatter.cpp
    src/splines/SplineTypes.cpp
    src/terrain/Terrain.cpp
    src/terrain/TerrainDetails.cpp
    src/terrain/TerrainCollider.cpp
    src/terrain/TerrainData.cpp
    src/terrain/TerrainEditing.cpp
    src/terrain/TerrainLayerFile.cpp
    src/terrain/TerrainLod.cpp
    src/terrain/TerrainSurface.cpp
    src/terrain/TerrainTypes.cpp
    src/foliage/Foliage.cpp
    src/foliage/FoliageFile.cpp
    src/foliage/FoliageSystem.cpp
    src/foliage/ExtractFoliage.cpp
    src/render/DecalAtlas.cpp
    src/render/DecalTable.cpp
    src/render/DecalGrid.cpp
    src/render/DecalSystem.cpp
    src/render/TerrainLayerAtlas.cpp
    src/render/TerrainPass.cpp
    src/render/GiPass.cpp
    src/render/ScreenGiPass.cpp
    src/render/TaaPass.cpp
    src/render/DofPass.cpp
    src/render/MotionBlurPass.cpp
    src/render/LookPass.cpp
    src/render/OutlineEffectPass.cpp
    src/render/LensPass.cpp
    src/render/PostEffectPass.cpp
    src/render/HistoryTextures.cpp
    src/render/EngineBindings.cpp
    src/render/EngineUniforms.cpp
    src/render/EnvironmentLighting.cpp
    src/render/ResourceUses.cpp
    src/render/ShadowCascades.cpp
    src/render/ShadowPass.cpp
    src/render/SkyPass.cpp
    src/render/SpotLight3D.cpp
    src/render/ExtractDebugLines.cpp
    src/render/ExtractUi.cpp
    src/render/ExtractDrawItems.cpp
    src/render/ExtractParticles.cpp
    src/render/ExtractEnvironment.cpp
    src/render/ExtractLights.cpp
    src/render/ExtractShadows.cpp
    src/render/ExtractViews.cpp
    src/render/FrameBuilder.cpp
    src/render/FrameMaterials.cpp
    src/render/GpuMaterial.cpp
    src/render/GpuMesh.cpp
    src/render/GpuTexture.cpp
    src/render/MaterialBinding.cpp
    src/render/MaterialBlock.cpp
    src/render/PipelineCache.cpp
    src/render/GraphicsBackend.cpp
    src/render/MeshPass.cpp
    src/render/ParticlePass.cpp
    src/render/Prepare.cpp
    src/render/RenderGraph.cpp
    src/render/Renderer.cpp
    src/render/RenderTarget.cpp
    src/render/SceneRenderer.cpp
    src/render/TextureData.cpp
    src/render/TextureSampler.cpp
    src/render/GraphicsSettings.cpp
    src/render/GraphicsChoice.cpp
    src/render/BufferRing.cpp
    src/render/BuiltinMeshes.cpp
    src/material/MaterialCooked.cpp
    src/material/MaterialData.cpp
    src/material/MaterialFile.cpp
    src/material/MaterialOverrides.cpp
    src/material/SharedMaterial.cpp
    src/render/BuiltinTextures.cpp
    src/render/LensTextures.cpp
    src/render/ColorLut.cpp
    src/render/ColorGrading.cpp
    src/render/MeshRenderer.cpp
    src/render/RuntimeMeshes.cpp
    src/render/MeshData.cpp
    src/render/MeshLevels.cpp
    src/render/PrimitiveMeshes.cpp
    src/render/RenderSystem.cpp
    src/render/EnginePrograms.cpp
    src/render/MeshCooked.cpp
    src/render/SkinCooked.cpp
    src/render/RenderTypes.cpp
    src/render/TextureCooked.cpp
    src/physics/BoxCollider.cpp
    src/physics/CapsuleCollider.cpp
    src/physics/CharacterController.cpp
    src/physics/CharacterControllerControl.cpp
    src/physics/Cloth.cpp
    src/physics/ClothBindingCache.cpp
    src/physics/ClothLevels.cpp
    src/physics/ClothMesh.cpp
    src/physics/ClothPlan.cpp
    src/physics/ColliderMeshSource.cpp
    src/physics/ColliderShape.cpp
    src/physics/ConvexCollider.cpp
    src/physics/MeshCollider.cpp
    src/physics/MeshShapeCache.cpp
    src/physics/Collider.cpp
    src/physics/CollisionIgnores.cpp
    src/physics/CylinderCollider.cpp
    src/physics/Joint.cpp
    src/physics/JointDefinition.cpp
    src/physics/JointControl.cpp
    src/physics/JoltBodyMass.cpp
    src/physics/JoltContacts.cpp
    src/physics/JoltLayers.cpp
    src/physics/JoltMaterials.cpp
    src/physics/JoltShapes.cpp
    src/physics/JoltTerrain.cpp
    src/physics/PhysicsBodies.cpp
    src/physics/PhysicsChain.cpp
    src/physics/PhysicsChainControl.cpp
    src/physics/PhysicsChains.cpp
    src/physics/PhysicsSoftBodies.cpp
    src/physics/Rope.cpp
    src/physics/RopeMesh.cpp
    src/physics/RopePlan.cpp
    src/physics/SoftBody.cpp
    src/physics/SoftBodyControl.cpp
    src/physics/SoftBodyPlan.cpp
    src/physics/PhysicsFoliage.cpp
    src/physics/PhysicsCharacters.cpp
    src/physics/PhysicsJoints.cpp
    src/physics/PhysicsVehicles.cpp
    src/physics/Vehicle.cpp
    src/physics/PhysicsDebug.cpp
    src/physics/PhysicsQueryDebug.cpp
    src/physics/PhysicsContacts.cpp
    src/physics/RigidBody.cpp
    src/physics/SphereCollider.cpp
    src/physics/JoltSetup.cpp
    src/physics/LayerCollisionMatrix.cpp
    src/physics/PhysicsLayers.cpp
    src/physics/PhysicsMaterialData.cpp
    src/physics/PhysicsMaterialCache.cpp
    src/physics/PhysicsMaterialFile.cpp
    src/physics/PhysicsRuntime.cpp
    src/physics/PhysicsSettings.cpp
    src/physics/PhysicsTypes.cpp
    src/physics/PhysicsQueries.cpp
    src/physics/PhysicsRagdolls.cpp
    src/physics/PhysicsWorld.cpp
    src/physics/PhysicsWorldQueries.cpp
    src/physics/RigidBodyControl.cpp
    src/rhi/Pipeline.cpp
    src/resource/BuiltinResourceTable.cpp
    src/resource/ByteStream.cpp
    src/resource/CookedFormat.cpp
    src/resource/ImportCache.cpp
    src/resource/Package.cpp
    src/resource/ResourceSource.cpp
    src/resource/ResourceCache.cpp
    src/resource/SourceFormats.cpp
    src/resource/ResourceDatabase.cpp
    src/resource/ResourceMeta.cpp
    src/resource/ResourceReferences.cpp
    src/resource/ResourceLoader.cpp
    src/runtime/GameRuntime.cpp
    src/runtime/Player.cpp
    src/runtime/Splash.cpp
    src/shader/BuiltinShaders.cpp
    src/shader/EngineShaders.cpp
    src/shader/ShaderCooked.cpp
    src/shader/EngineShaderPack.cpp
    src/shader/ShaderData.cpp
    src/shader/UniformLayout.cpp
    src/scripting/GameModule.cpp
    src/scripting/ModuleRegistrar.cpp
    src/scripting/Script.cpp
    src/scripting/ScriptingTypes.cpp
    src/ui/UiLayer.cpp
)
add_library(yqlora::yqlora ALIAS yqlora)

# include/ - публичный API для игр: математика, сцена, ввод, лог, tr().
# internal/ - окно, платформа, рендер, Application: см. yqlora::internal ниже.
target_include_directories(yqlora PUBLIC include PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
# Jolt - физика, FreeType, HarfBuzz и msdfgen - текст интерфейса игрока,
# bc7_codec - распаковка сжатых текстур, zstd_decompress - записей пакета,
# miniaudio и stb_vorbis - звук, Steam Audio - звук в пространстве, Detour -
# пути по карте навигации.
# Разбор исходников (glTF, картинки, шейдеры) - в библиотеке импорта
# (import/), игре он не нужен.
target_link_libraries(yqlora
    PUBLIC glm::glm imgui_headers
    PRIVATE
        yqlora_engine_code imgui SDL3::SDL3-static nlohmann_json::nlohmann_json xxhash_headers fastnoiselite_headers bc7_codec zstd_decompress
        Jolt freetype harfbuzz msdfgen miniaudio_headers stb_headers steam_audio detour
)
target_compile_definitions(yqlora PRIVATE YQLORA_ENGINE_VERSION="${PROJECT_VERSION}")
target_compile_definitions(yqlora INTERFACE
    ${YQLORA_PUBLIC_DEFINITIONS}
    "IMGUI_API=${YQLORA_DLL_IMPORT}"
)
if(UNIX AND NOT APPLE)
    # SDL помечает свои функции видимыми даже в статической сборке: прячем
    # всё, что пришло из статических архивов, наружу им незачем.
    target_link_options(yqlora PRIVATE "LINKER:--exclude-libs,ALL")
    # Steam Audio лежит рядом с библиотекой движка: RUNPATH не переходит от
    # программы к её библиотекам, поэтому свой $ORIGIN нужен и движку.
    set_target_properties(yqlora PROPERTIES BUILD_RPATH "\$ORIGIN")
endif()
yqlora_set_warnings(yqlora)

# Доступ к внутренним заголовкам: для программ (редактор, проигрыватель) и тестов движка.
# Игровой код подключает только yqlora::yqlora.
add_library(yqlora_internal INTERFACE)
add_library(yqlora::internal ALIAS yqlora_internal)
target_include_directories(yqlora_internal INTERFACE internal)
# Внутренние заголовки построены на nlohmann/json (только заголовки).
target_link_libraries(yqlora_internal INTERFACE yqlora::yqlora nlohmann_json::nlohmann_json)

include(${PROJECT_SOURCE_DIR}/cmake/Sdk.cmake)
