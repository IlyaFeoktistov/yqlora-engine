#pragma once

#include "yqlora/math/Curve.hpp"
#include "yqlora/math/Gradient.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/math/Noise.hpp"
#include "yqlora/particles/ParticleEffect.hpp"
#include "yqlora/particles/ParticleValues.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/render/DecalSystem.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/scene/Layers.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

// Модули эффекта частиц: каждый - запись со своими полями и именем типа
// в файле (kModuleName). Что модуль делает с частицами - его функция в
// движке (ParticleSteps.hpp), а список типов - particleModuleTypes():
// новый модуль - новая запись, функция и строка в этом списке.

namespace yqlora {

// Начальные значения частицы, когда эффект их не задаёт (нет модуля Start).
inline constexpr float kDefaultParticleLifetime = 5.0f;
inline constexpr float kDefaultParticleSpeed = 5.0f;
inline constexpr float kDefaultParticleSize = 1.0f;
inline constexpr float kDefaultEmissionRate = 10.0f;
inline constexpr int kDefaultBurstCount = 10;
inline constexpr float kDefaultShapeRadius = 1.0f;
inline constexpr float kDefaultConeAngle = 25.0f;
inline constexpr float kMaxConeAngle = 90.0f;
inline constexpr float kFullArc = 360.0f;
inline constexpr float kDefaultSpinSpeed = 45.0f;
inline constexpr float kDefaultParticleNoiseFrequency = 0.5f;

// Вспышка: count частиц сразу в миг time (секунды от начала цикла
// эффекта), и ещё cycles - 1 раз через interval секунд.
struct ParticleBurst {
    float time = 0.0f;
    int count = kDefaultBurstCount;
    int cycles = 1;
    float interval = 0.0f;

    bool operator==(const ParticleBurst&) const = default;
};

// Сколько частиц рождается: rate в секунду (кривая - по доле длительности
// эффекта), ratePerMeter на метр, пройденный узлом (след за движущимся
// предметом), и вспышки.
struct EmissionModule {
    static constexpr std::string_view kModuleName = "Emission";

    ParticleFloat rate = constantValue(kDefaultEmissionRate);
    float ratePerMeter = 0.0f;
    std::vector<ParticleBurst> bursts;

    bool operator==(const EmissionModule&) const = default;
};

// Фигура, из которой вылетают частицы, в осях узла. Ось фигуры - +Y.
enum class ParticleShape : std::uint8_t {
    // Из центра вдоль оси.
    Point,
    // Из шара, от центра наружу.
    Sphere,
    // Из верхней половины шара, наружу.
    Hemisphere,
    // Из круга radius в плоскости XZ, расходясь на угол angle от оси.
    Cone,
    // Из коробки boxSize вдоль оси.
    Box,
    // Из круга в плоскости XZ, от центра наружу.
    Circle,
    // С отрезка длиной 2 * radius вдоль X, вдоль оси.
    Edge,
    // С поверхности меша mesh, вдоль нормали.
    Mesh,
    // Вдоль сплайна (Spline) на узле эмиттера, равномерно по длине, по верху
    // его рамки.
    Spline,
};

struct ShapeModule {
    static constexpr std::string_view kModuleName = "Shape";

    ParticleShape shape = ParticleShape::Cone;
    float radius = kDefaultShapeRadius;
    // Доля радиуса, из которой вылетают: 1 - весь объём, 0 - только поверхность.
    float radiusThickness = 1.0f;
    // Градусы.
    float angle = kDefaultConeAngle;
    // Часть круга, градусы: 360 - весь.
    float arc = kFullArc;
    Vec3 boxSize{1.0f};
    Ref<MeshData> mesh;
    // Насколько направление случайное: 0 - по фигуре, 1 - в любую сторону.
    float randomDirection = 0.0f;

    bool operator==(const ShapeModule&) const = default;
};

// Начальные значения частицы; время кривых - доля длительности эффекта.
struct StartModule {
    static constexpr std::string_view kModuleName = "Start";

    // Секунды.
    ParticleFloat lifetime = constantValue(kDefaultParticleLifetime);
    // М/с вдоль направления фигуры.
    ParticleFloat speed = constantValue(kDefaultParticleSpeed);
    // Сторона квадрата частицы, м.
    ParticleFloat size = constantValue(kDefaultParticleSize);
    // Поворот в плоскости экрана, градусы.
    ParticleFloat rotation = constantValue(0.0f);
    ParticleColor color;

