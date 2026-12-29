#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/render/HistoryTextures.hpp"

#include <cstdint>
#include <map>
#include <tuple>
#include <vector>

namespace yqlora {

// Прошлый кадр вида для векторов движения и сглаживания: Extract памяти не
// держит, поэтому прошлые матрицы помнит рендерер.
struct ViewMotion {
    // Вид-проекция прошлого кадра без дрожания.
    Mat4 previousViewProjection{1.0f};
    // Место камеры в прошлом кадре.
    Vec3 previousCameraPosition{0.0f};
    // Сдвиг проекции этого кадра для TAA, в долях экрана -1..1 (NDC); ноль -
    // без дрожания.
    Vec2 jitter{0.0f};
    // Номер точки дрожания этого кадра в круге kJitterPhases (без дрожания
    // 0): шум, который TAA усредняет по кадрам круга.
    std::uint32_t phase = 0;
    // Кадров этого вида до этого, подряд (с нуля после разрыва): шум, который
    // усредняют свои прошлые кадры (облака).
    std::uint32_t frame = 0;
    // Прошлого кадра нет (первый кадр вида, другой размер, склейка камеры):
    // всё считается стоящим, история сглаживания - с нуля.
    bool fresh = true;
    // По FrameData::drawItems: мировая матрица прошлого кадра.
    std::vector<Mat4> previousWorlds;
    // По FrameData::skinMatrices: матрицы костей прошлого кадра.
    std::vector<Mat4> previousSkinMatrices;
};

// Прошлые кадры видов по цели и камере (как HistoryKey): матрицы вида, мешей
// по узлу и подмешу, матрицы костей по узлу. Меш, чей узел перенесли
// скачком (DrawItem::teleports) или которого не было, стоит на месте. Вид,
// которого не было kUnusedFramesToKeep кадров, забывается.
class YQLORA_API MotionHistory {
public:
    static constexpr std::uint64_t kUnusedFramesToKeep = HistoryTextures::kUnusedFramesToKeep;
    // Точек дрожания TAA за круг (последовательность Халтона 2, 3).
    static constexpr std::uint32_t kJitterPhases = 8;

    // Прошлый кадр вида view кадра frame в цель target размера size
    // (пиксели) и запоминает этот кадр как прошлый для следующего. jitter -
    // сдвигать ли проекцию для TAA.
    ViewMotion advance(const FrameData& frame, const ViewData& view, const void* target, IVec2 size, bool jitter);

    // Кадр показан: давно не виденные виды забываются.
    void endFrame();

    std::size_t size() const
    {
        return m_views.size();
    }

private:
    struct Item {
        Mat4 world{1.0f};
        std::uint64_t teleports = 0;
    };

    struct Skin {
        std::vector<Mat4> matrices;
        std::uint64_t teleports = 0;
    };

    struct View {
        Mat4 viewProjection{1.0f};
        Vec3 cameraPosition{0.0f};
        IVec2 size{0};
        std::uint64_t cameraTeleports = 0;
        std::uint32_t phase = 0;
        std::uint32_t frames = 0;
        std::uint64_t lastUsedFrame = 0;
        // По узлу и первому индексу подмеша.
        std::map<std::pair<NodeId, std::uint32_t>, Item> items;
        std::map<NodeId, Skin> skins;
    };

    std::map<std::tuple<const void*, NodeId>, View> m_views;
    std::uint64_t m_frame = 0;
};

// Точка phase последовательности Халтона по основаниям 2 и 3, в -0.5..0.5:
// сдвиг дрожания в пикселях.
YQLORA_API Vec2 haltonJitter(std::uint32_t phase);

} // namespace yqlora
