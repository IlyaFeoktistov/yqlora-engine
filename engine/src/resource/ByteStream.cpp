#include "yqlora/resource/ByteStream.hpp"

namespace yqlora {

void ByteWriter::writeString(std::string_view text)
{
    writeArray(std::span(text.data(), text.size()));
}

void ByteWriter::writeJson(const nlohmann::json& json)
{
    const std::vector<std::uint8_t> packed = nlohmann::json::to_msgpack(json);
    writeArray(std::span<const std::uint8_t>(packed));
}

bool ByteReader::take(std::size_t size)
{
    if (m_failed || size > m_bytes.size() - m_position) {
        m_failed = true;

        return false;
    }
    m_position += size;

    return true;
}

std::size_t ByteReader::readSize(std::size_t elementSize)
{
    const auto size = read<std::uint64_t>();
    const std::size_t left = m_bytes.size() - m_position;
    if (m_failed || (elementSize != 0 && size > left / elementSize)) {
        m_failed = true;

        return 0;
    }

    return static_cast<std::size_t>(size);
}

std::string ByteReader::readString()
{
    const std::vector<char> chars = readArray<char>();

    return std::string(chars.begin(), chars.end());
}

nlohmann::json ByteReader::readJson()
{
    const std::vector<std::uint8_t> packed = readArray<std::uint8_t>();
    if (m_failed) {
        return nullptr;
    }
    nlohmann::json json = nlohmann::json::from_msgpack(packed, true, false);
    if (json.is_discarded()) {
        m_failed = true;

        return nullptr;
    }

    return json;
}

} // namespace yqlora
