#pragma once

#include "yqlora/core/Export.hpp"

namespace yqlora {

// Громкость звука хранится множителем 0..1 (1 - как записано), а люди
// привыкли к децибелам от полной шкалы: 0 дБ - потолок, тише - с минусом,
// -6 дБ - примерно вдвое тише по амплитуде. Ниже kMinDecibels - тишина.
inline constexpr float kMinDecibels = -60.0f;

// Множитель volume в децибелах; 0 и меньше - kMinDecibels (тишина).
YQLORA_API float volumeToDecibels(float volume);

// Децибелы в множитель; kMinDecibels и ниже - 0 (тишина).
YQLORA_API float decibelsToVolume(float decibels);

} // namespace yqlora
