#include "yqlora/editor/ui/panels/GamePanel.hpp"

#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"
#include "yqlora/editor/ui/widgets/DebugChannelsMenu.hpp"
#include "yqlora/editor/ui/widgets/IconButton.hpp"
#include "yqlora/editor/ui/widgets/PlayFrame.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/debug/DebugDraw.hpp"
#include "yqlora/debug/StatsOverlay.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/EditorSettings.hpp"
#include "yqlora/editor/ui/core/EditorHost.hpp"
#include "yqlora/i18n/GameLanguage.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/render/FrameBuilder.hpp"
#include "yqlora/render/FrameExtract.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/ui/UiSystem.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <utility>

namespace yqlora::editor {

namespace {

constexpr const char* kViewportWindow = "###Viewport";
// Меню "Гизмо": отступ от правого верхнего угла, как у кнопок окна сцены.
constexpr float kMenuMargin = 8.0f;

// Готовые разрешения окна игры; первое (нули) - по размеру окна.
constexpr std::array<Vec2, 5> kResolutions{{
    {0.0f, 0.0f},
    {1920.0f, 1080.0f},
    {1280.0f, 720.0f},
    {2560.0f, 1440.0f},
    {1080.0f, 1920.0f},
}};
using math::kHalf;
constexpr float kResolutionMenuWidth = 150.0f;
constexpr float kLanguageMenuWidth = 120.0f;

std::string resolutionName(const Vec2& resolution)
{
    if (resolution.x <= 0.0f || resolution.y <= 0.0f) {
        return tr("editor.play.windowResolution");
    }

    return std::to_string(static_cast<int>(resolution.x)) + " x " + std::to_string(static_cast<int>(resolution.y));
}

// Выбор разрешения окна игры; меняет настройку редактора.
void resolutionMenu(EditorContext& context)
{
    Vec2& current = context.settings.gameResolution;
    ImGui::SetNextItemWidth(kResolutionMenuWidth);
    if (!ImGui::BeginCombo("##resolution", resolutionName(current).c_str())) {
        return;
    }
    for (const Vec2& resolution : kResolutions) {
        if (ImGui::Selectable(resolutionName(resolution).c_str(), resolution == current)) {
            current = resolution;
            context.settings.save();
        }
    }
    ImGui::EndCombo();
}

// Язык идущей игры: её переводы; без выбора - язык редактора (если он у
// игры есть). Выбор хранит Play вместе с остальным выбором игрока.
void languageMenu(GameLanguage& language)
{
    const std::string automatic = tr("editor.play.editorLanguage");
    const std::optional<std::string>& chosen = language.chosen();
    ImGui::SetNextItemWidth(kLanguageMenuWidth);
    if (!ImGui::BeginCombo("##language", chosen ? chosen->c_str() : automatic.c_str())) {
        return;
    }
    if (ImGui::Selectable(automatic.c_str(), !chosen)) {
        language.reset();
    }
    for (const std::string& code : language.languages()) {
        if (ImGui::Selectable(code.c_str(), chosen == code)) {
            language.set(code);
        }
    }
    ImGui::EndCombo();
}

// Окно на экране: не свёрнуто и, если это вкладка, выбрано в своей группе.
bool isShown(const ImGuiWindow& window)
{
    if (window.Hidden || window.Collapsed) {
        return false;
    }

    return !window.DockNode || window.DockNode->VisibleWindow == &window;
}

} // namespace

void GamePanel::draw(EditorContext& context)
{
    EditorSession& session = context.session;

    // В раскладке, сохранённой до появления окна игры, его нет: первый раз
    // встаёт вкладкой рядом с окном вида, а не висит посреди экрана.
    const ImGuiWindow* viewport = maximized(context) ? nullptr : ImGui::FindWindowByName(kViewportWindow);
    if (viewport) {
        ImGui::SetNextWindowDockID(viewport->DockId, ImGuiCond_FirstUseEver);
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    const bool visible = beginWindow(context);
    ImGui::PopStyleVar();

    // Игра началась: окно игры выходит вперёд и сразу получает ввод. Если
    // перед этим было видно окно вида, после Stop оно возвращается.
    const bool playing = session.playing();
    ImGuiWindow* sceneView = ImGui::FindWindowByName(kViewportWindow);
    if (playing && !m_wasPlaying) {
        m_returnToScene = sceneView && isShown(*sceneView);
        ImGui::SetWindowFocus();
    } else if (!playing && m_wasPlaying && std::exchange(m_returnToScene, false) && sceneView) {
        ImGui::FocusWindow(sceneView);
    }
    m_wasPlaying = playing;

    const ImVec2 area = ImGui::GetContentRegionAvail();
    const ImVec2 areaOrigin = ImGui::GetCursorScreenPos();
    // С заданным разрешением картинка игры - этого размера, вписанная в окно с полями.
    const Vec2 resolution = context.settings.gameResolution;
    const bool fixed = resolution.x > 0.0f && resolution.y > 0.0f;
    const float fit = fixed ? std::min(area.x / resolution.x, area.y / resolution.y) : 1.0f;
    const ImVec2 size = fixed ? ImVec2(resolution.x * fit, resolution.y * fit) : area;
    const ImVec2 origin(areaOrigin.x + (area.x - size.x) * kHalf, areaOrigin.y + (area.y - size.y) * kHalf);
    if (!visible || size.x < 1.0f || size.y < 1.0f || !m_view.resize(context.host.renderer(), size)) {
        ImGui::End();

        return;
    }
    session.setGameInputFocused(playing && ImGui::IsWindowFocused());
    context.mouseCaptured = context.mouseCaptured || session.gameCursor() == CursorMode::Locked;

    if (fixed) {
        ImGui::GetWindowDrawList()->AddRectFilled(
            areaOrigin,
            ImVec2(areaOrigin.x + area.x, areaOrigin.y + area.y),
            toImU32(context.theme.colors().viewportBackground)
        );
    }
    // Указатель интерфейса - в пикселях экрана игры: заданного разрешения или окна.
    const float pixelScale = fixed ? resolution.x / size.x : ImGui::GetIO().DisplayFramebufferScale.x;
    session.setGameView(Vec2(origin.x, origin.y), Vec2(size.x, size.y), pixelScale);
    ImGui::SetCursorScreenPos(origin);
    m_view.image(size);
    if (playing && ImGui::IsItemClicked()) {
        session.recaptureGameCursor();
    }
    // Слой интерфейса иначе показывал бы курсор каждый кадр поверх просьбы игры.
    if (session.gameCursor() != CursorMode::Visible) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_None);
    }

