#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/render/FrameData.hpp"

namespace yqlora {

class Camera3D;
class Scene;

// Extract: снимок сцены для рендерера на текущий кадр. Виды всех активных
// камер в порядке отрисовки (см. RenderSystem) и всё, что рисовать. После
// него рендерер сцену не читает.
//
// lighting - сцена с запасным светом (предпросмотр префаба в редакторе, где
// своего света нет): её окружение берётся, если у scene окружения нет, а её
// направленный свет - если у scene нет направленного. Свой свет scene
// остаётся в любом случае.
//
// viewer - откуда смотрят на кадр, если вызывающий потом ставит свои виды
// (камера окна сцены редактора): по ней выбираются уровни детализации
// мешей, вокруг неё растёт мелочь ландшафта. Пусто - камера первого вида
// сцены.
YQLORA_API FrameData extractFrame(
    const Scene& scene,
    float aspect,
    const Scene* lighting = nullptr,
    std::optional<CameraData> viewer = std::nullopt
);

// Вид через одну камеру, например для превью камеры в редакторе.
YQLORA_API ViewData cameraView(const Camera3D& camera, float aspect);
// Вид той же камеры, поставленной в pose с углом обзора fovDegrees (0 - угол
// камеры): превью рига камеры в редакторе.
YQLORA_API ViewData cameraView(const Camera3D& camera, float aspect, const Pose& pose, float fovDegrees);

// Экспозиция и тональная компрессия камеры: их берёт и вид не через
// камеру сцены (окно сцены редактора показывает кадр как главная камера).
// nullptr - как у новой камеры.
YQLORA_API ViewExposure viewExposure(const Camera3D* camera);

// Постобработка вида с настройками camera (nullptr - только проекта),
// смотрящего из point сцены scene: её объёмы там и настройки проекта. Без
// сцены или её системы - только настройки камеры поверх значений по
// умолчанию.
YQLORA_API PostProcessEffects viewPostProcess(const Scene* scene, const Camera3D* camera, const Vec3& point);

} // namespace yqlora
