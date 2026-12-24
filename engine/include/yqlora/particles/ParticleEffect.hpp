#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

inline constexpr std::string_view kParticleEffectFileExtension = ".yparticles";

inline constexpr float kDefaultParticleDuration = 5.0f;
// Короче цикл не бывает: цикл нулевой длины крутился бы бесконечно за кадр.
inline constexpr float kMinParticleDuration = 0.05f;
inline constexpr int kDefaultMaxParticles = 1000;
inline constexpr int kMaxParticlesLimit = 1000000;
inline constexpr float kDefaultParticleStretch = 0.1f;
// Поле текстуры шейдеров частиц движка (и шаблона): его заменяет texture эффекта.
inline constexpr std::string_view kParticleTextureSlot = "baseColorMap";

// Где живут частицы: World - остаются там, где родились, когда узел
// движется (дым за машиной); Local - движутся вместе с узлом (огонь факела
// в руке).
enum class ParticleSpace : std::uint8_t {
    World,
    Local,
};

// Как рисуется частица: квадрат лицом к камере, он же вытянутый вдоль
// скорости, квадрат, лежащий в плоскости XZ, или меш mesh.
enum class ParticleRender : std::uint8_t {
    Billboard,
    StretchedBillboard,
    HorizontalBillboard,
    Mesh,
};

// Модуль эффекта: тип (имя записи модуля, ParticleModuleType::name), включён
// ли он и значения полей по описанию его записи. Модуль неизвестного типа
// (из более новой версии или с опечаткой) хранит себя как был в файле
// (unknownSource, JSON) и записывается обратно без изменений; частицы его
// пропускают.
struct ParticleModule {
    std::string type;
    bool enabled = true;
    RecordValue fields;
    std::string unknownSource;

    bool operator==(const ParticleModule&) const = default;
};

// Ресурс эффекта частиц (.yparticles): что эмиттер делает с частицами. О
// сцене и о GPU не знает: им пользуются ParticleEmitter и рендер.
struct ParticleEffectData {
    static constexpr std::string_view kResourceKind = kinds::kParticleEffect;

    // Цикл эффекта, секунды: время кривых начальных значений и вспышек.
    float duration = kDefaultParticleDuration;
    bool loop = true;
    // Больше живых частиц у одного эмиттера не бывает: новые не рождаются.
    int maxParticles = kDefaultMaxParticles;
    ParticleSpace space = ParticleSpace::World;
    Ref<MaterialAsset> material;
    // Картинка частицы поверх текстуры материала: достаточно её, чтобы
    // частицы стали своими (искры, дым, листья), без своего материала.
    // Пусто - текстура материала.
    Ref<TextureAsset> texture;
    ParticleRender render = ParticleRender::Billboard;
    // Меш частицы при render == Mesh.
    Ref<MeshData> mesh;
    // StretchedBillboard: частица длиннее своего размера на путь за stretch
    // секунд при её скорости.
    float stretch = kDefaultParticleStretch;
    // Модули по порядку в файле; работают они в порядке particleModuleTypes().
    std::vector<ParticleModule> modules;

    bool operator==(const ParticleEffectData&) const = default;
};

// duration не меньше kMinParticleDuration, maxParticles в [0, kMaxParticlesLimit].
YQLORA_API ParticleEffectData sanitized(ParticleEffectData effect);

// С чего начинается новый эффект ("Создать > Эффект частиц"): рождение,
// конус, начальные значения и затухание к концу жизни - сразу видно, что
// частицы летят.
YQLORA_API ParticleEffectData newParticleEffect();

struct ParticleEmit;
struct ParticleSpawn;
struct ParticleUpdate;

// Тип модуля частиц: имя в файле, описание полей его записи (для файла и
// инспектора) и шаги, которые он делает с частицами. Значения полей модуль
// получает один раз, при подготовке эффекта (decode), а не каждый кадр.
struct YQLORA_API ParticleModuleType {
    using Decoded = std::shared_ptr<const void>;

    std::string_view name;
    const Property* fields = nullptr;
    Decoded (*decode)(const RecordValue& fields) = nullptr;
    // Сколько частиц родить за отрезок; nullptr - модуль не рождает.
    int (*emit)(const void* module, ParticleEmit& step) = nullptr;
    // Начальные значения новых частиц; nullptr - модуль их не задаёт.
    void (*spawn)(const void* module, ParticleSpawn& step) = nullptr;
    // Шаг живых частиц; nullptr - модуль их не меняет.
    void (*update)(const void* module, ParticleUpdate& step) = nullptr;

    // Значения полей нового модуля.
    RecordValue defaults() const;
};

// Типы модулей движка в порядке работы: модули эффекта выполняются в этом
// порядке, а не в порядке файла.
YQLORA_API std::span<const ParticleModuleType> particleModuleTypes();

// nullptr - такого типа нет.
YQLORA_API const ParticleModuleType* findParticleModuleType(std::string_view name);

// Модуль из записи T (EmissionModule, GravityModule и другие).
template <Record T>
ParticleModule makeParticleModule(const T& module = T{}, bool enabled = true)
{
    ParticleModule result;
    result.type = std::string(T::kModuleName);
    result.enabled = enabled;
    result.fields = PropertyStorage<T>::store(module);

    return result;
}

// Значения первого модуля типа T в эффекте; nullopt - такого модуля нет.
template <Record T>
std::optional<T> findParticleModule(const ParticleEffectData& effect)
{
    for (const ParticleModule& module : effect.modules) {
        if (module.type == T::kModuleName && module.unknownSource.empty()) {
            return PropertyStorage<T>::load(module.fields);
        }
    }

    return std::nullopt;
}

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::ParticleSpace, "World", "Local")
YQLORA_ENUM_NAMES(yqlora::ParticleRender, "Billboard", "StretchedBillboard", "HorizontalBillboard", "Mesh")

// Поля эффекта, кроме модулей: модули пишутся каждый по своей записи.
YQLORA_RECORD(
    yqlora::ParticleEffectData,
    field("duration", &yqlora::ParticleEffectData::duration).min(yqlora::kMinParticleDuration),
    field("loop", &yqlora::ParticleEffectData::loop),
    field("maxParticles", &yqlora::ParticleEffectData::maxParticles).range(0.0f, yqlora::kMaxParticlesLimit),
    field("space", &yqlora::ParticleEffectData::space),
    field("material", &yqlora::ParticleEffectData::material)
        .resource(yqlora::kinds::kMaterial, yqlora::uses::kParticleMaterial),
    field("texture", &yqlora::ParticleEffectData::texture),
    field("render", &yqlora::ParticleEffectData::render),
    field("mesh", &yqlora::ParticleEffectData::mesh).shownWhen("render", {"Mesh"}),
    field("stretch", &yqlora::ParticleEffectData::stretch).min(0.0f).shownWhen("render", {"StretchedBillboard"})
)
