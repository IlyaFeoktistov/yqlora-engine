#include "yqlora/render/FrameExtract.hpp"

#include "yqlora/core/EngineServices.hpp"

#include "yqlora/render/TextureData.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/text/FontCache.hpp"
#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiDrawing.hpp"
#include "yqlora/ui/UiSystem.hpp"

namespace yqlora {

void extractUi(Scene& scene, FrameData& frame)
{
    UiSystem* ui = scene.system<UiSystem>();
    if (!ui) {
        return;
    }
    ui->layout();
    UiDrawList list;
    drawUi(*ui, list);
    // Надписи могли добавить глифы в атлас: кэш ресурсов получает его новые пиксели.
    scene.services().fonts().atlasTexture();
    frame.ui.screenSize = ui->screenSize();
    appendUi(list, scene.services().resources(), frame.ui);
}

void appendUi(const UiDrawList& list, ResourceCache& resources, UiFrameData& ui)
{
    const auto offset = static_cast<std::uint32_t>(ui.vertices.size());
    ui.vertices.insert(ui.vertices.end(), list.vertices().begin(), list.vertices().end());
    for (const UiDrawBatch& batch : list.batches()) {
        FrameTexture texture{.id = batch.texture, .fallback = DefaultTexture::White};
        if (batch.texture != 0) {
            const LoadedData<TextureData> loaded = resources.get<TextureData>(batch.texture);
            texture.data = loaded.data;
            texture.revision = loaded.revision;
        }
        ui.batches.push_back({
            .texture = texture,
            .clip = batch.clip,
            .distanceField = batch.distanceField,
            .firstVertex = offset + batch.firstVertex,
            .vertexCount = batch.vertexCount,
        });
    }
}

} // namespace yqlora
