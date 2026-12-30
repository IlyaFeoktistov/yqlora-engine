#include "yqlora/shader/BuiltinShaders.hpp"

#include "yqlora/resource/BuiltinResources.hpp"

namespace yqlora {

std::span<const BuiltinShader> builtinShaders()
{
    static const BuiltinShader shaders[] = {
        {builtin::kStandardShader, "Standard", "standard.yshader"},
        {builtin::kErrorShader, "Error", "error.yshader"},
        {builtin::kPhysicalSkyShader, "Physical", "physical_sky.yshader"},
        {builtin::kPanoramicSkyShader, "Panoramic", "panoramic_sky.yshader"},
        {builtin::kGradientSkyShader, "Gradient", "gradient_sky.yshader"},
        {builtin::kBlockoutShader, "Blockout", "blockout.yshader"},
        {builtin::kToonShader, "Toon", "toon.yshader"},
        {builtin::kDecalShader, "Decal", "decal.yshader"},
        {builtin::kTerrainShader, "Terrain", "terrain.yshader"},
        {builtin::kImpostorShader, "Impostor", "impostor.yshader"},
        {builtin::kParticleUnlitShader, "Particle Unlit", "particle_unlit.yshader"},
        {builtin::kParticleLitShader, "Particle Lit", "particle_lit.yshader"},
    };

    return shaders;
}

} // namespace yqlora
