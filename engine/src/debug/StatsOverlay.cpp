#include "yqlora/debug/StatsOverlay.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/debug/FrameStats.hpp"
#include "yqlora/input/Input.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/FrameExtract.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/text/FontCache.hpp"
#include "yqlora/text/TextLayout.hpp"
#include "yqlora/text/TextMarkup.hpp"
#include "yqlora/ui/TextBlock.hpp"
#include "yqlora/ui/UiDrawList.hpp"

#include <algorithm>
#include <format>
#include <string>
#include <vector>

namespace yqlora {

namespace {

constexpr float kFontSize = 16.0f;
constexpr float kPadding = 8.0f;
constexpr float kMargin = 8.0f;
// Средняя частота кадров - за столько последних кадров: цифры не прыгают.
constexpr std::size_t kAverageFrames = 60;
constexpr float kMillisecondsPerSecond = 1000.0f;
// График кадров: столбец на кадр истории, высота - до kGraphMs.
constexpr float kGraphHeight = 80.0f;
constexpr float kGraphMs = 50.0f;
// Бюджеты кадра 60 и 30 к/с: линии на графике и цвета столбцов.
constexpr float kBudget60 = 1000.0f / 60.0f;
constexpr float kBudget30 = 1000.0f / 30.0f;
// Самых дорогих проходов видеокарты в полном виде.
constexpr std::size_t kTopGpuPasses = 12;
constexpr float kMillion = 1.0e6f;
constexpr float kThousand = 1.0e3f;

const Vec4 kBackground{0.0f, 0.0f, 0.0f, 0.6f};
const Vec4 kText{1.0f, 1.0f, 1.0f, 1.0f};
const Vec4 kGood{0.3f, 0.9f, 0.3f, 1.0f};
const Vec4 kSlow{0.95f, 0.8f, 0.2f, 1.0f};
const Vec4 kBad{0.95f, 0.3f, 0.25f, 1.0f};
const Vec4 kBudgetLine{1.0f, 1.0f, 1.0f, 0.35f};

std::string count(std::uint64_t value)
{
    const auto number = static_cast<float>(value);
    if (number >= kMillion) {
        return std::format("{:.2f}M", number / kMillion);
    }
    if (number >= kThousand) {
        return std::format("{:.1f}k", number / kThousand);
    }

    return std::to_string(value);
}

// CPU кадра без Present: там ожидание экрана, а не работа.
float cpuMs(const FrameSample& sample)
{
    float sum = 0.0f;
    for (std::size_t i = 0; i < kFrameStages; ++i) {
        if (i != static_cast<std::size_t>(FrameStage::Present)) {
            sum += sample.stageMs[i];
        }
    }

    return sum;
}

Vec4 frameColor(float milliseconds)
{
    return milliseconds <= kBudget60 ? kGood : milliseconds <= kBudget30 ? kSlow : kBad;
}

std::vector<std::string> overlayLines(const FrameStats& stats, StatsLevel level)
{
    const FrameSample& last = stats.at(0);
    const float average = stats.averageFrameMs(kAverageFrames);
    const float fps = average > 0.0f ? kMillisecondsPerSecond / average : 0.0f;
    std::vector<std::string> lines{std::format(
        "{:.0f} FPS  {:.1f} ms   CPU {:.1f}  GPU {:.1f}   draws {}  triangles {}",
        fps,
        average,
        cpuMs(last),
        last.gpuMs,
        count(last.drawCalls),
        count(last.triangles)
    )};
    if (level != StatsLevel::Full) {
        return lines;
    }
    lines.emplace_back();
    std::string stages = "CPU:";
    for (std::size_t i = 0; i < kFrameStages; ++i) {
        stages += std::format("  {} {:.2f}", EnumNames<FrameStage>::names[i], last.stageMs[i]);
    }
    lines.push_back(std::move(stages));
    lines.push_back(
        std::format(
            "objects {} drawn, {} culled   nodes {}  components {}   bodies {} awake of {}",
            last.objectsDrawn,
            last.objectsCulled,
            last.nodes,
            last.components,
            last.awakeBodies,
            last.bodies
        )
    );
    std::vector<GpuPassTime> passes;
    std::ranges::copy_if(last.gpuPasses, std::back_inserter(passes), [](const GpuPassTime& pass) {
        return pass.depth == 0;
    });
    std::ranges::stable_sort(passes, std::ranges::greater{}, &GpuPassTime::milliseconds);
    lines.push_back(passes.empty() ? "GPU: waiting for the first timings" : "GPU passes:");
    for (std::size_t i = 0; i < std::min(passes.size(), kTopGpuPasses); ++i) {
        lines.push_back(std::format("  {:6.2f}  {}", passes[i].milliseconds, passes[i].name));
    }

    return lines;
}

void drawGraph(UiDrawList& list, const FrameStats& stats, const Rect& area)
{
    list.addRect(area, kBackground);
    const float width = area.size.x / static_cast<float>(kFrameStatsHistory);
    for (std::size_t age = 0; age < stats.size(); ++age) {
        const float milliseconds = stats.at(age).frameMs;
        const float height = std::min(milliseconds / kGraphMs, 1.0f) * area.size.y;
        const float x = area.position.x + area.size.x - width * static_cast<float>(age + 1);
        list.addRect({Vec2(x, area.position.y + area.size.y - height), Vec2(width, height)}, frameColor(milliseconds));
    }
    for (const float budget : {kBudget60, kBudget30}) {
        const float y = area.position.y + area.size.y * (1.0f - budget / kGraphMs);
        list.addRect({Vec2(area.position.x, y), Vec2(area.size.x, 1.0f)}, kBudgetLine);
    }
}

void appendOverlay(Scene& scene, const FrameStats& stats, FrameData& frame)
{
    if (stats.size() == 0) {
        return;
    }
    FontCache& fonts = scene.services().fonts();
    std::string text;
    for (const std::string& line : overlayLines(stats, stats.level())) {
        text += (text.empty() ? "" : "\n") + line;
    }
    const TextLayout layout = layoutText(
        fonts,
        {.font = builtin::kDefaultFont, .size = kFontSize, .color = kText},
        plainText(text),
        0.0f
    );
    UiDrawList list;
    const Vec2 origin(kMargin);
    const Rect panel{origin, layout.size + Vec2(2.0f * kPadding)};
    list.addRect(panel, kBackground);
    drawText(list, fonts, layout, {origin + Vec2(kPadding), layout.size}, Vec2(0.0f));
    if (stats.level() == StatsLevel::Full) {
        const float width = std::max(panel.size.x, static_cast<float>(kFrameStatsHistory));
        drawGraph(list, stats, {Vec2(origin.x, panel.position.y + panel.size.y + kMargin), Vec2(width, kGraphHeight)});
    }
    // Новые глифы - в атлас до того, как кадр его прочтёт.
    fonts.atlasTexture();
    appendUi(list, scene.services().resources(), frame.ui);
}

} // namespace

void extractStats(Scene& scene, FrameData& frame)
{
    FrameStats& stats = scene.services().stats();
    if (stats.toggleAllowed() && scene.services().input().wasActionPressed(kStatisticsAction)) {
        stats.cycleLevel();
    }
    if (!stats.active()) {
        return;
    }
    FrameSample& sample = stats.current();
    sample.nodes = static_cast<std::uint32_t>(scene.nodeCount());
    sample.components = static_cast<std::uint32_t>(scene.componentCount());
    if (const PhysicsWorld* physics = scene.system<PhysicsWorld>()) {
        sample.bodies = static_cast<std::uint32_t>(physics->bodyCount());
        sample.awakeBodies = static_cast<std::uint32_t>(physics->awakeBodyCount());
    }
    if (stats.level() != StatsLevel::Off) {
        appendOverlay(scene, stats, frame);
    }
}

} // namespace yqlora
