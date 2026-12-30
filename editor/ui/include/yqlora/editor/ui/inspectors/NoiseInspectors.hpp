#pragma once

#include "yqlora/editor/ui/inspectors/ResourceKindInspector.hpp"

#include "yqlora/render/TextureData.hpp"

#include <cstdint>

namespace yqlora::editor {

// Шум (.ynoise): его настройки и превью. Правка сразу идёт в кэш (текстуры
// шума видят её после записи файла), превью строится заново по новой
// ревизии, не чаще раза за кадр.
class NoiseInspector final : public ResourceKindInspector {
public:
    void reset() override;
    void draw(EditorContext& context, ResourceId id) override;

private:
    TextureData m_preview;
    // Ревизия шума, из которой построено превью; 0 - не строилось.
    std::uint64_t m_previewRevision = 0;
};

// Текстура шума (.ynoisetex): настройки из файла и готовая картинка из кэша.
class NoiseTextureInspector final : public ResourceKindInspector {
public:
    void reset() override
    {
    }

    void draw(EditorContext& context, ResourceId id) override;
};

} // namespace yqlora::editor
