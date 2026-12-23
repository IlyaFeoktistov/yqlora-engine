#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/RenderGraph.hpp"
#include "yqlora/rhi/Device.hpp"

#include <memory>

namespace yqlora {

struct FrameData;
struct RenderContext;

// Интерфейс игрока кадра (FrameData::ui) поверх итоговой цели в sRGB, после
// прохода вывода и проходов владельцев видов: тональная компрессия и
// экспозиция его не касаются. Пакет - один вызов рисования со своей
// текстурой и обрезкой ножницами.
class YQLORA_API UiPass {
public:
    explicit UiPass(const RenderContext& context);
    ~UiPass();

    // Без интерфейса в кадре прохода нет.
    void addTo(RenderGraph& graph, const FrameData& frame, RenderGraph::TextureId target) const;

private:
    const RenderContext& m_context;
    std::unique_ptr<rhi::Shader> m_shader;
    std::unique_ptr<rhi::Pipeline> m_pipeline;
};

} // namespace yqlora
