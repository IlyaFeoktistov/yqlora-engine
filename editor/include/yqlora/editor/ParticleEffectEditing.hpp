#pragma once

#include "yqlora/particles/ParticleEffect.hpp"

#include <cstddef>
#include <vector>

namespace yqlora::editor {

// Что инспектор эффекта частиц делает со списком модулей, без ImGui.

// Типы модулей, которых в эффекте ещё нет, в порядке работы: их предлагает
// меню "Добавить модуль" (два модуля одного типа почти никогда не нужны).
std::vector<const ParticleModuleType*> modulesToAdd(const ParticleEffectData& effect);

// Модуль типа type со значениями по умолчанию в конец списка; его номер.
std::size_t addModule(ParticleEffectData& effect, const ParticleModuleType& type);

void removeModule(ParticleEffectData& effect, std::size_t index);

// Тип модуля index; nullptr - модуль неизвестного типа (хранится как был).
const ParticleModuleType* moduleType(const ParticleEffectData& effect, std::size_t index);

} // namespace yqlora::editor
