#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/navigation/NavigationLink3D.hpp"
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

// Связь карты, как её запекли: концы в мире, радиус поиска карты у концов,
// номер области, как проходить.
struct NavigationLinkData {
    Vec3 start{0.0f};
    Vec3 end{0.0f};
    float radius = 0.0f;
    std::uint8_t area = 0;
    NavigationLinkKind kind = NavigationLinkKind::Jump;
    bool bidirectional = true;
    float speed = 0.0f;
    float jumpHeight = 0.0f;

    bool operator==(const NavigationLinkData&) const = default;
};

// Слой тайла карты: клетки одного яруса тайла (x, y) - высоты, области и
// связи клеток, как их собрал dtBuildTileCacheLayer (без сжатия). Из слоёв
// при загрузке строятся многоугольники; препятствия перестраивают их тайлы.
struct NavigationLayerData {
    int x = 0;
    int y = 0;
    int layer = 0;
    std::vector<std::uint8_t> bytes;

    bool operator==(const NavigationLayerData&) const = default;
};

// Запечённая карта навигации области (NavigationRegion3D): угол сетки тайлов
// в мире, клетки и тайлы, размеры агента, под которого карта (по ним строятся
// многоугольники и вырезаются препятствия), предел тайлов и многоугольников в
// тайле, слои тайлов. Только данные: ни сцены, ни запросов.
struct NavigationMeshData {
    static constexpr std::string_view kResourceKind = kinds::kNavigationMesh;

    Vec3 origin{0.0f};
    float cellSize = 0.0f;
    float cellHeight = 0.0f;
    int tileCells = 0;
    float agentRadius = 0.0f;
    float agentHeight = 0.0f;
    float stepHeight = 0.0f;
    int maxTiles = 0;
    int maxPolygons = 0;
    std::vector<NavigationLayerData> layers;
    // Связи карты; их номер - userId связи в Detour.
    std::vector<NavigationLinkData> links;

    bool operator==(const NavigationMeshData&) const = default;
};

// Файл .ynavmesh: метка, версия формата, сетка, размеры агента, слои и связи.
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
