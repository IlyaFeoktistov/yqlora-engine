#include "RecordingDevice.hpp"
#include "TestFrames.hpp"

#include <yqlora/editor/render/GridPass.hpp>
#include <yqlora/editor/render/OutlinePass.hpp>

#include <doctest/doctest.h>

#include <yqlora/material/MaterialOverrides.hpp>
#include <yqlora/render/CloudsPass.hpp>
#include <yqlora/render/EngineUniforms.hpp>
#include <yqlora/render/EnvironmentLighting.hpp>
#include <yqlora/render/FrameData.hpp>
#include <yqlora/render/FrameMaterials.hpp>
#include <yqlora/render/GpuMesh.hpp>
#include <yqlora/render/MeshData.hpp>
#include <yqlora/render/Prepare.hpp>
#include <yqlora/render/PrimitiveMeshes.hpp>
#include <yqlora/render/RenderGraph.hpp>
#include <yqlora/render/Renderer.hpp>
#include <yqlora/render/UniformRing.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceCache.hpp>

#include <algorithm>
#include <array>
#include <cstring>
#include <stdexcept>
#include <vector>

using namespace yqlora;
using yqlora::test::CommandKind;
using yqlora::test::RecordingBuffer;
using yqlora::test::RecordingDevice;

namespace {

const rhi::ShaderBinding kAlbedo{.name = "albedo", .kind = rhi::BindingKind::Texture, .slot = {kMaterialSet, 1}};

// Отражение блока, как его дал бы шейдер; тестовому устройству хватает места и вида.
rhi::ShaderBinding block(const UniformLayout& layout)
{
    return {
        .name = std::string(layout.name),
        .kind = rhi::BindingKind::UniformBlock,
        .slot = layout.slot,
        .size = static_cast<std::uint32_t>(layout.size),
    };
}

std::unique_ptr<rhi::Shader> meshShader(rhi::Device& device)
{
    return device.createShader({.name = "mesh", .reflection = {.bindings = {block(kViewBlock), block(kObjectBlock)}}});
}

// Камера в (0, 0, 5) смотрит на начало координат по -Z.
const CameraData kTestCamera{
    .view = glm::lookAt(Vec3(0.0f, 0.0f, 5.0f), Vec3(0.0f), Vec3(0.0f, 1.0f, 0.0f)),
    .projection = math::perspective(glm::radians(60.0f), 1.0f, 0.1f, 100.0f),
    .position = Vec3(0.0f, 0.0f, 5.0f),
};

// Проход в задний буфер с его глубиной.
void beginWindowPass(rhi::Device& device)
{
    rhi::CommandList& commands = device.commands();
    commands.transition(device.backBuffer(), rhi::ResourceState::ColorTarget);
    commands.beginRenderPass({.color = &device.backBuffer(), .depth = &device.backBufferDepth()});
}

} // namespace

TEST_CASE("RHI: transition records only a change of state")
{
    RecordingDevice device;
    auto texture = device.createTexture({.usage = rhi::kColorTarget | rhi::kSampled}, {});
    CHECK(texture->state() == rhi::ResourceState::ColorTarget);

    device.commands().transition(*texture, rhi::ResourceState::ColorTarget);
    CHECK(device.recorded.empty());

    device.commands().transition(*texture, rhi::ResourceState::ShaderRead);
    CHECK(texture->state() == rhi::ResourceState::ShaderRead);
    CHECK(device.kinds() == std::vector{CommandKind::Transition});
}

TEST_CASE("RHI: a new texture starts as a target or for reading")
{
    CHECK(rhi::initialState({.usage = rhi::kSampled}) == rhi::ResourceState::ShaderRead);
    CHECK(rhi::initialState({.usage = rhi::kColorTarget | rhi::kSampled}) == rhi::ResourceState::ColorTarget);
    CHECK(rhi::initialState({.usage = rhi::kDepthTarget}) == rhi::ResourceState::DepthTarget);
}