    Scene& scene = session.scene();
    // Интерфейс игры раскладывается под окно "Игра"; пока игры нет -
    // редактируемая сцена, которую это окно показывает.
    if (UiSystem* ui = scene.system<UiSystem>()) {
        const ImVec2 pixels = m_view.pixelSize();
        ui->setScreenSize(fixed ? resolution : Vec2(pixels.x, pixels.y));
    }
    const RenderSystem* render = scene.system<RenderSystem>();
    const bool hasCamera = render && render->mainCamera();
    FrameData frame = hasCamera ? extractFrame(scene, size.x / size.y) : FrameData{};
    // Вне игры сцена стоит, а глаз привыкает к свету по часам окна.
    frame.deltaTime = ImGui::GetIO().DeltaTime;
    if (hasCamera) {
        // Отладка, которую включила сама игра, и выбранная в меню окна.
        DebugChannels channels = context.settings.gameDebugChannels;
        if (const DebugDraw* debug = scene.system<DebugDraw>()) {
            channels.merge(debug->gameChannels());
        }
        const Vec3 viewer = frame.views.empty() ? Vec3(0.0f) : frame.views.front().camera.position;
        extractDebugLines(scene, {channels, viewer}, frame);
    }
    // Интерфейс игрока виден и без камеры: меню на чёрном фоне.
    extractUi(scene, frame);
    extractStats(scene, frame);
    if (hasCamera || !frame.ui.empty()) {
        m_view.render(context.host.renderer(), frame);
    } else {
        // Без камеры игре не через что показываться.
        const std::string text = tr("editor.play.noCamera");
        const ImVec2 textSize = ImGui::CalcTextSize(text.c_str());
        ImGui::GetWindowDrawList()->AddRectFilled(
            origin,
            ImVec2(origin.x + size.x, origin.y + size.y),
            toImU32(context.theme.colors().viewportBackground)
        );
        ImGui::GetWindowDrawList()->AddText(
            ImVec2(origin.x + (size.x - textSize.x) * 0.5f, origin.y + (size.y - textSize.y) * 0.5f),
            ImGui::GetColorU32(ImGuiCol_TextDisabled),
            text.c_str()
        );
    }
    if (playing) {
        drawPlayFrame(origin, size, context.theme.colors());
    }
    const float menuLeft = areaOrigin.x + area.x - kMenuMargin - iconButtonWidth(icons::kDebugGizmos);
    ImGui::SetCursorScreenPos(ImVec2(menuLeft, areaOrigin.y + kMenuMargin));
    debugChannelsMenu("debug", scene, context.settings.gameDebugChannels, context.settings);
    ImGui::SetCursorScreenPos(ImVec2(areaOrigin.x + kMenuMargin, areaOrigin.y + kMenuMargin));
    resolutionMenu(context);
    if (playing) {
        ImGui::SameLine();
        languageMenu(scene.services().language());
    }
    ImGui::End();
}

} // namespace yqlora::editor
