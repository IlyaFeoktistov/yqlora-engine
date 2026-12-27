#pragma once

#include "yqlora/render/FrameData.hpp"

#include <memory>

namespace yqlora {

// Материал Error в кадре: им рисуется материал, чей шейдер (или нужный
// проходу вариант шейдера) бэкенд не собрал.
class ErrorMaterial {
public:
    ErrorMaterial();

    const FrameMaterial& material() const
    {
        return m_material;
    }

private:
    std::shared_ptr<const void> m_shaderData;
    std::shared_ptr<const void> m_materialData;
    FrameMaterial m_material;
};

} // namespace yqlora
