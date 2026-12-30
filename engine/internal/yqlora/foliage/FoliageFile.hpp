#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/foliage/FoliageData.hpp"
#include "yqlora/resource/ResourceLoader.hpp"
#include "yqlora/resource/ResourceReferences.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Начало файла .yfoliage: по нему видно, что файл - экземпляры.
inline constexpr std::string_view kFoliageFileMagic = "YQFOLIAG";

// Байты файла: начало, заголовок (версия формата и виды записями) и
// экземпляры подряд.
YQLORA_API std::vector<std::uint8_t> foliageFileBytes(const FoliageData& data);

// Обратное к foliageFileBytes; nullopt с причиной в error.
YQLORA_API std::optional<FoliageData> foliageFromBytes(std::span<const std::uint8_t> bytes, std::string& error);

// Атомарно (platform::writeFileAtomically).
YQLORA_API bool writeFoliageFile(const std::filesystem::path& file, const FoliageData& data);

class YQLORA_API FoliageLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;
};

// Префабы видов (сборка пакета).
void foliageReferences(const void* data, const ReferenceContext& context, std::vector<ResourceId>& out);

} // namespace yqlora
