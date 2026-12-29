#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/render/MeshData.hpp"

#include <span>
#include <vector>

namespace yqlora {

// Порог уровня, который считается по ошибке упрощения.
inline constexpr float kAutoLodScreenSize = 0.0f;

// Уровень детализации в настройках импорта модели: доля треугольников
// основного уровня, что у него остаётся, и порог MeshLod::screenSize
// (kAutoLodScreenSize - по ошибке упрощения: уровень наступает, когда она
// меньше пикселя на экране высотой kLodReferenceHeight).
struct LodSetting {
    float keep = 0.5f;
    float screenSize = kAutoLodScreenSize;

    bool operator==(const LodSetting&) const = default;
};

// Высота экрана в пикселях, для которой считается порог по ошибке.
inline constexpr float kLodReferenceHeight = 1080.0f;

// Уровни новой модели: половина, четверть и восьмая часть треугольников.
YQLORA_IMPORT_API std::vector<LodSetting> defaultLodSettings();

// Строит упрощённые уровни меша по levels вместо прежних. Подмеши
// упрощаются каждый сам, стыки подмешей остаются на месте (иначе между
// ними появились бы щели). Уровень, где треугольников почти не убавилось,
// и все после него не строятся: упрощать дальше некуда.
YQLORA_IMPORT_API void generateLods(MeshData& mesh, std::span<const LodSetting> levels);

// Добавляет уровнем отдельный меш файла (узел _LOD1, _LOD2): его вершины -
// в конец вершин mesh, подмеши - в слоты с тем же материалом файла (без
// пары - в первый). screenSize - порог уровня.
YQLORA_IMPORT_API void appendLod(MeshData& mesh, const MeshData& level, float screenSize);

// Порядок треугольников каждого подмеша и уровня под кэш вершин
// видеокарты и против перерисовки, порядок вершин под их чтение (с потоком
// костей); вершины, на которые никто не ссылается, уходят. Треугольники те
// же, рисуются быстрее.
YQLORA_IMPORT_API void optimizeMesh(MeshData& mesh);

} // namespace yqlora
