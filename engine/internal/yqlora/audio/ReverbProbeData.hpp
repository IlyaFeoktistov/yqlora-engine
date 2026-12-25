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

inline constexpr std::string_view kReverbProbesFileExtension = ".yprobes";

// Отзвук, запечённый в пробы (ReverbProbes): точки на высоте ушей над полом
// и отклик помещения в каждой, как их сохранил Steam Audio
// (iplProbeBatchSave).
struct ReverbProbeData {
    static constexpr std::string_view kResourceKind = kinds::kReverbProbes;

    int probeCount = 0;
    std::vector<std::uint8_t> batch;
};

// Файл .yprobes: метка, версия формата, число проб и байты Steam Audio.
YQLORA_API std::vector<std::uint8_t> reverbProbeFileBytes(const ReverbProbeData& data);
// nullopt - не файл проб или версия новее движка (причина в error).
YQLORA_API std::optional<ReverbProbeData> reverbProbesFromBytes(std::string_view bytes, std::string& error);
YQLORA_API bool writeReverbProbeFile(const std::filesystem::path& file, const ReverbProbeData& data);

class YQLORA_API ReverbProbeLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
