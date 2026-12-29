#pragma once

#include "yqlora/audio/AcousticScene.hpp"
#include "yqlora/audio/AudioOcclusion.hpp"
#include "yqlora/audio/AudioSpatial.hpp"
#include "yqlora/core/Export.hpp"

#include "yqlora/math/Pose.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <span>

namespace yqlora {

class Acoustics;
struct AcousticProbeData;

// Длина отклика помещения, секунды: хвост большого каменного зала.
inline constexpr float kReverbDuration = 2.0f;
// Лучи от слушателя и сколько раз каждый отражается: больше - точнее хвост,
// дольше расчёт. Одни и те же для расчёта на ходу и запекания в пробы, чтобы
// запечённое звучало как живое.
inline constexpr int kReverbRays = 4096;
inline constexpr int kReverbBounces = 16;
inline constexpr int kDiffuseSamples = 32;
// Амбисоника первого порядка: четыре канала направлений отклика.
inline constexpr int kReverbOrder = 1;
inline constexpr int kReverbChannels = (kReverbOrder + 1) * (kReverbOrder + 1);
// Ближе этого к поверхности энергия считается как на этом расстоянии, м.
inline constexpr float kIrradianceMinDistance = 1.0f;
// Смешанный отзвук: столько секунд отклика - точная свёртка, дальше -
// искусственный хвост по оценке затухания (лучи с ограниченным числом
// отражений сами длинный хвост не дотягивают), с перекрытием на стыке.
inline constexpr float kHybridTransition = 1.0f;
inline constexpr float kHybridOverlap = 0.25f;
// Видимость проб для путей вокруг препятствий: каждая проба - шар такого
// радиуса, по нему столько точек; две пробы видят друг друга, если открыта
// такая доля лучей между точками и они не дальше visRange. Пути длиннее
// pathRange не ищутся. Одни и те же при запекании и в игре.
inline constexpr int kPathVisSamples = 16;
inline constexpr float kPathVisRadius = 0.1f;
inline constexpr float kPathVisThreshold = 0.1f;
inline constexpr float kPathVisRange = 50.0f;
inline constexpr float kPathRange = 100.0f;
// Амбисоника направлений обхода.
inline constexpr int kPathOrder = 1;

// Отклик помещения вокруг слушателя для смешанного эффекта отражений
// Steam Audio: начало - свёртка с IR (IPLReflectionEffectIR, ручка), дальше
// - искусственный хвост по временам затухания трёх полос (RT60), с
// поправкой eq на стыке после delay отсчётов. ir == nullptr - ещё не
// посчитан.
struct ReverbResponse {
    void* ir = nullptr;
    int irSize = 0;
    int channels = 0;
    float reverbTimes[3]{};
    float eq[3]{};
    int delay = 0;
};

// Звук по геометрии мира (Steam Audio): сцена из треугольников неподвижных
// тел с их материалами, один симулятор и рабочий поток, который несколько
// раз в секунду считает отражения вокруг слушателя (один источник в его
// точке: отзвук общий для всех звуков, так дешевле всего) и пути звуков
// вокруг препятствий по запечённым пробам (источник на каждый звук; пути
// проверяются по нынешней сцене, закрытая дверь путь обрывает). Главный
// поток только отдаёт геометрию, слушателя и звуки и забирает результат,
// не ожидая потока.
class YQLORA_API AcousticSimulation {
public:
    explicit AcousticSimulation(const Acoustics& acoustics);
    ~AcousticSimulation();

    AcousticSimulation(const AcousticSimulation&) = delete;
    AcousticSimulation& operator=(const AcousticSimulation&) = delete;

    bool valid() const;

    // Геометрия мира под номером revision: если номер другой, collect
    // отдаёт все треугольники, и сцена строится заново (поток подхватит её
    // перед следующим расчётом), но не чаще раза в секунду; immediately -
    // сейчас же (загрузка уровня, тесты).
    void setGeometry(std::uint64_t revision, const TriangleSource& collect, bool immediately = false);

    // Подвижные меши: неподвижные тела, которые двигают (дверь на петле), в
    // сцене отдельно от остального мира. В bodies - тело и его положение и
    // поворот; collect(body, visit) отдаёт треугольники тела в его осях и
    // зовётся, только когда тела ещё нет или revision другая. Дальше поток
    // только двигает меш тела, сцена не перестраивается.
    struct MovedBody {
        std::uint64_t id = 0;
        Pose pose;
    };
    using MovedTriangles = std::function<void(std::uint64_t, const std::function<void(const StaticTriangle&)>&)>;
    void setMovedBodies(std::uint64_t revision, std::span<const MovedBody> bodies, const MovedTriangles& collect);

    void setListener(const AudioEar& ear);

    // Что считать: отзвук по геометрии, пути вокруг препятствий.
    void setEnabled(bool reflections, bool pathing);

    // Звук, которому искать пути вокруг препятствий; живёт до removePathSource.
    using PathSourceId = std::uint64_t;
    PathSourceId addPathSource();
    void removePathSource(PathSourceId id);
    void setPathSource(PathSourceId id, const Vec3& position);
    // Последний посчитанный обход; без проб с путями - не найден.
    AroundPath around(PathSourceId id) const;

    // Запечённые пробы, по которым брать отклик вместо расчёта лучами и
    // искать пути (слушатель в их коробке); nullptr - отклик на ходу, путей нет. Пробы подхватит
    // поток перед следующим расчётом; загруженные пробы остаются в памяти,
    // пока жив расчёт, и второй раз не читаются.
    void setProbes(std::shared_ptr<const AcousticProbeData> probes);

    // Последний отклик взят из запечённых проб.
    bool baked() const;

    // Последний посчитанный отклик.
    ReverbResponse response() const;

    // Посчитать отклик сейчас, в этом потоке (тесты, загрузка уровня).
    void simulateNow();

private:
    struct State;

    std::unique_ptr<State> m_state;
};

} // namespace yqlora
