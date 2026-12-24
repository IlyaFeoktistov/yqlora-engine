#include "yqlora/ui/UiSystem.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/i18n/GameLanguage.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/ui/Control.hpp"
#include "yqlora/ui/Theme.hpp"
#include "yqlora/ui/UiCanvas.hpp"

#include <algorithm>

namespace yqlora {

void UiSystem::lateUpdate(float /*deltaSeconds*/)
{
    checkTranslations();
    checkResources();
    layout();
}

void UiSystem::updateTransforms()
{
    checkTranslations();
    checkResources();
    layout();
}

void UiSystem::checkResources()
{
    if (const std::uint64_t revision = scene().services().resources().lastRevision(); revision != m_resourceRevision) {
        m_resourceRevision = revision;
        invalidate();
    }
}

const UiTheme& UiSystem::theme(std::span<const ResourceId> chain)
{
    ResourceCache& resources = scene().services().resources();
    std::vector<std::pair<ResourceId, std::uint64_t>> key;
    std::vector<const ThemeData*> themes;
    for (const ResourceId id : chain) {
        const LoadedData<ThemeData> data = resources.get<ThemeData>(id);
        if (data) {
            key.emplace_back(id, data.revision);
            themes.push_back(data.data);
        }
    }
    if (key.empty()) {
        return defaultUiTheme();
    }
    const auto found = m_themes.find(key);
    if (found != m_themes.end()) {
        return found->second;
    }
    UiTheme theme = defaultUiTheme();
    for (const ThemeData* data : themes) {
        theme = overlaidTheme(theme, *data);
    }

    return m_themes.emplace(std::move(key), std::move(theme)).first->second;
}

void UiSystem::checkTranslations()
{
    // Язык движка или игры поменялся, или поменялись переводы игры.
    const std::uint64_t revision = translationRevision() + scene().services().language().textsRevision();
    if (revision != m_translationRevision) {
        m_translationRevision = revision;
        invalidate();
    }
}

void UiSystem::onBranchChanged(Node& /*node*/)
{
    // Включённый или выключенный узел, перенос к другому родителю: место
    // элементов могло измениться. Без холстов раскладывать нечего.
    if (!m_canvases.empty()) {
        invalidate();
    }
}

void UiSystem::setScreenSize(const Vec2& size)
{
    if (size != m_screenSize) {
        m_screenSize = size;
        invalidate();
    }
}

void UiSystem::layout()
{
    for (int pass = 0; m_dirty && pass < kMaxLayoutPasses; ++pass) {
        m_dirty = false;
        for (UiCanvas* canvas : m_canvases) {
            if (canvas->activeInHierarchy()) {
                layoutCanvas(*canvas);
            }
        }
    }
    // Не сошлось за kMaxLayoutPasses: остаётся как есть до следующего изменения.
    m_dirty = false;
}

void UiSystem::layoutCanvas(UiCanvas& canvas)
{
    const float scale = canvasScaleFactor(canvas, m_screenSize);
    // Свёрнутое окно: экрана нет, раскладка остаётся прежней.
    if (scale <= 0.0f) {
        return;
    }
    canvas.m_scaleFactor = scale;
    canvas.m_size = m_screenSize / scale;
    const Rect whole{Vec2(0.0f), canvas.m_size};
    forEachControlUnder(canvas, [](Control& control) {
        control.updateMinimumSize();
    });
    forEachControlUnder(canvas, [&](Control& control) {
        Control::arrange(control, anchoredRect(control, whole));
    });
}

void UiSystem::add(UiCanvas& canvas)
{
    if (std::ranges::find(m_canvases, &canvas) == m_canvases.end()) {
        m_canvases.push_back(&canvas);
        sortCanvases();
    }
    invalidate();
}

void UiSystem::remove(const UiCanvas& canvas)
{
    std::erase(m_canvases, &canvas);
    invalidate();
}

void UiSystem::sortCanvases()
{
    std::ranges::stable_sort(m_canvases, {}, &UiCanvas::order);
}

} // namespace yqlora
