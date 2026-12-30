include(FetchContent)

# Папка больших зависимостей, которые качаются файлами, а не через git:
# одна на все папки сборки (Steam Audio, заголовки FSR).
set(YQLORA_DEPS_CACHE "${PROJECT_SOURCE_DIR}/.deps" CACHE PATH
    "Large dependencies downloaded once for every build folder")

# Файл url в file с проверкой SHA256 hash; уже скачанный не качается снова.
function(yqlora_download url file hash)
    if(EXISTS "${file}")
        file(SHA256 "${file}" existing)
        if(existing STREQUAL hash)
            return()
        endif()
    endif()
    file(DOWNLOAD "${url}" "${file}" EXPECTED_HASH SHA256=${hash} STATUS result)
    list(GET result 0 code)
    if(NOT code EQUAL 0)
        file(REMOVE "${file}")
        message(FATAL_ERROR "'${url}' is not downloaded: ${result}")
    endif()
endfunction()

# Некоторые зависимости объявляют старый cmake_minimum_required, CMake 4.x без этого падает.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

# SDL3 собираем статически: на Windows не нужно таскать SDL3.dll рядом с exe.
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_STATIC_PIC ON CACHE BOOL "" FORCE)

FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.4.16
    GIT_SHALLOW TRUE
)

FetchContent_Declare(glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.2
    GIT_SHALLOW TRUE
)

# Всё качаем через git, а не URL: curl внутри некоторых сборок CMake (например, WinLibs)
# не видит системные сертификаты Windows, а git использует их всегда.
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
FetchContent_Declare(nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0
    GIT_SHALLOW TRUE
)

# Dear ImGui (ветка docking) для интерфейса редактора. Своего CMakeLists у неё нет,
# поэтому цели собираем сами: ядро плюс платформенная часть на SDL3.
# Часть для конкретного графического API собирает соответствующий бэкенд.
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.92.9b-docking
    GIT_SHALLOW TRUE
)

# ImGuizmo: манипуляторы перемещения, поворота и масштаба в окне сцены редактора.
# Её CMakeLists собирает лишнее, поэтому только скачиваем (SOURCE_SUBDIR без
# CMakeLists) и собираем один нужный файл сами.
FetchContent_Declare(imguizmo
    GIT_REPOSITORY https://github.com/CedricGuillemet/ImGuizmo.git
    GIT_TAG 1.10
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR do-not-build
)

# cgltf: чтение glTF 2.0 (.gltf, .glb) для мешей из файлов. Один заголовок без
# CMakeLists: только скачиваем, реализацию собирает движок в одном своём файле.
FetchContent_Declare(cgltf
    GIT_REPOSITORY https://github.com/jkuhlmann/cgltf.git
    GIT_TAG v1.15
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR do-not-build
)

# stb_image: картинки PNG, JPG, TGA, BMP для текстур. Тегов у stb нет,
# поэтому закреплён коммит. Реализацию собирает движок, как у cgltf.
FetchContent_Declare(stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG 003501f6d7a8668ce8b6d875e34dd97ad0d5d5b5
    SOURCE_SUBDIR do-not-build
)

# MikkTSpace: касательные для карт нормалей, как их ждёт glTF и программы,
# в которых пекут карты. Тегов нет, закреплён коммит; один файл на C
# собирается отдельной библиотекой ниже.
FetchContent_Declare(mikktspace
    GIT_REPOSITORY https://github.com/mmikk/MikkTSpace.git
    GIT_TAG 3e895b49d05ea07e4c2133156cfa94369e19e409
    SOURCE_SUBDIR do-not-build
)

# meshoptimizer: порядок треугольников и вершин под кэш видеокарты и
# упрощённые уровни детализации мешей при импорте. Собирается отдельной
# библиотекой ниже, нужна только импорту.
FetchContent_Declare(meshoptimizer
    GIT_REPOSITORY https://github.com/zeux/meshoptimizer.git
    GIT_TAG v1.3
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR do-not-build
)

# bc7enc_rdo: сжатие текстур в BC7 (bc7enc), BC4 и BC5 (rgbcx) и их
# распаковка (bc7decomp, rgbcx) там, где видеокарта форматов не умеет. MIT
# или public domain. Тегов нет, закреплён коммит; три файла собираются
# отдельной библиотекой ниже, без ISPC-кодировщика и RDO.
FetchContent_Declare(bc7enc
    GIT_REPOSITORY https://github.com/richgel999/bc7enc_rdo.git
    GIT_TAG b9438627eef73a1157e84201b6fa6eb2ffd6d9f0
    SOURCE_SUBDIR do-not-build
)

