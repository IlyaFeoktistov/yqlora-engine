#include "yqlora/particles/ParticleEffect.hpp"
#include "yqlora/particles/ParticleModules.hpp"
#include "yqlora/particles/ParticleSteps.hpp"

#include <array>
#include <memory>

namespace yqlora {

namespace {

// Тип модуля из записи T: шаги - те функции из ParticleSteps.hpp, что есть
// для T.
template <Record T>
ParticleModuleType moduleType()
{
    ParticleModuleType type;
    type.name = T::kModuleName;
    type.fields = &recordProperty<T>();
    type.decode = [](const RecordValue& fields) -> ParticleModuleType::Decoded {
        // Значения не по описанию записи (не тот тип или не то число полей)
        // дали бы чтение мимо: такой модуль работает со значениями по умолчанию.
        if (fields.fields.size() != recordProperty<T>().fields().size()) {
            return std::make_shared<const T>();
        }

        return std::make_shared<const T>(PropertyStorage<T>::load(fields));
    };
    if constexpr (requires(const T& module, ParticleEmit& step) { emitParticles(module, step); }) {
        type.emit = [](const void* module, ParticleEmit& step) {
            return emitParticles(*static_cast<const T*>(module), step);
        };
    }
    if constexpr (requires(const T& module, ParticleSpawn& step) { spawnParticles(module, step); }) {
        type.spawn = [](const void* module, ParticleSpawn& step) {
            spawnParticles(*static_cast<const T*>(module), step);
        };
    }
    if constexpr (requires(const T& module, ParticleUpdate& step) { updateParticles(module, step); }) {
        type.update = [](const void* module, ParticleUpdate& step) {
            updateParticles(*static_cast<const T*>(module), step);
        };
    }

    return type;
}

} // namespace

RecordValue ParticleModuleType::defaults() const
{
    return std::get<RecordValue>(fields->defaultElement());
}

std::span<const ParticleModuleType> particleModuleTypes()
{
    // Порядок работы: тяготение до сопротивления, чтобы сопротивление гасило
    // и набранную за шаг скорость.
    static const std::array kTypes{
        moduleType<EmissionModule>(),
        moduleType<ShapeModule>(),
        moduleType<StartModule>(),
        moduleType<VelocityOverLifetimeModule>(),
        moduleType<NoiseModule>(),
        moduleType<GravityModule>(),
        moduleType<DragModule>(),
        moduleType<WindModule>(),
        // После всех скоростей: удар видит итоговый путь частицы за шаг.
        moduleType<CollisionModule>(),
        moduleType<ColorOverLifetimeModule>(),
        moduleType<SizeOverLifetimeModule>(),
        moduleType<RotationOverLifetimeModule>(),
        moduleType<SpriteSheetModule>(),
        // Шагов нет: частицы вложенного эффекта рождает эмиттер по событиям.
        moduleType<SubEmitterModule>(),
    };

    return kTypes;
}

const ParticleModuleType* findParticleModuleType(std::string_view name)
{
    for (const ParticleModuleType& type : particleModuleTypes()) {
        if (type.name == name) {
            return &type;
        }
    }

    return nullptr;
}

} // namespace yqlora
