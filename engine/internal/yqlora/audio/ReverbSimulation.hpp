#pragma once

#include "yqlora/audio/AudioSpatial.hpp"
#include "yqlora/core/Export.hpp"

#include <cstdint>
#include <functional>
#include <memory>

namespace yqlora {

class Acoustics;
struct StaticTriangle;

// Длина отклика помещения, секунды: хвост большого каменного зала.
inline constexpr float kReverbDuration = 2.0f;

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
    using TriangleSource = std::function<void(const std::function<void(const StaticTriangle&)>&)>;
    void setGeometry(std::uint64_t revision, const TriangleSource& collect);

    void setListener(const AudioEar& ear);

    // Последний посчитанный отклик.
    ReverbResponse response() const;

    // Посчитать отклик сейчас, в этом потоке (тесты, загрузка уровня).
    void simulateNow();

private:
    struct State;

    std::unique_ptr<State> m_state;
};

} // namespace yqlora
