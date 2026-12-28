#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceLoader.hpp"
#include "yqlora/terrain/TerrainLayerData.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace yqlora {

// Слой из документа .yterrainlayer (формат "TerrainLayer" версии 1): поля
// записи TerrainLayerData, недостающие - по умолчанию, повтор не мельче
// kMinTerrainLayerTiling. nullopt и текст в error, если документ не слой,
// его версия не читается или поле не того типа.
YQLORA_API std::optional<TerrainLayerData> terrainLayerFromJson(const nlohmann::json& document, std::string& error);

YQLORA_API nlohmann::json terrainLayerToJson(const TerrainLayerData& layer);

// Атомарно (platform::writeFileAtomically).
YQLORA_API bool writeTerrainLayerFile(const std::filesystem::path& file, const TerrainLayerData& layer);

class YQLORA_API TerrainLayerLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
