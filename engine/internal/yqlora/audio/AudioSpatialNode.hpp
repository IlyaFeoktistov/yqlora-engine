#pragma once

#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/audio/AudioOcclusion.hpp"
#include "yqlora/audio/AudioSpatial.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"

#include <cstdint>
#include <memory>

struct ma_engine;

namespace yqlora {

// Самая долгая задержка по скорости звука, секунды: около километра.
inline constexpr float kMaxSoundDelay = 3.0f;

// Что узел пространства делает со звуком сейчас.
struct SpatialNodeParams {
    // Откуда звук в пространстве слушателя (вправо +X, вверх +Y, вперёд -Z),
    // единичный.
    Vec3 direction{0.0f, 0.0f, -1.0f};
    // 0 - звук проходит как есть, 1 - весь в пространстве.
    float spatial = 1.0f;
    // HRTF (наушники); выключено - панорама для колонок.
    bool binaural = true;
    // Сколько от каждой полосы оставляет воздух.
    AcousticBands air{1.0f, 1.0f, 1.0f};
    // Задержка по скорости звука, секунды (0 - нет).
    float delay = 0.0f;
    // Доля прямого звука, которую не закрыли стены, и что стены пропускают
    // по полосам из закрытой доли.
    float occlusion = 1.0f;
    AcousticBands transmission{1.0f, 1.0f, 1.0f};
    // Доля звука в отзвук слушателя (второй выход узла), ещё умножается на spatial.
    float reverbSend = 1.0f;
    // Звук, обошедший препятствия, и слушатель, к которому его поворачивать
    // (направления обхода - в осях мира).
    AroundPath around;
    AudioEar ear;
};

// Пространство одного голоса на Steam Audio, узел графа miniaudio между
// звуком и его шиной: воздух гасит высокие (прямой эффект), задержка по
// скорости звука, затем HRTF или панорама и смесь с исходным звуком по
// spatial; поверх - звук, обошедший препятствия (эффект пути Steam Audio:
// полосы и направления обхода, HRTF или панорама по повороту слушателя). Второй выход узла (моно) - доля звука в отзвук слушателя
// (AudioReverbNode). Steam Audio считает кадрами Acoustics::frameSize, поэтому узел
// копит звук и отдаёт его с задержкой в один такой кадр. Параметры задаёт
// главный поток, аудиопоток берёт их, не ожидая.
class YQLORA_API AudioSpatialNode {
public:
    // inputChannels - каналы звука (1 или 2); выход - стерео.
    AudioSpatialNode(ma_engine& engine, const Acoustics& acoustics, std::uint32_t inputChannels);
    ~AudioSpatialNode();

    AudioSpatialNode(const AudioSpatialNode&) = delete;
    AudioSpatialNode& operator=(const AudioSpatialNode&) = delete;

    bool valid() const;

    // ma_node* (в miniaudio это void*); выход 0 - стерео, выход 1 - в отзвук.
    void* node();

    void setParams(const SpatialNodeParams& params);

    // Состояние узла: открыто для его обработчика в аудиопотоке.
    struct State;

private:
    std::unique_ptr<State> m_state;
};

} // namespace yqlora
