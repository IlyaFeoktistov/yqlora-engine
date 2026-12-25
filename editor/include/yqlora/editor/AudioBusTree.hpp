#pragma once

#include "yqlora/audio/AudioBus.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace yqlora {
class Property;
}

namespace yqlora::editor {

class EditorSession;

// Строка дерева шин: шина (номер в списке раздела Audio) и её глубина.
struct BusRow {
    std::size_t index = 0;
    int depth = 0;

    bool operator==(const BusRow&) const = default;
};

// Шины деревом, как их соединяет движок (audioBusParent): Master, под ним
// его дети по порядку списка, глубже - их дети. Шина, которую не достать
// от Master (его нет в списке или имя повторяется), - в корне.
std::vector<BusRow> audioBusTree(const std::vector<AudioBus>& buses);

// Свойство buses раздела Audio: его рисует дерево шин и меняют правки
// ниже. nullptr - тип раздела не зарегистрирован.
const Property* audioBusesProperty(const EditorSession& session);

// Шины раздела Audio открытого проекта; пусто - проекта нет.
std::vector<AudioBus> projectAudioBuses(const EditorSession& session);

// Новый список шин раздела Audio одной правкой (с отменой). false - нет
// проекта или список тот же.
bool setAudioBuses(EditorSession& session, const std::vector<AudioBus>& buses);

// Шина index стала bus: одна правка раздела.
bool setAudioBus(EditorSession& session, std::size_t index, const AudioBus& bus);

// Свободное имя для новой шины: "Bus", "Bus 2"...
std::string newAudioBusName(const std::vector<AudioBus>& buses);

} // namespace yqlora::editor
