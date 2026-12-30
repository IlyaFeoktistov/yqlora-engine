# Библиотека импорта yqlora_import: разбор исходников проекта и их подготовка
# для игры - glTF (cgltf), картинки (stb_image), касательные (MikkTSpace),
# порядок и уровни детализации мешей (meshoptimizer),
# сжатие текстур (bc7enc), компилятор и отражение шейдеров (glslang,
# SPIRV-Cross), запись ландшафтов (zstd) и карт высот (PNG через miniz).
# Её подключают редактор, программа подготовки шейдеров и тесты;
# проигрыватель подгружает её во время работы для --project.
# Собранная игра её не получает.
add_library(yqlora_import SHARED
    src/BuiltinShaderCompile.cpp
    src/Cgltf.cpp
    src/EngineShaderCook.cpp
    src/GltfDocument.cpp
    src/GltfImages.cpp
    src/GltfLoader.cpp
    src/GltfMaterials.cpp
    src/GltfMeshes.cpp
    src/MeshOptimize.cpp
    src/ModelLods.cpp
    src/GltfAnimations.cpp
    src/GltfNodes.cpp
    src/GltfSkins.cpp
    src/GltfWriter.cpp
    src/HeightImage.cpp
    src/ImageLoader.cpp
    src/ImportLoaders.cpp
    src/MaterialAnnotations.cpp
    src/MeshTangents.cpp
    src/NavigationBake.cpp
    src/OrmPacking.cpp
    src/PackageBuild.cpp
    src/PackageEntry.cpp
    src/PackageWriter.cpp
    src/ShaderAnnotations.cpp
    src/ShaderBuild.cpp
    src/ShaderCompiler.cpp
    src/ShaderDataBuild.cpp
    src/ShaderLoader.cpp
    src/ShaderReflect.cpp
    src/StbImage.cpp
    src/TerrainFileWriter.cpp
    src/ImpostorFile.cpp
    src/TextureImport.cpp
    src/TexturePrepare.cpp
    src/ZstdCompress.cpp
)
add_library(yqlora::import ALIAS yqlora_import)
target_include_directories(yqlora_import PUBLIC internal)
target_compile_definitions(yqlora_import PRIVATE YQLORA_BUILDING_IMPORT)
target_link_libraries(yqlora_import
    PUBLIC yqlora::internal
    PRIVATE
        cgltf_headers stb_headers mikktspace meshoptimizer bc7_encoder zstd_compress miniz xxhash_headers
        glslang glslang-default-resource-limits spirv-cross-core recast detour
)
if(UNIX AND NOT APPLE)
    target_link_options(yqlora_import PRIVATE "LINKER:--exclude-libs,ALL")
endif()
yqlora_set_warnings(yqlora_import)

# Проигрыватель (в библиотеке игры) подгружает эту библиотеку по имени файла:
# какое оно на этой системе и у этого компилятора (libyqlora_import.dll у
# MinGW, yqlora_import.dll у MSVC), знает только CMake.
target_compile_definitions(yqlora PRIVATE YQLORA_IMPORT_LIBRARY_FILE="$<TARGET_FILE_NAME:yqlora_import>")
