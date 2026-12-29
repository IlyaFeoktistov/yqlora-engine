#include "yqlora/render/MotionHistory.hpp"

#include <algorithm>
#include <iterator>
#include <span>

namespace yqlora {

namespace {

// Корень обратной последовательности ван дер Корпута по основанию base.
float radicalInverse(std::uint32_t index, std::uint32_t base)
{
    float result = 0.0f;
    float fraction = 1.0f / static_cast<float>(base);
    for (std::uint32_t i = index; i > 0; i /= base) {
        result += static_cast<float>(i % base) * fraction;
        fraction /= static_cast<float>(base);
    }

    return result;
}

} // namespace

Vec2 haltonJitter(std::uint32_t phase)
{
    // С единицы: точка 0 последовательности - угол, а не середина.
    const std::uint32_t index = phase + 1;
    constexpr float kCenter = 0.5f;

    return {radicalInverse(index, 2) - kCenter, radicalInverse(index, 3) - kCenter};
}

ViewMotion MotionHistory::advance(
    const FrameData& frame,
    const ViewData& view,
    const void* target,
    IVec2 size,
    bool jitter
)
{
    const Mat4 viewProjection = view.camera.projection * view.camera.view;
    const auto found = m_views.find({target, view.cameraNode});
    const bool known = found != m_views.end() && found->second.lastUsedFrame + 1 == m_frame
                       && found->second.size == size && found->second.cameraTeleports == view.cameraTeleports;
    View& state = m_views[{target, view.cameraNode}];

    ViewMotion motion;
    motion.fresh = !known;
    state.frames = known ? state.frames + 1 : 0;
    motion.frame = state.frames;
    motion.previousViewProjection = known ? state.viewProjection : viewProjection;
    motion.previousCameraPosition = known ? state.cameraPosition : view.camera.position;
    if (jitter && size.x > 0 && size.y > 0) {
        motion.phase = state.phase;
        const Vec2 pixels = haltonJitter(state.phase);
        motion.jitter = Vec2(
            2.0f * pixels.x / static_cast<float>(size.x),
            2.0f * pixels.y / static_cast<float>(size.y)
        );
        state.phase = (state.phase + 1) % kJitterPhases;
    }

    // Прошлое мешей и скинов - у тех, кого узнали по узлу и кто не скакнул.
    motion.previousWorlds.reserve(frame.drawItems.size());
    motion.previousSkinMatrices = frame.skinMatrices;
    std::map<std::pair<NodeId, std::uint32_t>, Item> items;
    std::map<NodeId, Skin> skins;
    for (const DrawItem& item : frame.drawItems) {
        Mat4 previous = item.world;
        if (item.node != 0) {
            const std::pair key{item.node, item.firstIndex};
            if (known) {
                const auto old = state.items.find(key);
                if (old != state.items.end() && old->second.teleports == item.teleports) {
                    previous = old->second.world;
                }
            }
            items[key] = {item.world, item.teleports};
        }
        motion.previousWorlds.push_back(previous);

        if (item.skinCount == 0 || item.node == 0 || skins.contains(item.node)) {
            continue;
        }
        const std::span current(frame.skinMatrices.begin() + item.skinOffset, item.skinCount);
        if (known) {
            const auto old = state.skins.find(item.node);
            if (old != state.skins.end() && old->second.teleports == item.teleports
                && old->second.matrices.size() == current.size()) {
                std::ranges::copy(old->second.matrices, motion.previousSkinMatrices.begin() + item.skinOffset);
            }
        }
        skins[item.node] = {std::vector<Mat4>(current.begin(), current.end()), item.teleports};
    }

    state.viewProjection = viewProjection;
    state.cameraPosition = view.camera.position;
    state.size = size;
    state.cameraTeleports = view.cameraTeleports;
    state.lastUsedFrame = m_frame;
    state.items = std::move(items);
    state.skins = std::move(skins);

    return motion;
}

void MotionHistory::endFrame()
{
    ++m_frame;
    std::erase_if(m_views, [&](const auto& entry) {
        return m_frame - entry.second.lastUsedFrame > kUnusedFramesToKeep;
    });
}

} // namespace yqlora
