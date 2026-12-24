#include "yqlora/runtime/Splash.hpp"

#include "yqlora/project/GeneralSettings.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/text/FontCache.hpp"
#include "yqlora/text/TextLayout.hpp"
#include "yqlora/text/TextMarkup.hpp"
#include "yqlora/ui/TextBlock.hpp"
#include "yqlora/ui/UiDrawList.hpp"

#include <algorithm>
#include <utility>

namespace yqlora {

namespace {

using math::kHalf;

constexpr std::string_view kEngineName = "Yqlora Engine";
constexpr Vec4 kBackgroundColor{0.05f, 0.05f, 0.06f, 1.0f};
constexpr Vec3 kLogoColor{0.95f, 0.95f, 0.97f};
constexpr Vec3 kNameColor{0.8f, 0.81f, 0.85f};

// Логотип - доля меньшей стороны экрана, надпись - доля логотипа.
constexpr float kLogoShare = 0.2f;
constexpr float kNameShare = 0.26f;
constexpr float kNameGapShare = 0.18f;
// Логотип вырастает из этой доли своего размера, надпись поднимается на
// столько своих кеглей; надпись начинает позже логотипа.
constexpr float kLogoGrowFrom = 0.85f;
constexpr float kNameRise = 0.4f;
constexpr float kLogoAppearSeconds = 0.8f;
constexpr float kNameDelaySeconds = 0.25f;
constexpr float kNameAppearSeconds = 0.6f;

// Быстрый старт и плавная остановка: t от 0 до 1.
float easeOut(float t)
{
    const float rest = 1.0f - std::clamp(t, 0.0f, 1.0f);

    return 1.0f - rest * rest * rest;
}

Vec4 faded(const Vec3& color, float alpha)
{
    return {color, alpha};
}

void drawEngineSplash(float time, float opacity, const Vec2& screen, FontCache& fonts, UiDrawList& list)
{
    const float logoSize = std::min(screen.x, screen.y) * kLogoShare;
    const float fontSize = logoSize * kNameShare;
    const float gap = logoSize * kNameGapShare;
    const float blockHeight = logoSize + gap + fontSize;
    const float top = (screen.y - blockHeight) * kHalf;

    const float grow = easeOut(time / kLogoAppearSeconds);
    const float size = logoSize * (kLogoGrowFrom + (1.0f - kLogoGrowFrom) * grow);
    const Vec2 logoCenter(screen.x * kHalf, top + logoSize * kHalf);
    list.addRect(
        Rect{logoCenter - Vec2(size * kHalf), Vec2(size)},
        faded(kLogoColor, opacity * grow),
        builtin::kEngineLogoTexture
    );

    const float appear = easeOut((time - kNameDelaySeconds) / kNameAppearSeconds);
    const TextStyle style{
        .font = builtin::kDefaultFont,
        .size = fontSize,
        .color = faded(kNameColor, opacity * appear)
    };
    const TextLayout name = layoutText(fonts, style, plainText(kEngineName), 0.0f);
    const float nameTop = top + logoSize + gap + fontSize * kNameRise * (1.0f - appear);
    drawText(list, fonts, name, Rect{Vec2(0.0f, nameTop), Vec2(screen.x, name.size.y)}, Vec2(kHalf, 0.0f));
}

void drawPicture(ResourceId picture, float opacity, const Vec2& screen, ResourceCache& resources, UiDrawList& list)
{
    const LoadedData<TextureData> texture = resources.get<TextureData>(picture);
    if (!texture || texture.data->width <= 0 || texture.data->height <= 0) {
        return;
    }
    const Vec2 size(static_cast<float>(texture.data->width), static_cast<float>(texture.data->height));
    const float scale = std::min(screen.x / size.x, screen.y / size.y);
    const Vec2 fitted = size * scale;
    list.addRect(Rect{(screen - fitted) * kHalf, fitted}, Vec4(1.0f, 1.0f, 1.0f, opacity), picture);
}

} // namespace

std::vector<SplashItem> splashItems(const GeneralSettings& general)
{
    std::vector<SplashItem> items;
    if (general.engineSplash) {
        items.push_back({});
    }
    for (const SplashPicture& picture : general.splashScreens) {
        if (picture.picture.id != 0) {
            items.push_back({
                .picture = picture.picture.id,
                .seconds = std::clamp(picture.seconds, kMinSplashSeconds, kMaxSplashSeconds),
            });
        }
    }

    return items;
}

SplashSequence::SplashSequence(std::vector<SplashItem> items)
    : m_items(std::move(items))
{
}

float SplashSequence::opacity() const
{
    if (finished()) {
        return 0.0f;
    }
    if (m_fadeOutStart >= 0.0f) {
        return m_fadeOutFrom * std::max(1.0f - (m_time - m_fadeOutStart) / kSplashFadeSeconds, 0.0f);
    }

    return std::min(m_time / kSplashFadeSeconds, 1.0f);
}

void SplashSequence::advance(float seconds, bool skip, bool loaded)
{
    if (finished()) {
        return;
    }
    m_time += seconds;
    if (skip && m_time >= kSplashSkipAfterSeconds) {
        m_skipped = true;
    }
    const SplashItem& item = m_items[m_index];
    const bool due = m_skipped || m_time >= item.seconds - kSplashFadeSeconds;
    if (m_fadeOutStart < 0.0f && due && (loaded || !isLast())) {
        m_fadeOutFrom = opacity();
        m_fadeOutStart = m_time;
    }
    if (m_fadeOutStart >= 0.0f && m_time >= m_fadeOutStart + kSplashFadeSeconds) {
        ++m_index;
        m_time = 0.0f;
        m_skipped = false;
        m_fadeOutStart = -1.0f;
        m_fadeOutFrom = 1.0f;
    }
}

void drawSplash(
    const SplashSequence& sequence,
    const Vec2& screen,
    FontCache& fonts,
    ResourceCache& resources,
    UiDrawList& list
)
{
    const SplashItem* item = sequence.current();
    if (!item) {
        return;
    }
    list.addRect(Rect{Vec2(0.0f), screen}, kBackgroundColor);
    // Невидимую не рисуем: картинка, чей файл ещё читается в фоне, иначе
    // прочиталась бы здесь же, в главном потоке.
    if (sequence.opacity() <= 0.0f) {
        return;
    }
    if (item->picture == 0) {
        drawEngineSplash(sequence.time(), sequence.opacity(), screen, fonts, list);
    } else {
        drawPicture(item->picture, sequence.opacity(), screen, resources, list);
    }
    // Надпись могла добавить глифы в атлас: кэш ресурсов получает его новые пиксели.
    fonts.atlasTexture();
}

} // namespace yqlora
