#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/debug/Profiler.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace yqlora {

// Зона кадра в таблице профайлера: все её вызовы во всех потоках вместе.
// total - сумма длительностей, self - без вложенных в неё зон.
struct ProfileZoneRow {
    std::string name;
    std::size_t calls = 0;
    double totalMs = 0.0;
    double selfMs = 0.0;
};

// Строки по зонам кадра capture, от дорогой (total) к дешёвой.
YQLORA_API std::vector<ProfileZoneRow> profileZoneTable(const ProfileCapture& capture);

// Длительность кадра в миллисекундах.
YQLORA_API double frameMilliseconds(const ProfileFrame& frame);

} // namespace yqlora
