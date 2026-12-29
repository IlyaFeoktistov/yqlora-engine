#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/material/MaterialOverrides.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace yqlora {

// Предел сдвига уровня детализации в обе стороны: больше уровней меш не
// получает.
inline constexpr int kMaxLodBias = 8;

// Рисует меш в положении узла. Живёт только на Node3D (requiresNode): положение берётся из его Transform.
class YQLORA_API MeshRenderer final : public Component {
public:
    YQLORA_TYPE(MeshRenderer, Component)

    // Ресурс меша: встроенный (builtin::kCubeMesh и другие) или из файла
    // проекта. Пустая ссылка (по умолчанию) - меша нет, и компонент ничего
    // не рисует, как и с отсутствующим или битым мешем.
    ResourceRef mesh() const
    {
        return m_mesh;
    }

    void setMesh(ResourceRef mesh)
    {
        m_mesh = mesh;
    }

    // Меш из кода (addRuntimeMesh), который рисуется вместо mesh, пока
    // задан; owner - кто его задал (имя типа компонента), инспектор
    // показывает поле mesh только для чтения с этим именем. Как и замены
    // материалов, это состояние времени работы: в файл не пишется. Пустая
    // ссылка - снова рисуется mesh.
    void setRuntimeMesh(ResourceRef mesh, std::string owner);

    ResourceRef runtimeMesh() const
    {
        return m_runtimeMesh;
    }

    const std::string& runtimeMeshOwner() const
    {
        return m_runtimeMeshOwner;
    }

    // Что рисуется: меш из кода, если задан, иначе mesh.
    ResourceRef drawnMesh() const
    {
        return m_runtimeMesh.id != 0 ? m_runtimeMesh : m_mesh;
    }

    // Материалы по подмешам меша: слот i - подмеш i. Пустой слот или слот за
    // концом списка рисуется материалом по умолчанию (builtin::kDefaultMaterial).
    const std::vector<ResourceRef>& materials() const
    {
        return m_materials;
    }

    void setMaterials(std::vector<ResourceRef> materials)
    {
        m_materials = std::move(materials);
    }

    // Материал слота; пустая ссылка, если слота нет.
    ResourceRef material(std::size_t slot) const
    {
        return slot < m_materials.size() ? m_materials[slot] : ResourceRef{};
    }

    // Замены полей материала слота только у этого объекта (см.
    // MaterialOverrides). Не сохраняются со сценой.
    MaterialOverrides& overrides(std::size_t slot);

    // nullptr, если у слота нет замен.
    const MaterialOverrides* findOverrides(std::size_t slot) const;

    // Имена слотов по подмешам меша: имя материала исходного файла, пусто -
    // без имени. Без загруженного меша или вне сцены - пусто.
    std::vector<std::string> slotNames() const;

    // Меш отбрасывает тени источников с тенями.
    bool castShadows = true;
    // На меш падают тени.
    bool receiveShadows = true;
    // Сдвиг уровня детализации: больше 0 - грубее, чем по размеру на экране
    // (дальний фон, мелочь), меньше 0 - подробнее (герой, крупный план).
    int lodBias = 0;

private:
    ResourceRef m_mesh;
    ResourceRef m_runtimeMesh;
    std::string m_runtimeMeshOwner;
    std::vector<ResourceRef> m_materials;
    std::vector<MaterialOverrides> m_overrides;
};

// Имя свойства mesh в реестре: его подменяет меш из кода.
inline constexpr char kMeshProperty[] = "mesh";

// Имя свойства materials в реестре: по нему редактор ставит слот командой с отменой.
inline constexpr char kMaterialsProperty[] = "materials";

} // namespace yqlora
