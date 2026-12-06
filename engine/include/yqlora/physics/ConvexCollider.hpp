#pragma once

#include "yqlora/physics/Collider.hpp"
#include "yqlora/reflection/Property.hpp"

namespace yqlora {

// Выпуклая оболочка меша: форма для движущихся тел сложной формы (камень, бочка). Вогнутые места заполняются.
class YQLORA_API ConvexCollider final : public Collider {
public:
    YQLORA_TYPE(ConvexCollider, Collider)

    // Меш из файла или встроенный; пусто - коллайдер ни с чем не сталкивается.
    ResourceRef mesh() const
    {
        return m_mesh;
    }

    void setMesh(ResourceRef mesh);

    // Mesh - меш из свойства mesh, Renderer - меш, который рисует
    // MeshRenderer узла (без рендерера фигуры нет).
    MeshSource source() const
    {
        return m_source;
    }

    void setSource(MeshSource source);

    ColliderShape shape() const override;
    std::string_view shapeProblem() const override;

private:
    ResourceRef m_mesh;
    MeshSource m_source = MeshSource::Mesh;
};

} // namespace yqlora
