#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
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

inline constexpr std::string_view kNavigationMeshFileExtension = ".ynavmesh";

// Запечённая карта навигации области (NavigationRegion3D): сетка тайлов
// Detour - угол сетки в мире, сторона тайла, сколько тайлов и многоугольников
// в тайле может быть, и байты каждого тайла, как их собрал
// dtCreateNavMeshData. Только данные: ни сцены, ни запросов.
struct NavigationMeshData {
    static constexpr std::string_view kResourceKind = kinds::kNavigationMesh;

    Vec3 origin{0.0f};
    float tileSize = 0.0f;
    int maxTiles = 0;
    int maxPolygons = 0;
    std::vector<std::vector<std::uint8_t>> tiles;

    bool operator==(const NavigationMeshData&) const = default;
};

// Файл .ynavmesh: метка, версия формата, сетка тайлов и байты тайлов.
YQLORA_API std::vector<std::uint8_t> navigationMeshFileBytes(const NavigationMeshData& data);
// nullopt - не файл карты, обрезан или версия новее движка (причина в error).
YQLORA_API std::optional<NavigationMeshData> navigationMeshFromBytes(std::string_view bytes, std::string& error);
YQLORA_API bool writeNavigationMeshFile(const std::filesystem::path& file, const NavigationMeshData& data);

class YQLORA_API NavigationMeshLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
