#pragma once

#include "yqlora/math/Math.hpp"

#include <imgui.h>

#include <filesystem>

namespace yqlora::editor {

// Цвета редактора, которых нет среди цветов ImGui.
struct EditorColors {
    Vec4 errorText{1.0f, 0.45f, 0.4f, 1.0f};
    Vec4 warningText{0.9f, 0.75f, 0.48f, 1.0f};
    Vec4 selectionOutline{1.0f, 0.6f, 0.1f, 1.0f};
    // Контур камер в окне сцены.
    Vec4 cameraGizmo{0.78f, 0.8f, 0.84f, 1.0f};
    // Значки и очертания источников света в окне сцены.
    Vec4 lightGizmo{0.95f, 0.82f, 0.42f, 1.0f};
    // Каркас и ручки коллайдеров выделения в окне сцены.
    Vec4 colliderGizmo{0.5f, 0.83f, 0.54f, 1.0f};
    // Скрепления выбранного узла: точка, ось, пределы.
    Vec4 jointGizmo{0.48f, 0.72f, 0.96f, 1.0f};
    // Колёса машины выделения: обод и ход подвески.
    Vec4 vehicleGizmo{0.95f, 0.65f, 0.3f, 1.0f};
    // Путь и размах движущихся узлов выделения.
    Vec4 motionGizmo{0.85f, 0.55f, 0.95f, 1.0f};
    // Рамки элементов интерфейса игрока в 2D-виде холста и метки якорей
    // выбранного.
    Vec4 uiOutline{1.0f, 1.0f, 1.0f, 0.35f};
    Vec4 uiAnchor{0.48f, 0.72f, 0.96f, 1.0f};
    // Луч или конус поиска предметов у Interactor выделения.
    Vec4 interactionGizmo{0.98f, 0.8f, 0.35f, 1.0f};
    Vec4 particleGizmo{0.49f, 0.83f, 0.99f, 1.0f};
    // Звук: сферы и конус источников, зоны, коробка проб.
    Vec4 audioGizmo{0.96f, 0.6f, 0.82f, 1.0f};
    // Объёмы постобработки, тумана и GI.
    Vec4 volumeGizmo{0.62f, 0.86f, 0.78f, 1.0f};
    // Зоны ветра: форма и стрелка, куда дует.
    Vec4 windGizmo{0.55f, 0.85f, 1.0f, 1.0f};
    // Круг кисти ландшафта: внешний - край кисти, внутренний - где она в полную силу.
    Vec4 terrainBrush{0.99f, 0.85f, 0.45f, 1.0f};
    // Круг кисти растительности по поверхности под курсором.
    Vec4 foliageBrush{0.55f, 0.9f, 0.45f, 1.0f};
    // Ткань: шар кисти закрепления, частицы по весу от закреплённых к
    // свободным и меш симуляции проволокой.
    Vec4 clothBrush{0.99f, 0.6f, 0.35f, 1.0f};
    Vec4 clothPinned{0.95f, 0.3f, 0.3f, 1.0f};
    Vec4 clothFree{0.85f, 0.88f, 0.92f, 1.0f};
    Vec4 clothSimMesh{0.6f, 0.75f, 0.95f, 1.0f};
    // Панель "Анимация": ключи, линия текущего времени и запись (Rec): в
    // режиме записи ею же отмечено поле, которое получит ключ.
    Vec4 animationKey{0.85f, 0.87f, 0.9f, 1.0f};
    Vec4 animationTime{0.38f, 0.66f, 0.98f, 1.0f};
    Vec4 animationRecord{0.93f, 0.3f, 0.3f, 1.0f};
    // Панель "Дерево поведения" в Play: узел выполняется, последний итог узла.
    Vec4 behaviorRunning{0.38f, 0.66f, 0.98f, 1.0f};
    Vec4 behaviorSuccess{0.37f, 0.72f, 0.47f, 1.0f};
    Vec4 behaviorFailure{0.93f, 0.4f, 0.36f, 1.0f};
    // Фон окна сцены, когда смотрим через камеру редактора.
    Vec4 viewportBackground{0.08f, 0.09f, 0.12f, 1.0f};
    // Рамка окна сцены и кнопка Play, пока идёт игра.
    Vec4 playMode{0.37f, 0.72f, 0.47f, 1.0f};
    // Подписи X, Y, Z, W у полей векторов.
    Vec4 axisX{0.9f, 0.35f, 0.33f, 1.0f};
    Vec4 axisY{0.45f, 0.75f, 0.35f, 1.0f};
    Vec4 axisZ{0.35f, 0.55f, 0.95f, 1.0f};
    Vec4 axisW{0.6f, 0.6f, 0.6f, 1.0f};
    // Узлы экземпляров префабов в дереве сцены.
    Vec4 prefabInstance{0.42f, 0.71f, 0.93f, 1.0f};
    // Подписи переопределённых в экземпляре свойств и компонентов.
    Vec4 prefabOverride{0.94f, 0.72f, 0.35f, 1.0f};
};

// Размеры элементов редактора, которых нет среди настроек ImGui.
struct EditorMetrics {
    // Отступ вокруг флажка по вертикали: флажок меньше поля ввода.
    float checkboxPadding = 2.0f;
};

// Внешний вид интерфейса задаётся файлом темы (assets/themes/*.json), а не кодом:
// шрифт, размеры и отступы, цвета ImGui и цвета редактора. Чего нет в файле,
// остаётся как в стандартной тёмной теме ImGui. Принадлежит EditorApp,
// панелям доступна через EditorContext.
class Theme {
public:
    // Применяет тему к ImGui. Вызывать до первого кадра интерфейса: шрифт
    // добавляется в атлас ImGui. assetsDir - папка, от которой считается путь к шрифту.
    bool load(const std::filesystem::path& file, const std::filesystem::path& assetsDir);

    const EditorColors& colors() const
    {
        return m_colors;
    }

    const EditorMetrics& metrics() const
    {
        return m_metrics;
    }

private:
    EditorColors m_colors;
    EditorMetrics m_metrics;
};

// Цвет темы в виде, который принимает ImGui. alpha умножается на прозрачность цвета.
inline ImVec4 toImVec4(const Vec4& color, float alpha = 1.0f)
{
    return {color.r, color.g, color.b, color.a * alpha};
}

inline ImU32 toImU32(const Vec4& color, float alpha = 1.0f)
{
    return ImGui::GetColorU32(toImVec4(color, alpha));
}

} // namespace yqlora::editor
