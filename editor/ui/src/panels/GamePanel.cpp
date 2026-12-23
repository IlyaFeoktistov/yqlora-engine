#include "yqlora/editor/ui/panels/GamePanel.hpp"

#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"
#include "yqlora/editor/ui/widgets/DebugChannelsMenu.hpp"
#include "yqlora/editor/ui/widgets/IconButton.hpp"
#include "yqlora/editor/ui/widgets/PlayFrame.hpp"

#include "yqlora/debug/DebugDraw.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/EditorSettings.hpp"
#include "yqlora/editor/ui/core/EditorHost.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/render/FrameBuilder.hpp"
#include "yqlora/render/FrameExtract.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/ui/UiSystem.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <string>
#include <utility>

namespace yqlora::editor {

namespace {

constexpr const char* kViewportWindow = "###Viewport";
// Меню "Гизмо": отступ от правого верхнего угла, как у кнопок окна сцены.
constexpr float kMenuMargin = 8.0f;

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

    const ImVec2 size = ImGui::GetContentRegionAvail();
    if (!visible || !m_view.resize(context.host.renderer(), size)) {
        ImGui::End();

        return;
    }
    session.setGameInputFocused(playing && ImGui::IsWindowFocused());

    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 framebufferScale = ImGui::GetIO().DisplayFramebufferScale;
    session.setGameView(Vec2(origin.x, origin.y), Vec2(size.x, size.y), framebufferScale.x);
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
        ui->setScreenSize(Vec2(pixels.x, pixels.y));
    }
    const RenderSystem* render = scene.system<RenderSystem>();
    const bool hasCamera = render && render->mainCamera();
    FrameData frame = hasCamera ? extractFrame(scene, size.x / size.y) : FrameData{};
    if (hasCamera) {
        // Отладка, которую включила сама игра, и выбранная в меню окна.
        DebugChannels channels = context.settings.gameDebugChannels;
        if (const DebugDraw* debug = scene.system<DebugDraw>()) {
            channels.merge(debug->gameChannels());
        }
        extractDebugLines(scene, channels, frame);
    }
    // Интерфейс игрока виден и без камеры: меню на чёрном фоне.
    extractUi(scene, frame);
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
    const float menuLeft = origin.x + size.x - kMenuMargin - iconButtonWidth(icons::kDebugGizmos);
    ImGui::SetCursorScreenPos(ImVec2(menuLeft, origin.y + kMenuMargin));
    debugChannelsMenu("debug", scene, context.settings.gameDebugChannels, context.settings);
    ImGui::End();
}

} // namespace yqlora::editor
