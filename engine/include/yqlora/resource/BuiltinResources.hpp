#pragma once

#include "yqlora/resource/ResourceId.hpp"

namespace yqlora::builtin {

// Ресурсы, встроенные в движок. ID у них постоянные и маленькие,
// ID ресурсов проекта начинаются с kFirstProjectId и с ними не пересекаются.
// Сами меши - в BuiltinMeshes.hpp, шейдеры - в BuiltinShaders.hpp,
// материалы - в BuiltinResourceTable.cpp.
inline constexpr ResourceId kCubeMesh = 1;
inline constexpr ResourceId kSphereMesh = 2;
inline constexpr ResourceId kPlaneMesh = 3;
inline constexpr ResourceId kCapsuleMesh = 4;
inline constexpr ResourceId kCylinderMesh = 5;
// Плоскость 1 x 1 из частой сетки клеток: вода, флаг - вершины двигает шейдер.
inline constexpr ResourceId kPlaneGridMesh = 6;
// Плоскость 1 x 1 из сетки для ткани (Cloth): частиц столько, чтобы флаг и
// штора гнулись плавно и не выходили за бюджет скорости.
inline constexpr ResourceId kClothMesh = 7;

// Освещённый шейдер PBR, с которого начинается каждый новый материал.
inline constexpr ResourceId kStandardShader = 0x101;
// Пурпурный: им рисуется материал, чей шейдер не компилируется.
inline constexpr ResourceId kErrorShader = 0x102;
// Шейдеры неба: атмосфера окружения с диском солнца, равнопромежуточная
// панорама, три цвета по высоте.
inline constexpr ResourceId kPhysicalSkyShader = 0x103;
inline constexpr ResourceId kPanoramicSkyShader = 0x104;
inline constexpr ResourceId kGradientSkyShader = 0x105;
// Сетка блокаута по метрам поверх освещённого цвета.
inline constexpr ResourceId kBlockoutShader = 0x106;
// Шейдеры частиц: без освещения (огонь, искры) и освещённые (дым, пыль).
inline constexpr ResourceId kParticleUnlitShader = 0x107;
inline constexpr ResourceId kParticleLitShader = 0x108;
// Мультяшный: свет источников полосами, ровный свет неба, подсветка края.
inline constexpr ResourceId kToonShader = 0x109;
// Декаль по картинкам: цвет, нормали, шероховатость и металличность, свечение.
inline constexpr ResourceId kDecalShader = 0x10A;
// Ландшафт: слои по весам с переходом по высоте.
inline constexpr ResourceId kTerrainShader = 0x10B;
// Импостер: квадрат к камере с картинкой меша из атласа кадров (ImpostorData).
inline constexpr ResourceId kImpostorShader = 0x10C;

// Материал пустого слота: шейдер Standard, белый.
inline constexpr ResourceId kDefaultMaterial = 0x201;
// Шейдер Error: им рисуется материал, чей шейдер не компилируется или пропал.
inline constexpr ResourceId kErrorMaterial = 0x202;
// Небо нового окружения: шейдер Physical со значениями по умолчанию.
inline constexpr ResourceId kDefaultSkyMaterial = 0x203;
// Небо из трёх цветов по высоте (шейдер Gradient); через него сцену освещают
// источники окружающего света Gradient и Color.
inline constexpr ResourceId kGradientSkyMaterial = 0x204;
// Материалы блокаута (шейдер Blockout) с цветами со смыслом: нейтральный,
// тёмный, пол (можно ходить), стена (препятствие), оранжевый
// (интерактивное), зелёный, синий, красный (опасность).
inline constexpr ResourceId kBlockoutGreyMaterial = 0x205;
inline constexpr ResourceId kBlockoutDarkMaterial = 0x206;
inline constexpr ResourceId kBlockoutFloorMaterial = 0x207;
inline constexpr ResourceId kBlockoutWallMaterial = 0x208;
inline constexpr ResourceId kBlockoutOrangeMaterial = 0x209;
inline constexpr ResourceId kBlockoutGreenMaterial = 0x20A;
inline constexpr ResourceId kBlockoutBlueMaterial = 0x20B;
inline constexpr ResourceId kBlockoutRedMaterial = 0x20C;
// Материалы частиц с мягким кругом: эффект без материала (Particle Unlit,
// по альфе), огонь и искры (Particle Unlit, сложением), дым (Particle Lit).
inline constexpr ResourceId kDefaultParticleMaterial = 0x20D;
inline constexpr ResourceId kAdditiveParticleMaterial = 0x20E;
inline constexpr ResourceId kLitParticleMaterial = 0x20F;
// Декаль по умолчанию (шейдер Decal): тёмное пятно с мягким краем - новая
// декаль сразу видна.
inline constexpr ResourceId kDefaultDecalMaterial = 0x210;
// Материал ландшафта без своего (шейдер Terrain со значениями по умолчанию).
inline constexpr ResourceId kDefaultTerrainMaterial = 0x211;

// Физический материал по умолчанию раздела Physics настроек проекта:
// значения PhysicsMaterialData{}.
inline constexpr ResourceId kDefaultPhysicsMaterial = 0x301;

// Текстуры-сетки для своих материалов и моделей: одна клетка на текстуру,
// тонкие линии через четверть, метка в середине. При UV в метрах клетка -
// 1 м. Светлая и тёмная.
inline constexpr ResourceId kGrid1mTexture = 0x381;
inline constexpr ResourceId kGrid1mDarkTexture = 0x382;

// Заготовки интерфейса игрока: белые, окрашиваются цветом элемента. Фон со
// скруглёнными углами (кнопки, панели) и фон поля ввода с меньшими углами
// режутся на девять частей; галочка, ручка ползунка, стрелка списка вниз и
// мягкая круглая маска (свечение, тень, виньетка) тянутся целиком.
inline constexpr ResourceId kUiRoundedTexture = 0x383;
inline constexpr ResourceId kUiFieldTexture = 0x384;
inline constexpr ResourceId kUiCheckmarkTexture = 0x385;
inline constexpr ResourceId kUiKnobTexture = 0x386;
inline constexpr ResourceId kUiArrowTexture = 0x387;
inline constexpr ResourceId kUiSoftCircleTexture = 0x388;
// Логотип движка, белый на прозрачном: его рисует заставка собранной игры.
inline constexpr ResourceId kEngineLogoTexture = 0x389;
// Картинка частицы по умолчанию: белый круг с мягкими краями.
inline constexpr ResourceId kDefaultParticleTexture = 0x38A;
// Грязь на объективе по умолчанию (LensDirt): пятна и разводы на чёрном.
inline constexpr ResourceId kLensDirtTexture = 0x38B;
// Лучи бликов по умолчанию (LensFlare): звезда из середины на чёрном.
inline constexpr ResourceId kLensStarburstTexture = 0x38C;

// Шрифт по умолчанию текста интерфейса игрока (Noto Sans: латиница,
// кириллица, греческий) и последний запасной у любого шрифта.
inline constexpr ResourceId kDefaultFont = 0x3C1;

inline constexpr ResourceId kFirstProjectId = 1024;

inline bool isBuiltin(ResourceId id)
{
    return id != 0 && id < kFirstProjectId;
}

} // namespace yqlora::builtin
