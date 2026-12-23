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
    ResourceCache& resources = scene.services().resources();
    UiFrameData& data = frame.ui;
    data.screenSize = ui->screenSize();
    data.vertices.assign(list.vertices().begin(), list.vertices().end());
    for (const UiDrawBatch& batch : list.batches()) {
        FrameTexture texture{.id = batch.texture, .fallback = DefaultTexture::White};
        if (batch.texture != 0) {
            const LoadedData<TextureData> loaded = resources.get<TextureData>(batch.texture);
            texture.data = loaded.data;
            texture.revision = loaded.revision;
        }
        data.batches.push_back({
            .texture = texture,
            .clip = batch.clip,
            .distanceField = batch.distanceField,
            .firstVertex = batch.firstVertex,
            .vertexCount = batch.vertexCount,
        });
    }
}

} // namespace yqlora
