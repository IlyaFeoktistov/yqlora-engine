#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/ImpostorData.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/rhi/Device.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace yqlora {

class ResourceCache;
struct RenderContext;

// Каналы атласов импостера: повторяют YQLORA_IMPOSTOR_* в lighting.glsl.
enum class ImpostorChannel : int {
    // Базовый цвет (sRGB), альфа - покрытие.
    Color = 0,
    // Нормаль в осях меша (xyz * 0.5 + 0.5), альфа - глубина кадра 0..1.
    NormalDepth = 1,
    // Затенение, шероховатость, металличность.
    Surface = 2,
    // Свечение в нитах (половинные float).
    Emission = 3,
};

inline constexpr std::size_t kImpostorChannels = 4;

// Что запекать: меш и материалы его подмешей по слотам, как у
// MeshRenderer (пустой или отсутствующий слот - материал по умолчанию).
struct ImpostorBakeRequest {
    const MeshData* mesh = nullptr;
    ResourceId meshId = 0;
    std::uint64_t meshRevision = 0;
    std::vector<ResourceId> materials{};
    ImpostorSettings settings{};
};

// Запечённый импостер в пикселях, до мипов и сжатия (их делает запись файла,
// impostorFileBytes). Атласы - по ImpostorChannel, один мип, строки в
// координатах текстуры (см. ImpostorData); у меша без свечения атлас
// свечения пуст.
struct ImpostorBake {
    ImpostorData data{};
    std::array<TextureData, kImpostorChannels> atlases{};
};

// Снимает меш с направлений октаэдра в атласы кадров вариантом шейдера
// YQLORA_IMPOSTOR_CAPTURE его материалов (по набору каналов за проход) и
// читает их обратно. Прозрачные подмеши не снимаются: импостер непрозрачный,
// с альфа-тестом по покрытию. Ждёт видеокарту, поэтому для редактора и
// тестов, не для кадра игры.
class YQLORA_API ImpostorBaker {
public:
    explicit ImpostorBaker(const RenderContext& context);

    // nullopt - меша нет, у него нет непрозрачных подмешей или настройки вне
    // пределов.
    std::optional<ImpostorBake> bake(const ImpostorBakeRequest& request, ResourceCache& resources);

private:
    const RenderContext& m_context;
};

// Формат цели канала при запекании.
YQLORA_API rhi::Format impostorChannelFormat(ImpostorChannel channel);

} // namespace yqlora
