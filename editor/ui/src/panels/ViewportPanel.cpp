#include "yqlora/editor/ui/panels/ViewportPanel.hpp"
#include "yqlora/editor/ui/widgets/DragDrop.hpp"

#include "yqlora/editor/ui/gizmos/AudioGizmo.hpp"
#include "yqlora/editor/ui/gizmos/AxisGizmo.hpp"
#include "yqlora/editor/ui/gizmos/BlockoutGizmo.hpp"
#include "yqlora/editor/ui/gizmos/BlockoutToolGizmo.hpp"
#include "yqlora/editor/ui/gizmos/CameraGizmo.hpp"
#include "yqlora/editor/ui/gizmos/ClothGizmo.hpp"
#include "yqlora/editor/ui/gizmos/ColliderGizmo.hpp"
#include "yqlora/editor/ui/gizmos/FoliageBrushGizmo.hpp"
#include "yqlora/editor/ui/gizmos/GridGizmo.hpp"
#include "yqlora/editor/ui/gizmos/InteractionGizmo.hpp"
#include "yqlora/editor/ui/gizmos/JointGizmo.hpp"
#include "yqlora/editor/ui/gizmos/LightGizmo.hpp"
#include "yqlora/editor/ui/gizmos/ManipulatorGizmo.hpp"
#include "yqlora/editor/ui/gizmos/MotionGizmo.hpp"
#include "yqlora/editor/ui/gizmos/ParticleGizmo.hpp"
#include "yqlora/editor/ui/gizmos/PointPickGizmo.hpp"
#include "yqlora/editor/ui/gizmos/SelectionGizmo.hpp"
#include "yqlora/editor/ui/gizmos/SplineGizmo.hpp"
#include "yqlora/editor/ui/gizmos/TerrainBrushGizmo.hpp"
#include "yqlora/editor/ui/gizmos/VehicleGizmo.hpp"
#include "yqlora/editor/ui/gizmos/VolumeGizmo.hpp"
#include "yqlora/editor/ui/gizmos/WindGizmo.hpp"
#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"
#include "yqlora/editor/ui/widgets/DebugChannelsMenu.hpp"
#include "yqlora/editor/ui/widgets/IconButton.hpp"
#include "yqlora/editor/ui/widgets/PlayFrame.hpp"

#include "yqlora/debug/FrameStats.hpp"
#include "yqlora/debug/StatsOverlay.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/EditorSettings.hpp"
#include "yqlora/editor/Picking.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/editor/Snapping.hpp"
#include "yqlora/editor/ui/core/EditorHost.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/material/MaterialData.hpp"
#include "yqlora/physics/PhysicsDebug.hpp"
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/render/FrameBuilder.hpp"
#include "yqlora/render/FrameExtract.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/render/Renderer.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/ui/Control.hpp"
#include "yqlora/ui/UiCanvas.hpp"

#include <imgui.h>

#include <string>
#include <utility>

