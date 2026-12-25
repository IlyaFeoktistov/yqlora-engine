#pragma once

#include "yqlora/audio/AudioSpatial.hpp"
#include "yqlora/audio/ReverbSimulation.hpp"
#include "yqlora/core/Export.hpp"

#include <memory>

struct ma_engine;

namespace yqlora {

class Acoustics;

// Что узел отзвука делает сейчас: отклик помещения, куда смотрит слушатель
// (отклик - в осях мира) и HRTF или колонки.
struct ReverbNodeParams {
    ReverbResponse response;
    AudioEar ear;
    bool binaural = true;
};

// Отзвук вокруг слушателя, узел графа miniaudio: вход - сумма долей звуков
// в отзвук (моно, второй выход узлов пространства голосов), выход -
// стерео. Смешанный отзвук Steam Audio (свёртка начала и искусственный
// хвост) в амбисонике, затем HRTF или
// колонки по повороту слушателя. Хвост доигрывает и без входа.
class YQLORA_API AudioReverbNode {
public:
    AudioReverbNode(ma_engine& engine, const Acoustics& acoustics);
    ~AudioReverbNode();

    AudioReverbNode(const AudioReverbNode&) = delete;
    AudioReverbNode& operator=(const AudioReverbNode&) = delete;

    bool valid() const;

    // ma_node* (в miniaudio это void*).
    void* node();

    void setParams(const ReverbNodeParams& params);

    // Состояние узла: открыто для его обработчика в аудиопотоке.
    struct State;

private:
    std::unique_ptr<State> m_state;
};

} // namespace yqlora