TEST_CASE("RHI: a pipeline draws only into a target of its formats")
{
    RecordingDevice device;
    auto shader = meshShader(device);
    auto mask = device.createTexture({.format = rhi::Format::R8, .usage = rhi::kColorTarget | rhi::kSampled}, {});

    auto windowPipeline = device.createPipeline({.shader = shader.get()});
    device.commands().beginRenderPass({.color = mask.get()});
    CHECK_THROWS_AS(device.commands().bindPipeline(*windowPipeline), std::logic_error);
    device.commands().endRenderPass();

    auto maskPipeline = device.createPipeline({
        .shader = shader.get(),
        .colorFormat = rhi::Format::R8,
        .depthFormat = rhi::Format::None,
    });
    device.commands().beginRenderPass({.color = mask.get()});
    CHECK_NOTHROW(device.commands().bindPipeline(*maskPipeline));
    device.commands().endRenderPass();

    // Та же разница в числе образцов.
    CHECK_THROWS_AS(
        rhi::checkPipelineTarget(
            {.shader = shader.get(), .samples = 4},
            {.color = rhi::Format::Rgba8, .depth = rhi::Format::Depth24Stencil8}
        ),
        std::logic_error
    );
}

TEST_CASE("RHI: the attachments of a pass are in target states")
{
    RecordingDevice device;
    // Между кадрами задний буфер показывается на экране, рисовать в него нельзя.
    CHECK_THROWS_AS(device.commands().beginRenderPass({.color = &device.backBuffer()}), std::logic_error);

    beginWindowPass(device);
    // Смена состояния внутри прохода запрещена.
    CHECK_THROWS_AS(device.commands().transition(device.backBuffer(), rhi::ResourceState::Present), std::logic_error);
    device.commands().endRenderPass();

    // Кадр показывается только из состояния Present.
    CHECK_THROWS_AS(device.present(), std::logic_error);
    device.commands().transition(device.backBuffer(), rhi::ResourceState::Present);
    CHECK_NOTHROW(device.present());
}

TEST_CASE("RHI: a draw needs every resource of the shader set after the pipeline")
{
    RecordingDevice device;
    auto shader = meshShader(device);
    auto pipeline = device.createPipeline({.shader = shader.get()});
    auto uniforms = device.createBuffer({.size = 1024, .usage = rhi::BufferUsage::Uniform, .dynamic = true}, {});
    auto vertices = device.createBuffer({.size = 16, .usage = rhi::BufferUsage::Vertex}, {});

    beginWindowPass(device);
    rhi::CommandList& commands = device.commands();
    commands.bindPipeline(*pipeline);
    commands.setUniformBuffer(kViewSet, 0, *uniforms, 0, sizeof(ViewUniforms));
    CHECK_THROWS_AS(commands.draw(3), std::logic_error);

    commands.setUniformBuffer(kObjectSet, 0, *uniforms, 256, sizeof(ObjectUniforms));
    CHECK_NOTHROW(commands.draw(3));

    // После смены конвейера ресурсы задаются заново.
    commands.bindPipeline(*pipeline);
    CHECK_THROWS_AS(commands.draw(3), std::logic_error);
    commands.endRenderPass();

    // Смещение кратно ограничению устройства, ресурс есть у шейдера.
    beginWindowPass(device);
    commands.bindPipeline(*pipeline);
    CHECK_THROWS_AS(commands.setUniformBuffer(kViewSet, 0, *uniforms, 16, sizeof(ViewUniforms)), std::logic_error);
    CHECK_THROWS_AS(commands.setUniformBuffer(kFrameSet, 0, *uniforms, 0, 16), std::logic_error);
    CHECK_THROWS_AS(commands.setUniformBuffer(kViewSet, 0, *vertices, 0, 16), std::logic_error);
    commands.endRenderPass();
}

TEST_CASE("RHI: a texture is read only in ShaderRead")
{
    RecordingDevice device;
    auto shader = device.createShader({.name = "textured", .reflection = {.bindings = {kAlbedo}}});
    auto pipeline = device.createPipeline({.shader = shader.get()});
    auto sampler = device.createSampler({});
    auto target = device.createTexture({.usage = rhi::kColorTarget | rhi::kSampled}, {});

    beginWindowPass(device);
    rhi::CommandList& commands = device.commands();
    commands.bindPipeline(*pipeline);
    CHECK_THROWS_AS(commands.setTexture(kAlbedo.slot.set, kAlbedo.slot.binding, *target, *sampler), std::logic_error);
    commands.endRenderPass();

    commands.transition(*target, rhi::ResourceState::ShaderRead);
    beginWindowPass(device);
    commands.bindPipeline(*pipeline);
    commands.setTexture(kAlbedo.slot.set, kAlbedo.slot.binding, *target, *sampler);
    CHECK_NOTHROW(commands.draw(3));
    commands.endRenderPass();
}

