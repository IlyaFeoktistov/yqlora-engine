#pragma once

#include <array>
#include <string_view>

namespace yqlora {

// Канал отладочной отрисовки восприятия (AiWorld::drawDebug): конусы зрения,
// лучи к видимым целям, места, где цели видели последний раз, и шумы.
inline constexpr std::string_view kPerceptionDebugChannel = "ai.perception";

inline constexpr std::array kAiDebugChannels{
    kPerceptionDebugChannel,
};

} // namespace yqlora
