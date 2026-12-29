#pragma once

#include "yqlora/core/Export.hpp"

#include <string_view>

namespace yqlora {

class Scene;
struct FrameData;

// Действие, которое переключает оверлей статистики (F3 по умолчанию).
inline constexpr std::string_view kStatisticsAction = "Statistics";

// Статистика кадра сцены игры: действие kStatisticsAction переключает
// уровень (если FrameStats::toggleAllowed), пока статистику смотрят -
// узлы, компоненты и тела сцены идут в текущий кадр, а оверлей - поверх
// интерфейса игрока в frame.ui. Зовётся после extractUi.
YQLORA_API void extractStats(Scene& scene, FrameData& frame);

} // namespace yqlora