# xxHash: быстрый хеш содержимого файлов - ключи кэша импорта. Только
# заголовок (XXH_INLINE_ALL), его собирает движок.
FetchContent_Declare(xxhash
    GIT_REPOSITORY https://github.com/Cyan4973/xxHash.git
    GIT_TAG v0.8.3
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR do-not-build
)

# FastNoiseLite: процедурные шумы. Одни и те же алгоритмы заголовком C++ и
# файлом GLSL, поэтому шум в коде и в шейдере совпадает. Тегов после 1.1.1
# нет, закреплён коммит; только заголовки, без его CMake.
FetchContent_Declare(fastnoiselite
    GIT_REPOSITORY https://github.com/Auburn/FastNoiseLite.git
    GIT_TAG 785f37a9ad76e283586a379675085f2063ae03f7
    SOURCE_SUBDIR do-not-build
)

# zstd: сжатие записей пакета игры (.ypak). Собираем его файлы сами, двумя
# библиотеками: распаковка нужна игре, сжатие - только сборке пакета. Без
# ассемблерной распаковки: одни и те же исходники на всех компиляторах.
FetchContent_Declare(zstd
    GIT_REPOSITORY https://github.com/facebook/zstd.git
    GIT_TAG v1.5.7
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR do-not-build
)

# miniz: архивы zip - экспорт и импорт проекта и сцен (.yexport). Только
# редактору; собираем его файлы сами, без его CMake.
FetchContent_Declare(miniz
    GIT_REPOSITORY https://github.com/richgel999/miniz.git
    GIT_TAG 3.1.2
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR do-not-build
)

