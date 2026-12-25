# Steam Audio (Valve, Apache 2.0): звук в пространстве (HRTF), воздух,
# стены и отражения. Готовые библиотеки релиза: сборка из исходников
# рассчитана на MSVC и долгая. Архив большой (172 МБ), поэтому он качается
# один раз в общую папку YQLORA_DEPS_CACHE, а не в каждую папку сборки, и
# из него остаются только заголовки, библиотека под Linux и Windows и
# лицензии; сам архив после распаковки удаляется.
set(YQLORA_STEAM_AUDIO_VERSION 4.8.1)
set(YQLORA_DEPS_CACHE "${PROJECT_SOURCE_DIR}/.deps" CACHE PATH
    "Large dependencies downloaded once for every build folder (Steam Audio)")

set(steam_audio_url
    "https://github.com/ValveSoftware/steam-audio/releases/download/v${YQLORA_STEAM_AUDIO_VERSION}/steamaudio_${YQLORA_STEAM_AUDIO_VERSION}.zip")
set(steam_audio_hash "4a0aa5ec1176f38f0b0993a37c2259d9e86f27e22d5e24f83ec4c3cb9a1d5449")
# Лицензии самого Steam Audio в архиве нет, только сторонних библиотек.
set(steam_audio_license_url
    "https://raw.githubusercontent.com/ValveSoftware/steam-audio/v${YQLORA_STEAM_AUDIO_VERSION}/LICENSE.md")
set(steam_audio_license_hash "cfc7749b96f63bd31c3c42b5c471bf756814053e847c10f3eb003417bc523d30")
set(YQLORA_STEAM_AUDIO_DIR "${YQLORA_DEPS_CACHE}/steamaudio-${YQLORA_STEAM_AUDIO_VERSION}")

if(NOT EXISTS "${YQLORA_STEAM_AUDIO_DIR}/include/phonon.h")
    set(archive "${YQLORA_DEPS_CACHE}/steamaudio_${YQLORA_STEAM_AUDIO_VERSION}.zip")
    set(unpacked "${YQLORA_DEPS_CACHE}/steamaudio-unpacked")
    if(NOT EXISTS "${archive}")
        message(STATUS "Steam Audio ${YQLORA_STEAM_AUDIO_VERSION}: downloading 172 MB once into ${YQLORA_DEPS_CACHE}")
        file(DOWNLOAD "${steam_audio_url}" "${archive}" EXPECTED_HASH SHA256=${steam_audio_hash} STATUS result)
        list(GET result 0 code)
        if(NOT code EQUAL 0)
            file(REMOVE "${archive}")
            message(FATAL_ERROR "Steam Audio is not downloaded: ${result}")
        endif()
    endif()
    file(REMOVE_RECURSE "${unpacked}")
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${unpacked}"
        PATTERNS
            "steamaudio/include/*"
            "steamaudio/lib/linux-x64/libphonon.so"
            "steamaudio/lib/windows-x64/phonon.dll"
            "steamaudio/lib/windows-x64/phonon.lib"
            "steamaudio/THIRDPARTY.md")
    file(DOWNLOAD "${steam_audio_license_url}" "${unpacked}/steamaudio/LICENSE.md"
        EXPECTED_HASH SHA256=${steam_audio_license_hash} STATUS result)
    list(GET result 0 code)
    if(NOT code EQUAL 0)
        message(FATAL_ERROR "The Steam Audio license is not downloaded: ${result}")
    endif()
    file(RENAME "${unpacked}/steamaudio" "${YQLORA_STEAM_AUDIO_DIR}")
    file(REMOVE_RECURSE "${unpacked}")
    file(REMOVE "${archive}")
endif()

add_library(steam_audio SHARED IMPORTED GLOBAL)
set_target_properties(steam_audio PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${YQLORA_STEAM_AUDIO_DIR}/include")
if(WIN32)
    set(YQLORA_STEAM_AUDIO_LIBRARY "${YQLORA_STEAM_AUDIO_DIR}/lib/windows-x64/phonon.dll")
    set_target_properties(steam_audio PROPERTIES
        IMPORTED_LOCATION "${YQLORA_STEAM_AUDIO_LIBRARY}"
        IMPORTED_IMPLIB "${YQLORA_STEAM_AUDIO_DIR}/lib/windows-x64/phonon.lib")
else()
    set(YQLORA_STEAM_AUDIO_LIBRARY "${YQLORA_STEAM_AUDIO_DIR}/lib/linux-x64/libphonon.so")
    set_target_properties(steam_audio PROPERTIES IMPORTED_LOCATION "${YQLORA_STEAM_AUDIO_LIBRARY}")
endif()
get_filename_component(YQLORA_STEAM_AUDIO_FILE "${YQLORA_STEAM_AUDIO_LIBRARY}" NAME)

# Библиотека рядом с программами, как библиотека движка: редактор, тесты и
# собранная игра находят её у себя в папке.
file(COPY "${YQLORA_STEAM_AUDIO_LIBRARY}" DESTINATION "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
foreach(config ${CMAKE_CONFIGURATION_TYPES})
    string(TOUPPER ${config} config_upper)
    file(COPY "${YQLORA_STEAM_AUDIO_LIBRARY}" DESTINATION "${CMAKE_RUNTIME_OUTPUT_DIRECTORY_${config_upper}}")
endforeach()
