#include "yqlora/editor/ui/widgets/CurveFields.hpp"

#include "yqlora/editor/ui/widgets/EnumCombo.hpp"

#include "yqlora/editor/CurveEditing.hpp"
#include "yqlora/i18n/Translate.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>

namespace yqlora::editor {

namespace {

// Высота графика кривой в строках поля ввода.
constexpr float kCurveRows = 4.0f;
// Сколько отрезков в линии графика и полосе градиента.
constexpr int kCurveSegments = 64;
constexpr int kGradientSegments = 64;
// Радиус точки ключа и зона попадания по нему, в долях высоты строки.
constexpr float kKeyRadiusShare = 0.2f;
constexpr float kKeyHitShare = 0.4f;
constexpr float kLineThickness = 2.0f;
// Нет выбранного ключа (хранилище ImGui держит int).
constexpr int kNoKey = -1;
// Части поля градиента сверху вниз: ключи прозрачности, полоса, ключи цвета.
constexpr float kMarkerRowShare = 0.6f;
// Подложка прозрачного цвета в полосе градиента: тёмная, чтобы альфа была видна.
constexpr float kGradientBacking = 0.15f;
constexpr float kHalf = 0.5f;
// Отрезки полосы внахлёст на пиксель: без щелей между ними.
constexpr float kSegmentOverlap = 1.0f;

ImU32 styleColor(ImGuiCol color, float alpha = 1.0f)
{
    return ImGui::GetColorU32(color, alpha);
}

// Выбранный ключ поля: ImGui хранит его между кадрами по ID поля.
int selectedKey(ImGuiID id)
{
    return ImGui::GetStateStorage()->GetInt(id, kNoKey);
}

void selectKey(ImGuiID id, int key)
{
    ImGui::GetStateStorage()->SetInt(id, key);
}

bool keyMenu(Curve& curve, std::size_t index)
{
    bool changed = false;
    if (ImGui::BeginPopup("key")) {
        for (const CurveTangent tangent :
             {CurveTangent::Auto, CurveTangent::Linear, CurveTangent::Constant, CurveTangent::Free}) {
            const std::string_view name = enumName(tangent);
            const std::string label = trOr("enum." + std::string(name), name);
            if (ImGui::MenuItem(label.c_str(), nullptr, curve.keys[index].tangent == tangent)) {
                setCurveKeyTangent(curve, index, tangent);
                changed = true;
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("editor.curve.deleteKey").c_str())) {
            removeCurveKey(curve, index);
            changed = true;
        }
        ImGui::EndPopup();
    }

    return changed;
}

} // namespace

bool curveField(Curve& curve)
{
    ImGui::PushID("curve");
    const ImGuiID id = ImGui::GetID("selected");
    const float row = ImGui::GetFrameHeight();
    const ImVec2 size(std::max(ImGui::GetContentRegionAvail().x, row), row * kCurveRows);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("canvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const CurveView view = fitCurveView(curve);
    const auto toScreen = [&](const Vec2& point) {
        const Vec2 share = view.toShare(point);

        return ImVec2(origin.x + share.x * size.x, origin.y + share.y * size.y);
    };
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const Vec2 mouseShare((mouse.x - origin.x) / size.x, (mouse.y - origin.y) / size.y);
    const float hit = row * kKeyHitShare / size.y;

    bool changed = false;
    int selected = selectedKey(id);
    if (ImGui::IsItemActivated() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        const auto key = curveKeyAt(curve, view, mouseShare, hit);
        selected = key ? static_cast<int>(*key) : kNoKey;
    }
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)
        && !curveKeyAt(curve, view, mouseShare, hit)) {
        const Vec2 point = view.fromShare(glm::clamp(mouseShare, Vec2(0.0f), Vec2(1.0f)));
        selected = static_cast<int>(addCurveKey(curve, point.x, point.y));
        changed = true;
    }
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left) && selected != kNoKey
        && static_cast<std::size_t>(selected) < curve.keys.size()) {
        const Vec2 point = view.fromShare(Vec2(std::clamp(mouseShare.x, 0.0f, 1.0f), mouseShare.y));
        selected = static_cast<int>(moveCurveKey(curve, static_cast<std::size_t>(selected), point.x, point.y));
        changed = true;
    }
    if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
        if (const auto key = curveKeyAt(curve, view, mouseShare, hit)) {
            selected = static_cast<int>(*key);
            ImGui::OpenPopup("key");
        }
    }
    if (selected != kNoKey && static_cast<std::size_t>(selected) < curve.keys.size()) {
        if (keyMenu(curve, static_cast<std::size_t>(selected))) {
            changed = true;
        }
    }

    ImDrawList& list = *ImGui::GetWindowDrawList();
    const ImVec2 end(origin.x + size.x, origin.y + size.y);
    list.AddRectFilled(origin, end, styleColor(ImGuiCol_FrameBg));
    if (view.valueMin < 0.0f && view.valueMax > 0.0f) {
        const float zero = toScreen({0.0f, 0.0f}).y;
        list.AddLine(ImVec2(origin.x, zero), ImVec2(end.x, zero), styleColor(ImGuiCol_Border));
    }
    ImVec2 previous = toScreen({view.timeMin, evaluate(curve, view.timeMin)});
    for (int i = 1; i <= kCurveSegments; ++i) {
        const float time = view.timeMin
                           + (view.timeMax - view.timeMin) * static_cast<float>(i) / static_cast<float>(kCurveSegments);
        const ImVec2 point = toScreen({time, evaluate(curve, time)});
        list.AddLine(previous, point, styleColor(ImGuiCol_PlotLines), kLineThickness);
        previous = point;
    }
    for (std::size_t i = 0; i < curve.keys.size(); ++i) {
        const ImVec2 point = toScreen({curve.keys[i].time, curve.keys[i].value});
        const bool chosen = static_cast<int>(i) == selected;
        list.AddCircleFilled(
            point,
            row * kKeyRadiusShare,
            styleColor(chosen ? ImGuiCol_SliderGrabActive : ImGuiCol_Text)
        );
    }
    list.AddRect(origin, end, styleColor(ImGuiCol_Border));

    if (selected != kNoKey && static_cast<std::size_t>(selected) < curve.keys.size()) {
        CurveKey& key = curve.keys[static_cast<std::size_t>(selected)];
        float point[2] = {key.time, key.value};
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (ImGui::DragFloat2("##key", point, 0.01f)) {
            selected = static_cast<int>(moveCurveKey(curve, static_cast<std::size_t>(selected), point[0], point[1]));
            changed = true;
        }
        CurveKey& moved = curve.keys[static_cast<std::size_t>(selected)];
        if (moved.tangent == CurveTangent::Free) {
            float slopes[2] = {moved.inSlope, moved.outSlope};
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::DragFloat2("##slopes", slopes, 0.01f)) {
                moved.inSlope = slopes[0];
                moved.outSlope = slopes[1];
                changed = true;
            }
        }
    }
    selectKey(id, selected);
    ImGui::PopID();

    return changed;
}