TEST_CASE("RHI: a depth-only pass draws into part of its target, a shadow texture wants a comparison sampler")
{
    RecordingDevice device;
    constexpr int kMapSize = 32;
    const rhi::ShaderBinding shadowMap{
        .name = "shadowMap",
        .kind = rhi::BindingKind::Texture,
        .slot = {kMaterialSet, 1},
        .stages = rhi::stageBit(rhi::ShaderStage::Fragment),
        .dimension = rhi::TextureDimension::Shadow2D,
    };
    auto depthShader = device.createShader({.name = "depth"});
    auto depthPipeline = device.createPipeline({
        .shader = depthShader.get(),
        .colorFormat = rhi::Format::None,
        .depthFormat = rhi::Format::Depth32Float,
    });
    auto map = device.createTexture(
        {
            .width = kMapSize,
            .height = kMapSize,
            .format = rhi::Format::Depth32Float,
            .usage = rhi::kDepthTarget | rhi::kSampled,
        },
        {}
    );

    TransientTextures transients(device);
    RenderGraph graph(transients);
    const RenderGraph::TextureId id = graph.import(*map);
    graph.addPass({
        .name = "shadows",
        .depth = RenderGraph::Target{id, rhi::LoadOp::Clear},
        .record = [&](rhi::CommandList& commands, const RenderGraph&) {
            commands.setViewport({.x = kMapSize / 2, .y = 0, .width = kMapSize / 2, .height = kMapSize / 2});
            CHECK_THROWS_AS(commands.setViewport({.width = kMapSize + 1, .height = 1}), std::logic_error);
            commands.bindPipeline(*depthPipeline);
            commands.draw(3);
        },
    });
    graph.execute(device.commands());
    CHECK(std::ranges::count(device.kinds(), CommandKind::SetViewport) == 1);

    // Чтение: sampler2DShadow - только со сравнением и только глубину.
    auto readShader = device.createShader({.name = "read", .reflection = {.bindings = {shadowMap}}});
    auto readPipeline = device.createPipeline({.shader = readShader.get()});
    auto compare = device.createSampler({.compare = true});
    auto plain = device.createSampler({});
    rhi::CommandList& commands = device.commands();
    commands.transition(*map, rhi::ResourceState::ShaderRead);
    beginWindowPass(device);
    commands.bindPipeline(*readPipeline);
    CHECK_THROWS_AS(commands.setTexture(kMaterialSet, 1, *map, *plain), std::logic_error);
    CHECK_NOTHROW(commands.setTexture(kMaterialSet, 1, *map, *compare));
    commands.endRenderPass();
}

TEST_CASE("RHI: only a dynamic buffer is written after creation")
{
    RecordingDevice device;
    const std::array<std::byte, 4> data{};
    auto fixed = device.createBuffer({.size = data.size(), .usage = rhi::BufferUsage::Vertex}, data);
    CHECK_THROWS_AS(fixed->write(0, data), std::logic_error);

    auto dynamic = device.createBuffer({.size = data.size(), .usage = rhi::BufferUsage::Uniform, .dynamic = true}, {});
    CHECK_NOTHROW(dynamic->write(0, data));
    CHECK_THROWS_AS(dynamic->write(1, data), std::logic_error);
}