    bool operator==(const StartModule&) const = default;
};

// Тяготение мира (PhysicsWorld::gravity), умноженное на scale.
struct GravityModule {
    static constexpr std::string_view kModuleName = "Gravity";

    float scale = 1.0f;

    bool operator==(const GravityModule&) const = default;
};

// Сопротивление: скорость теряет долю drag в секунду (затухание по
// экспоненте, от длины кадра не зависит).
struct DragModule {
    static constexpr std::string_view kModuleName = "Drag";

    float drag = 1.0f;

    bool operator==(const DragModule&) const = default;
};

// Скорость поверх своей скорости частицы, м/с по осям пространства эффекта;
// время кривых - доля прожитого.
struct VelocityOverLifetimeModule {
    static constexpr std::string_view kModuleName = "VelocityOverLifetime";

    ParticleFloat x;
    ParticleFloat y;
    ParticleFloat z;

    bool operator==(const VelocityOverLifetimeModule&) const = default;
};

// Цвет частицы - начальный, умноженный на градиент по доле прожитого.
struct ColorOverLifetimeModule {
    static constexpr std::string_view kModuleName = "ColorOverLifetime";

    Gradient gradient;

    bool operator==(const ColorOverLifetimeModule&) const = default;
};

// Размер частицы - начальный, умноженный на кривую по доле прожитого.
struct SizeOverLifetimeModule {
    static constexpr std::string_view kModuleName = "SizeOverLifetime";

    Curve curve = constantCurve(1.0f);

    bool operator==(const SizeOverLifetimeModule&) const = default;
};

// Вращение в плоскости экрана, градусы в секунду; время кривой - доля прожитого.
struct RotationOverLifetimeModule {
    static constexpr std::string_view kModuleName = "RotationOverLifetime";

    ParticleFloat speed = constantValue(kDefaultSpinSpeed);

    bool operator==(const RotationOverLifetimeModule&) const = default;
};

// Турбулентность: скорость поверх своей из шума в точке частицы, по шуму на
// каждую ось, strength м/с при значении шума 1 (время кривой - доля
// прожитого). Шум течёт со скоростью scroll (м/с), поэтому узор вихрей
// движется, а не стоит на месте.
struct NoiseModule {
    static constexpr std::string_view kModuleName = "Noise";

    // Общий шум из .ynoise; пусто - свой шум settings.
    Ref<NoiseAsset> noise{};
    NoiseSettings settings{.frequency = kDefaultParticleNoiseFrequency};
    ParticleFloat strength = constantValue(1.0f);
    Vec3 scroll{0.0f};

    bool operator==(const NoiseModule&) const = default;
};

// Ветер сцены (WindSystem): скорость частицы тянется к скорости ветра в
// её точке с темпом influence в секунду, как воздух, который несёт её с
// собой: 1 - лёгкий дым догоняет ветер примерно за секунду, 0 - ветер не
// действует. Без зон ветра ничего не делает.
struct WindModule {
    static constexpr std::string_view kModuleName = "Wind";

    float influence = 1.0f;

    bool operator==(const WindModule&) const = default;
};

// Кадры текстуры по сетке columns x rows (слева направо, сверху вниз) за
// время жизни: frame - доля всех кадров по доле прожитого, cycles - сколько
// раз кадры проходятся за жизнь.
struct SpriteSheetModule {
    static constexpr std::string_view kModuleName = "SpriteSheet";

    int columns = 1;
    int rows = 1;
    ParticleFloat frame = curveValue(
        Curve{
            {{.time = 0.0f, .value = 0.0f, .tangent = CurveTangent::Linear},
             {.time = 1.0f, .value = 1.0f, .tangent = CurveTangent::Linear}}
        }
    );
    float cycles = 1.0f;

    bool operator==(const SpriteSheetModule&) const = default;
};

// С чем сталкиваются частицы: со своими плоскостями или с коллайдерами
// физического мира (лучом по пути частицы за шаг).
enum class ParticleCollisionMode : std::uint8_t {
    Planes,
    World,
};

// Плоскость в мире: точка на ней и нормаль, частицы - с её стороны.
struct CollisionPlane {
    Vec3 point{0.0f};
    Vec3 normal{0.0f, 1.0f, 0.0f};