bool gradientField(Gradient& gradient)
{
    ImGui::PushID("gradient");
    // Выбранный ключ: номер ключа цвета или -(номер + 2) ключа прозрачности.
    const ImGuiID id = ImGui::GetID("selected");
    const float row = ImGui::GetFrameHeight();
    const float markers = row * kMarkerRowShare;
    // Два ряда ключей и полоса между ними.
    const ImVec2 size(std::max(ImGui::GetContentRegionAvail().x, row), markers + row + markers);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("bar", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const float mouseTime = std::clamp((mouse.x - origin.x) / size.x, 0.0f, 1.0f);
    const bool alphaRow = mouse.y < origin.y + size.y * kHalf;
    const float hit = row * kKeyHitShare / size.x;
    const auto keyAt = [&](bool alpha) -> std::optional<std::size_t> {
        std::optional<std::size_t> nearest;
        float best = hit;
        const std::size_t count = alpha ? gradient.alphas.size() : gradient.colors.size();
        for (std::size_t i = 0; i < count; ++i) {
            const float time = alpha ? gradient.alphas[i].time : gradient.colors[i].time;
            if (std::abs(time - mouseTime) <= best) {
                best = std::abs(time - mouseTime);
                nearest = i;
            }
        }

        return nearest;
    };
    const auto encode = [](std::size_t index, bool alpha) {
        return alpha ? -static_cast<int>(index) - 2 : static_cast<int>(index);
    };

    bool changed = false;
    int selected = selectedKey(id);
    if (ImGui::IsItemActivated() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        const auto key = keyAt(alphaRow);
        selected = key ? encode(*key, alphaRow) : kNoKey;
    }
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && !keyAt(alphaRow)) {
        const std::size_t added = alphaRow ? addGradientAlphaKey(gradient, mouseTime)
                                           : addGradientColorKey(gradient, mouseTime);
        selected = encode(added, alphaRow);
        changed = true;
    }
    const bool alphaSelected = selected < kNoKey;
    const std::size_t index = static_cast<std::size_t>(alphaSelected ? -selected - 2 : selected);
    const bool valid = selected != kNoKey && index < (alphaSelected ? gradient.alphas.size() : gradient.colors.size());
    if (valid && ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        const std::size_t moved = alphaSelected ? moveGradientAlphaKey(gradient, index, mouseTime)
                                                : moveGradientColorKey(gradient, index, mouseTime);
        selected = encode(moved, alphaSelected);
        changed = true;
    }
    if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
        if (const auto key = keyAt(alphaRow)) {
            if (alphaRow) {
                removeGradientAlphaKey(gradient, *key);
            } else {
                removeGradientColorKey(gradient, *key);
            }
            selected = kNoKey;
            changed = true;
        }
    }

    ImDrawList& list = *ImGui::GetWindowDrawList();
    const float barTop = origin.y + markers;
    const float barBottom = barTop + row;
    const float step = size.x / static_cast<float>(kGradientSegments);
    for (int i = 0; i < kGradientSegments; ++i) {
        const float time = (static_cast<float>(i) + kHalf) / static_cast<float>(kGradientSegments);
        const Vec4 color = evaluate(gradient, time);
        const Vec3 shown = glm::mix(Vec3(kGradientBacking), Vec3(color), color.a);
        const float left = origin.x + step * static_cast<float>(i);
        list.AddRectFilled(
            ImVec2(left, barTop),
            ImVec2(left + step + kSegmentOverlap, barBottom),
            ImGui::ColorConvertFloat4ToU32(ImVec4(shown.r, shown.g, shown.b, 1.0f))
        );
    }
    list.AddRect(ImVec2(origin.x, barTop), ImVec2(origin.x + size.x, barBottom), styleColor(ImGuiCol_Border));
    const auto marker = [&](float time, float y, float pointY, bool chosen) {
        const float x = origin.x + time * size.x;
        const float half = markers * kHalf;
        list.AddTriangleFilled(
            ImVec2(x - half, y),
            ImVec2(x + half, y),
            ImVec2(x, pointY),
            styleColor(chosen ? ImGuiCol_SliderGrabActive : ImGuiCol_Text)
        );
    };
    for (std::size_t i = 0; i < gradient.alphas.size(); ++i) {
        marker(gradient.alphas[i].time, origin.y, barTop, selected == encode(i, true));
    }
    for (std::size_t i = 0; i < gradient.colors.size(); ++i) {
        marker(gradient.colors[i].time, barBottom + markers, barBottom, selected == encode(i, false));
    }

    const bool chosenAlpha = selected < kNoKey;
    const std::size_t chosen = static_cast<std::size_t>(chosenAlpha ? -selected - 2 : selected);
    if (selected != kNoKey && chosenAlpha && chosen < gradient.alphas.size()) {
        ImGui::SetNextItemWidth(-FLT_MIN);
        changed = ImGui::SliderFloat("##alpha", &gradient.alphas[chosen].alpha, 0.0f, 1.0f) || changed;
    } else if (selected != kNoKey && !chosenAlpha && chosen < gradient.colors.size()) {
        ImGui::SetNextItemWidth(-FLT_MIN);
        changed = ImGui::ColorEdit3("##color", &gradient.colors[chosen].color.x) || changed;
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    changed = enumCombo("##mode", gradient.mode) || changed;
    selectKey(id, selected);
    ImGui::PopID();

    return changed;
}

} // namespace yqlora::editor