TEST_CASE("UniformRing: slices are aligned, survive growth, and each frame in flight writes its own buffer")
{
    RecordingDevice device;
    const std::size_t alignment = device.limits().uniformOffsetAlignment;
    UniformRing ring(device, 2 * alignment);

    // Блок Object меньше выравнивания: два влезают в кольцо.
    REQUIRE(sizeof(ObjectUniforms) <= alignment);
    const Mat4 moved = glm::translate(Mat4(1.0f), Vec3(1.0f, 2.0f, 3.0f));
    const UniformSlice first = ring.push(ObjectUniforms{.model = moved});
    const UniformSlice second = ring.push(ObjectUniforms{});
    CHECK(first.offset == 0);
    CHECK(first.size == sizeof(ObjectUniforms));
    CHECK(second.offset == alignment);
    CHECK(second.buffer == first.buffer);

    // Не влезло: новый буфер побольше, старый со своими данными ещё жив.
    const UniformSlice third = ring.push(ObjectUniforms{});
    CHECK(third.buffer != first.buffer);
    CHECK(third.offset == 0);
    CHECK(ring.capacity() == 4 * alignment);
    ObjectUniforms stored;
    std::memcpy(&stored, static_cast<const RecordingBuffer*>(first.buffer)->bytes.data(), sizeof(stored));
    CHECK(stored.model == moved);

    // Запись не ждёт видеокарту: следующий кадр пишет свой буфер, а не
    // тот, который, может быть, ещё читает прошлый.
    ring.reset();
    const UniformSlice next = ring.push(ObjectUniforms{});
    CHECK(next.offset == 0);
    CHECK(next.buffer != third.buffer);
    CHECK(next.buffer->desc().size == ring.capacity());
    std::memcpy(&stored, static_cast<const RecordingBuffer*>(first.buffer)->bytes.data(), sizeof(stored));
    CHECK(stored.model == moved);

    // Через кадры в полёте кадр снова пишет свой буфер.
    for (int frame = 1; frame < rhi::kFramesInFlight; ++frame) {
        ring.reset();
    }
    CHECK(ring.push(ObjectUniforms{}).buffer == third.buffer);
}

TEST_CASE("GpuMesh: a mesh goes to buffers and draws all its indices")
{
    RecordingDevice device;
    MeshData mesh;
    mesh.vertices = {{Vec3(0.0f), Vec3(0.0f, 1.0f, 0.0f)}, {Vec3(1.0f, 0.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f)}};
    mesh.indices = {0, 1, 0};
    const auto gpu = uploadMesh(device, mesh);
    CHECK(gpu->vertices->desc().size == 2 * sizeof(Vertex));
    CHECK(gpu->indices->desc().usage == rhi::BufferUsage::Index);
    CHECK(gpu->indexCount == 3);

    const rhi::VertexLayout layout = meshVertexLayout();
    CHECK(layout.stride == sizeof(Vertex));
    CHECK(layout.attributes.size() == 4);

    auto shader = device.createShader({.name = "plain"});
    auto pipeline = device.createPipeline({.shader = shader.get(), .vertexLayout = layout});
    beginWindowPass(device);
    device.commands().bindPipeline(*pipeline);
    device.recorded.clear();
    drawMesh(device.commands(), *gpu);
    device.commands().endRenderPass();

    CHECK(
        device.kinds()
        == std::vector{
            CommandKind::SetVertexBuffer,
            CommandKind::SetIndexBuffer,
            CommandKind::DrawIndexed,
            CommandKind::EndPass
        }
    );
    CHECK(device.recorded[2].value == 3);
}

TEST_CASE("GpuMeshCache: a new revision replaces the copy")
{
    RecordingDevice device;
    GpuMeshCache cache(device);
    MeshData mesh;
    mesh.vertices = {{Vec3(0.0f), Vec3(0.0f, 1.0f, 0.0f)}};
    mesh.indices = {0, 0, 0};

    DrawItem item{.mesh = &mesh, .meshId = 7, .meshRevision = 1};
    const GpuMesh* first = &cache.get(item);
    CHECK(&cache.get(item) == first);

    mesh.indices = {0, 0, 0, 0, 0, 0};
    item.meshRevision = 2;
    CHECK(cache.get(item).indexCount == 6);
}

