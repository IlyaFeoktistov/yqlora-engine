#pragma once

#include "yqlora/audio/AudioBus.hpp"
#include "yqlora/core/Export.hpp"

#include <memory>

struct ma_engine;

namespace yqlora {

// Эффект шины как узел графа miniaudio: вход - звук шины, выход - дальше
// по цепочке. Параметры меняются на ходу, звук не прерывается.
class YQLORA_API AudioEffectNode {
public:
    virtual ~AudioEffectNode() = default;

    // ma_node* (в miniaudio это void*).
    virtual void* node() = 0;

    // Новые параметры эффекта того же типа. false - на ходу их не поменять
    // (у задержки другая длина): нужен новый узел.
    virtual bool update(const AudioEffect& effect) = 0;
};

// Узел эффекта effect в графе движка engine; nullptr - не создался.
YQLORA_API std::unique_ptr<AudioEffectNode> makeAudioEffectNode(ma_engine& engine, const AudioEffect& effect);

} // namespace yqlora
