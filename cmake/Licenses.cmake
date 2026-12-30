# licenses.txt рядом с программами: лицензии движка и библиотек, которые
# входят в библиотеку игры (yqlora). Сборка игры кладёт его в папку игры.
# Библиотеки только импорта и редактора (cgltf, stb_image, MikkTSpace, meshoptimizer,
# glslang, кодировщик BC7) в игру не попадают, их здесь нет; из stb в игре
# только stb_vorbis.
set(YQLORA_GAME_LICENSES
    "Yqlora Engine|${PROJECT_SOURCE_DIR}/LICENSE"
    "SDL|${sdl3_SOURCE_DIR}/LICENSE.txt"
    "GLM|${glm_SOURCE_DIR}/copying.txt"
    "JSON for Modern C++|${nlohmann_json_SOURCE_DIR}/LICENSE.MIT"
    "Dear ImGui|${imgui_SOURCE_DIR}/LICENSE.txt"
    "ImGuizmo|${imguizmo_SOURCE_DIR}/LICENSE"
    "Jolt Physics|${joltphysics_SOURCE_DIR}/LICENSE"
    "Recast & Detour (Detour)|${recastnavigation_SOURCE_DIR}/License.txt"
    "FreeType|${freetype_SOURCE_DIR}/docs/FTL.TXT"
    "HarfBuzz|${harfbuzz_SOURCE_DIR}/COPYING"
    "msdfgen|${msdfgen_SOURCE_DIR}/LICENSE.txt"
    "Zstandard|${zstd_SOURCE_DIR}/LICENSE"
    "xxHash|${xxhash_SOURCE_DIR}/LICENSE"
    "FastNoiseLite|${fastnoiselite_SOURCE_DIR}/LICENSE"
    "bc7enc_rdo (decoders)|${bc7enc_SOURCE_DIR}/LICENSE"
    "SPIRV-Cross|${spirv_cross_SOURCE_DIR}/LICENSE"
    "AMD FidelityFX FSR 1|${YQLORA_FFX_FSR_DIR}/license.txt"
    "miniaudio|${miniaudio_SOURCE_DIR}/LICENSE"
    "stb_vorbis|${stb_SOURCE_DIR}/LICENSE"
    "Steam Audio|${YQLORA_STEAM_AUDIO_DIR}/LICENSE.md"
    "Steam Audio third-party libraries (Intel IPP and others)|${YQLORA_STEAM_AUDIO_DIR}/THIRDPARTY.md"
)
set(YQLORA_LICENSES_FILE ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/licenses.txt)
set(licenses_text "")
foreach(entry ${YQLORA_GAME_LICENSES})
    string(REPLACE "|" ";" parts "${entry}")
    list(GET parts 0 name)
    list(GET parts 1 file)
    file(READ "${file}" text)
    string(APPEND licenses_text "==============================================================================\n${name}\n==============================================================================\n\n${text}\n\n")
endforeach()
file(WRITE ${YQLORA_LICENSES_FILE} "${licenses_text}")
