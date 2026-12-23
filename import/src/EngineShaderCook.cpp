#include "yqlora/import/EngineShaderCook.hpp"

#include "yqlora/import/BuiltinShaderCompile.hpp"
#include "yqlora/import/ShaderBuild.hpp"
#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/shader/EngineShaders.hpp"

namespace yqlora {

EngineShaderPack cookEngineShaderPack()
{
    // Шейдеры движка вшиты: файлов проекта читать не нужно.
    ShaderCompiler compiler(ShaderFileReader{});
    EngineShaderPack pack;
    pack.sourcesHash = engineShaderSourcesHash();
    for (const EngineProgram& program : enginePrograms()) {
        // Блоки C++ сверяет проход, когда берёт программу (engineProgram).
        pack.programs[program.name] = buildBuiltinShader(
            compiler,
            {
                .name = program.name,
                .vertexPath = engineShaderPath(program.vertex),
                .fragmentPath = engineShaderPath(program.fragment),
                .defines = program.defines,
            }
        );
    }
    for (const BuiltinShader& shader : builtinShaders()) {
        pack.builtins[std::string(shader.file)] = compileBuiltinShader(shader);
    }

    return pack;
}

} // namespace yqlora