    bool operator==(const CollisionPlane&) const = default;
};

inline constexpr float kDefaultParticleBounce = 0.5f;
inline constexpr float kDefaultParticleDecalSize = 0.2f;
inline constexpr float kDefaultParticleDecalLifetime = 10.0f;
inline constexpr float kDefaultParticleDecalsPerSecond = 20.0f;

// Частицы отскакивают: скорость вдоль нормали отражается с долей bounce,
// вдоль поверхности теряет долю dampen; каждый удар отнимает долю
// lifetimeLoss всей жизни (1 - частица гаснет при ударе). Радиус частицы -
// половина её размера, умноженная на radiusScale. С материалом decal удар
// оставляет декаль из пула (DecalSystem) в точке удара: капли, искры,
// брызги - с вероятностью decalChance и не больше decalsPerSecond в секунду
// у эмиттера; новый след заменяет свой прежний рядом (decalReplaceShare).
struct CollisionModule {
    static constexpr std::string_view kModuleName = "Collision";

    ParticleCollisionMode mode = ParticleCollisionMode::World;
    std::vector<CollisionPlane> planes{CollisionPlane{}};
    LayerMask layers = kAllLayers;
    float bounce = kDefaultParticleBounce;
    float dampen = 0.0f;
    float lifetimeLoss = 0.0f;
    float radiusScale = 1.0f;
    // Материал декали удара; пусто - следов нет.
    Ref<MaterialAsset> decal;
    // Сторона декали в метрах; сколько она живёт (0 - пока не вытеснит предел).
    float decalSize = kDefaultParticleDecalSize;
    float decalLifetime = kDefaultParticleDecalLifetime;
    float decalChance = 1.0f;
    float decalsPerSecond = kDefaultParticleDecalsPerSecond;
    // Новая декаль заменяет свои прежние ближе этой доли стороны
    // (DecalSpawnOptions::replaceShare); 0 - следы копятся.
    float decalReplaceShare = kDefaultDecalReplaceShare;

    bool operator==(const CollisionModule&) const = default;
};

// Когда вложенный эмиттер рождает частицы.
enum class ParticleSubEvent : std::uint8_t {
    Birth,
    Death,
    Collision,
};

inline constexpr int kDefaultSubEmitterCount = 10;

// Вложенный эмиттер: при рождении, смерти или ударе частицы - count частиц
// эффекта effect в её точке (искры гаснущего фейерверка, брызги капли).
// Частицы берут его фигуру, начальные значения и шаги, а не его рождение;
// скорость частицы-родителя добавляется с долей inheritVelocity. Свои
// вложенные эмиттеры эффекта effect не работают: один уровень.
struct SubEmitterModule {
    static constexpr std::string_view kModuleName = "SubEmitter";

    Ref<ParticleEffectData> effect;
    ParticleSubEvent event = ParticleSubEvent::Death;
    int count = kDefaultSubEmitterCount;
    float inheritVelocity = 0.0f;

