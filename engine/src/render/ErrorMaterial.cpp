#include "yqlora/render/ErrorMaterial.hpp"

#include "yqlora/resource/BuiltinResourceTable.hpp"

namespace yqlora {

ErrorMaterial::ErrorMaterial()
    : m_shaderData(findBuiltinResource(builtin::kErrorShader)->make())
    , m_materialData(findBuiltinResource(builtin::kErrorMaterial)->make())
    , m_material{
          .id = builtin::kErrorMaterial,
          .data = static_cast<const MaterialData*>(m_materialData.get()),
          .shaderId = builtin::kErrorShader,
          .shader = static_cast<const ShaderData*>(m_shaderData.get()),
      }
{
}

} // namespace yqlora