TEST_CASE("GpuMeshCache: a mesh that moves every frame rewrites its vertices in place, never a buffer a frame drew")
{
    RecordingDevice device;
    GpuMeshCache cache(device);
    MeshData mesh;
    mesh.vertices = {{Vec3(0.0f), Vec3(0.0f, 1.0f, 0.0f)}, {Vec3(1.0f), Vec3(0.0f, 1.0f, 0.0f)}};
    mesh.indices = {0, 1, 0};
    DrawItem item{.mesh = &mesh, .meshId = 7, .meshRevision = 1};
    const GpuMesh* copy = &cache.get(item);
    cache.endFrame();

    // Кадр за кадром: та же копия, а буфер вершин не тот, которым рисовал
    // любой из кадров в полёте.
    std::vector<const rhi::Buffer*> drawn;
    for (std::uint64_t revision = 2; revision < 8; ++revision) {
        mesh.vertices[1].position.y = static_cast<float>(revision);
        item.meshRevision = revision;
        const GpuMesh& gpu = cache.get(item);
        CHECK(&gpu == copy);
        for (std::size_t back = 1; back < rhi::kFramesInFlight && back <= drawn.size(); ++back) {
            CHECK(gpu.vertices.get() != drawn[drawn.size() - back]);
        }
        drawn.push_back(gpu.vertices.get());
        cache.endFrame();
    }
    CHECK(cache.vertexRewrites() == 6);

    SUBCASE("a second revision in the same frame makes a new copy")
    {
        item.meshRevision = 100;
        cache.get(item);
        item.meshRevision = 101;
        cache.get(item);
        CHECK(cache.vertexRewrites() == 7);
    }
    SUBCASE("other indices make a new copy")
    {
        mesh.indices = {1, 0, 1};
        item.meshRevision = 100;
        cache.get(item);
        CHECK(cache.vertexRewrites() == 6);
    }
}

TEST_CASE("Renderer: a frame with the editor passes goes through the RHI contracts")
{
    // Рендерер не знает API: на тестовом устройстве он проходит все его проверки
    // (состояния целей, форматы конвейеров, ресурсы шейдеров перед draw).
    auto owned = std::make_unique<RecordingDevice>();
    RecordingDevice& device = *owned;
    Renderer renderer(GraphicsApi::OpenGL, std::move(owned), nullptr);
    editor::GridPass grid(renderer.context());
    editor::OutlinePass outline(renderer.context());
    outline.setSelection({7}, Vec4(1.0f));

    const MeshData cube = makeCube();
    test::TestMaterials materials;
    FrameData frame;
    frame.views.push_back({.camera = kTestCamera, .passes = {&grid, &outline}});
    frame.drawItems.push_back(
        {.mesh = &cube,
         .meshId = 1,
         .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
         .bounds = cube.bounds,
         .material = materials.add(frame),
         .node = 7}
    );

    auto target = renderer.createRenderTarget(32, 32);
    CHECK_NOTHROW(renderer.render(frame, *target));
    CHECK(target->color().state() == rhi::ResourceState::ShaderRead);
    CHECK_NOTHROW(renderer.render(frame));
    CHECK_NOTHROW(renderer.present());

    const std::vector<CommandKind> kinds = device.kinds();
    // Меш в предпроходе и в основном проходе и маска контура, в цель и в окно.
    CHECK(std::ranges::count(kinds, CommandKind::DrawIndexed) == 6);
    // Проход вывода, сетка и полноэкранный контур, в цель и в окно; и один
    // раз за всё время - таблица BRDF света неба.
    CHECK(std::ranges::count(kinds, CommandKind::Draw) == 7);
    CHECK(std::ranges::count(kinds, CommandKind::Present) == 1);
    // Без связки с интерфейсом текстуры для него нет.
    CHECK_THROWS_AS(target->uiTexture(), std::logic_error);
}

TEST_CASE("Renderer: what a view does not see is not drawn")
{
    auto owned = std::make_unique<RecordingDevice>();
    RecordingDevice& device = *owned;
    Renderer renderer(GraphicsApi::OpenGL, std::move(owned), nullptr);
    editor::OutlinePass outline(renderer.context());
    outline.setSelection({7}, Vec4(1.0f));

    // Выбранный куб за спиной камеры: ни меша, ни маски, ни контура.
    const MeshData cube = makeCube();
    const Mat4 behind = glm::translate(Mat4(1.0f), Vec3(0.0f, 0.0f, 20.0f));
    test::TestMaterials materials;
    FrameData frame;
    frame.views.push_back({.camera = kTestCamera, .passes = {&outline}});
    frame.drawItems.push_back({
        .mesh = &cube,
        .meshId = 1,
        .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
        .world = behind,
        .bounds = transformBounds(cube.bounds, behind),
        .material = materials.add(frame),
        .node = 7,
    });
    // Первый кадр ещё строит таблицы света неба: считаем второй.
    renderer.render(frame);
    device.recorded.clear();
    renderer.render(frame);

    const std::vector<CommandKind> kinds = device.kinds();
    CHECK(std::ranges::count(kinds, CommandKind::DrawIndexed) == 0);
    // Остаются только предпроход и сцена вида (пустые), проход вывода,
    // экспозиция вида, текстура "затенения нет" и две карты теней (атлас и
    // каскады) - стёртые, без отрисовки: теней в кадре нет, а экспозиция и
    // затенение записываются очисткой.
    CHECK(std::ranges::count(kinds, CommandKind::Draw) == 1);
    CHECK(std::ranges::count(kinds, CommandKind::BeginPass) == 7);
}