    bool operator==(const SubEmitterModule&) const = default;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::ParticleCollisionMode, "Planes", "World")
YQLORA_ENUM_NAMES(yqlora::ParticleSubEvent, "Birth", "Death", "Collision")

YQLORA_RECORD(
    yqlora::CollisionPlane,
    field("point", &yqlora::CollisionPlane::point),
    field("normal", &yqlora::CollisionPlane::normal)
)

YQLORA_RECORD(
    yqlora::CollisionModule,
    field("mode", &yqlora::CollisionModule::mode),
    field("planes", &yqlora::CollisionModule::planes).shownWhen("mode", {"Planes"}),
    field("layers", &yqlora::CollisionModule::layers, PropertyHint::Layers).shownWhen("mode", {"World"}),
    field("bounce", &yqlora::CollisionModule::bounce).range(0.0f, 1.0f),
    field("dampen", &yqlora::CollisionModule::dampen).range(0.0f, 1.0f),
    field("lifetimeLoss", &yqlora::CollisionModule::lifetimeLoss).range(0.0f, 1.0f),
    field("radiusScale", &yqlora::CollisionModule::radiusScale).min(0.0f),
    field("decal", &yqlora::CollisionModule::decal).resource(yqlora::kinds::kMaterial, yqlora::uses::kDecalMaterial),
    field("decalSize", &yqlora::CollisionModule::decalSize).min(0.0f),
    field("decalLifetime", &yqlora::CollisionModule::decalLifetime).min(0.0f),
    field("decalChance", &yqlora::CollisionModule::decalChance).range(0.0f, 1.0f),
    field("decalsPerSecond", &yqlora::CollisionModule::decalsPerSecond).min(0.0f),
    field("decalReplaceShare", &yqlora::CollisionModule::decalReplaceShare).min(0.0f)
)

YQLORA_RECORD(
    yqlora::SubEmitterModule,
    field("effect", &yqlora::SubEmitterModule::effect),
    field("event", &yqlora::SubEmitterModule::event),
    field("count", &yqlora::SubEmitterModule::count).min(0.0f),
    field("inheritVelocity", &yqlora::SubEmitterModule::inheritVelocity).range(0.0f, 1.0f)
)

YQLORA_ENUM_NAMES(
    yqlora::ParticleShape,
    "Point",
    "Sphere",
    "Hemisphere",
    "Cone",
    "Box",
    "Circle",
    "Edge",
    "Mesh",
    "Spline"
)

YQLORA_RECORD(
    yqlora::ParticleBurst,
    field("time", &yqlora::ParticleBurst::time).min(0.0f),
    field("count", &yqlora::ParticleBurst::count).min(0.0f),
    field("cycles", &yqlora::ParticleBurst::cycles).min(1.0f),
    field("interval", &yqlora::ParticleBurst::interval).min(0.0f)
)

YQLORA_RECORD(
    yqlora::EmissionModule,
    field("rate", &yqlora::EmissionModule::rate),
    field("ratePerMeter", &yqlora::EmissionModule::ratePerMeter).min(0.0f),
    field("bursts", &yqlora::EmissionModule::bursts)
)

YQLORA_RECORD(
    yqlora::ShapeModule,
    field("shape", &yqlora::ShapeModule::shape),
    field("radius", &yqlora::ShapeModule::radius)
        .min(0.0f)
        .shownWhen("shape", {"Sphere", "Hemisphere", "Cone", "Circle", "Edge"}),
    field("radiusThickness", &yqlora::ShapeModule::radiusThickness)
        .range(0.0f, 1.0f)
        .shownWhen("shape", {"Sphere", "Hemisphere", "Cone", "Circle"}),
    field("angle", &yqlora::ShapeModule::angle, PropertyHint::Angle)
        .range(0.0f, yqlora::kMaxConeAngle)
        .shownWhen("shape", {"Cone"}),
    field("arc", &yqlora::ShapeModule::arc, PropertyHint::Angle)
        .range(0.0f, yqlora::kFullArc)
        .shownWhen("shape", {"Cone", "Circle"}),
    field("boxSize", &yqlora::ShapeModule::boxSize).shownWhen("shape", {"Box"}),
    field("mesh", &yqlora::ShapeModule::mesh).shownWhen("shape", {"Mesh"}),
    field("randomDirection", &yqlora::ShapeModule::randomDirection).range(0.0f, 1.0f)
)

YQLORA_RECORD(
    yqlora::StartModule,
    field("lifetime", &yqlora::StartModule::lifetime),
    field("speed", &yqlora::StartModule::speed),
    field("size", &yqlora::StartModule::size),
    field("rotation", &yqlora::StartModule::rotation),
    field("color", &yqlora::StartModule::color)
)

YQLORA_RECORD(yqlora::GravityModule, field("scale", &yqlora::GravityModule::scale))

YQLORA_RECORD(yqlora::DragModule, field("drag", &yqlora::DragModule::drag).min(0.0f))

YQLORA_RECORD(
    yqlora::VelocityOverLifetimeModule,
    field("x", &yqlora::VelocityOverLifetimeModule::x),
    field("y", &yqlora::VelocityOverLifetimeModule::y),
    field("z", &yqlora::VelocityOverLifetimeModule::z)
)

YQLORA_RECORD(yqlora::ColorOverLifetimeModule, field("gradient", &yqlora::ColorOverLifetimeModule::gradient))

YQLORA_RECORD(yqlora::SizeOverLifetimeModule, field("curve", &yqlora::SizeOverLifetimeModule::curve))

YQLORA_RECORD(yqlora::RotationOverLifetimeModule, field("speed", &yqlora::RotationOverLifetimeModule::speed))

YQLORA_RECORD(
    yqlora::NoiseModule,
    field("noise", &yqlora::NoiseModule::noise),
    field("settings", &yqlora::NoiseModule::settings),
    field("strength", &yqlora::NoiseModule::strength),
    field("scroll", &yqlora::NoiseModule::scroll)
)

YQLORA_RECORD(yqlora::WindModule, field("influence", &yqlora::WindModule::influence).min(0.0f))

YQLORA_RECORD(
    yqlora::SpriteSheetModule,
    field("columns", &yqlora::SpriteSheetModule::columns).min(1.0f),
    field("rows", &yqlora::SpriteSheetModule::rows).min(1.0f),
    field("frame", &yqlora::SpriteSheetModule::frame),
    field("cycles", &yqlora::SpriteSheetModule::cycles).min(0.0f)
)
