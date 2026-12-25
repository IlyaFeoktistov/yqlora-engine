#pragma once

#include "yqlora/audio/AudioChoice.hpp"
#include "yqlora/core/Display.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/input/InputBindings.hpp"
#include "yqlora/render/GraphicsChoice.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <string_view>

namespace yqlora {

class EngineServices;

// Файл настроек пользователя: язык, а у игры и выбор игрока. В папке данных
// пользователя программы; у Play в редакторе выбор игрока - в папке сборки
// проекта (.build), чтобы проверка не трогала выбор игрока выпущенной игры.
inline constexpr std::string_view kUserSettingsFile = "settings.json";

// Выбор игрока по разделам одного файла (settings.json в папке данных
// пользователя игры): display, graphics, audio, input и language - выбранный язык
// игры, под тем же ключом, под которым язык движка пишет Language.
// Чего в файле нет или что в нём неверно - не выбрано; чужие ключи файла
// остаются при записи.

YQLORA_API nlohmann::json displayChoiceToJson(const Display& display);
YQLORA_API void readDisplayChoice(Display& display, const nlohmann::json& json);

YQLORA_API nlohmann::json graphicsChoiceToJson(const GraphicsChoice& graphics);
YQLORA_API void readGraphicsChoice(GraphicsChoice& graphics, const nlohmann::json& json);

// Звук: {"volumes": {"Music": 0.5}, "headphones": true, "acoustics": false}.
YQLORA_API nlohmann::json audioChoiceToJson(const AudioChoice& audio);
YQLORA_API void readAudioChoice(AudioChoice& audio, const nlohmann::json& json);

// Переназначения: {"Jump": {"0": "Space"}} - элемент по номеру привязки.
YQLORA_API nlohmann::json inputChoicesToJson(const InputBindings::Choices& choices);
YQLORA_API InputBindings::Choices inputChoicesFromJson(const nlohmann::json& json);

// Все разделы выбора служб services из файла file; файла нет - ничего не выбрано.
YQLORA_API void readPlayerChoices(EngineServices& services, const std::filesystem::path& file);
// Записывает разделы выбора в file, не трогая остальных его ключей.
YQLORA_API bool writePlayerChoices(const EngineServices& services, const std::filesystem::path& file);

// Растёт с каждым изменением любого выбора игрока у services: по нему
// владелец окна знает, что пора записать файл.
YQLORA_API std::uint64_t playerChoicesRevision(const EngineServices& services);

} // namespace yqlora
