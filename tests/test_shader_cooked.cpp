#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/import/ShaderLoader.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/EnginePrograms.hpp>
#include <yqlora/render/EngineUniforms.hpp>
#include <yqlora/resource/ImportCache.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/shader/BuiltinShaders.hpp>
#include <yqlora/shader/EngineShaderCook.hpp>
#include <yqlora/shader/EngineShaderPack.hpp>
#include <yqlora/shader/EngineShaders.hpp>

#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

using namespace yqlora;
namespace fs = std::filesystem;

namespace {

// Шейдер проекта, который подключает свой файл и библиотеку движка.
constexpr std::string_view kLitShader = "#version 450\n"
                                        "#include <yqlora/standard.glsl>\n"
                                        "#include \"common.glsl\"\n"
                                        "#ifdef YQLORA_VERTEX\n"
                                        "void main() { standardVertex(); }\n"
                                        "#endif\n"
                                        "#ifdef YQLORA_FRAGMENT\n"
                                        "void main() { fragColor = vec4(kValue); }\n"
                                        "#endif\n";

// Свой кэш ресурсов на каждый запуск: как новый запуск редактора.
std::unique_ptr<ResourceCache> startCache(Project& project)
{
    auto cache = std::make_unique<ResourceCache>();
    cache->addLoader(std::make_unique<ShaderLoader>());
    cache->setMetaPolicy(MetaPolicy::Import);
    cache->setProject(&project);

    return cache;
}

} // namespace

TEST_CASE("Engine shaders: the cooked pack equals a fresh compile of every program and built-in shader")
{
    const EngineShaderPack& cooked = engineShaderPack();
    CHECK(cooked.sourcesHash == engineShaderSourcesHash());
    const EngineShaderPack fresh = cookEngineShaderPack();
    REQUIRE(cooked.programs.size() == enginePrograms().size());
    for (const EngineProgram& program : enginePrograms()) {
        REQUIRE(cooked.programs.contains(program.name));
        // Те же SPIR-V и отражение - тот же кадр на любом устройстве.
        CHECK(cooked.programs.at(program.name) == fresh.programs.at(program.name));
    }
    REQUIRE(cooked.builtins.size() == builtinShaders().size());
    for (const BuiltinShader& shader : builtinShaders()) {
        CHECK(engineBuiltinShader(shader.file) == fresh.builtins.at(std::string(shader.file)));
    }

    // Набор читается так, как записан, испорченный не читается.
    std::vector<std::uint8_t> bytes = writeEngineShaderPack(fresh);
    const auto read = readEngineShaderPack(bytes);
    REQUIRE(read);
    CHECK(read->programs == fresh.programs);
    CHECK(read->builtins == fresh.builtins);
    bytes.resize(bytes.size() / 2);
    CHECK_FALSE(readEngineShaderPack(bytes));
}

TEST_CASE("Engine shaders: a program is checked against the C++ blocks of its pass")
{
    CHECK_NOTHROW(engineProgram(programs::kShadowDepth, kEngineBlocks));
    CHECK_THROWS_AS(engineProgram("no such program"), std::runtime_error);
    // Блок View в C++ без полей, которые шейдер в нём читает.
    const UniformLayout wrong{"View", kViewBlock.slot, kViewBlock.size, {{"time", 0, 4, 0, {}}}};
    const UniformLayout* const wrongLayouts[] = {&wrong};
    CHECK_THROWS_AS(engineProgram(programs::kDebugLines, wrongLayouts), std::runtime_error);
}

TEST_CASE("Import cache: a cooked project shader equals the compiled one, a changed include cooks it again")
{
    const fs::path directory = test::freshDirectory("shader_cooked");
    test::EngineRegistry registry;
    REQUIRE(Project::create(directory, "Game", registry));
    auto project = Project::open(directory, registry);
    REQUIRE(project);
    test::writeFile(directory / "shaders" / "common.glsl", "const float kValue = 0.5;\n");
    test::writeFile(directory / "shaders" / "lit.yshader", kLitShader);
    const ResourceId id = project->resources().add("shaders/lit.yshader");

    std::optional<ShaderData> compiled;
    {
        auto cache = startCache(*project);
        const ShaderData* shader = cache->find<ShaderData>(id);
        REQUIRE(shader);
        compiled = *shader;
        CHECK(cache->importCache().cooked() == 1);
        cache->setProject(nullptr);
    }
    {
        auto cache = startCache(*project);
        const ShaderData* shader = cache->find<ShaderData>(id);
        REQUIRE(shader);
        CHECK(cache->importCache().hits() == 1);
        CHECK(*shader == *compiled);
        cache->setProject(nullptr);
    }

    test::rewriteFile(directory / "shaders" / "common.glsl", "const float kValue = 0.25;\n");
    auto cache = startCache(*project);
    const ShaderData* shader = cache->find<ShaderData>(id);
    REQUIRE(shader);
    CHECK(cache->importCache().cooked() == 1);
    CHECK(cache->importCache().hits() == 0);
    CHECK(shader->desc.fragment != compiled->desc.fragment);
    cache->setProject(nullptr);
}
