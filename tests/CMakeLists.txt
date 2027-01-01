# Модули игры, которые тесты загружают, как редактор загружает модуль проекта.
add_subdirectory(game_module)

add_executable(yqlora_tests
    main.cpp
    test_text_files.cpp
    test_transform.cpp
    test_component.cpp
    test_node.cpp
    test_audio.cpp
    test_audio_ambience.cpp
    test_audio_buses.cpp
    test_audio_clips.cpp
    test_audio_editor.cpp
    test_post_process_editor.cpp
    test_audio_paths.cpp
    test_audio_reverb.cpp
    test_audio_sources.cpp
    test_audio_surfaces.cpp
    test_audio_space.cpp
    test_audio_walls.cpp
    test_blockout.cpp
    test_blockout_editing.cpp
    test_camera.cpp
    test_lights.cpp
    test_shadows.cpp
    test_scene.cpp
    test_scene_access.cpp
    test_object_ids.cpp
    test_references.cpp
    test_events.cpp
    test_timers.cpp
    test_prefabs.cpp
    test_prefab_instances.cpp
    test_prefab_editor.cpp
    test_script.cpp
    test_reflection.cpp
    test_cameras.cpp
    test_player_controller.cpp
    test_model_export.cpp
    test_movers.cpp
    test_type_catalog.cpp
    test_ui_layer.cpp
    test_behavior.cpp
    test_behavior_editing.cpp
    test_behavior_leaves.cpp
    test_perception.cpp
    test_navigation.cpp
    test_navigation_baking.cpp
    test_serializer.cpp
    test_materials.cpp
    test_decals.cpp
    test_draw_batches.cpp
    test_impostors.cpp
    test_foliage.cpp
    test_splines.cpp
    test_terrain.cpp
    test_terrain_details.cpp
    test_terrain_editing.cpp
    test_foliage_editing.cpp
    test_terrain_physics.cpp
    test_mesh.cpp
    test_mesh_lods.cpp
    test_input.cpp
    test_health.cpp
    test_input_contexts.cpp
    test_interaction.cpp
    test_window.cpp
    test_editor.cpp
    test_project.cpp
    test_session.cpp
    test_log.cpp
    test_world_transform.cpp
    test_ui_layout.cpp
    test_ui_drawing.cpp
    test_ui_text.cpp
    test_ui_input.cpp
    test_ui_controls.cpp
    test_ui_themes.cpp
    test_ui_screens.cpp
    test_ui_editing.cpp
    test_history.cpp
    test_resources.cpp
    test_resource_cache.cpp
    test_gltf.cpp
    test_texture.cpp
    test_resource_editor.cpp
    test_probe_baking.cpp
    test_reparent.cpp
    test_snapping.cpp
    test_methods.cpp
    test_runtime_meshes.cpp
    test_runtime_types.cpp
    test_project_files.cpp
    test_project_settings.cpp
    test_property_values.cpp
    test_lifecycle.cpp
    test_localization.cpp
    test_settings.cpp
    test_component_rules.cpp
    test_node_tree.cpp
    test_file_format.cpp
    test_play_document.cpp
    test_project_manager.cpp
    test_frame_clock.cpp
    test_frame_stats.cpp
    test_profiler.cpp
    test_game_module.cpp
    test_missing_types.cpp
    test_log_buffer.cpp
    test_process.cpp
    test_import_cache.cpp
    test_texture_prepare.cpp
    test_shader_cooked.cpp
    test_player.cpp
    test_scene_requests.cpp
    test_splash.cpp
    test_graphics_choice.cpp
    test_input_bindings.cpp
    test_game_language.cpp
    test_ui_menus.cpp
    test_ui_templates.cpp
    test_curves.cpp
    test_noise.cpp
    test_noise_resources.cpp
    test_wind.cpp
    test_animation.cpp
    test_animation_player.cpp
    test_animation_editing.cpp
    test_inverse_kinematics.cpp
    test_package.cpp
    test_game_build.cpp
    test_export.cpp
    test_particle_editing.cpp
    test_particles.cpp
    test_physics.cpp
    test_physics_bodies.cpp
    test_physics_chains.cpp
    test_physics_cloth.cpp
    test_cloth_editing.cpp
    test_ragdoll.cpp
    test_physics_contacts.cpp
    test_physics_materials.cpp
    test_chain_builder.cpp
    test_collider_editing.cpp
    test_joint_editing.cpp
    test_character_controller.cpp
    test_debug_draw.cpp
    test_physics_joints.cpp
    test_physics_vehicles.cpp
    test_physics_queries.cpp
    test_post_process.cpp
    test_physics_shapes.cpp
    test_code_editor.cpp
    test_compiler_diagnostics.cpp
    test_script_build.cpp
    test_rhi.cpp
    test_shaders.cpp
    test_shader_resources.cpp
    test_showcase.cpp
    test_render_graph.cpp
    test_opengl.cpp
    RecordingDevice.cpp
)
target_link_libraries(yqlora_tests PRIVATE yqlora::internal yqlora::import yqlora::editor yqlora::editor_ui doctest::doctest stb_headers)
# Только заголовки SDL: тесты собирают события окна, сама SDL - в движке.
target_include_directories(yqlora_tests PRIVATE $<TARGET_PROPERTY:SDL3::SDL3-static,INTERFACE_INCLUDE_DIRECTORIES>)
target_compile_definitions(yqlora_tests PRIVATE
    YQLORA_LOCALES_DIR="${PROJECT_SOURCE_DIR}/assets/locales"
    YQLORA_SCRIPT_TEMPLATE_DIR="${PROJECT_SOURCE_DIR}/assets/templates/cpp-script"
    YQLORA_ASSETS_DIR="${PROJECT_SOURCE_DIR}/assets"
    YQLORA_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
    YQLORA_CMAKE_COMMAND="${CMAKE_COMMAND}"
    YQLORA_SHOWCASE_DIR="${PROJECT_SOURCE_DIR}/examples/showcase"
    YQLORA_SDK_DIR="$<TARGET_FILE_DIR:yqlora>/sdk"
    YQLORA_TEST_GAME_MODULE="$<TARGET_FILE:yqlora_test_game>"
    YQLORA_THROWING_GAME_MODULE="$<TARGET_FILE:yqlora_throwing_game>"
    YQLORA_PLAYER="$<TARGET_FILE:yqlora_player>"
    YQLORA_ENGINE_LIBRARY_FILE="$<TARGET_FILE_NAME:yqlora>"
    YQLORA_STEAM_AUDIO_FILE="${YQLORA_STEAM_AUDIO_FILE}"
)
# Тесты загружают модули и запускают проигрыватель сами, во время работы,
# поэтому только зависимость сборки.
# SDK: сборки модулей игры в тестах идут против него.
add_dependencies(yqlora_tests yqlora_test_game yqlora_throwing_game yqlora_sdk yqlora_player yqlora_shader_cook)
# Примеры тоже проходят через загрузку модуля, если их собирают.
if(TARGET yqlora_example_scripts)
    target_compile_definitions(yqlora_tests PRIVATE
        YQLORA_EXAMPLE_SCRIPTS_MODULE="$<TARGET_FILE:yqlora_example_scripts>"
    )
    add_dependencies(yqlora_tests yqlora_example_scripts)
