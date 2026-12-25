#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

inline constexpr std::string_view kAcousticProbesFileExtension = ".yprobes";

// Отзвук, запечённый в пробы (AcousticProbes): точки на высоте ушей над полом
// и отклик помещения в каждой, как их сохранил Steam Audio
// (iplProbeBatchSave).
struct AcousticProbeData {
    static constexpr std::string_view kResourceKind = kinds::kAcousticProbes;

    int probeCount = 0;
    std::vector<std::uint8_t> batch;
};

// Файл .yprobes: метка, версия формата, число проб и байты Steam Audio.
YQLORA_API std::vector<std::uint8_t> acousticProbeFileBytes(const AcousticProbeData& data);
// nullopt - не файл проб или версия новее движка (причина в error).
YQLORA_API std::optional<AcousticProbeData> acousticProbesFromBytes(std::string_view bytes, std::string& error);
YQLORA_API bool writeAcousticProbeFile(const std::filesystem::path& file, const AcousticProbeData& data);

class YQLORA_API AcousticProbeLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