TEST_CASE("EnvironmentLighting: the sky is captured again only when it changes")
{
    auto owned = std::make_unique<RecordingDevice>();
    RecordingDevice& device = *owned;
    Renderer renderer(GraphicsApi::OpenGL, std::move(owned), nullptr);
    EnvironmentLighting lighting(renderer.context());
    TransientTextures transients(device);

    ResourceCache cache;
    FrameData frame;
    frame.views.push_back({.camera = kTestCamera});
    FrameMaterials materials(cache, frame);
    frame.environment.ambientSky = materials.sky(builtin::kGradientSkyMaterial);
    const auto build = [&] {
        RenderGraph graph(transients);
        lighting.addTo(graph, frame, {}, {});
        graph.execute(device.commands());
        transients.endFrame();
    };

    build();
    CHECK(lighting.captures() == 1);
    build();
    CHECK(lighting.captures() == 1);

    // Другие цвета неба - новый захват.
    MaterialOverrides colors;
    colors.setColor("skyColor", Vec3(1.0f, 0.0f, 0.0f));
    frame.environment.ambientOverrides = materials.addOverrides(*frame.environment.ambientSky, colors);
    build();
    CHECK(lighting.captures() == 2);
    // Камера поднялась меньше чем на шаг - небо то же.
    frame.views.front().camera.position.y += EnvironmentLighting::kHeightStep * 0.5f;
    build();
    CHECK(lighting.captures() == 2);
    frame.views.front().camera.position.y += EnvironmentLighting::kHeightStep;
    build();
    CHECK(lighting.captures() == 3);

    // Без света неба таблицы стираются, а не захватываются.
    frame.environment.ambientSky.reset();
    build();
    CHECK(lighting.captures() == 3);
}

TEST_CASE("EnvironmentLighting: a sky with clouds in the wind is captured again only every few seconds")
{
    ResourceCache cache;
    FrameData frame;
    frame.views.push_back({.camera = kTestCamera});
    FrameMaterials materials(cache, frame);
    frame.environment.ambientSky = materials.sky(builtin::kDefaultSkyMaterial);
    const auto keyAt = [&](float time) {
        frame.time = time;

        return EnvironmentLighting::keyOf(frame);
    };
    constexpr float kStep = EnvironmentLighting::kCloudRecaptureSeconds;

    // Облака по умолчанию плывут: в пределах шага - тот же захват.
    CHECK(keyAt(0.0f) == keyAt(kStep * 0.5f));
    CHECK(keyAt(0.0f) != keyAt(kStep * 1.5f));

    // Без ветра время небо не меняет.
    MaterialOverrides still;
    still.setFloat(CloudsPass::kWindSpeedField, 0.0f);
    frame.environment.ambientOverrides = materials.addOverrides(*frame.environment.ambientSky, still);
    CHECK(keyAt(0.0f) == keyAt(kStep * 10.0f));
}

