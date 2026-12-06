#pragma once

#include <cstdint>

namespace yqlora {

// Ресурс проекта (меш, материал, текстура...) по ID, а не по пути: файл можно
// переименовать или перенести, и ссылки на него не сломаются. 0 - ресурса нет.
using ResourceId = std::uint64_t;

// Ресурсы, сделанные во время работы (меши из кода), получают ID по счёту
// начиная с этого: верхние 2^32 значений. В проект и в файлы они не
// попадают, новые ID проекта выбираются ниже.
inline constexpr ResourceId kFirstRuntimeId = ~ResourceId{0} - 0xFFFFFFFFull;

constexpr bool isRuntimeResource(ResourceId id)
{
    return id >= kFirstRuntimeId;
}

} // namespace yqlora
