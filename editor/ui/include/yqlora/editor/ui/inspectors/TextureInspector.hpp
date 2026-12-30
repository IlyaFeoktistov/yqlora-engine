#pragma once

#include "yqlora/editor/ui/inspectors/ResourceKindInspector.hpp"

#include "yqlora/import/TextureImport.hpp"
#include "yqlora/render/TextureData.hpp"

#include <cstdint>
#include <optional>

namespace yqlora::editor {

struct EditorContext;

// Размер и картинка texture во всю ширину панели (не выше её ширины); id и
// revision - чья копия в видеопамяти (Renderer::uiTexture).
void drawTexturePreview(EditorContext& context, ResourceId id, std::uint64_t revision, const TextureData& texture);

// Текстура: размер, превью и настройки импорта (цвет, фильтр, повтор, мипмапы).
class TextureInspector final : public ResourceKindInspector {
public:
    void reset() override;
    void draw(EditorContext& context, ResourceId id) override;

private:
    // Правка настроек импорта; nullopt - ещё не начата.
    std::optional<TextureImport> m_import;
};

} // namespace yqlora::editor