TEST_CASE("EnvironmentLighting: frames with different skies in turn keep their own tables")
{
    auto owned = std::make_unique<RecordingDevice>();
    RecordingDevice& device = *owned;
    Renderer renderer(GraphicsApi::OpenGL, std::move(owned), nullptr);
    EnvironmentLighting lighting(renderer.context());
    TransientTextures transients(device);

    ResourceCache cache;
    const auto frameAt = [&](float height) {
        FrameData frame;
        frame.views.push_back({.camera = kTestCamera});
        frame.views.front().camera.position.y = height;
        FrameMaterials materials(cache, frame);
        frame.environment.ambientSky = materials.sky(builtin::kGradientSkyMaterial);

        return frame;
    };
    const auto build = [&](const FrameData& frame) {
        RenderGraph graph(transients);
        const EnvironmentLighting::Textures textures = lighting.addTo(graph, frame, {}, {});
        graph.execute(device.commands());
        transients.endFrame();

        return textures;
    };

    // Сцена и превью по очереди: каждое небо захватывается один раз.
    const FrameData scene = frameAt(0.0f);
    const FrameData preview = frameAt(EnvironmentLighting::kHeightStep * 3.0f);
    for (int i = 0; i < 3; ++i) {
        build(scene);
        build(preview);
    }
    CHECK(lighting.captures() == 2);

    // Небес больше, чем наборов: уходит то, что дольше всех не нужно.
    for (std::size_t i = 0; i < EnvironmentLighting::kSets; ++i) {
        build(frameAt(EnvironmentLighting::kHeightStep * static_cast<float>(10 + i)));
    }
    CHECK(lighting.captures() == 2 + EnvironmentLighting::kSets);
    build(scene);
    CHECK(lighting.captures() == 3 + EnvironmentLighting::kSets);
}

TEST_CASE("RHI: an instanced draw needs the instance buffer of its pipeline and records its count")
{
    RecordingDevice device;
    auto shader = device.createShader({.name = "instances"});
    auto pipeline = device.createPipeline({
        .shader = shader.get(),
        .instanceLayout =
            {.stride = sizeof(Vec2), .attributes = {{.location = 0, .format = rhi::VertexFormat::Float2}}},
    });
    auto instances = device.createBuffer({.size = 16, .usage = rhi::BufferUsage::Vertex}, {});

    beginWindowPass(device);
    rhi::CommandList& commands = device.commands();
    commands.bindPipeline(*pipeline);
    CHECK_THROWS_AS(commands.drawInstanced(6, 2), std::logic_error);
    commands.setInstanceBuffer(*instances);
    CHECK_NOTHROW(commands.drawInstanced(6, 2));
    commands.endRenderPass();

    const auto draw = std::ranges::find(device.recorded, CommandKind::DrawInstanced, &test::Command::kind);
    REQUIRE(draw != device.recorded.end());
    CHECK(draw->value == 6);
    CHECK(draw->instances == 2);
}

namespace {

bool drewWith(const RecordingDevice& device, std::string_view shader)
{
    return std::ranges::any_of(device.recorded, [&](const test::Command& command) {
        return command.kind == CommandKind::BindPipeline && command.shader == shader;
    });
}

} // namespace

TEST_CASE("Renderer: auto exposure and bloom go through the RHI contracts, turned off their passes are gone")
{
    auto owned = std::make_unique<RecordingDevice>();
    RecordingDevice& device = *owned;
    Renderer renderer(GraphicsApi::OpenGL, std::move(owned), nullptr);
    const auto render = [&](bool autoExposure, bool bloom, float threshold = 0.0f) {
        FrameData frame;
        PostProcessEffects effects;
        effects.autoExposure.enabled = autoExposure;
        effects.bloom.enabled = bloom;
        effects.bloom.threshold = threshold;
        frame.views.push_back({.camera = kTestCamera, .postProcess = effects});
        frame.deltaTime = 1.0f / 60.0f;
        device.recorded.clear();
        renderer.render(frame);
        renderer.present();
    };

    // Два кадра: во втором автоэкспозиция читает историю первого.
    render(true, true);
    render(true, true);
    CHECK(drewWith(device, "post/luminance.frag"));
    CHECK(drewWith(device, "post/adapt.frag"));
    CHECK(drewWith(device, "post/upsample.frag"));
    CHECK_FALSE(drewWith(device, "bloom prefilter"));

    render(false, false);
    CHECK_FALSE(drewWith(device, "post/luminance.frag"));
    CHECK_FALSE(drewWith(device, "post/adapt.frag"));
    CHECK_FALSE(drewWith(device, "post/upsample.frag"));

    // С порогом первый уровень свечения - свой шейдер.
    render(false, true, 1.0f);
    CHECK(drewWith(device, "bloom prefilter"));
}
