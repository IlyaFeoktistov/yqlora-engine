#pragma once

#include "yqlora/core/Export.hpp"

#include <nlohmann/json.hpp>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace yqlora {

// Подготовленные данные пишутся как лежат в памяти: все платформы движка
// little-endian, другой порядок байт - ошибка сборки, а не тихая порча кэша.
static_assert(std::endian::native == std::endian::little, "cooked data is little-endian");

// Значение, которое пишется байтами как есть: числа, векторы glm, перечисления.
template <typename T>
concept PlainBytes = std::is_trivially_copyable_v<T> && !std::is_pointer_v<T>;

// Двоичная запись подготовленных данных. Длины - 64-битные, поэтому файл
// одинаков на всех платформах.
class YQLORA_API ByteWriter {
public:
    template <PlainBytes T>
    void write(const T& value)
    {
        const auto* bytes = reinterpret_cast<const std::uint8_t*>(&value);
        m_bytes.insert(m_bytes.end(), bytes, bytes + sizeof(T));
    }

    template <PlainBytes T>
    void writeArray(std::span<const T> values)
    {
        writeSize(values.size());
        const auto* bytes = reinterpret_cast<const std::uint8_t*>(values.data());
        m_bytes.insert(m_bytes.end(), bytes, bytes + values.size_bytes());
    }

    void writeSize(std::size_t size)
    {
        write(static_cast<std::uint64_t>(size));
    }

    void writeString(std::string_view text);
    // JSON в MessagePack: деревья сцен и настройки импорта.
    void writeJson(const nlohmann::json& json);

    const std::vector<std::uint8_t>& bytes() const
    {
        return m_bytes;
    }

    std::vector<std::uint8_t> take()
    {
        return std::move(m_bytes);
    }

private:
    std::vector<std::uint8_t> m_bytes;
};

// Чтение того, что записал ByteWriter. Чтение за концом или неверная длина
// не бросают и не выходят за буфер: читатель запоминает ошибку (failed), а
// значения дальше - по умолчанию. Проверять failed после чтения целого.
class YQLORA_API ByteReader {
public:
    explicit ByteReader(std::span<const std::uint8_t> bytes)
        : m_bytes(bytes)
    {
    }

    template <PlainBytes T>
    T read()
    {
        T value{};
        if (take(sizeof(T))) {
            std::memcpy(&value, m_bytes.data() + m_position - sizeof(T), sizeof(T));
        }

        return value;
    }

    template <PlainBytes T>
    std::vector<T> readArray()
    {
        const std::size_t count = readSize(sizeof(T));
        std::vector<T> values(count);
        if (count != 0 && take(count * sizeof(T))) {
            std::memcpy(values.data(), m_bytes.data() + m_position - count * sizeof(T), count * sizeof(T));
        }

        return values;
    }

    // Длина, которая помещается в остаток буфера элементами по elementSize
    // байт; иначе 0 и ошибка.
    std::size_t readSize(std::size_t elementSize = 1);

    std::string readString();
    // null и ошибка, если MessagePack не читается.
    nlohmann::json readJson();

    bool failed() const
    {
        return m_failed;
    }

    // Всё прочитано без ошибок и без лишних байт в конце.
    bool finished() const
    {
        return !m_failed && m_position == m_bytes.size();
    }

    void fail()
    {
        m_failed = true;
    }

private:
    bool take(std::size_t size);

    std::span<const std::uint8_t> m_bytes;
    std::size_t m_position = 0;
    bool m_failed = false;
};

} // namespace yqlora