namespace yqlora::editor {

namespace {

// Наискосок сверху, как вид по умолчанию в Blender: видно все три оси сразу.
const Vec3 kStartCameraPosition(6.0f, 4.5f, 6.0f);
const Vec3 kStartCameraTarget(0.0f, 0.5f, 0.0f);
// Превью камеры: доля ширины окна сцены и отступ от его угла.
constexpr float kPreviewShare = 0.3f;
constexpr float kPreviewMargin = 12.0f;
// Ширина поля скорости предпросмотра частиц в высотах строки.
constexpr float kSpeedFieldRows = 4.0f;
constexpr float kPreviewBorder = 1.0f;
// Кнопки справа: тот же отступ от угла, что у панели инструментов слева.
constexpr float kToggleMargin = 8.0f;

// Ставит курсор под кнопку icon с правым краем right; right сдвигается
// левее неё.
void placeAtRight(const char* icon, float& right, float top)
{
    right -= iconButtonWidth(icon);
    ImGui::SetCursorScreenPos(ImVec2(right, top));
    right -= ImGui::GetStyle().ItemSpacing.x;
}

// Кнопка-переключатель с правым краем right; right сдвигается левее неё.
// Возвращает true, если курсор над ней.
bool drawToggle(
    EditorContext& context,
    const char* icon,
    bool& enabled,
    const char* tooltipKey,
    float& right,
    float top
)
{
    placeAtRight(icon, right, top);
    if (iconToggle(icon, enabled)) {
        context.settings.save();
    }
    ImGui::SetItemTooltip("%s", tr(tooltipKey).c_str());

    return ImGui::IsItemHovered();
}

// Переключатель одного канала отладочной отрисовки: короткий путь к пункту
// меню "Гизмо", состояние - тот же набор каналов.
bool drawChannelToggle(
    EditorContext& context,
    const char* icon,
    DebugChannels& shown,
    std::string_view channel,
    const char* tooltipKey,
    float& right,
    float top
)
{
    placeAtRight(icon, right, top);
    bool enabled = shown.contains(channel);
    if (iconToggle(icon, enabled)) {
        if (enabled) {
            shown.emplace(channel);
        } else {
            shown.erase(shown.find(channel));
        }
        context.settings.save();
    }
    ImGui::SetItemTooltip("%s", tr(tooltipKey).c_str());

    return ImGui::IsItemHovered();
}

// Меню "Гизмо" окна с правым краем right; right сдвигается левее него.
bool drawDebugMenu(EditorContext& context, DebugChannels& shown, float& right, float top)
{
    placeAtRight(icons::kDebugGizmos, right, top);

    return debugChannelsMenu("debug", context.session.scene(), shown, context.settings);
}

// Холст выбранного узла: сам холст или холст элемента; nullptr - выбран не интерфейс.
UiCanvas* selectedCanvas(EditorSession& session)
{
    Node* node = session.selectedNode();
    if (auto* canvas = dynamic_cast<UiCanvas*>(node)) {
        return canvas;
    }
    auto* control = dynamic_cast<Control*>(node);

    return control ? control->canvas() : nullptr;
}

} // namespace

ViewportPanel::ViewportPanel()
{
    // Порядок - приоритет мыши: выбор точки для инструмента забирает щелчок
    // первым; ручки коллайдеров и скреплений раньше манипулятора (они мельче,
    // манипулятор - в середине), манипулятор и оси раньше выбора кликом. Он
    // же порядок проходов вида: сетка мышь не берёт и стоит перед выбором,
    // чтобы контур выделения рисовался поверх неё.
    m_gizmos.add(std::make_unique<PointPickGizmo>());
    // Включённый инструмент рисования забирает щелчки по сцене, ручки
    // фигуры - раньше манипулятора, как ручки коллайдеров.
    m_gizmos.add(std::make_unique<BlockoutToolGizmo>());
    // Включённые кисти ландшафта и растительности забирают щелчки по сцене.
    m_gizmos.add(std::make_unique<TerrainBrushGizmo>());
    m_gizmos.add(std::make_unique<FoliageBrushGizmo>());
    m_gizmos.add(std::make_unique<ClothGizmo>());
    m_gizmos.add(std::make_unique<BlockoutGizmo>());
    m_gizmos.add(std::make_unique<SplineGizmo>());
    m_gizmos.add(std::make_unique<JointGizmo>());
    m_gizmos.add(std::make_unique<VehicleGizmo>());
    m_gizmos.add(std::make_unique<MotionGizmo>());
    m_gizmos.add(std::make_unique<InteractionGizmo>());
    m_gizmos.add(std::make_unique<ParticleGizmo>());
    m_gizmos.add(std::make_unique<ColliderGizmo>());
    m_gizmos.add(std::make_unique<ManipulatorGizmo>());
    m_gizmos.add(std::make_unique<AxisGizmo>());
    m_gizmos.add(std::make_unique<CameraGizmo>());
    m_gizmos.add(std::make_unique<LightGizmo>());
    m_gizmos.add(std::make_unique<AudioGizmo>());
    m_gizmos.add(std::make_unique<VolumeGizmo>());
    m_gizmos.add(std::make_unique<WindGizmo>());
    m_gizmos.add(std::make_unique<GridGizmo>());
    m_gizmos.add(std::make_unique<SelectionGizmo>());
}

void ViewportPanel::onProjectOpened(EditorContext& /*context*/)
{
    m_camera.setPosition(kStartCameraPosition);
    m_camera.lookAt(kStartCameraTarget);
    m_bringForward = true;
}

void ViewportPanel::draw(EditorContext& context)
{
    EditorSession& session = context.session;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    const bool visible = beginWindow(context);
    ImGui::PopStyleVar();
    // Проект открыт: впереди окно вида, а не игры, где бы ни стояли вкладки.
    if (std::exchange(m_bringForward, false)) {
        ImGui::SetWindowFocus();
    }

    const ImVec2 size = ImGui::GetContentRegionAvail();
    if (UiCanvas* canvas = selectedCanvas(session); visible && canvas && size.x >= 1.0f && size.y >= 1.0f) {
        m_uiView.draw(context, *canvas, ImGui::GetCursorScreenPos(), size);
        ImGui::End();

        return;
    }
    if (!visible || !m_view.resize(context.host.renderer(), size)) {
        ImGui::End();

        return;
    }

    const ImVec2 origin = ImGui::GetCursorScreenPos();
    session.setViewRay(m_camera.screenRay({size.x * 0.5f, size.y * 0.5f}, {size.x, size.y}));
    m_view.image(size);
    const bool hovered = ImGui::IsItemHovered();
    if (const auto dropped = acceptResourceDrop()) {
        const ImVec2 mouse = ImGui::GetMousePos();
        const Ray ray = m_camera.screenRay({mouse.x - origin.x, mouse.y - origin.y}, {size.x, size.y});
        // Материал ложится в слот объекта под курсором, остальное ставится в сцену.
        if (session.resources().loadedKind(*dropped) == MaterialData::kResourceKind) {
            session.editing().dropMaterial(ray, {*dropped});
        } else {
            session.editing().addResource(*dropped, nullptr, dropPoint(session.scene(), ray, context.settings.snap));
        }
    }

    m_particles.update(session.scene(), session.selectedNode(), session.playing(), context.deltaSeconds);
    session.clothEditing().update(context.deltaSeconds);
    // Превью и его кнопка лежат поверх сцены: клики по ним до сцены не доходят.
    const bool overToggle = drawToggles(context, origin, size) || drawParticlePanel(context, origin, size);
    const std::optional<CameraPreview> shown = previewed(context);
    const Rect preview = previewRect(origin, size);
    const bool overPreview = shown && preview.hovered();
    const bool sceneHovered = hovered && !overToggle && !overPreview;

    // Гизмо и кисти берут левую кнопку, камера - правую и колёсико: над
    // кистью и ручками камера летает так же.
    m_camera.update(context.host.input(), context.deltaSeconds, sceneHovered);
    context.mouseWrapping = context.mouseWrapping || m_camera.flying();
    context.mouseCaptured = context.mouseCaptured || m_camera.flying();
    context.keyboardCaptured = context.keyboardCaptured || m_camera.flying();

    const float aspect = size.x / size.y;
    GizmoContext gizmoContext{
        .session = session,
        .camera = m_camera,
        .theme = context.theme,
        .settings = context.settings,
        .view = m_camera.cameraData(aspect),
        .origin = origin,
        .size = size,
        .mouseFree = sceneHovered && !m_camera.flying(),
    };
    m_gizmos.draw(gizmoContext);
    if (session.playing()) {
        drawPlayFrame(origin, size, context.theme.colors());
    }

    renderScene(context, aspect, gizmoContext);
    if (shown) {
        drawCameraPreview(context, *shown, preview);
    }
    ImGui::End();
}

void ViewportPanel::renderScene(EditorContext& context, float aspect, const GizmoContext& gizmoContext)
{
    const EditorHost& host = context.host;
    Scene& scene = context.session.scene();
    const CameraData camera = m_camera.cameraData(aspect);
    FrameData frame = extractFrame(scene, aspect, previewLighting(context), camera);
    // Сцена редактора стоит, а глаз привыкает к свету по часам окна.
    frame.deltaTime = ImGui::GetIO().DeltaTime;
    extractDebugLines(scene, {context.settings.sceneDebugChannels, camera.position}, frame);
    // Окно сцены показывает кадр с экспозицией и постобработкой главной
    // камеры, а объёмы постобработки - там, где стоит камера редактора.
    const RenderSystem* render = scene.system<RenderSystem>();
    const Camera3D* main = render ? render->mainCamera() : nullptr;
    frame.views = {{
        .camera = camera,
        .exposure = viewExposure(main),
        .postProcess = context.settings.viewportPostProcess ? viewPostProcess(&scene, main, camera.position)
                                                            : noPostProcess(),
        .cameraNode = main ? main->id() : 0,
        .showShadowCascades = context.settings.viewportShadowCascades,
    }};
    // Небо сцены за объектами, а без него (выключено или в сцене нет) -
    // фон темы, первым из проходов поверх кадра, под сеткой и контуром.
    if (context.settings.viewportSky && frame.environment.sky) {
        frame.views.front().clear = CameraClear::Sky;
    } else {
        if (!m_background) {
            m_background = std::make_unique<BackgroundPass>(host.renderer().context());
        }
        m_background->setColor(context.theme.colors().viewportBackground);
        frame.views.front().passes.push_back(m_background.get());
    }
    m_gizmos.prepareView(frame.views.front(), host.renderer().context(), gizmoContext);
    // Статистика кадра поверх сцены, в пикселях окна.
    const ImVec2 pixels = m_view.pixelSize();
    frame.ui.screenSize = Vec2(pixels.x, pixels.y);
    extractStats(scene, frame);
    m_view.render(host.renderer(), frame);
}

bool ViewportPanel::Rect::hovered() const
{
    return ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(min, ImVec2(min.x + size.x, min.y + size.y));
}

std::optional<CameraPreview> ViewportPanel::previewed(EditorContext& context)
{
    if (!context.settings.cameraPreview) {
        return std::nullopt;
    }

    return cameraPreviewOf(context.session.selectedNode());
}

ViewportPanel::Rect ViewportPanel::previewRect(const ImVec2& origin, const ImVec2& size)
{
    const ImVec2 previewSize(size.x * kPreviewShare, size.y * kPreviewShare);

    return {
        .min = ImVec2(
            origin.x + size.x - previewSize.x - kPreviewMargin,
            origin.y + size.y - previewSize.y - kPreviewMargin
        ),
        .size = previewSize,
    };
}

bool ViewportPanel::drawToggles(EditorContext& context, const ImVec2& origin, const ImVec2& size)
{
    float right = origin.x + size.x - kToggleMargin;
    const float top = origin.y + kToggleMargin;
    EditorSettings& settings = context.settings;
    // Не через ||: все кнопки рисуются в каждом кадре.
    const bool overPreview = drawToggle(
        context,
        icons::kCamera3D,
        settings.cameraPreview,
        "editor.viewport.cameraPreview",
        right,
        top
    );
    const bool
        overSky = drawToggle(context, icons::kEnvironment, settings.viewportSky, "editor.viewport.sky", right, top);
    const bool overPostProcess = drawToggle(
        context,
        icons::kPostProcessVolume,
        settings.viewportPostProcess,
        "editor.viewport.postProcess",
        right,
        top
    );
    // Кнопка света предпросмотра - только у открытого префаба: у сцены свой свет.
    const bool overLighting = context.session.editingPrefab()
                              && drawToggle(
                                  context,
                                  icons::kDirectionalLight3D,
                                  settings.viewportPreviewLighting,
                                  "editor.viewport.previewLighting",
                                  right,
                                  top
                              );
    const bool overCascades = drawToggle(
        context,
        icons::kShadowCascades,
        settings.viewportShadowCascades,
        "editor.viewport.shadowCascades",
        right,
        top
    );
    const bool overAnimate = drawToggle(
        context,
        icons::kWindZone,
        settings.viewportAnimateMaterials,
        "editor.viewport.animateMaterials",
        right,
        top
    );

    // Статистика кадра общая на программу (FrameStats): кнопка показывает её полностью.
    FrameStats& stats = context.session.services().stats();
    bool statistics = stats.level() != StatsLevel::Off;
    const bool
        overStatistics = drawToggle(context, icons::kStatistics, statistics, "editor.viewport.statistics", right, top);
    if (statistics != (stats.level() != StatsLevel::Off)) {
        stats.setLevel(statistics ? StatsLevel::Full : StatsLevel::Off);
    }

    const bool overColliders = drawChannelToggle(
        context,
        icons::kShowColliders,
        settings.sceneDebugChannels,
        kCollidersDebugChannel,
        "editor.viewport.showColliders",
        right,
        top
    );
    const bool overDebug = drawDebugMenu(context, settings.sceneDebugChannels, right, top);

    return overPreview || overSky || overPostProcess || overLighting || overCascades || overAnimate || overStatistics
           || overColliders || overDebug;
}

bool ViewportPanel::drawParticlePanel(EditorContext& context, const ImVec2& origin, const ImVec2& size)
{
    if (!m_particles.active()) {
        return false;
    }
    Scene& scene = context.session.scene();
    // Одна строка кнопок в рамке с отступами: высота известна заранее, и
    // панель стоит у нижнего края с первого кадра.
    const float padding = ImGui::GetStyle().WindowPadding.y;
    const float height = padding + ImGui::GetFrameHeight() + padding;
    ImGui::SetCursorScreenPos(ImVec2(origin.x + kPreviewMargin, origin.y + size.y - kPreviewMargin - height));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::GetStyleColorVec4(ImGuiCol_PopupBg));
    bool hovered = false;
    if (ImGui::BeginChild(
            "particle preview",
            ImVec2(0.0f, 0.0f),
            ImGuiChildFlags_AutoResizeX | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_Borders
        )) {
        if (iconButton(icons::kRefresh, false)) {
            m_particles.restart(scene);
        }
        ImGui::SetItemTooltip("%s", tr("editor.particles.restart").c_str());
        ImGui::SameLine();
        if (iconButton(m_particles.paused() ? icons::kPlay : icons::kPause, false)) {
            m_particles.setPaused(!m_particles.paused());
        }
        ImGui::SetItemTooltip(
            "%s",
            tr(m_particles.paused() ? "editor.particles.resume" : "editor.particles.pause").c_str()
        );
        ImGui::SameLine();
        float speed = m_particles.speed();
        ImGui::SetNextItemWidth(ImGui::GetFrameHeight() * kSpeedFieldRows);
        if (ImGui::SliderFloat("##speed", &speed, kMinPreviewSpeed, kMaxPreviewSpeed, "x%.2f")) {
            m_particles.setSpeed(speed);
        }
        ImGui::SetItemTooltip("%s", tr("editor.particles.speed").c_str());
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(trFormat("editor.particles.count", m_particles.particleCount(scene)).c_str());
        hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    return hovered;
}

void ViewportPanel::drawCameraPreview(EditorContext& context, const CameraPreview& preview, const Rect& rect)
{
    const EditorHost& host = context.host;
    if (!m_preview.resize(host.renderer(), rect.size)) {
        return;
    }
    const ImVec2 max(rect.min.x + rect.size.x, rect.min.y + rect.size.y);
    ImDrawList& list = *ImGui::GetWindowDrawList();
    m_preview.image(list, rect.min, max);
    list.AddRect(rect.min, max, toImU32(context.theme.colors().cameraGizmo), 0.0f, 0, kPreviewBorder);
    list.AddText(
        ImVec2(rect.min.x + kPreviewBorder, rect.min.y - ImGui::GetTextLineHeightWithSpacing()),
        ImGui::GetColorU32(ImGuiCol_Text),
        context.session.selectedNode()->name().c_str()
    );

    // Только эта камера, как её увидит игра: без гизмо и без остальных камер.
    const float aspect = rect.size.x / rect.size.y;
    FrameData frame = extractFrame(context.session.scene(), aspect, previewLighting(context));
    frame.deltaTime = ImGui::GetIO().DeltaTime;
    const Camera3D& camera = *preview.camera;
    frame.views = {
        preview.pose ? cameraView(camera, aspect, preview.pose->pose, preview.pose->fov) : cameraView(camera, aspect)
    };
    m_preview.render(host.renderer(), frame);
}

const Scene* ViewportPanel::previewLighting(EditorContext& context)
{
    return context.settings.viewportPreviewLighting ? context.session.prefabLighting() : nullptr;
}

} // namespace yqlora::editor
