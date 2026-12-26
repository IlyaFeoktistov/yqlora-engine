#pragma once

#include <array>
#include <string_view>

namespace yqlora {

// Каналы отладочной отрисовки навигации (NavigationWorld::drawDebug).

// Запечённые карты областей: многоугольники, края карты ярче.
inline constexpr std::string_view kNavigationMapDebugChannel = "navigation.map";
// Агенты: радиус обхода, путь до цели, скорость.
inline constexpr std::string_view kNavigationAgentsDebugChannel = "navigation.agents";

inline constexpr std::array kNavigationDebugChannels{
    kNavigationMapDebugChannel,
    kNavigationAgentsDebugChannel,
};

} // namespace yqlora