# glslang: шейдеры GLSL 450 в SPIR-V. Только компилятор: без оптимизатора
# (ему нужен SPIRV-Tools), HLSL, программ и тестов. SYSTEM: наши строгие
# предупреждения не распространяются на чужие заголовки.
set(ENABLE_OPT OFF CACHE BOOL "" FORCE)
set(ENABLE_HLSL OFF CACHE BOOL "" FORCE)
set(ENABLE_GLSLANG_BINARIES OFF CACHE BOOL "" FORCE)
set(ENABLE_SPVREMAPPER OFF CACHE BOOL "" FORCE)
set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
set(GLSLANG_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(BUILD_EXTERNAL OFF CACHE BOOL "" FORCE)
# Со сведениями о типах и исключениями: наш код наследует классы glslang
# (их typeinfo требует проверка vptr у UBSan в пресете asan), а исключение из
# чтения файла шейдера проходит через код glslang.
set(ENABLE_RTTI ON CACHE BOOL "" FORCE)
set(ENABLE_EXCEPTIONS ON CACHE BOOL "" FORCE)
FetchContent_Declare(glslang
    GIT_REPOSITORY https://github.com/KhronosGroup/glslang.git
    GIT_TAG vulkan-sdk-1.4.341.0
    GIT_SHALLOW TRUE
    SYSTEM
)

# SPIRV-Cross: отражение SPIR-V (движок) и перевод в GLSL 330 (бэкенд OpenGL).
# Перевод в HLSL добавится с бэкендом D3D12.
set(SPIRV_CROSS_CLI OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_HLSL OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_MSL OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_CPP OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_REFLECT OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_C_API OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_UTIL OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_SHARED OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_STATIC ON CACHE BOOL "" FORCE)
set(SPIRV_CROSS_SKIP_INSTALL ON CACHE BOOL "" FORCE)
FetchContent_Declare(spirv_cross
    GIT_REPOSITORY https://github.com/KhronosGroup/SPIRV-Cross.git
    GIT_TAG vulkan-sdk-1.4.341.0
    GIT_SHALLOW TRUE
    SYSTEM
)

# Jolt Physics: физика (docs/architecture/physics.md). Только внутри движка:
# в открытых заголовках его типов нет, поэтому его определения (точность,
# наборы команд процессора) не обязаны совпадать с кодом игры.
# Наши флаги компиляции он не переписывает, предупреждения - не наши.
set(OVERRIDE_CXX_FLAGS OFF CACHE BOOL "" FORCE)
set(ENABLE_ALL_WARNINGS OFF CACHE BOOL "" FORCE)
set(GENERATE_DEBUG_SYMBOLS OFF CACHE BOOL "" FORCE)
set(INTERPROCEDURAL_OPTIMIZATION OFF CACHE BOOL "" FORCE)
set(ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(JPH_BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
# Исключения процессора включаются только в его тестах; в игре ими ведает она сама.
set(FLOATING_POINT_EXCEPTIONS_ENABLED OFF CACHE BOOL "" FORCE)
# Как у glslang: наши классы наследуют интерфейсы Jolt, а проверке vptr у
# UBSan (пресет asan) нужны их typeinfo.
set(CPP_RTTI_ENABLED ON CACHE BOOL "" FORCE)
set(CPP_EXCEPTIONS_ENABLED ON CACHE BOOL "" FORCE)
# Проверки Jolt - в отладочной сборке, как наши assert.
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(USE_ASSERTS ON CACHE BOOL "" FORCE)
else()
    set(USE_ASSERTS OFF CACHE BOOL "" FORCE)
endif()
# Игра должна идти на любом x86-64 с SSE4.2 (процессоры с 2008 года), а не
# только там, где есть AVX2.
set(USE_AVX OFF CACHE BOOL "" FORCE)
set(USE_AVX2 OFF CACHE BOOL "" FORCE)
set(USE_AVX512 OFF CACHE BOOL "" FORCE)
set(USE_LZCNT OFF CACHE BOOL "" FORCE)
set(USE_TZCNT OFF CACHE BOOL "" FORCE)
set(USE_F16C OFF CACHE BOOL "" FORCE)
set(USE_FMADD OFF CACHE BOOL "" FORCE)
# Отрисовка отладки и профилировщик Jolt не нужны: коллайдеры рисует
# редактор, сериализация объектов Jolt - тоже. Вычисления на GPU - позже.
set(DEBUG_RENDERER_IN_DEBUG_AND_RELEASE OFF CACHE BOOL "" FORCE)
set(PROFILER_IN_DEBUG_AND_RELEASE OFF CACHE BOOL "" FORCE)
set(ENABLE_OBJECT_STREAM OFF CACHE BOOL "" FORCE)
set(JPH_USE_DX12 OFF CACHE BOOL "" FORCE)
set(JPH_USE_VK OFF CACHE BOOL "" FORCE)
set(JPH_USE_MTL OFF CACHE BOOL "" FORCE)
set(JPH_USE_CPU_COMPUTE OFF CACHE BOOL "" FORCE)
FetchContent_Declare(JoltPhysics
    GIT_REPOSITORY https://github.com/jrouwe/JoltPhysics.git
    GIT_TAG v5.7.0
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR Build
    SYSTEM
)

# FreeType: шрифты .ttf и .otf (контуры и метрики глифов) для текста
# интерфейса игрока. Без сжатых шрифтов и картинок в шрифтах: им нужны
# zlib, bzip2, png и brotli.
set(FT_DISABLE_ZLIB ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)
set(SKIP_INSTALL_ALL ON CACHE BOOL "" FORCE)
FetchContent_Declare(freetype
    GIT_REPOSITORY https://github.com/freetype/freetype.git
    GIT_TAG VER-2-14-3
    GIT_SHALLOW TRUE
    SYSTEM
)

# HarfBuzz: формирование строк (кернинг, лигатуры, письменности кроме
# латиницы) своими функциями OpenType, без FreeType. Собираем один файл
# harfbuzz.cc, в который сведены все его исходники.
FetchContent_Declare(harfbuzz
    GIT_REPOSITORY https://github.com/harfbuzz/harfbuzz.git
    GIT_TAG 15.2.0
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR do-not-build
)

# msdfgen: многоканальные поля расстояний глифов, по которым текст резок при
# любом размере. Только ядро (core): контуры глифов ему передаёт движок из
# FreeType, его загрузчик шрифтов не нужен.
FetchContent_Declare(msdfgen
    GIT_REPOSITORY https://github.com/Chlumsky/msdfgen.git
    GIT_TAG v1.13.1
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR do-not-build
)

# AMD FidelityFX FSR 1: растягивание кадра (EASU) и резкость (RCAS) при
# масштабе рендера меньше 1. Нужны только два заголовка GLSL (их вшивает в
# библиотеку движка список шейдеров) и лицензия: репозиторий целиком с
# историей и примерами весит больше 2 ГБ. Поэтому частичный клон git без
# содержимого файлов, из которого выгружаются только эти три (git, а не
# file(DOWNLOAD): см. выше про сертификаты).
set(YQLORA_FFX_FSR_VERSION 1.0.2)
set(YQLORA_FFX_FSR_DIR "${YQLORA_DEPS_CACHE}/ffx-fsr-${YQLORA_FFX_FSR_VERSION}")
set(ffx_fsr_files
    "ffx-fsr/ffx_a.h|f60e2722fcd13989523b9164d776ab382b3692791767f3bf8bb19967f763f3fb"
    "ffx-fsr/ffx_fsr1.h|93c3922362ea7fc99cbcc698ca30c98de4f8c246d1fbb0b09e015ddef38ce3a5"
    "license.txt|db089274ce766da70f5b7d791029c3486f9f9e27c8c79c652689603d3192e802")
# Все ли три файла на месте и целы: иначе папка выкачивается заново.
function(yqlora_ffx_fsr_ready result)
    set(ready TRUE)
    foreach(entry IN LISTS ffx_fsr_files)
        string(REPLACE "|" ";" parts "${entry}")
        list(GET parts 0 path)
        list(GET parts 1 hash)
        set(file "${YQLORA_FFX_FSR_DIR}/${path}")
        if(NOT EXISTS "${file}")
            set(ready FALSE)
        else()
            file(SHA256 "${file}" actual)
            if(NOT actual STREQUAL hash)
                set(ready FALSE)
            endif()
        endif()
    endforeach()
    set(${result} ${ready} PARENT_SCOPE)
endfunction()

yqlora_ffx_fsr_ready(ffx_fsr_ready)
if(NOT ffx_fsr_ready)
    find_package(Git REQUIRED)
    file(REMOVE_RECURSE "${YQLORA_FFX_FSR_DIR}")
    set(paths)
    foreach(entry IN LISTS ffx_fsr_files)
        string(REPLACE "|" ";" parts "${entry}")
        list(GET parts 0 path)
        list(APPEND paths "${path}")
    endforeach()
    # Без замены переводов строк: на Windows git иначе пишет CRLF, и хэши
    # не сходятся.
    foreach(step
            "-c;core.autocrlf=false;clone;--depth;1;--branch;v${YQLORA_FFX_FSR_VERSION};--filter=blob:none;--no-checkout;https://github.com/GPUOpen-Effects/FidelityFX-FSR.git;${YQLORA_FFX_FSR_DIR}"
            "-C;${YQLORA_FFX_FSR_DIR};sparse-checkout;set;--no-cone;${paths}"
            "-C;${YQLORA_FFX_FSR_DIR};-c;core.autocrlf=false;checkout")
        execute_process(COMMAND "${GIT_EXECUTABLE}" ${step} RESULT_VARIABLE code ERROR_VARIABLE output)
        if(NOT code EQUAL 0)
            file(REMOVE_RECURSE "${YQLORA_FFX_FSR_DIR}")
            message(FATAL_ERROR "AMD FidelityFX FSR is not downloaded: ${output}")
        endif()
    endforeach()
    yqlora_ffx_fsr_ready(ffx_fsr_ready)
    if(NOT ffx_fsr_ready)
        message(FATAL_ERROR "AMD FidelityFX FSR in ${YQLORA_FFX_FSR_DIR} does not match its hashes")
    endif()
endif()

# miniaudio: вывод звука, декодеры WAV, FLAC и MP3, граф звуков с
# пространственным звуком и эффектами. Один заголовок; реализацию собирает
# движок (audio/Miniaudio.cpp), как у cgltf.
FetchContent_Declare(miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG 0.11.26
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR do-not-build
)

# Recast & Detour: карта навигации. Recast строит её из геометрии (нужен
# только запеканию, в библиотеке импорта), Detour ищет по ней пути и ведёт
# агентов (в библиотеке движка). Собираем свои цели из исходников, без их
# CMake (демо, тесты, установка).
FetchContent_Declare(recastnavigation
    GIT_REPOSITORY https://github.com/recastnavigation/recastnavigation.git
    GIT_TAG v1.6.0
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR do-not-build
)

FetchContent_MakeAvailable(
    SDL3 glm nlohmann_json imgui imguizmo cgltf stb mikktspace meshoptimizer bc7enc xxhash fastnoiselite zstd miniz glslang spirv_cross JoltPhysics freetype harfbuzz msdfgen miniaudio recastnavigation
)
# Входит в разделяемую библиотеку движка.
set_target_properties(Jolt PROPERTIES POSITION_INDEPENDENT_CODE ON)

# SYSTEM: наши строгие предупреждения не распространяются на чужой код.
add_library(cgltf_headers INTERFACE)
target_include_directories(cgltf_headers SYSTEM INTERFACE ${cgltf_SOURCE_DIR})
add_library(stb_headers INTERFACE)
target_include_directories(stb_headers SYSTEM INTERFACE ${stb_SOURCE_DIR})
add_library(miniaudio_headers INTERFACE)
target_include_directories(miniaudio_headers SYSTEM INTERFACE ${miniaudio_SOURCE_DIR})
add_library(xxhash_headers INTERFACE)
target_include_directories(xxhash_headers SYSTEM INTERFACE ${xxhash_SOURCE_DIR})
add_library(fastnoiselite_headers INTERFACE)
target_include_directories(fastnoiselite_headers SYSTEM INTERFACE ${fastnoiselite_SOURCE_DIR}/Cpp)
# Код входит в разделяемую библиотеку движка, поэтому позиционно-независимый.
add_library(mikktspace STATIC ${mikktspace_SOURCE_DIR}/mikktspace.c)
target_include_directories(mikktspace SYSTEM PUBLIC ${mikktspace_SOURCE_DIR})
set_target_properties(mikktspace PROPERTIES POSITION_INDEPENDENT_CODE ON)
file(GLOB MESHOPTIMIZER_SOURCES ${meshoptimizer_SOURCE_DIR}/src/*.cpp)
add_library(meshoptimizer STATIC ${MESHOPTIMIZER_SOURCES})
target_include_directories(meshoptimizer SYSTEM PUBLIC ${meshoptimizer_SOURCE_DIR}/src)
set_target_properties(meshoptimizer PROPERTIES POSITION_INDEPENDENT_CODE ON)
# Распаковка (BC7 и rgbcx, в котором и сжатие BC4/BC5) нужна игре на
# видеокартах без форматов; кодировщик BC7 - только импорту.
add_library(bc7_codec STATIC ${bc7enc_SOURCE_DIR}/bc7decomp.cpp ${bc7enc_SOURCE_DIR}/rgbcx.cpp)
target_include_directories(bc7_codec SYSTEM PUBLIC ${bc7enc_SOURCE_DIR})
set_target_properties(bc7_codec PROPERTIES POSITION_INDEPENDENT_CODE ON)
add_library(bc7_encoder STATIC ${bc7enc_SOURCE_DIR}/bc7enc.cpp)
target_link_libraries(bc7_encoder PUBLIC bc7_codec)
set_target_properties(bc7_encoder PROPERTIES POSITION_INDEPENDENT_CODE ON)
set_target_properties(freetype PROPERTIES POSITION_INDEPENDENT_CODE ON)
# miniz_export.h создаёт его CMake; у статической сборки макрос пустой.
set(MINIZ_GENERATED_DIR ${CMAKE_BINARY_DIR}/generated/miniz)
file(WRITE ${MINIZ_GENERATED_DIR}/miniz_export.h "#pragma once\n#define MINIZ_EXPORT\n")
add_library(miniz STATIC
    ${miniz_SOURCE_DIR}/miniz.c
    ${miniz_SOURCE_DIR}/miniz_tdef.c
    ${miniz_SOURCE_DIR}/miniz_tinfl.c
    ${miniz_SOURCE_DIR}/miniz_zip.c
)
target_include_directories(miniz SYSTEM PUBLIC ${miniz_SOURCE_DIR} ${MINIZ_GENERATED_DIR})
set_target_properties(miniz PROPERTIES POSITION_INDEPENDENT_CODE ON)
file(GLOB ZSTD_COMMON_SOURCES ${zstd_SOURCE_DIR}/lib/common/*.c)
file(GLOB ZSTD_DECOMPRESS_SOURCES ${zstd_SOURCE_DIR}/lib/decompress/*.c)
file(GLOB ZSTD_COMPRESS_SOURCES ${zstd_SOURCE_DIR}/lib/compress/*.c)
add_library(zstd_decompress STATIC ${ZSTD_COMMON_SOURCES} ${ZSTD_DECOMPRESS_SOURCES})
target_include_directories(zstd_decompress SYSTEM PUBLIC ${zstd_SOURCE_DIR}/lib)
target_compile_definitions(zstd_decompress PUBLIC ZSTD_DISABLE_ASM)
set_target_properties(zstd_decompress PROPERTIES POSITION_INDEPENDENT_CODE ON)
add_library(zstd_compress STATIC ${ZSTD_COMPRESS_SOURCES})
target_link_libraries(zstd_compress PUBLIC zstd_decompress)
set_target_properties(zstd_compress PROPERTIES POSITION_INDEPENDENT_CODE ON)
add_library(harfbuzz STATIC ${harfbuzz_SOURCE_DIR}/src/harfbuzz.cc)
target_include_directories(harfbuzz SYSTEM PUBLIC ${harfbuzz_SOURCE_DIR}/src)
set_target_properties(harfbuzz PROPERTIES POSITION_INDEPENDENT_CODE ON)
file(GLOB MSDFGEN_CORE_SOURCES ${msdfgen_SOURCE_DIR}/core/*.cpp)
add_library(msdfgen STATIC ${MSDFGEN_CORE_SOURCES})
target_include_directories(msdfgen SYSTEM PUBLIC ${msdfgen_SOURCE_DIR})
# Его msdfgen-config.h создаёт только установка; вместо него - пустой макрос
# видимости и C++11, как в его сборке по умолчанию.
target_compile_definitions(msdfgen PUBLIC MSDFGEN_PUBLIC= MSDFGEN_USE_CPP11)
set_target_properties(msdfgen PROPERTIES POSITION_INDEPENDENT_CODE ON)
file(GLOB DETOUR_SOURCES
    ${recastnavigation_SOURCE_DIR}/Detour/Source/*.cpp
    ${recastnavigation_SOURCE_DIR}/DetourCrowd/Source/*.cpp
    ${recastnavigation_SOURCE_DIR}/DetourTileCache/Source/*.cpp
)
add_library(detour STATIC ${DETOUR_SOURCES})
target_include_directories(detour SYSTEM PUBLIC
    ${recastnavigation_SOURCE_DIR}/Detour/Include
    ${recastnavigation_SOURCE_DIR}/DetourCrowd/Include
    ${recastnavigation_SOURCE_DIR}/DetourTileCache/Include
)
set_target_properties(detour PROPERTIES POSITION_INDEPENDENT_CODE ON)
file(GLOB RECAST_SOURCES ${recastnavigation_SOURCE_DIR}/Recast/Source/*.cpp)
add_library(recast STATIC ${RECAST_SOURCES})
target_include_directories(recast SYSTEM PUBLIC ${recastnavigation_SOURCE_DIR}/Recast/Include)
set_target_properties(recast PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ImGui и ImGuizmo входят в библиотеку движка, чтобы у всех модулей был один
# контекст ImGui. Внутри неё функции ImGui экспортируются, снаружи импортируются.
if(WIN32)
    set(YQLORA_DLL_EXPORT "__declspec(dllexport)")
    set(YQLORA_DLL_IMPORT "__declspec(dllimport)")
else()
    set(YQLORA_DLL_EXPORT "__attribute__((visibility(\"default\")))")
    set(YQLORA_DLL_IMPORT "__attribute__((visibility(\"default\")))")
endif()

# Только заголовки. SYSTEM: наши строгие предупреждения не распространяются на чужой код.
add_library(imgui_headers INTERFACE)
target_include_directories(imgui_headers SYSTEM INTERFACE
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${imgui_SOURCE_DIR}/misc/cpp
    ${imguizmo_SOURCE_DIR}/src
)

# OBJECT, а не STATIC: из статического архива в библиотеку попало бы только то,
# что вызывает сам движок, а редактору нужны и ImGuizmo, и обёртки над std::string.
add_library(imgui OBJECT
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
    ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
    ${imguizmo_SOURCE_DIR}/src/ImGuizmo.cpp
)
target_link_libraries(imgui PUBLIC imgui_headers PRIVATE SDL3::SDL3-static)
target_compile_definitions(imgui PRIVATE "IMGUI_API=${YQLORA_DLL_EXPORT}")

if(YQLORA_BUILD_TESTS)
    FetchContent_Declare(doctest
        GIT_REPOSITORY https://github.com/doctest/doctest.git
        GIT_TAG v2.4.12
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(doctest)
endif()
