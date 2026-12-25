#pragma once

#include "yqlora/core/Export.hpp"

#include <functional>

// Ручки Steam Audio (DECLARE_OPAQUE_HANDLE в phonon.h).
struct _IPLContext_t;
struct _IPLScene_t;
struct _IPLStaticMesh_t;

namespace yqlora {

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

// Сцена из треугольников collect; без треугольников - пустая (отражать
// нечему), scene == nullptr - Steam Audio её не создал.
YQLORA_API AcousticSceneData buildAcousticScene(_IPLContext_t* context, const TriangleSource& collect);

} // namespace yqlora
