#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/foliage/FoliageData.hpp"
#include "yqlora/physics/PhysicsQuery.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/scene/Component.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

namespace yqlora {

// Расставленные экземпляры (деревья, кусты, камни, брёвна) из файла
// .yfoliage: рисуются экземплярами по мешу и материалу со своими уровнями
// детализации и импостерами, а не узлами. Положения - в осях узла. Из
// префаба вида берутся только меши и коллайдеры. Живёт на Node3D.
class YQLORA_API Foliage final : public Component {
public:
    YQLORA_TYPE(Foliage, Component)

    Ref<FoliageAsset> data{};

    // Экземпляры и виды сейчас: копия, которую изменила игра (add, remove),
    // иначе ресурс data. nullptr - ресурса нет и копии тоже.
    const FoliageData* current() const;

    // Экземпляры сейчас (пусто без данных).
    std::span<const FoliageInstance> instances() const;

    // Добавляет экземпляр вида instance.kind и отдаёт его номер; вида нет
    // (или данных нет) - nullopt. Меняет копию идущей игры, файл не пишется.
    std::optional<std::size_t> add(const FoliageInstance& instance);

    // Убирает экземпляр index; номера дальше сдвигаются на один. false -
    // такого нет.
    bool remove(std::size_t index);

    // Убирает экземпляры вида kind (kAnyFoliageKind - любого), чья точка
    // ближе radius к point (в мире): рубка, расчистка пути. Отдаёт, сколько
    // убрано.
    std::size_t removeInRadius(const Vec3& point, float radius, std::uint32_t kind = kAnyFoliageKind);

    // Экземпляр, в который попал луч или фигура (PhysicsWorld::raycast):
    // его номер, если попали в экземпляр этого Foliage; иначе nullopt.
    std::optional<std::size_t> instanceAt(const RaycastHit& hit) const;

    // Растёт с каждой правкой копии и сменой ресурса: по ней рисование и
    // столкновения узнают, что экземпляры другие.
    std::uint64_t revision() const;

    // Копию идущей игры забыть: снова рисуется ресурс (редактор после
    // правки файла).
    void resetChanges();

protected:
    // Столкновения экземпляров живут в мире физики сцены: он появляется
    // вместе с растительностью.
    void onEnterScene() override;

private:
    // Копия для правок; живёт, пока её не забудут.
    FoliageData& editable();

    std::optional<FoliageData> m_changed;
    std::uint64_t m_changes = 0;
};

} // namespace yqlora
