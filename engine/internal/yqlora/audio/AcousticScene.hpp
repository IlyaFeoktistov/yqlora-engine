#pragma once

#include "yqlora/audio/AcousticMaterial.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"

#include <array>
#include <functional>
#include <vector>

// Ручки Steam Audio (DECLARE_OPAQUE_HANDLE в phonon.h).
struct _IPLScene_t;
struct _IPLStaticMesh_t;

namespace yqlora {

class Acoustics;
struct StaticTriangle;

// Треугольники мира: collect зовёт visit для каждого.
using TriangleSource = std::function<void(const std::function<void(const StaticTriangle&)>&)>;

// Сцена Steam Audio с одним неподвижным мешем из треугольников мира, у
// каждого - акустика физического материала его коллайдера. Освобождает
// владелец (release): живой расчёт меняет сцены местами между потоками.
struct YQLORA_API AcousticSceneData {
    _IPLScene_t* scene = nullptr;
    _IPLStaticMesh_t* mesh = nullptr;

    void release();
};

// Треугольники мира для сцены Steam Audio, собранные из физики: вершины
// тройками, у каждого треугольника - номер материала. Собирается на главном
// потоке (физика), а сцена из него строится где угодно - в потоке расчёта
// звука, чтобы кадр её не ждал.
struct AcousticMesh {
    std::vector<Vec3> vertices;
    std::vector<int> materialIndices;
    std::vector<AcousticMaterial> materials;
};

YQLORA_API AcousticMesh collectAcousticMesh(const TriangleSource& collect);

// Вид сцен Steam Audio (IPLSceneType): Embree, если он запущен. Один и тот
// же для сцены, симулятора и запекания.
YQLORA_API int acousticSceneType(const Acoustics& acoustics);

// Сцена из треугольников mesh; без треугольников - пустая (отражать
// нечему), scene == nullptr - Steam Audio её не создал.
YQLORA_API AcousticSceneData buildAcousticScene(const Acoustics& acoustics, const AcousticMesh& mesh);
// То же сразу из треугольников collect.
YQLORA_API AcousticSceneData buildAcousticScene(const Acoustics& acoustics, const TriangleSource& collect);

} // namespace yqlora