endif()
# Витрина играется со своими скриптами, если их собирают.
if(TARGET yqlora_showcase_scripts)
    target_compile_definitions(yqlora_tests PRIVATE
        YQLORA_SHOWCASE_MODULE="$<TARGET_FILE:yqlora_showcase_scripts>"
    )
    add_dependencies(yqlora_tests yqlora_showcase_scripts)
endif()
yqlora_set_warnings(yqlora_tests)
# Перевод шейдеров в GLSL 330 проверяется без контекста OpenGL. Бэкенд
# спрятан внутри библиотеки движка, поэтому тесты собирают переводчик сами.
if(YQLORA_BACKEND_OPENGL)
    target_sources(yqlora_tests PRIVATE ${PROJECT_SOURCE_DIR}/backends/opengl/src/GlslTranslator.cpp)
    target_include_directories(yqlora_tests PRIVATE ${PROJECT_SOURCE_DIR}/backends/opengl/internal)
    target_link_libraries(yqlora_tests PRIVATE spirv-cross-glsl)
    target_compile_definitions(yqlora_tests PRIVATE YQLORA_HAS_OPENGL=1)
endif()

add_test(NAME yqlora_tests COMMAND yqlora_tests)
# Библиотека игры без разборщиков исходников (B.3d): проверка по её символам.
if(CMAKE_NM)
    add_test(NAME yqlora_game_library_symbols
        COMMAND ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DLIBRARY=$<TARGET_FILE:yqlora>
            -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/game_library_symbols.txt
            -P ${CMAKE_CURRENT_SOURCE_DIR}/CheckGameLibrarySymbols.cmake
    )
endif()

# Проект со скриптами из шаблона собирается против SDK так же, как в
# редакторе. Только Ninja: им собирает и редактор.
if(CMAKE_GENERATOR STREQUAL "Ninja")
    add_test(NAME yqlora_game_project
        COMMAND ${CMAKE_COMMAND}
            -DTEMPLATE_DIR=${PROJECT_SOURCE_DIR}/assets/templates/cpp-script
            -DBUILD_DIR=${CMAKE_BINARY_DIR}/tests/game_project
            -DSDK_DIR=$<TARGET_FILE_DIR:yqlora>/sdk
            -DGENERATOR=${CMAKE_GENERATOR}
            -DMAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}
            -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
            "-DCXX_FLAGS=${CMAKE_CXX_FLAGS}"
            "-DLINKER_FLAGS=${CMAKE_SHARED_LINKER_FLAGS}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/sdk/BuildTemplate.cmake
    )
endif()
