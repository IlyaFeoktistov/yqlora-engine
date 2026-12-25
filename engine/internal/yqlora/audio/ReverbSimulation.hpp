#pragma once

#include "yqlora/audio/AcousticScene.hpp"
#include "yqlora/audio/AudioSpatial.hpp"
#include "yqlora/core/Export.hpp"

#include <cstdint>
#include <memory>

namespace yqlora {

class Acoustics;
struct ReverbProbeData;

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

// Отражения звука вокруг слушателя по геометрии мира (Steam Audio):
// сцена из треугольников неподвижных тел с их материалами, симулятор с
// одним источником в точке слушателя (отзвук общий для всех звуков, так
// дешевле всего) и рабочий поток, который пересчитывает отклик несколько
// раз в секунду. Главный поток только отдаёт геометрию и слушателя и
// забирает отклик, не ожидая потока.
class YQLORA_API ReverbSimulation {
public:
    explicit ReverbSimulation(const Acoustics& acoustics);
    ~ReverbSimulation();

    ReverbSimulation(const ReverbSimulation&) = delete;
    ReverbSimulation& operator=(const ReverbSimulation&) = delete;

    bool valid() const;

    // Геометрия мира под номером revision: если номер другой, collect
    // отдаёт все треугольники, и сцена строится заново (поток подхватит её
    // перед следующим расчётом), но не чаще раза в секунду.
    void setGeometry(std::uint64_t revision, const TriangleSource& collect);

    void setListener(const AudioEar& ear);

    // Запечённые пробы, по которым брать отклик вместо расчёта лучами
    // (слушатель в их коробке); nullptr - считать на ходу. Пробы подхватит
    // поток перед следующим расчётом; загруженные пробы остаются в памяти,
    // пока жив расчёт, и второй раз не читаются.
    void setProbes(std::shared_ptr<const ReverbProbeData> probes);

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
