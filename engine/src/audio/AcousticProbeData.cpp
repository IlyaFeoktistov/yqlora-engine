#include "yqlora/audio/AcousticProbeData.hpp"

#include "yqlora/platform/Files.hpp"

#include <array>
#include <format>

namespace yqlora {

namespace {

constexpr std::string_view kMagic = "YQPROBES";
constexpr std::uint32_t kFormatVersion = 1;
constexpr std::size_t kWordBytes = 4;
constexpr std::size_t kHeaderBytes = kMagic.size() + 2 * kWordBytes;
constexpr unsigned kByteBits = 8;
constexpr std::uint32_t kByteMask = 0xFF;
constexpr std::array<std::string_view, 1> kExtensions{kAcousticProbesFileExtension};

// Слова файла - от младшего байта, на любой машине одинаково.
void putWord(std::vector<std::uint8_t>& out, std::uint32_t word)
{
    for (std::size_t i = 0; i < kWordBytes; ++i) {
        out.push_back(static_cast<std::uint8_t>((word >> (i * kByteBits)) & kByteMask));
    }
}

std::uint32_t wordAt(std::string_view bytes, std::size_t offset)
{
    std::uint32_t word = 0;
    for (std::size_t i = 0; i < kWordBytes; ++i) {
        word |= static_cast<std::uint32_t>(static_cast<std::uint8_t>(bytes[offset + i])) << (i * kByteBits);
    }

    return word;
}

} // namespace

std::vector<std::uint8_t> acousticProbeFileBytes(const AcousticProbeData& data)
{
    std::vector<std::uint8_t> out(kMagic.begin(), kMagic.end());
    out.reserve(kHeaderBytes + data.batch.size());
    putWord(out, kFormatVersion);
    putWord(out, static_cast<std::uint32_t>(data.probeCount));
    out.insert(out.end(), data.batch.begin(), data.batch.end());

    return out;
}

std::optional<AcousticProbeData> acousticProbesFromBytes(std::string_view bytes, std::string& error)
{
    if (bytes.size() < kHeaderBytes || bytes.substr(0, kMagic.size()) != kMagic) {
        error = "not a file of baked reverb probes";

        return std::nullopt;
    }
    const std::uint32_t version = wordAt(bytes, kMagic.size());
    if (version == 0 || version > kFormatVersion) {
        error = std::format("format version {} is not supported, this engine reads up to {}", version, kFormatVersion);

        return std::nullopt;
    }
    AcousticProbeData data;
    data.probeCount = static_cast<int>(wordAt(bytes, kMagic.size() + kWordBytes));
    const std::string_view batch = bytes.substr(kHeaderBytes);
    data.batch.assign(batch.begin(), batch.end());

    return data;
}

bool writeAcousticProbeFile(const std::filesystem::path& file, const AcousticProbeData& data)
{
    const std::vector<std::uint8_t> bytes = acousticProbeFileBytes(data);

    return platform::writeFileAtomically(file, {reinterpret_cast<const char*>(bytes.data()), bytes.size()});
}

std::span<const std::string_view> AcousticProbeLoader::extensions() const
{
    return kExtensions;
}

std::string_view AcousticProbeLoader::kind() const
{
    return AcousticProbeData::kResourceKind;
}

LoadResult AcousticProbeLoader::load(const LoadRequest& request) const
{
    std::string error;
    auto data = acousticProbesFromBytes(request.bytes, error);
    if (!data) {
        return loadError(std::move(error));
    }
    LoadResult result;
    result.resources.push_back(makeLoadedResource({}, std::move(*data)));

    return result;
}

} // namespace yqlora
