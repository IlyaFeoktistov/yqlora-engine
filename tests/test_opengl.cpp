// Небольшие проверки на настоящем OpenGL: скрытое окно ради контекста. Где
// контекст не создать (сервер сборки без экрана), тесты пропускаются с
// сообщением.

#include "EngineRegistry.hpp"
#include "GltfBuilder.hpp"
#include "TestFiles.hpp"
#include "TestFrames.hpp"

#include <doctest/doctest.h>

#include <yqlora/debug/FrameStats.hpp>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/JsonFile.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/ImpostorBaking.hpp>
#include <yqlora/editor/ModelInspection.hpp>
#include <yqlora/editor/ProjectFiles.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/editor/render/BackgroundPass.hpp>
#include <yqlora/editor/render/GridPass.hpp>
#include <yqlora/editor/render/OutlinePass.hpp>
#include <yqlora/foliage/Foliage.hpp>
#include <yqlora/foliage/FoliageFile.hpp>
#include <yqlora/import/ImpostorFile.hpp>
#include <yqlora/import/PackageBuild.hpp>
#include <yqlora/import/ShaderBuild.hpp>
#include <yqlora/import/ShaderDataBuild.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/material/MaterialOverrides.hpp>
#include <yqlora/math/Half.hpp>
#include <yqlora/math/Noise.hpp>
#include <yqlora/platform/Platform.hpp>
#include <yqlora/platform/Window.hpp>
#include <yqlora/project/GeneralSettings.hpp>
#include <yqlora/render/BloomPass.hpp>
#include <yqlora/render/BuiltinTextures.hpp>
#include <yqlora/render/ColorLut.hpp>
#include <yqlora/render/Decal.hpp>
#include <yqlora/render/DecalGrid.hpp>
#include <yqlora/render/DepthPrepass.hpp>
#include <yqlora/render/DofPass.hpp>
#include <yqlora/render/DownsamplePass.hpp>
#include <yqlora/render/EngineUniforms.hpp>
#include <yqlora/render/FrameExtract.hpp>
#include <yqlora/render/FrameFormats.hpp>
#include <yqlora/render/FrameMaterials.hpp>
#include <yqlora/render/GiVolume.hpp>
#include <yqlora/render/GpuMesh.hpp>
#include <yqlora/render/GraphicsBackend.hpp>
#include <yqlora/render/HistoryTextures.hpp>
#include <yqlora/render/ImpostorBaker.hpp>
#include <yqlora/render/ImpostorData.hpp>
#include <yqlora/render/LensPass.hpp>
#include <yqlora/render/MeshData.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/render/MotionHistory.hpp>
#include <yqlora/render/OutputPass.hpp>
#include <yqlora/render/Prepare.hpp>
#include <yqlora/render/PrimitiveMeshes.hpp>
#include <yqlora/render/RenderGraph.hpp>
#include <yqlora/render/Renderer.hpp>
#include <yqlora/render/TextureData.hpp>
#include <yqlora/render/ToneMapping.hpp>
#include <yqlora/render/ViewPass.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scripting/GameModule.hpp>
#include <yqlora/shader/EngineShaders.hpp>
#include <yqlora/terrain/Terrain.hpp>
#include <yqlora/terrain/TerrainData.hpp>
#include <yqlora/ui/BuiltinSprites.hpp>
#include <yqlora/ui/Label.hpp>
#include <yqlora/ui/UiCanvas.hpp>
#include <yqlora/ui/UiDrawList.hpp>
#include <yqlora/ui/UiSystem.hpp>
#include <yqlora/wind/WindSystem.hpp>
#include <yqlora/wind/WindZone.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <stb_image_write.h>

using namespace yqlora;
namespace fs = std::filesystem;

namespace {

constexpr int kSize = 64;

// Окно и рендерер над ним. Рендерер (с устройством) уходит раньше окна.
struct GlFixture {
    std::unique_ptr<Window> window;
    std::unique_ptr<Renderer> renderer;

    ~GlFixture()
    {
        renderer.reset();
        window.reset();
        platform::shutdown();
    }
};

std::unique_ptr<GlFixture> openGl()
{
    if (!isBuilt(GraphicsApi::OpenGL) || !platform::initialize()) {
        MESSAGE("skipped: no video");

        return nullptr;
    }
    auto fixture = std::make_unique<GlFixture>();
    try {
        prepareWindowForApi(GraphicsApi::OpenGL);
        fixture->window = std::make_unique<Window>(WindowDesc{
            .title = "yqlora tests",
            .width = kSize,
            .height = kSize,
            .resizable = false,
            .visible = false,
            .api = GraphicsApi::OpenGL,
        });
        fixture->renderer = std::make_unique<Renderer>(
            GraphicsApi::OpenGL,
            createDevice(GraphicsApi::OpenGL, *fixture->window),
            nullptr
        );
    } catch (const std::exception& error) {
        MESSAGE("skipped: no OpenGL context: " << error.what());

        return nullptr;
    }

    return fixture;
}

using Pixel = std::array<std::uint8_t, 4>;

Pixel pixelAt(const std::vector<std::byte>& pixels, int x, int y, int width)
{
    const std::size_t at = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x))
                           * 4;

    return {
        std::to_integer<std::uint8_t>(pixels[at]),
        std::to_integer<std::uint8_t>(pixels[at + 1]),
        std::to_integer<std::uint8_t>(pixels[at + 2]),
        std::to_integer<std::uint8_t>(pixels[at + 3]),
    };
}

std::uint8_t toByte(float value)
{
    constexpr float kMax = 255.0f;

    return static_cast<std::uint8_t>(value * kMax + 0.5f);
}

CameraData cameraAtZ(float z)
{
    return {
        .view = glm::lookAt(Vec3(0.0f, 0.0f, z), Vec3(0.0f), Vec3(0.0f, 1.0f, 0.0f)),
        .projection = math::perspective(glm::radians(60.0f), 1.0f, 0.1f, 100.0f),
        .position = Vec3(0.0f, 0.0f, z),
    };
}

// Насколько канал цвета поверхности ярче остальных. Блик неметалла белый и
// поднимает все каналы одинаково, поэтому сравниваем каналы, а не ждём нулей.
constexpr int kDominantMargin = 100;

// Белый направленный свет вдоль dir в пи люкс: повёрнутая к нему белая
// рассеивающая поверхность имеет яркость 1, а вид без камеры - экспозицию 1.
LightData directional(const Vec3& dir)
{
    return {.kind = LightKind::Directional, .direction = glm::normalize(dir), .color = Vec3(glm::pi<float>())};
}

// Свет со стороны камеры (она на +Z и смотрит на -Z): освещает то, что камера видит.
const LightData kFrontLight = directional(Vec3(0.0f, 0.0f, -1.0f));

// Куб в начале координат перед камерой cameraAtZ(3) в кадре с этим светом;
// цвет пикселя посередине.
Pixel litCubeCenter(Renderer& renderer, const std::vector<LightData>& lights)
{
    const MeshData cube = makeCube();
    test::TestMaterials materials;
    FrameData frame;
    frame.views.push_back({.camera = cameraAtZ(3.0f)});
    frame.drawItems.push_back(
        {.mesh = &cube,
         .meshId = 1,
         .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
         .bounds = cube.bounds,
         .material = materials.add(frame)}
    );
    frame.lights = lights;
    auto target = renderer.createRenderTarget(kSize, kSize);
    renderer.render(frame, *target);

    return pixelAt(renderer.device().readPixels(target->color()), kSize / 2, kSize / 2, kSize);
}

} // namespace

TEST_CASE("OpenGL: an uploaded texture is sampled and read back the right way up")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    rhi::Device& device = gl->renderer->device();

    // 2 x 2: сверху красный и зелёный, снизу синий и белый.
    // clang-format off
    const std::array<std::uint8_t, 16> image{
        255, 0, 0, 255,    0, 255, 0, 255,
        0, 0, 255, 255,    255, 255, 255, 255,
    };
    // clang-format on
    auto texture = device.createTexture({.width = 2, .height = 2}, std::as_bytes(std::span(image)));
    auto sampler = device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false});
    auto target = device.createTexture({.width = 2, .height = 2, .usage = rhi::kColorTarget | rhi::kSampled});

    // Верх экрана - v = 0, первая строка картинки.
    const std::string fragment = "#version 450\n"
                                 "layout(location = 0) in vec2 vUv;\n"
                                 "layout(set = 2, binding = 0) uniform sampler2D image;\n"
                                 "layout(location = 0) out vec4 fragColor;\n"
                                 "void main() { fragColor = texture(image, vec2(vUv.x, 1.0 - vUv.y)); }\n";
    ShaderCompiler compiler([&](const std::string& path) -> std::optional<std::string> {
        return path == "test/image.frag" ? std::optional(fragment) : std::nullopt;
    });
    auto shader = device.createShader(buildBuiltinShader(
        compiler,
        {.name = "image", .vertexPath = engineShaderPath("fullscreen.vert"), .fragmentPath = "test/image.frag"}
    ));
    auto pipeline = device.createPipeline({
        .shader = shader.get(),
        .depthTest = false,
        .depthWrite = false,
        .depthFormat = rhi::Format::None,
    });

    rhi::CommandList& commands = device.commands();
    commands.beginRenderPass({.color = target.get()});
    commands.bindPipeline(*pipeline);
    commands.setTexture(2, 0, *texture, *sampler);
    commands.draw(3);
    commands.endRenderPass();

    const std::vector<std::byte> pixels = device.readPixels(*target);
    CHECK(pixelAt(pixels, 0, 0, 2) == Pixel{255, 0, 0, 255});
    CHECK(pixelAt(pixels, 1, 0, 2) == Pixel{0, 255, 0, 255});
    CHECK(pixelAt(pixels, 0, 1, 2) == Pixel{0, 0, 255, 255});
    CHECK(pixelAt(pixels, 1, 1, 2) == Pixel{255, 255, 255, 255});
}

TEST_CASE("OpenGL: a region write changes only that region of a 16-bit texture and of an array layer")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    rhi::Device& device = gl->renderer->device();
    constexpr int kSide = 4;
    constexpr std::uint16_t kOld = 1000;
    constexpr std::uint16_t kNew = 65000;
    const std::vector<std::uint16_t> old(kSide * kSide, kOld);
    auto heights = device.createTexture(
        {.width = kSide, .height = kSide, .format = rhi::Format::R16, .usage = rhi::kColorTarget | rhi::kSampled},
        std::as_bytes(std::span(old))
    );
    // Область 2 x 2 с углом в (1, 2): строки сверху, как при создании.
    const std::vector<std::uint16_t> region(4, kNew);
    device.writeTexture(*heights, {.x = 1, .y = 2, .width = 2, .height = 2}, std::as_bytes(std::span(region)));
    const std::vector<std::byte> pixels = device.readPixels(*heights);
    REQUIRE(pixels.size() == old.size() * sizeof(std::uint16_t));
    for (int row = 0; row < kSide; ++row) {
        for (int x = 0; x < kSide; ++x) {
            // readPixels отдаёт строки, как их рисуют: первой - последнюю
            // строку пикселей создания.
            const int uploadedRow = kSide - 1 - row;
            std::uint16_t value = 0;
            std::memcpy(&value, pixels.data() + (row * kSide + x) * sizeof(value), sizeof(value));
            const bool inside = x >= 1 && x < 3 && uploadedRow >= 2;
            CHECK(value == (inside ? kNew : kOld));
        }
    }

    const std::vector<std::uint8_t> black(kSide * kSide * 4 * 2, 0);
    auto layers = device.createTexture(
        {.width = kSide, .height = kSide, .usage = rhi::kColorTarget | rhi::kSampled, .array = true, .depth = 2},
        std::as_bytes(std::span(black))
    );
    const std::array<std::uint8_t, 4> red{255, 0, 0, 255};
    device.writeTexture(*layers, {.x = 3, .y = 0, .width = 1, .height = 1}, std::as_bytes(std::span(red)));
    const std::vector<std::byte> layer = device.readPixels(*layers);
    CHECK(pixelAt(layer, 3, kSide - 1, kSide) == Pixel{255, 0, 0, 255});
    CHECK(pixelAt(layer, 2, kSide - 1, kSide) == Pixel{0, 0, 0, 0});
    CHECK(pixelAt(layer, 3, 0, kSide) == Pixel{0, 0, 0, 0});
}

TEST_CASE("OpenGL: a frame with a mesh and the editor passes is drawn into a target")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    editor::GridPass grid(renderer.context());
    editor::OutlinePass outline(renderer.context());
    const Vec4 outlineColor(1.0f, 0.6f, 0.1f, 1.0f);
    outline.setSelection({7}, outlineColor);

    const Vec4 background(0.0f, 0.0f, 1.0f, 1.0f);
    const MeshData cube = makeCube();
    test::TestMaterials materials;
    FrameData frame;
    frame.views.push_back({
        .camera = cameraAtZ(3.0f),
        .background = background,
        .passes = {&grid, &outline},
    });
    frame.drawItems.push_back({
        .mesh = &cube,
        .meshId = 1,
        .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
        .bounds = cube.bounds,
        .material = materials.add(frame, Vec4(1.0f, 0.0f, 0.0f, 1.0f)),
        .node = 7,
    });
    frame.lights.push_back(kFrontLight);

    auto target = renderer.createRenderTarget(kSize, kSize);
    renderer.render(frame, *target);
    const std::vector<std::byte> pixels = renderer.device().readPixels(target->color());

    // Посередине - освещённый красный куб, в углу - фон, вокруг куба - контур.
    const Pixel center = pixelAt(pixels, kSize / 2, kSize / 2, kSize);
    CHECK(int(center[0]) > int(center[1]) + kDominantMargin);
    CHECK(center[1] == center[2]);
    CHECK(pixelAt(pixels, 0, 0, kSize) == Pixel{0, 0, 255, 255});

    // Цвет контура с точностью до округления драйвера (0.1 * 255 = 25.5).
    const Pixel outlinePixel{toByte(outlineColor.r), toByte(outlineColor.g), toByte(outlineColor.b), 255};
    const auto close = [&](const Pixel& pixel) {
        for (std::size_t channel = 0; channel < pixel.size(); ++channel) {
            if (std::abs(int(pixel[channel]) - int(outlinePixel[channel])) > 1) {
                return false;
            }
        }

        return true;
    };
    bool outlined = false;
    for (int y = 0; y < kSize && !outlined; ++y) {
        for (int x = 0; x < kSize && !outlined; ++x) {
            outlined = close(pixelAt(pixels, x, y, kSize));
        }
    }
    CHECK(outlined);
}

TEST_CASE("OpenGL: the nearer object wins the depth test with clip depth 0..1")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    const MeshData cube = makeCube();
    // Зелёный ближе к камере, красный дальше; в кадре красный идёт позже.
    const Mat4 near = glm::translate(Mat4(1.0f), Vec3(0.0f, 0.0f, 1.0f));
    const Mat4 far = glm::translate(Mat4(1.0f), Vec3(0.0f, 0.0f, -1.0f));
    test::TestMaterials materials;
    FrameData frame;
    frame.views.push_back({.camera = cameraAtZ(4.0f)});
    frame.lights.push_back(kFrontLight);
    frame.drawItems.push_back({
        .mesh = &cube,
        .meshId = 1,
        .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
        .world = near,
        .bounds = transformBounds(cube.bounds, near),
        .material = materials.add(frame, Vec4(0.0f, 1.0f, 0.0f, 1.0f)),
    });
    frame.drawItems.push_back({
        .mesh = &cube,
        .meshId = 1,
        .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
        .world = far,
        .bounds = transformBounds(cube.bounds, far),
        .material = materials.add(frame, Vec4(1.0f, 0.0f, 0.0f, 1.0f)),
    });

    auto target = renderer.createRenderTarget(kSize, kSize);
    renderer.render(frame, *target);
    const Pixel center = pixelAt(renderer.device().readPixels(target->color()), kSize / 2, kSize / 2, kSize);
    CHECK(int(center[1]) > int(center[0]) + kDominantMargin);
}

TEST_CASE("OpenGL: the side of a cube facing a directional light is brighter than the side away from it")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Без окружающего света сторона спиной к свету чёрная.
    const Pixel facing = litCubeCenter(*gl->renderer, {kFrontLight});
    const Pixel away = litCubeCenter(*gl->renderer, {directional(Vec3(0.0f, 0.0f, 1.0f))});
    CHECK(facing[0] > 200);
    CHECK(away[0] == 0);
}

TEST_CASE("OpenGL: a point light out of its range adds nothing")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Свет на оси камеры в 2,5 м от передней грани куба.
    LightData point{.kind = LightKind::Point, .position = Vec3(0.0f, 0.0f, 3.0f), .color = Vec3(10.0f)};
    point.range = 2.0f;
    CHECK(litCubeCenter(*gl->renderer, {point})[0] == 0);
    point.range = 10.0f;
    CHECK(litCubeCenter(*gl->renderer, {point})[0] > 50);
}

TEST_CASE("OpenGL: half transparent white over black blends in linear RGB")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    rhi::Device& device = renderer.device();
    const std::string fragment = "#version 450\n"
                                 "layout(location = 0) out vec4 fragColor;\n"
                                 "void main() { fragColor = vec4(1.0, 1.0, 1.0, 0.5); }\n";
    ShaderCompiler compiler([&](const std::string& path) -> std::optional<std::string> {
        return path == "test/half.frag" ? std::optional(fragment) : std::nullopt;
    });
    auto shader = device.createShader(buildBuiltinShader(
        compiler,
        {.name = "half", .vertexPath = engineShaderPath("fullscreen.vert"), .fragmentPath = "test/half.frag"}
    ));
    auto pipeline = device.createPipeline({
        .shader = shader.get(),
        .depthTest = false,
        .depthWrite = false,
        .cull = rhi::CullMode::None,
        .blend = rhi::BlendMode::Alpha,
        .colorFormat = kHdrColorFormat,
        .depthFormat = rhi::Format::None,
    });
    auto final = device.createTexture({.width = kSize, .height = kSize, .usage = rhi::kColorTarget | rhi::kSampled});
    const OutputPass output(renderer.context());

    TransientTextures transients(device);
    RenderGraph graph(transients);
    const RenderGraph::TextureId hdr = graph.create({
        .width = kSize,
        .height = kSize,
        .format = kHdrColorFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
    const RenderGraph::TextureId target = graph.import(*final);
    graph.addPass({
        .name = "half white",
        .color = {hdr, rhi::LoadOp::Clear},
        .clearColor = Vec4(0.0f, 0.0f, 0.0f, 1.0f),
        .record = [&](rhi::CommandList& commands, const RenderGraph&) {
            commands.bindPipeline(*pipeline);
            commands.draw(3);
        },
    });
    output.addTo(graph, hdr, target, ToneMapping::None);
    graph.execute(device.commands());

    // Линейная середина 0,5 в sRGB - 0,735, то есть 188 из 255; смешивание в
    // sRGB дало бы 128.
    const Pixel center = pixelAt(device.readPixels(*final), kSize / 2, kSize / 2, kSize);
    CHECK(std::abs(int(center[0]) - 188) <= 1);
}

namespace {

// Куб перед камерой материалом frame.materials[material] (с заменами
// overrides, если есть); цвет пикселя посередине при свете спереди.
Pixel cubeCenter(
    Renderer& renderer,
    FrameData& frame,
    std::size_t material,
    std::size_t overrides = DrawItem::kNoOverrides
)
{
    static const MeshData cube = makeCube();
    frame.views = {{.camera = cameraAtZ(3.0f)}};
    frame.lights = {kFrontLight};
    frame.drawItems = {{
        .mesh = &cube,
        .meshId = 1,
        .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
        .bounds = cube.bounds,
        .material = material,
        .overrides = overrides,
    }};
    auto target = renderer.createRenderTarget(kSize, kSize);
    renderer.render(frame, *target);

    return pixelAt(renderer.device().readPixels(target->color()), kSize / 2, kSize / 2, kSize);
}

} // namespace

TEST_CASE("OpenGL: a texture of a material imported as sRGB is decoded when read")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    // Серый 0.5 в sRGB: цветом материала и тем же серым из текстуры sRGB.
    constexpr float kGray = 0.5f;
    test::TestMaterials materials;
    FrameData byColor;
    const Pixel colored = cubeCenter(renderer, byColor, materials.add(byColor, Vec4(Vec3(kGray), 1.0f)));

    TextureData gray{.width = 1, .height = 1, .pixels = {toByte(kGray), toByte(kGray), toByte(kGray), 255}};
    FrameData byTexture;
    const std::size_t textured = materials.add(byTexture);
    for (FrameTexture& texture : byTexture.materials[textured].textures) {
        if (texture.slot.binding == byTexture.materials[textured].shader->findTexture("baseColorMap")->slot.binding) {
            texture = {.slot = texture.slot, .id = 900, .revision = 1, .data = &gray};
        }
    }
    const Pixel sampled = cubeCenter(renderer, byTexture, textured);
    for (std::size_t channel = 0; channel < 3; ++channel) {
        CHECK(std::abs(int(sampled[channel]) - int(colored[channel])) <= 2);
    }
    // Без декодирования серый вышел бы заметно светлее. Новая ревизия - новая копия.
    gray.sampling.colorSpace = ColorSpace::Linear;
    for (FrameTexture& texture : byTexture.materials[textured].textures) {
        texture.revision = 2;
    }
    CHECK(int(cubeCenter(renderer, byTexture, textured)[0]) > int(colored[0]) + 20);
}

TEST_CASE("OpenGL: overrides change one of two objects with the same material")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    test::TestMaterials materials;
    FrameData frame;
    const std::size_t white = materials.add(frame);
    FrameOverrides red{.textures = frame.materials[white].textures};
    red.values.setColor("baseColor", Vec4(1.0f, 0.0f, 0.0f, 1.0f));
    frame.overrides.push_back(red);

    const Pixel plain = cubeCenter(renderer, frame, white);
    const Pixel overridden = cubeCenter(renderer, frame, white, 0);
    CHECK(int(plain[1]) > 200);
    CHECK(int(overridden[0]) > int(overridden[1]) + kDominantMargin);
    // Общий материал не изменился.
    CHECK(cubeCenter(renderer, frame, white) == plain);
}

TEST_CASE("OpenGL: alphaCutoff discards fragments with alpha below it")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    // Непрозрачный материал с альфой 0.3: без порога альфа не значит ничего.
    const Vec4 faint(1.0f, 1.0f, 1.0f, 0.3f);
    test::TestMaterials materials;
    FrameData frame;
    const std::size_t plain = materials.add(frame, faint);
    const std::size_t below = materials.add(frame, faint, MaterialBlend::Opaque, {{"alphaCutoff", {0.5f}}});
    const std::size_t above = materials.add(frame, faint, MaterialBlend::Opaque, {{"alphaCutoff", {0.2f}}});

    const Pixel drawn = cubeCenter(renderer, frame, plain);
    CHECK(int(drawn[1]) > 200);
    // Отброшенный фрагмент оставляет заливку вида (чёрный).
    CHECK(int(cubeCenter(renderer, frame, below)[1]) < 10);
    CHECK(cubeCenter(renderer, frame, above) == drawn);
}

namespace {

// Квадрат 1 x 1 в начале координат, повёрнутый лицом к -Z (от камеры
// cameraAtZ(3)) или к +Z; цвет пикселя посередине при свете спереди.
Pixel quadCenter(Renderer& renderer, bool facingCamera, MaterialCull cull)
{
    static const MeshData plane = makePlane();
    const float angle = glm::radians(facingCamera ? 90.0f : -90.0f);
    test::TestMaterials materials;
    FrameData frame;
    const std::size_t material = materials.add(frame, Vec4(1.0f), MaterialBlend::Opaque, {}, cull);
    frame.views = {{.camera = cameraAtZ(3.0f)}};
    frame.lights = {kFrontLight};
    frame.drawItems = {{
        .mesh = &plane,
        .meshId = 2,
        .indexCount = static_cast<std::uint32_t>(plane.indices.size()),
        .world = glm::rotate(Mat4(1.0f), angle, Vec3(1.0f, 0.0f, 0.0f)),
        .bounds = {Vec3(-1.0f), Vec3(1.0f)},
        .material = material,
    }};
    auto target = renderer.createRenderTarget(kSize, kSize);
    renderer.render(frame, *target);

    return pixelAt(renderer.device().readPixels(target->color()), kSize / 2, kSize / 2, kSize);
}

} // namespace

TEST_CASE("OpenGL: a back face of a material without culling is lit from its own side")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    const Pixel front = quadCenter(renderer, true, MaterialCull::Back);
    CHECK(int(front[1]) > 200);
    // С отсечением задней грани не видно.
    CHECK(int(quadCenter(renderer, false, MaterialCull::Back)[1]) < 10);
    // Без отсечения она освещена, как лицевая: нормаль развёрнута к камере.
    const Pixel back = quadCenter(renderer, false, MaterialCull::None);
    for (std::size_t channel = 0; channel < 3; ++channel) {
        CHECK(std::abs(int(back[channel]) - int(front[channel])) <= 2);
    }
}

namespace {

// Линейная яркость канала по байту sRGB итоговой цели.
float linearOf(std::uint8_t value)
{
    constexpr float kMax = 255.0f;

    return math::srgbToLinear(float(value) / kMax);
}

// Совсем шероховатый белый неметалл: отражает почти только рассеянно (4
// процента Френеля дают блик около 1 процента яркости при свете спереди).
const std::map<std::string, std::vector<float>> kRough{{"roughness", {1.0f}}};

// Передняя грань куба cameraAtZ(3) с этим светом и экспозицией; яркость
// посередине в линейном RGB (красный канал, свет белый).
float frontFaceLuminance(Renderer& renderer, const LightData& light, float exposure)
{
    static const MeshData cube = makeCube();
    test::TestMaterials materials;
    FrameData frame;
    frame.views.push_back({.camera = cameraAtZ(3.0f), .exposure = {.factor = exposure}});
    frame.drawItems.push_back({
        .mesh = &cube,
        .meshId = 1,
        .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
        .bounds = cube.bounds,
        .material = materials.add(frame, Vec4(1.0f), MaterialBlend::Opaque, kRough),
    });
    frame.lights = {light};
    auto target = renderer.createRenderTarget(kSize, kSize);
    renderer.render(frame, *target);

    return linearOf(pixelAt(renderer.device().readPixels(target->color()), kSize / 2, kSize / 2, kSize)[0]);
}

} // namespace

TEST_CASE("OpenGL: a white surface facing E lux has the luminance E / pi")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    constexpr float kLux = 1000.0f;
    // Экспозиция, при которой яркость E / пи выходит ровно в 0.5.
    constexpr float kHalf = 0.5f;
    const float exposure = kHalf * glm::pi<float>() / kLux;
    LightData sun{.kind = LightKind::Directional, .direction = Vec3(0.0f, 0.0f, -1.0f), .color = Vec3(kLux)};
    const float luminance = frontFaceLuminance(*gl->renderer, sun, exposure);
    // Рассеянная часть - (1 - 0.04) / пи, блик добавляет около 1 процента.
    CHECK(luminance > kHalf * 0.95f);
    CHECK(luminance < kHalf * 1.0f);
}

TEST_CASE("OpenGL: a point light of I candela gives I / d^2 lux")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    constexpr float kCandela = 100.0f;
    constexpr float kExposure = 0.02f;
    constexpr float kFrontFace = 0.5f;
    LightData point{.kind = LightKind::Point, .color = Vec3(kCandela), .range = 100.0f};
    point.position = Vec3(0.0f, 0.0f, kFrontFace + 1.0f);
    const float near = frontFaceLuminance(*gl->renderer, point, kExposure);
    point.position = Vec3(0.0f, 0.0f, kFrontFace + 2.0f);
    const float far = frontFaceLuminance(*gl->renderer, point, kExposure);
    // 100 лк на метре, 25 на двух.
    CHECK(near / far == doctest::Approx(4.0f).epsilon(0.05));
    CHECK(near == doctest::Approx(kCandela / glm::pi<float>() * kExposure).epsilon(0.05));
}

TEST_CASE(
    "OpenGL: a spot light lights a surface on its axis as a point light of the same candela, outside its cone not"
)
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    constexpr float kCandela = 100.0f;
    constexpr float kExposure = 0.02f;
    constexpr float kFrontFace = 0.5f;
    const Vec3 position(0.0f, 0.0f, kFrontFace + 1.0f);
    const LightData point{.kind = LightKind::Point, .position = position, .color = Vec3(kCandela), .range = 100.0f};
    LightData spot{
        .kind = LightKind::Spot,
        .position = position,
        .direction = Vec3(0.0f, 0.0f, -1.0f),
        .color = Vec3(kCandela),
        .range = 100.0f,
        .cosInner = std::cos(glm::radians(30.0f)),
        .cosOuter = std::cos(glm::radians(40.0f)),
    };
    const float pointLight = frontFaceLuminance(*gl->renderer, point, kExposure);
    REQUIRE(pointLight > 0.1f);
    CHECK(frontFaceLuminance(*gl->renderer, spot, kExposure) == doctest::Approx(pointLight).epsilon(0.05));
    // Отвёрнутый прожектор грань не освещает.
    spot.direction = Vec3(0.0f, 0.0f, 1.0f);
    CHECK(frontFaceLuminance(*gl->renderer, spot, kExposure) < 0.1f * pointLight);
}

TEST_CASE("OpenGL: tone mapping keeps black, grows with luminance and does not clip at 1")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    rhi::Device& device = renderer.device();
    // Слева направо яркость от 2^-8 до 2^8.
    const std::string fragment = "#version 450\n"
                                 "layout(location = 0) in vec2 vUv;\n"
                                 "layout(location = 0) out vec4 fragColor;\n"
                                 "void main() { fragColor = vec4(vec3(exp2(vUv.x * 16.0 - 8.0)), 1.0); }\n";
    ShaderCompiler compiler([&](const std::string& path) -> std::optional<std::string> {
        return path == "test/ramp.frag" ? std::optional(fragment) : std::nullopt;
    });
    auto shader = device.createShader(buildBuiltinShader(
        compiler,
        {.name = "ramp", .vertexPath = engineShaderPath("fullscreen.vert"), .fragmentPath = "test/ramp.frag"}
    ));
    auto pipeline = device.createPipeline({
        .shader = shader.get(),
        .depthTest = false,
        .depthWrite = false,
        .cull = rhi::CullMode::None,
        .colorFormat = kHdrColorFormat,
        .depthFormat = rhi::Format::None,
    });
    const OutputPass output(renderer.context());
    // Пиксель, где яркость 1: середина строки.
    constexpr int kOne = kSize / 2;

    for (const std::string_view name : EnumNames<ToneMapping>::names) {
        CAPTURE(name);
        const ToneMapping toneMapping = *enumFromName<ToneMapping>(name);
        auto final = device.createTexture(
            {.width = kSize, .height = kSize, .usage = rhi::kColorTarget | rhi::kSampled}
        );
        TransientTextures transients(device);
        RenderGraph graph(transients);
        const RenderGraph::TextureId hdr = graph.create({
            .width = kSize,
            .height = kSize,
            .format = kHdrColorFormat,
            .usage = rhi::kColorTarget | rhi::kSampled,
        });
        const RenderGraph::TextureId target = graph.import(*final);
        graph.addPass({
            .name = "ramp",
            .color = {hdr, rhi::LoadOp::Clear},
            .record = [&](rhi::CommandList& commands, const RenderGraph&) {
                commands.bindPipeline(*pipeline);
                commands.draw(3);
            },
        });
        output.addTo(graph, hdr, target, toneMapping);
        graph.execute(device.commands());

        const std::vector<std::byte> pixels = device.readPixels(*final);
        int previous = 0;
        for (int x = 0; x < kSize; ++x) {
            const int value = pixelAt(pixels, x, kSize / 2, kSize)[0];
            CHECK(value >= previous);
            previous = value;
        }
        CHECK(pixelAt(pixels, 0, kSize / 2, kSize)[0] < 16);
        const int atOne = pixelAt(pixels, kOne, kSize / 2, kSize)[0];
        if (toneMapping == ToneMapping::None) {
            CHECK(atOne >= 254);
        } else {
            CHECK(atOne < 250);
        }
    }
}

TEST_CASE("OpenGL: noise.glsl gives the values of Noise at the same points, in 2D and 3D")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    rhi::Device& device = gl->renderer->device();
    // Сто точек в одну строку: порядок строк чтения не важен.
    constexpr int kPoints = 100;
    constexpr float kStep = 3.7f;
    constexpr float kRow = 11.3f;
    constexpr float kDepth = -6.1f;
    constexpr float kTolerance = 1e-3f;
    const Noise noise({.kind = NoiseKind::Perlin, .seed = 7, .frequency = 0.05f, .fractal = NoiseFractal::FBm});
    const std::string state = "    fnl_state state = fnlCreateState(7);\n"
                              "    state.noise_type = FNL_NOISE_PERLIN;\n"
                              "    state.fractal_type = FNL_FRACTAL_FBM;\n"
                              "    state.frequency = 0.05;\n"
                              "    float x = (gl_FragCoord.x - 0.5) * "
                              + std::to_string(kStep) + ";\n";
    const std::string head = "#version 450\n"
                             "#include <yqlora/noise.glsl>\n"
                             "layout(location = 0) out vec4 fragColor;\n"
                             "void main() {\n";
    const std::array<std::pair<std::string, std::string>, 2> shaders{{
        {"test/noise2.frag",
         head + state + "    fragColor = vec4(fnlGetNoise2D(state, x, " + std::to_string(kRow) + "));\n}\n"},
        {"test/noise3.frag",
         head + state + "    fragColor = vec4(fnlGetNoise3D(state, x, " + std::to_string(kRow) + ", "
             + std::to_string(kDepth) + "));\n}\n"},
    }};
    ShaderCompiler compiler([&](const std::string& path) -> std::optional<std::string> {
        for (const auto& [name, source] : shaders) {
            if (path == name) {
                return source;
            }
        }

        return std::nullopt;
    });

    for (std::size_t dimension = 0; dimension < shaders.size(); ++dimension) {
        CAPTURE(dimension);
        auto shader = device.createShader(buildBuiltinShader(
            compiler,
            {.name = "noise",
             .vertexPath = engineShaderPath("fullscreen.vert"),
             .fragmentPath = shaders[dimension].first}
        ));
        auto pipeline = device.createPipeline({
            .shader = shader.get(),
            .depthTest = false,
            .depthWrite = false,
            .colorFormat = rhi::Format::R32Float,
            .depthFormat = rhi::Format::None,
        });
        auto target = device.createTexture(
            {.width = kPoints, .height = 1, .format = rhi::Format::R32Float, .usage = rhi::kColorTarget | rhi::kSampled}
        );
        rhi::CommandList& commands = device.commands();
        commands.beginRenderPass({.color = target.get()});
        commands.bindPipeline(*pipeline);
        commands.draw(3);
        commands.endRenderPass();

        const std::vector<std::byte> pixels = device.readPixels(*target);
        REQUIRE(pixels.size() == kPoints * sizeof(float));
        for (int i = 0; i < kPoints; ++i) {
            float value = 0.0f;
            std::memcpy(&value, pixels.data() + static_cast<std::size_t>(i) * sizeof(float), sizeof(float));
            const float x = static_cast<float>(i) * kStep;
            const float expected = dimension == 0 ? noise.sample(x, kRow) : noise.sample(Vec3(x, kRow, kDepth));
            CHECK(std::abs(value - expected) <= kTolerance);
        }
    }
}

TEST_CASE("OpenGL: windVelocity in wind.glsl gives the wind of WindSystem at the same points")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    rhi::Device& device = gl->renderer->device();
    constexpr int kPoints = 100;
    constexpr float kStep = 0.9f;
    constexpr float kTime = 3.7f;
    constexpr float kTolerance = 2e-3f;
    const Vec3 rowStart(-45.0f, 1.5f, 4.0f);

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    scene.createRoot<Node3D>("Root");
    auto addZone = [&](const std::string& name, const Vec3& position, const Vec3& degrees) -> WindZone& {
        auto& node = scene.root()->addChild<Node3D>(name);
        node.transform().setPosition(position);
        node.transform().setRotationDegrees(degrees);

        return node.addComponent<WindZone>();
    };
    WindZone& global = addZone("Global", Vec3(3.0f, 0.0f, -2.0f), Vec3(0.0f, 30.0f, 0.0f));
    global.speed = 4.0f;
    global.turbulence = 0.4f;
    global.gustStrength = 0.8f;
    global.gustFrequency = 20.0f;
    global.setSeed(11);
    WindZone& blast = addZone("Blast", Vec3(-10.0f, 1.0f, 3.0f), Vec3(0.0f));
    blast.shape = {.type = ZoneShapeType::Sphere, .radius = 6.0f, .blendDistance = 4.0f};
    blast.radial = true;
    blast.speed = 7.0f;
    WindZone& gate = addZone("Gate", Vec3(20.0f, 0.0f, 4.0f), Vec3(0.0f, -60.0f, 10.0f));
    gate.shape = {.type = ZoneShapeType::Box, .size = Vec3(8.0f, 4.0f, 6.0f), .blendDistance = 3.0f};
    gate.speed = -3.0f;
    gate.turbulenceScale = 2.5f;
    scene.updateTransforms();

    FrameData frame;
    frame.windZones = extractWind(*scene.system<WindSystem>(), Vec3(0.0f));
    REQUIRE(frame.windZones.size() == 3);
    const FrameUniforms values = frameUniforms(frame);
    auto block = device.createBuffer(
        {.size = sizeof(FrameUniforms), .usage = rhi::BufferUsage::Uniform},
        std::as_bytes(std::span(&values, 1))
    );

    const std::string head = "#version 450\n"
                             "#include <yqlora/wind.glsl>\n"
                             "layout(location = 0) out vec4 fragColor;\n"
                             "void main() {\n"
                             "    vec3 point = vec3("
                             + std::to_string(rowStart.x) + " + (gl_FragCoord.x - 0.5) * " + std::to_string(kStep)
                             + ", " + std::to_string(rowStart.y) + ", " + std::to_string(rowStart.z)
                             + ");\n"
                               "    vec3 wind = windVelocityAt(point, "
                             + std::to_string(kTime) + ");\n";
    const std::array<std::string, 3> axes{"x", "y", "z"};
    ShaderCompiler compiler([&](const std::string& path) -> std::optional<std::string> {
        for (std::size_t axis = 0; axis < axes.size(); ++axis) {
            if (path == "test/wind_" + axes[axis] + ".frag") {
                return head + "    fragColor = vec4(wind." + axes[axis] + ");\n}\n";
            }
        }

        return std::nullopt;
    });
    std::array<std::vector<float>, 3> read;
    for (std::size_t axis = 0; axis < axes.size(); ++axis) {
        auto shader = device.createShader(buildBuiltinShader(
            compiler,
            {.name = "wind",
             .vertexPath = engineShaderPath("fullscreen.vert"),
             .fragmentPath = "test/wind_" + axes[axis] + ".frag"}
        ));
        auto pipeline = device.createPipeline({
            .shader = shader.get(),
            .depthTest = false,
            .depthWrite = false,
            .colorFormat = rhi::Format::R32Float,
            .depthFormat = rhi::Format::None,
        });
        auto target = device.createTexture(
            {.width = kPoints, .height = 1, .format = rhi::Format::R32Float, .usage = rhi::kColorTarget | rhi::kSampled}
        );
        rhi::CommandList& commands = device.commands();
        commands.beginRenderPass({.color = target.get()});
        commands.bindPipeline(*pipeline);
        commands.setUniformBuffer(kFrameSet, 0, *block, 0, sizeof(FrameUniforms));
        commands.draw(3);
        commands.endRenderPass();
        const std::vector<std::byte> pixels = device.readPixels(*target);
        REQUIRE(pixels.size() == kPoints * sizeof(float));
        read[axis].resize(kPoints);
        std::memcpy(read[axis].data(), pixels.data(), pixels.size());
    }

    const WindSystem& wind = *scene.system<WindSystem>();
    int windy = 0;
    for (int i = 0; i < kPoints; ++i) {
        const Vec3 point = rowStart + Vec3(static_cast<float>(i) * kStep, 0.0f, 0.0f);
        const Vec3 expected = wind.velocityAt(point, kTime);
        const Vec3 drawn(read[0][i], read[1][i], read[2][i]);
        CAPTURE(i);
        CHECK(glm::length(drawn - expected) <= kTolerance * std::max(1.0f, glm::length(expected)));
        windy += glm::length(expected) > 0.0f ? 1 : 0;
    }
    CHECK(windy == kPoints);
}

TEST_CASE("OpenGL: windBend leans a blade of grass downwind, a stiffer one less")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    rhi::Device& device = gl->renderer->device();
    constexpr float kWindSpeed = 5.0f;
    constexpr float kSoft = 1.0f;
    constexpr float kStiff = 0.2f;

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    scene.createRoot<Node3D>("Root");
    auto& zone = scene.root()->addChild<Node3D>("Wind").addComponent<WindZone>();
    zone.speed = kWindSpeed;
    zone.turbulence = 0.0f;
    zone.gustStrength = 0.0f;
    scene.updateTransforms();
    FrameData frame;
    frame.windZones = extractWind(*scene.system<WindSystem>(), Vec3(0.0f));
    const FrameUniforms values = frameUniforms(frame);
    auto block = device.createBuffer(
        {.size = sizeof(FrameUniforms), .usage = rhi::BufferUsage::Uniform},
        std::as_bytes(std::span(&values, 1))
    );

    // Пиксель 0 - мягкая травинка, 1 - жёсткая; верхушка в метре над корнем.
    const std::string head = "#version 450\n"
                             "#include <yqlora/wind.glsl>\n"
                             "layout(location = 0) out vec4 fragColor;\n"
                             "void main() {\n"
                             "    float flexibility = gl_FragCoord.x < 1.0 ? "
                             + std::to_string(kSoft) + " : " + std::to_string(kStiff)
                             + ";\n"
                               "    vec3 top = windBendAt(vec3(0.0, 1.0, 0.0), vec3(0.0), flexibility, 0.0);\n";
    ShaderCompiler compiler([&](const std::string& path) -> std::optional<std::string> {
        if (path == "test/bend_z.frag") {
            return head + "    fragColor = vec4(top.z);\n}\n";
        }
        if (path == "test/bend_y.frag") {
            return head + "    fragColor = vec4(top.y);\n}\n";
        }

        return std::nullopt;
    });
    auto draw = [&](const std::string& path) {
        auto shader = device.createShader(buildBuiltinShader(
            compiler,
            {.name = "bend", .vertexPath = engineShaderPath("fullscreen.vert"), .fragmentPath = path}
        ));
        auto pipeline = device.createPipeline({
            .shader = shader.get(),
            .depthTest = false,
            .depthWrite = false,
            .colorFormat = rhi::Format::R32Float,
            .depthFormat = rhi::Format::None,
        });
        auto target = device.createTexture(
            {.width = 2, .height = 1, .format = rhi::Format::R32Float, .usage = rhi::kColorTarget | rhi::kSampled}
        );
        rhi::CommandList& commands = device.commands();
        commands.beginRenderPass({.color = target.get()});
        commands.bindPipeline(*pipeline);
        commands.setUniformBuffer(kFrameSet, 0, *block, 0, sizeof(FrameUniforms));
        commands.draw(3);
        commands.endRenderPass();
        const std::vector<std::byte> pixels = device.readPixels(*target);
        std::array<float, 2> result{};
        std::memcpy(result.data(), pixels.data(), sizeof(result));

        return result;
    };
    const std::array<float, 2> leanZ = draw("test/bend_z.frag");
    const std::array<float, 2> topY = draw("test/bend_y.frag");
    // Ветер дует вдоль -Z: верхушка уходит туда же.
    CHECK(leanZ[0] < -0.1f);
    CHECK(leanZ[1] < 0.0f);
    CHECK(leanZ[1] > leanZ[0]);
    // Стебель не вытягивается: верхушка опускается, оставаясь в метре от корня.
    CHECK(topY[0] < 1.0f);
    CHECK(std::sqrt(leanZ[0] * leanZ[0] + topY[0] * topY[0]) == doctest::Approx(1.0f).epsilon(1e-3));
}

TEST_CASE("OpenGL: depth compare LessEqual draws on the far plane, Less does not")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    rhi::Device& device = gl->renderer->device();
    const std::string vertex = "#version 450\n"
                               "void main() {\n"
                               "    vec2 uv = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);\n"
                               "    gl_Position = vec4(uv * 2.0 - 1.0, 1.0, 1.0);\n"
                               "}\n";
    const std::string fragment = "#version 450\n"
                                 "layout(location = 0) out vec4 fragColor;\n"
                                 "void main() { fragColor = vec4(1.0, 0.0, 0.0, 1.0); }\n";
    ShaderCompiler compiler([&](const std::string& path) -> std::optional<std::string> {
        if (path == "test/far.vert") {
            return vertex;
        }

        return path == "test/far.frag" ? std::optional(fragment) : std::nullopt;
    });
    auto shader = device.createShader(
        buildBuiltinShader(compiler, {.name = "far", .vertexPath = "test/far.vert", .fragmentPath = "test/far.frag"})
    );
    auto color = device.createTexture({.width = kSize, .height = kSize, .usage = rhi::kColorTarget | rhi::kSampled});
    auto depth = device.createTexture(
        {.width = kSize, .height = kSize, .format = kDepthFormat, .usage = rhi::kDepthTarget}
    );

    const auto drawn = [&](rhi::CompareOp compare) {
        auto pipeline = device.createPipeline({
            .shader = shader.get(),
            .depthWrite = false,
            .depthCompare = compare,
            .cull = rhi::CullMode::None,
        });
        rhi::CommandList& commands = device.commands();
        commands.beginRenderPass({.color = color.get(), .depth = depth.get()});
        commands.bindPipeline(*pipeline);
        commands.draw(3);
        commands.endRenderPass();

        return pixelAt(device.readPixels(*color), kSize / 2, kSize / 2, kSize)[0] == 255;
    };
    CHECK_FALSE(drawn(rhi::CompareOp::Less));
    CHECK(drawn(rhi::CompareOp::LessEqual));
}

namespace {

// Солнце в 100000 лк, к которому направление toSun.
LightData sunTowards(const Vec3& toSun)
{
    constexpr float kSunLux = 100000.0f;

    return {.kind = LightKind::Directional, .direction = -glm::normalize(toSun), .color = Vec3(kSunLux), .sun = true};
}

// Направление к солнцу на высоте elevation (градусы) над горизонтом, по
// азимуту along (единичный вектор в плоскости земли).
Vec3 sunAt(float elevationDegrees, const Vec3& along)
{
    const float elevation = glm::radians(elevationDegrees);

    return along * std::cos(elevation) + Vec3(0.0f, std::sin(elevation), 0.0f);
}

// Кадр с окружением: небо Default Sky и атмосфера Земли; камера на высоте
// человека смотрит вдоль -Z, без компрессии, с экспозицией exposure.
struct SkyFrame {
    ResourceCache cache;
    test::TestMaterials materials;
    FrameData frame;

    SkyFrame(const Vec3& toSun, float exposure, float far = 100.0f)
    {
        constexpr float kEyeHeight = 1.7f;
        const Vec3 eye(0.0f, kEyeHeight, 0.0f);
        frame.views.push_back({
            .camera =
                {
                    .view = glm::lookAt(eye, eye + Vec3(0.0f, 0.0f, -1.0f), Vec3(0.0f, 1.0f, 0.0f)),
                    .projection = math::perspective(glm::radians(60.0f), 1.0f, 0.1f, far),
                    .position = eye,
                },
            .clear = CameraClear::Sky,
            .exposure = {.factor = exposure},
        });
        FrameMaterials frameMaterials(cache, frame);
        const std::optional<std::size_t> skyMaterial = frameMaterials.sky(builtin::kDefaultSkyMaterial);
        // Свет неба - из того же неба, как у источника Sky окружения.
        frame.environment = {.sky = skyMaterial, .ambientSky = skyMaterial, .atmosphere = Atmosphere{}};
        frame.lights = {sunTowards(toSun)};
        // Небо атмосферы без облаков: их проверяют отдельно (setSky).
        MaterialOverrides clear;
        clear.setFloat("clouds", 0.0f);
        setSky(clear);
    }

    // Замены видимого неба.
    void setSky(const MaterialOverrides& values)
    {
        FrameMaterials frameMaterials(cache, frame);
        frame.environment.skyOverrides = frameMaterials.addOverrides(*frame.environment.sky, values);
    }

    // Куб материала material в мире world (с его границами).
    void addCube(const Mat4& world, std::size_t material)
    {
        static const MeshData cube = makeCube();
        frame.drawItems.push_back({
            .mesh = &cube,
            .meshId = 1,
            .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
            .world = world,
            .bounds = transformBounds(cube.bounds, world),
            .material = material,
        });
    }

    std::vector<std::byte> render(Renderer& renderer, int size = kSize)
    {
        auto target = renderer.createRenderTarget(size, size);
        renderer.render(frame, *target);

        return renderer.device().readPixels(target->color());
    }
};

// Линейный цвет пикселя.
Vec3 linearPixel(const std::vector<std::byte>& pixels, int x, int y)
{
    const Pixel pixel = pixelAt(pixels, x, y, kSize);

    return {linearOf(pixel[0]), linearOf(pixel[1]), linearOf(pixel[2])};
}

// Экспозиция, при которой голубое небо днём (несколько тысяч нит) выходит в
// середину диапазона.
constexpr float kDaylightExposure = 1.0f / 20000.0f;

} // namespace

TEST_CASE("OpenGL: a Sky camera draws the sky only where there are no objects")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    SkyFrame sky(sunAt(60.0f, Vec3(0.0f, 0.0f, 1.0f)), kDaylightExposure);
    const std::size_t red = sky.materials.add(sky.frame, Vec4(1.0f, 0.0f, 0.0f, 1.0f));
    sky.addCube(glm::translate(Mat4(1.0f), Vec3(0.0f, 1.7f, -3.0f)), red);
    const std::vector<std::byte> pixels = sky.render(*gl->renderer);

    // Посередине - куб, вверху - голубое небо.
    const Vec3 cube = linearPixel(pixels, kSize / 2, kSize / 2);
    CHECK(cube.r > cube.b * 4.0f);
    const Vec3 zenith = linearPixel(pixels, kSize / 2, 2);
    CHECK(zenith.b > zenith.r * 1.5f);
    CHECK(zenith.b > 0.02f);
}

TEST_CASE("OpenGL: the sky near the horizon is redder at sunset than at noon")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Солнце сбоку (по +X), вне кадра; пиксель чуть выше горизонта.
    const auto redness = [&](float elevation) {
        SkyFrame sky(sunAt(elevation, Vec3(1.0f, 0.0f, 0.0f)), kDaylightExposure * 4.0f);
        const Vec3 color = linearPixel(sky.render(*gl->renderer), kSize / 2, kSize / 2 - 3);
        REQUIRE(color.b > 0.0f);

        return color.r / color.b;
    };
    CHECK(redness(2.0f) > redness(60.0f) * 1.5f);
}

TEST_CASE("OpenGL: at sunset the sun through the atmosphere is dimmer and redder")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Солнце низко за камерой: белый куб перед ней освещён почти в лоб.
    const auto lit = [&](bool atmosphere) {
        SkyFrame sky(sunAt(3.0f, Vec3(0.0f, 0.0f, 1.0f)), kDaylightExposure);
        sky.frame.environment.atmosphere.enabled = atmosphere;
        sky.addCube(glm::translate(Mat4(1.0f), Vec3(0.0f, 1.7f, -3.0f)), sky.materials.add(sky.frame));

        return linearPixel(sky.render(*gl->renderer), kSize / 2, kSize / 2);
    };
    const Vec3 clear = lit(false);
    const Vec3 sunset = lit(true);
    CHECK(math::luminance(sunset) < math::luminance(clear) * 0.5f);
    REQUIRE(sunset.b > 0.0f);
    CHECK(sunset.r / sunset.b > clear.r / clear.b * 1.5f);
}

TEST_CASE("OpenGL: a far object is closer to the sky colour than a near one")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    constexpr float kFar = 100000.0f;
    SkyFrame sky(sunAt(60.0f, Vec3(0.0f, 0.0f, 1.0f)), kDaylightExposure, kFar);
    const std::size_t red = sky.materials.add(sky.frame, Vec4(1.0f, 0.0f, 0.0f, 1.0f));
    // Ближний слева в 5 м, дальний справа в 20 км и большой, чтобы его было видно.
    sky.addCube(glm::translate(Mat4(1.0f), Vec3(-1.5f, 1.7f, -5.0f)), red);
    sky.addCube(glm::scale(glm::translate(Mat4(1.0f), Vec3(6000.0f, 1.7f, -20000.0f)), Vec3(3000.0f)), red);
    const std::vector<std::byte> pixels = sky.render(*gl->renderer);
    // Проекции центров: x / z = -0.3 и 0.3 при tg(30) = 0.577.
    constexpr int kNearX = 15;
    constexpr int kFarX = 48;
    const Vec3 near = linearPixel(pixels, kNearX, kSize / 2);
    const Vec3 far = linearPixel(pixels, kFarX, kSize / 2);
    const Vec3 skyColor = linearPixel(pixels, kSize / 2, 2);
    // Оттенок без яркости: доли каналов.
    const auto hue = [](const Vec3& color) {
        return color / std::max(color.r + color.g + color.b, 1e-6f);
    };
    const float nearToSky = glm::distance(hue(near), hue(skyColor));
    const float farToSky = glm::distance(hue(far), hue(skyColor));
    CHECK(farToSky < nearToSky * 0.9f);
    // Без дымки они одного оттенка.
    sky.frame.environment.atmosphere.aerialPerspective = 0.0f;
    const std::vector<std::byte> clear = sky.render(*gl->renderer);
    CHECK(glm::distance(hue(linearPixel(clear, kFarX, kSize / 2)), hue(linearPixel(clear, kNearX, kSize / 2))) < 0.05f);
}

TEST_CASE("OpenGL: the editor background is the exact theme colour behind the scene, also with AgX")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    editor::BackgroundPass background(renderer.context());
    const Vec4 theme(0.08f, 0.09f, 0.12f, 1.0f);
    background.setColor(theme);

    const MeshData cube = makeCube();
    test::TestMaterials materials;
    FrameData frame;
    frame.views.push_back({
        .camera = cameraAtZ(3.0f),
        .exposure = {.factor = 1.0f, .toneMapping = ToneMapping::AgX},
        .passes = {&background},
    });
    frame.drawItems.push_back({
        .mesh = &cube,
        .meshId = 1,
        .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
        .bounds = cube.bounds,
        .material = materials.add(frame, Vec4(1.0f, 0.0f, 0.0f, 1.0f)),
    });
    frame.lights.push_back(kFrontLight);
    auto target = renderer.createRenderTarget(kSize, kSize);
    renderer.render(frame, *target);
    const std::vector<std::byte> pixels = renderer.device().readPixels(target->color());

    const Pixel corner = pixelAt(pixels, 0, 0, kSize);
    CHECK(std::abs(int(corner[0]) - int(toByte(theme.r))) <= 1);
    CHECK(std::abs(int(corner[1]) - int(toByte(theme.g))) <= 1);
    CHECK(std::abs(int(corner[2]) - int(toByte(theme.b))) <= 1);
    // Посередине куб, а не фон: AgX снимает насыщенность яркого красного,
    // но красный остаётся сильнее.
    const Pixel center = pixelAt(pixels, kSize / 2, kSize / 2, kSize);
    CHECK(int(center[0]) > int(center[2]) + 50);
    CHECK(int(center[0]) > 150);
}

namespace {

// Кадр, где сцену освещает только небо Gradient с заданными цветами (sRGB) и
// яркостью: ни источников, ни атмосферы. Камера смотрит на куб в начале
// координат с eye; экспозиция - половина от 1 / яркость, так что белая
// поверхность под белым небом выходит 0.5 и не упирается в предел цели.
struct AmbientFrame {
    ResourceCache cache;
    test::TestMaterials materials;
    FrameData frame;

    AmbientFrame(const Vec3& sky, const Vec3& equator, const Vec3& ground, float luminance, const Vec3& eye)
    {
        const Vec3 up = std::abs(glm::normalize(eye).y) > 0.99f ? Vec3(0.0f, 0.0f, -1.0f) : Vec3(0.0f, 1.0f, 0.0f);
        frame.views.push_back({
            .camera =
                {
                    .view = glm::lookAt(eye, Vec3(0.0f), up),
                    .projection = math::perspective(glm::radians(60.0f), 1.0f, 0.1f, 100.0f),
                    .position = eye,
                },
            .exposure = {.factor = 0.5f / luminance},
        });
        FrameMaterials frameMaterials(cache, frame);
        frame.environment.ambientSky = frameMaterials.sky(builtin::kGradientSkyMaterial);
        MaterialOverrides colors;
        colors.setColor("skyColor", sky);
        colors.setColor("equatorColor", equator);
        colors.setColor("groundColor", ground);
        colors.setFloat("luminance", luminance);
        frame.environment.ambientOverrides = frameMaterials.addOverrides(*frame.environment.ambientSky, colors);
    }

    void addCube(std::size_t material)
    {
        static const MeshData cube = makeCube();
        frame.drawItems.push_back({
            .mesh = &cube,
            .meshId = 1,
            .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
            .bounds = cube.bounds,
            .material = material,
        });
    }

    Vec3 center(Renderer& renderer)
    {
        auto target = renderer.createRenderTarget(kSize, kSize);
        renderer.render(frame, *target);

        return linearPixel(renderer.device().readPixels(target->color()), kSize / 2, kSize / 2);
    }
};

const Vec3 kWhite(1.0f);

} // namespace

TEST_CASE("OpenGL: a constant sky gives a white surface its luminance from any side")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    constexpr float kLuminance = 2000.0f;
    for (const Vec3& eye : {Vec3(0.0f, 0.0f, 3.0f), Vec3(0.0f, 3.0f, 0.01f), Vec3(0.0f, -3.0f, 0.01f)}) {
        CAPTURE(eye.y);
        AmbientFrame ambient(kWhite, kWhite, kWhite, kLuminance, eye);
        ambient.addCube(ambient.materials.add(ambient.frame, Vec4(1.0f), MaterialBlend::Opaque, kRough));
        const Vec3 color = ambient.center(*gl->renderer);
        CHECK(color.r == doctest::Approx(0.5f).epsilon(0.06));
        CHECK(color.g == doctest::Approx(color.r).epsilon(0.02));
    }
}

TEST_CASE("OpenGL: a gradient lights the top with the sky colour and the bottom with the ground colour")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    const Vec3 red(1.0f, 0.0f, 0.0f);
    const Vec3 gray(0.5f);
    const Vec3 green(0.0f, 1.0f, 0.0f);
    const auto lit = [&](const Vec3& eye) {
        AmbientFrame ambient(red, gray, green, 2000.0f, eye);
        ambient.addCube(ambient.materials.add(ambient.frame, Vec4(1.0f), MaterialBlend::Opaque, kRough));

        return ambient.center(*gl->renderer);
    };
    const Vec3 top = lit(Vec3(0.0f, 3.0f, 0.01f));
    const Vec3 bottom = lit(Vec3(0.0f, -3.0f, 0.01f));
    CHECK(top.r > top.g * 2.0f);
    CHECK(bottom.g > bottom.r * 2.0f);
}

TEST_CASE("OpenGL: a smooth metal reflects the sky in front of it, a rough one its average")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Вверху красное, у горизонта зелёное, внизу синее; передняя грань
    // гладкого металла отражает горизонт за камерой.
    const Vec3 red(1.0f, 0.0f, 0.0f);
    const Vec3 green(0.0f, 1.0f, 0.0f);
    const Vec3 blue(0.0f, 0.0f, 1.0f);
    const auto greenShare = [&](float roughness) {
        AmbientFrame ambient(red, green, blue, 2000.0f, Vec3(0.0f, 0.0f, 3.0f));
        const std::map<std::string, std::vector<float>> metal{{"metallic", {1.0f}}, {"roughness", {roughness}}};
        ambient.addCube(ambient.materials.add(ambient.frame, Vec4(1.0f), MaterialBlend::Opaque, metal));
        const Vec3 color = ambient.center(*gl->renderer);
        REQUIRE(color.r + color.g + color.b > 0.0f);

        return color.g / (color.r + color.g + color.b);
    };
    const float smooth = greenShare(0.05f);
    const float rough = greenShare(1.0f);
    CHECK(smooth > 0.8f);
    CHECK(rough < smooth * 0.8f);
}

TEST_CASE("OpenGL: a depth-only pass into part of a shadow map is read raw and with comparison")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    rhi::Device& device = gl->renderer->device();
    // Треугольник на весь экран на глубине 0.5.
    const std::string vertex = "#version 450\n"
                               "void main() {\n"
                               "    vec2 uv = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);\n"
                               "    gl_Position = vec4(uv * 2.0 - 1.0, 0.5, 1.0);\n"
                               "}\n";
    const std::string depthOnly = "#version 450\nvoid main() {}\n";
    // Красный - сравнение с 0.75 (свет доходит, если 0.75 не дальше
    // записанного), зелёный - сама глубина.
    const std::string
        read = "#version 450\n"
               "layout(set = 2, binding = 1) uniform sampler2DShadow shadowMap;\n"
               "layout(set = 2, binding = 2) uniform sampler2D depthMap;\n"
               "layout(location = 0) out vec4 fragColor;\n"
               "void main() {\n"
               "    vec2 uv = gl_FragCoord.xy / 64.0;\n"
               "    fragColor = vec4(texture(shadowMap, vec3(uv, 0.75)), texture(depthMap, uv).r, 0.0, 1.0);\n"
               "}\n";
    ShaderCompiler compiler([&](const std::string& path) -> std::optional<std::string> {
        if (path == "test/plane.vert") {
            return vertex;
        }
        if (path == "test/depth.frag") {
            return depthOnly;
        }

        return path == "test/read.frag" ? std::optional(read) : std::nullopt;
    });
    auto depthShader = device.createShader(buildBuiltinShader(
        compiler,
        {.name = "depth", .vertexPath = "test/plane.vert", .fragmentPath = "test/depth.frag"}
    ));
    auto readShader = device.createShader(buildBuiltinShader(
        compiler,
        {.name = "read", .vertexPath = engineShaderPath("fullscreen.vert"), .fragmentPath = "test/read.frag"}
    ));
    REQUIRE(readShader->findBinding({2, 1}));
    CHECK(readShader->findBinding({2, 1})->dimension == rhi::TextureDimension::Shadow2D);

    auto shadowMap = device.createTexture({
        .width = kSize,
        .height = kSize,
        .format = rhi::Format::Depth32Float,
        .usage = rhi::kDepthTarget | rhi::kSampled,
    });
    auto color = device.createTexture({.width = kSize, .height = kSize, .usage = rhi::kColorTarget | rhi::kSampled});
    auto depthPipeline = device.createPipeline({
        .shader = depthShader.get(),
        .depthBias = {.constant = 1.0f, .slope = 1.0f},
        .cull = rhi::CullMode::None,
        .colorFormat = rhi::Format::None,
        .depthFormat = rhi::Format::Depth32Float,
    });
    auto readPipeline = device.createPipeline({
        .shader = readShader.get(),
        .depthTest = false,
        .depthWrite = false,
        .cull = rhi::CullMode::None,
        .depthFormat = rhi::Format::None,
    });
    auto compare = device.createSampler(
        {.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false, .compare = true}
    );
    auto raw = device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false});

    rhi::CommandList& commands = device.commands();
    commands.transition(*shadowMap, rhi::ResourceState::DepthTarget);
    commands.beginRenderPass({.depth = shadowMap.get()});
    // Только правая половина: левая остаётся очищенной в 1.
    commands.setViewport({.x = kSize / 2, .y = 0, .width = kSize / 2, .height = kSize});
    commands.bindPipeline(*depthPipeline);
    commands.draw(3);
    commands.endRenderPass();

    commands.transition(*shadowMap, rhi::ResourceState::ShaderRead);
    commands.transition(*color, rhi::ResourceState::ColorTarget);
    commands.beginRenderPass({.color = color.get()});
    commands.bindPipeline(*readPipeline);
    commands.setTexture(2, 1, *shadowMap, *compare);
    commands.setTexture(2, 2, *shadowMap, *raw);
    commands.draw(3);
    commands.endRenderPass();

    const std::vector<std::byte> pixels = device.readPixels(*color);
    const auto left = pixelAt(pixels, kSize / 4, kSize / 2, kSize);
    const auto right = pixelAt(pixels, kSize * 3 / 4, kSize / 2, kSize);
    CHECK(left[0] == 255);
    CHECK(left[1] == 255);
    CHECK(right[0] == 0);
    // 0.5 и чуть дальше от смещения глубины.
    CHECK(right[1] == doctest::Approx(128).epsilon(0.02));
}

namespace {

// Сцена теней: белая плоскость 20 x 20 м с верхом на y = 0 и коробки над
// ней. Камера смотрит сверху вниз, коробки лежат на слое, которого она не
// рисует: в кадре только плоскость и тени на ней, а проход теней коробки
// рисует (слои видов к нему не относятся).
struct ShadowScene {
    static constexpr int kTargetSize = 256;
    static constexpr int kHiddenLayer = 1;
    static constexpr float kLux = 1000.0f;

    MeshData cube = makeCube();
    test::TestMaterials materials;
    FrameData frame;
    std::size_t white = 0;

    ShadowScene()
    {
        const Vec3 eye(0.0f, 10.0f, 0.0f);
        frame.views.push_back({
            .camera =
                {
                    .view = glm::lookAt(eye, Vec3(0.0f), Vec3(0.0f, 0.0f, -1.0f)),
                    .projection = math::perspective(glm::radians(40.0f), 1.0f, 0.1f, 100.0f),
                    .position = eye,
                },
            .mask = LayerMask{1} << 0,
            // Белая освещённая плоскость - около 0.5.
            .exposure = {.factor = 0.5f * glm::pi<float>() / kLux},
        });
        white = materials.add(frame, Vec4(1.0f), MaterialBlend::Opaque, kRough);
        add(Vec3(0.0f, -0.05f, 0.0f), Vec3(20.0f, 0.1f, 20.0f), 0);
    }

    DrawItem& add(const Vec3& center, const Vec3& size, int layer = kHiddenLayer)
    {
        const Mat4 world = glm::scale(glm::translate(Mat4(1.0f), center), size);
        frame.drawItems.push_back({
            .mesh = &cube,
            .meshId = 1,
            .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
            .world = world,
            .bounds = transformBounds(cube.bounds, world),
            .material = white,
            .layer = layer,
        });

        return frame.drawItems.back();
    }

    DrawItem& plane()
    {
        return frame.drawItems.front();
    }

    // Пиксели кадра сверху вниз.
    std::vector<std::byte> render(Renderer& renderer)
    {
        auto target = renderer.createRenderTarget(kTargetSize, kTargetSize);
        renderer.render(frame, *target);

        return renderer.device().readPixels(target->color());
    }

    // Линейная яркость точки плоскости (x, 0, z) в кадре pixels.
    float at(const std::vector<std::byte>& pixels, float x, float z) const
    {
        const CameraData& camera = frame.views.front().camera;
        const Vec4 clip = camera.projection * camera.view * Vec4(x, 0.0f, z, 1.0f);
        const Vec2 ndc = Vec2(clip) / clip.w;
        const int column = static_cast<int>((ndc.x * 0.5f + 0.5f) * kTargetSize);
        const int row = static_cast<int>((0.5f - ndc.y * 0.5f) * kTargetSize);

        return linearOf(pixelAt(pixels, column, row, kTargetSize)[0]);
    }

    // Ширина перехода от тени к свету в метрах вдоль x от from до to на
    // z = 0: между 10 и 90 процентами разницы между тенью и светом.
    float penumbra(const std::vector<std::byte>& pixels, float from, float to) const
    {
        constexpr int kSteps = 400;
        const float shadow = at(pixels, from, 0.0f);
        const float lit = at(pixels, to, 0.0f);
        float start = to;
        float end = to;
        bool started = false;
        for (int i = 0; i <= kSteps; ++i) {
            const float x = glm::mix(from, to, static_cast<float>(i) / kSteps);
            const float share = (at(pixels, x, 0.0f) - shadow) / (lit - shadow);
            if (!started && share > 0.1f) {
                start = x;
                started = true;
            }
            if (share > 0.9f) {
                end = x;
                break;
            }
        }

        return std::abs(end - start);
    }
};

// Солнце в ShadowScene::kLux, светит вдоль direction.
LightData shadowSun(const Vec3& direction, ShadowMode mode, float angularDiameterDegrees = 0.53f)
{
    return {
        .kind = LightKind::Directional,
        .direction = glm::normalize(direction),
        .color = Vec3(ShadowScene::kLux),
        .sun = true,
        .shadows = mode,
        .shadowBias = 0.5f,
        .shadowNormalBias = 1.0f,
        .sourceSize = glm::radians(angularDiameterDegrees) * 0.5f,
    };
}

} // namespace

TEST_CASE("OpenGL: a box above a plane shades it, not without castShadows or receiveShadows")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Солнце сверху и сбоку: тень коробки над началом координат падает на x = -2.
    ShadowScene scene;
    scene.frame.lights = {shadowSun(Vec3(-1.0f, -1.0f, 0.0f), ShadowMode::Hard)};
    DrawItem& box = scene.add(Vec3(0.0f, 2.0f, 0.0f), Vec3(1.0f));

    auto pixels = scene.render(*gl->renderer);
    const float lit = scene.at(pixels, 2.0f, 0.0f);
    CHECK(lit > 0.2f);
    CHECK(scene.at(pixels, -2.0f, 0.0f) < lit * 0.1f);
    // Под самой коробкой света нет только там, куда падает тень.
    CHECK(scene.at(pixels, 0.0f, 0.0f) == doctest::Approx(lit).epsilon(0.05));

    box.castShadows = false;
    pixels = scene.render(*gl->renderer);
    CHECK(scene.at(pixels, -2.0f, 0.0f) == doctest::Approx(lit).epsilon(0.05));

    box.castShadows = true;
    scene.plane().receiveShadows = false;
    pixels = scene.render(*gl->renderer);
    CHECK(scene.at(pixels, -2.0f, 0.0f) == doctest::Approx(lit).epsilon(0.05));

    // Половинная сила - половина света в тени.
    scene.plane().receiveShadows = true;
    scene.frame.lights.front().shadowStrength = 0.5f;
    pixels = scene.render(*gl->renderer);
    CHECK(scene.at(pixels, -2.0f, 0.0f) == doctest::Approx(lit * 0.5f).epsilon(0.1));

    // Тени выключены в настройках - теней нет.
    scene.frame.lights.front().shadowStrength = 1.0f;
    scene.frame.shadows.enabled = false;
    pixels = scene.render(*gl->renderer);
    CHECK(scene.at(pixels, -2.0f, 0.0f) == doctest::Approx(lit).epsilon(0.05));
}

TEST_CASE("OpenGL: a skinned box bends with its bone, and its shadow too")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Левая половина коробки на кости 0 (на месте), правая - на кости 1,
    // сдвинутой на 3 м по +Z: сверху видна скошенная коробка.
    ShadowScene scene;
    MeshData box = makeCube();
    box.skin.resize(box.vertices.size());
    for (std::size_t i = 0; i < box.vertices.size(); ++i) {
        box.skin[i].joints = Vec4(box.vertices[i].position.x > 0.0f ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f);
    }
    scene.frame.skinMatrices = {Mat4(1.0f), glm::translate(Mat4(1.0f), Vec3(0.0f, 0.0f, 3.0f))};
    const std::size_t red = scene.materials
                                .add(scene.frame, Vec4(1.0f, 0.0f, 0.0f, 1.0f), MaterialBlend::Opaque, kRough);
    const Mat4 world = glm::translate(Mat4(1.0f), Vec3(0.0f, 1.0f, 0.0f));
    scene.frame.drawItems.push_back({
        .mesh = &box,
        .meshId = 2,
        .indexCount = static_cast<std::uint32_t>(box.indices.size()),
        .world = world,
        .bounds = {Vec3(-1.0f, 0.0f, -1.0f), Vec3(1.0f, 2.0f, 4.0f)},
        .material = red,
        .layer = 0,
        .skinOffset = 0,
        .skinCount = 2,
    });
    // Солнце сбоку: тень того, что на высоте 1, ложится на 1 м левее.
    scene.frame.lights = {shadowSun(Vec3(-1.0f, -1.0f, 0.0f), ShadowMode::Hard)};
    const auto pixels = scene.render(*gl->renderer);

    const auto colorAt = [&](float x, float y, float z) {
        const CameraData& camera = scene.frame.views.front().camera;
        const Vec4 clip = camera.projection * camera.view * Vec4(x, y, z, 1.0f);
        const Vec2 ndc = Vec2(clip) / clip.w;
        const int column = static_cast<int>((ndc.x * 0.5f + 0.5f) * ShadowScene::kTargetSize);
        const int row = static_cast<int>((0.5f - ndc.y * 0.5f) * ShadowScene::kTargetSize);

        return pixelAt(pixels, column, row, ShadowScene::kTargetSize);
    };
    const auto isRed = [](const Pixel& pixel) {
        return pixel[0] > 2 * pixel[1] + 10 && pixel[0] > 2 * pixel[2] + 10;
    };
    // Левый край на месте, правый ушёл вперёд вместе с костью.
    CHECK(isRed(colorAt(-0.45f, 1.5f, 0.0f)));
    CHECK_FALSE(isRed(colorAt(0.45f, 1.5f, 0.0f)));
    CHECK(isRed(colorAt(0.45f, 1.5f, 2.85f)));
    // Тень правого края - тоже впереди: её отбрасывает меш по костям.
    const float lit = scene.at(pixels, 3.0f, 0.0f);
    CHECK(scene.at(pixels, -0.6f, 2.85f) < lit * 0.5f);
    CHECK(scene.at(pixels, -0.6f, -0.4f) > lit * 0.5f);
}

namespace {

// Экземпляры куба сеткой side x side с шагом step на плоскости y = height
// сцены теней, кубы со стороной size; оттенок у каждого tint.
std::vector<MeshInstance> cubeGrid(int side, float step, float size, float height, const Vec3& tint)
{
    std::vector<MeshInstance> instances;
    const float start = -0.5f * step * static_cast<float>(side - 1);
    for (int z = 0; z < side; ++z) {
        for (int x = 0; x < side; ++x) {
            const Vec3 at(start + step * static_cast<float>(x), height, start + step * static_cast<float>(z));
            instances.push_back(meshInstance(glm::scale(glm::translate(Mat4(1.0f), at), Vec3(size)), tint));
        }
    }

    return instances;
}

// Элемент сцены теней: куб экземплярами instances в осях мира.
DrawItem& addInstanced(ShadowScene& scene, const std::vector<MeshInstance>& instances, std::uint64_t id)
{
    Bounds bounds{Vec3(std::numeric_limits<float>::max()), Vec3(std::numeric_limits<float>::lowest())};
    for (const MeshInstance& instance : instances) {
        const Mat4 matrix = glm::transpose(
            Mat4(instance.rows[0], instance.rows[1], instance.rows[2], Vec4(0, 0, 0, 1))
        );
        const Bounds each = transformBounds(scene.cube.bounds, matrix);
        bounds.min = glm::min(bounds.min, each.min);
        bounds.max = glm::max(bounds.max, each.max);
    }
    DrawItem& item = scene.add(Vec3(0.0f), Vec3(1.0f), 0);
    item.world = Mat4(1.0f);
    item.bounds = bounds;
    item.instances = &instances;
    item.instancesId = id;
    item.instancesRevision = 1;

    return item;
}

Vec3 colourAt(const ShadowScene& scene, const std::vector<std::byte>& pixels, const Vec3& point)
{
    const CameraData& camera = scene.frame.views.front().camera;
    const Vec4 clip = camera.projection * camera.view * Vec4(point, 1.0f);
    const Vec2 ndc = Vec2(clip) / clip.w;
    const int column = static_cast<int>((ndc.x * 0.5f + 0.5f) * ShadowScene::kTargetSize);
    const int row = static_cast<int>((0.5f - ndc.y * 0.5f) * ShadowScene::kTargetSize);
    const Pixel pixel = pixelAt(pixels, column, row, ShadowScene::kTargetSize);

    return {linearOf(pixel[0]), linearOf(pixel[1]), linearOf(pixel[2])};
}

} // namespace

TEST_CASE("OpenGL: 100 instances of a cube stand at their places, each with its own tint")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Сетка 10 x 10 кубов по 0.3 м через 0.6 м; все красные, первый синий.
    constexpr int kSide = 10;
    constexpr float kStep = 0.6f;
    ShadowScene scene;
    scene.frame.lights = {shadowSun(Vec3(0.0f, -1.0f, 0.0f), ShadowMode::None)};
    std::vector<MeshInstance> instances = cubeGrid(kSide, kStep, 0.3f, 0.15f, Vec3(1.0f, 0.0f, 0.0f));
    instances.front().tint = Vec4(0.0f, 0.0f, 1.0f, 1.0f);
    addInstanced(scene, instances, 77);
    const std::uint64_t uploads = gl->renderer->context().meshes.instanceUploads();
    const auto pixels = scene.render(*gl->renderer);

    const float start = -0.5f * kStep * static_cast<float>(kSide - 1);
    int red = 0;
    for (int z = 0; z < kSide; ++z) {
        for (int x = 0; x < kSide; ++x) {
            const Vec3 top(start + kStep * static_cast<float>(x), 0.3f, start + kStep * static_cast<float>(z));
            const Vec3 colour = colourAt(scene, pixels, top);
            if (x == 0 && z == 0) {
                CHECK(colour.b > 4.0f * colour.r);
                continue;
            }
            red += colour.r > 4.0f * colour.g && colour.r > 4.0f * colour.b ? 1 : 0;
            // Между кубами - белая плоскость.
            const Vec3 gap = colourAt(scene, pixels, top + Vec3(0.5f * kStep, -0.3f, 0.0f));
            CHECK(gap.g == doctest::Approx(gap.r).epsilon(0.1));
        }
    }
    CHECK(red == kSide * kSide - 1);
    CHECK(gl->renderer->context().meshes.instanceUploads() == uploads + 1);

    // Тот же список той же ревизии больше не грузится, новая ревизия - грузится.
    scene.render(*gl->renderer);
    CHECK(gl->renderer->context().meshes.instanceUploads() == uploads + 1);
    ++scene.frame.drawItems.back().instancesRevision;
    scene.render(*gl->renderer);
    CHECK(gl->renderer->context().meshes.instanceUploads() == uploads + 2);
}

TEST_CASE("OpenGL: identical cubes draw as one instanced call, the picture is the same as one call per cube")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Сетка целиком в кадре.
    constexpr int kSide = 10;
    constexpr float kStep = 0.6f;
    constexpr float kSize = 0.3f;
    // Разница одного канала из 255: округление другого порядка вычислений.
    constexpr int kTolerance = 2;
    ShadowScene scene;
    scene.frame.lights = {shadowSun(glm::normalize(Vec3(0.3f, -1.0f, 0.2f)), ShadowMode::Hard)};
    const float start = -0.5f * kStep * static_cast<float>(kSide - 1);
    for (int z = 0; z < kSide; ++z) {
        for (int x = 0; x < kSide; ++x) {
            scene.add(
                Vec3(start + kStep * static_cast<float>(x), 0.5f * kSize, start + kStep * static_cast<float>(z)),
                Vec3(kSize),
                0
            );
        }
    }
    Renderer& renderer = *gl->renderer;
    FrameSample discarded;
    renderer.collectStats(discarded);
    const auto grouped = scene.render(renderer);
    FrameSample groupedSample;
    renderer.collectStats(groupedSample);

    // У каждого своя пустая замена: группы не собираются.
    for (DrawItem& item : scene.frame.drawItems) {
        item.overrides = scene.frame.overrides.size();
        scene.frame.overrides.emplace_back();
    }
    const auto separate = scene.render(renderer);
    FrameSample separateSample;
    renderer.collectStats(separateSample);

    // Предпроход и основной проход: вызов на всех вместо вызова на куб и
    // плоскость; остальные проходы - считанные вызовы.
    constexpr std::uint32_t kItems = kSide * kSide + 1;
    CHECK(groupedSample.objectsDrawn == kItems);
    CHECK(groupedSample.drawCalls < kSide);
    CHECK(separateSample.drawCalls >= 2 * kItems);
    REQUIRE(grouped.size() == separate.size());
    int worst = 0;
    for (std::size_t i = 0; i < grouped.size(); ++i) {
        worst = std::max(worst, std::abs(std::to_integer<int>(grouped[i]) - std::to_integer<int>(separate[i])));
    }
    CHECK(worst <= kTolerance);
}

// Покрытый прямоугольник кадра (x, y) атласа цвета импостера: ширина и высота
// в пикселях; цвет и нормаль - в его середине.
struct ImpostorFrameView {
    int width = 0;
    int height = 0;
    std::array<std::uint8_t, 4> color{};
    std::array<std::uint8_t, 4> normalDepth{};
};

ImpostorFrameView impostorFrame(const ImpostorBake& bake, int x, int y)
{
    const int size = bake.data.frameSize;
    const int side = bake.data.frames * size;
    const auto& color = bake.atlases[static_cast<std::size_t>(ImpostorChannel::Color)].pixels;
    const auto& normal = bake.atlases[static_cast<std::size_t>(ImpostorChannel::NormalDepth)].pixels;
    int left = size;
    int right = -1;
    int top = size;
    int bottom = -1;
    for (int row = 0; row < size; ++row) {
        for (int column = 0; column < size; ++column) {
            const std::size_t pixel = static_cast<std::size_t>((y * size + row) * side + x * size + column) * 4;
            if (color[pixel + 3] > 127) {
                left = std::min(left, column);
                right = std::max(right, column);
                top = std::min(top, row);
                bottom = std::max(bottom, row);
            }
        }
    }
    ImpostorFrameView view{.width = right - left + 1, .height = bottom - top + 1};
    const std::size_t middle = static_cast<std::size_t>((y * size + size / 2) * side + x * size + size / 2) * 4;
    std::copy_n(color.begin() + static_cast<std::ptrdiff_t>(middle), 4, view.color.begin());
    std::copy_n(normal.begin() + static_cast<std::ptrdiff_t>(middle), 4, view.normalDepth.begin());

    return view;
}

TEST_CASE("OpenGL: an impostor bake sees the model from the side in side frames and from above in the top frame")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Коробка 1 x 3 x 1: сбоку - высокая, сверху - квадрат.
    MeshData box = makeCube();
    for (Vertex& vertex : box.vertices) {
        vertex.position.y *= 3.0f;
    }
    box.bounds.min.y *= 3.0f;
    box.bounds.max.y *= 3.0f;
    ResourceCache cache;
    const ResourceId red = cache.addRuntime(MaterialData{.values = {{"baseColor", {1.0f, 0.0f, 0.0f, 1.0f}}}});
    // Пять кадров по стороне полусферы: середина (2, 2) - взгляд сверху,
    // край (4, 4) - сбоку по +X.
    constexpr int kFrames = 5;
    ImpostorBaker baker(gl->renderer->context());
    const auto bake = baker.bake(
        {
            .mesh = &box,
            .meshId = 910001,
            .meshRevision = 1,
            .materials = {red},
            .settings = {.frames = kFrames, .frameSize = 32, .hemisphere = true},
        },
        cache
    );
    REQUIRE(bake);
    CHECK(bake->data.frames == kFrames);
    CHECK(bake->atlases[static_cast<std::size_t>(ImpostorChannel::Emission)].pixels.empty());

    const ImpostorFrameView side = impostorFrame(*bake, kFrames - 1, kFrames - 1);
    const ImpostorFrameView top = impostorFrame(*bake, kFrames / 2, kFrames / 2);
    CHECK(side.height > 2 * side.width);
    CHECK(std::abs(top.height - top.width) <= 2);
    // Красный в sRGB; нормаль видимой грани - на зрителя: сбоку +X, сверху +Y.
    CHECK(side.color[0] > 200);
    CHECK(side.color[1] < 30);
    CHECK(side.normalDepth[0] > 230);
    CHECK(top.normalDepth[1] > 230);
    // Глубина передней грани - ближе середины сферы.
    CHECK(side.normalDepth[3] < 128);

    // Светящийся материал получает атлас свечения, и файл из запечённого читается.
    const ResourceId glowing = cache.addRuntime(MaterialData{.values = {{"emissionIntensity", {100.0f}}}});
    const auto glow = baker.bake({.mesh = &box, .meshId = 910001, .meshRevision = 1, .materials = {glowing}}, cache);
    REQUIRE(glow);
    CHECK_FALSE(glow->atlases[static_cast<std::size_t>(ImpostorChannel::Emission)].pixels.empty());
}

// Импостер меша: запечён, записан в файл и прочитан, как в проекте; атласы и
// материал - ресурсами cache. Отдаёт ID материала импостера.
ResourceId loadedImpostor(
    Renderer& renderer,
    ResourceCache& cache,
    const MeshData& mesh,
    ResourceId meshId,
    std::vector<ResourceId> materials,
    const ImpostorSettings& settings
)
{
    ImpostorBaker baker(renderer.context());
    auto bake = baker.bake(
        {.mesh = &mesh, .meshId = meshId, .meshRevision = 1, .materials = std::move(materials), .settings = settings},
        cache
    );
    REQUIRE(bake);
    const auto bytes = impostorFileBytes({{"mesh:Test", std::move(*bake)}});
    REQUIRE(bytes);
    LoadResult loaded = ImpostorLoader{}.load({
        .file = "test.glb.yimpostor",
        .bytes = {reinterpret_cast<const char*>(bytes->data()), bytes->size()},
    });
    REQUIRE(loaded.error.empty());
    std::map<std::string, ResourceId> ids;
    for (const LoadedResource& resource : loaded.resources) {
        if (resource.kind == TextureData::kResourceKind) {
            ids[resource.key] = cache.addRuntime(*static_cast<const TextureData*>(resource.data.get()));
        }
    }
    for (const LoadedResource& resource : loaded.resources) {
        if (resource.kind == MaterialData::kResourceKind) {
            MaterialData material = *static_cast<const MaterialData*>(resource.data.get());
            for (const NestedLink& link : resource.links) {
                material.textures[link.field] = ids.at(link.key);
            }

            return cache.addRuntime(std::move(material));
        }
    }
    FAIL("the impostor file has no material");

    return 0;
}

// Сцена импостера: плоскость, солнце и в начале координат либо меш, либо
// квадрат импостера на его месте.
struct ImpostorScene {
    ShadowScene scene;
    ResourceCache cache;
    MeshData model;
    MeshData quad = makePlane();
    ResourceId modelMaterial = 0;
    ResourceId impostorMaterial = 0;

    void place(const Vec3& eye, const Vec3& target)
    {
        scene.frame.views.front().camera.view = glm::lookAt(eye, target, Vec3(0.0f, 1.0f, 0.0f));
        scene.frame.views.front().camera.position = eye;
    }

    // Пиксели кадра с мешем (impostor = false) или с импостером.
    std::vector<std::byte> render(Renderer& renderer, bool impostor)
    {
        FrameData& frame = scene.frame;
        frame.drawItems.resize(1);
        frame.materials.resize(1);
        FrameMaterials materials(cache, frame);
        const Mat4 world(1.0f);
        DrawItem item{
            .mesh = impostor ? &quad : &model,
            .meshId = impostor ? ResourceId{910012} : ResourceId{910011},
            .meshRevision = 1,
            .indexCount = static_cast<std::uint32_t>((impostor ? quad : model).indices.size()),
            .world = world,
            .bounds = transformBounds(model.bounds, world),
            .material = materials.surface(impostor ? impostorMaterial : modelMaterial),
        };
        frame.drawItems.push_back(item);

        return scene.render(renderer);
    }
};

// Доля пикселей, которые закрывает один из масков, а не оба, и средний цвет
// там, где закрывают оба.
struct MaskCompare {
    float mismatch = 0.0f;
    Vec3 meanA{0.0f};
    Vec3 meanB{0.0f};
};

bool reddish(const std::vector<std::byte>& pixels, int x, int y)
{
    const Pixel pixel = pixelAt(pixels, x, y, ShadowScene::kTargetSize);

    return pixel[0] > 2 * pixel[1] + 10;
}

MaskCompare compareMasks(const std::vector<std::byte>& a, const std::vector<std::byte>& b)
{
    int either = 0;
    int both = 0;
    MaskCompare result;
    for (int y = 0; y < ShadowScene::kTargetSize; ++y) {
        for (int x = 0; x < ShadowScene::kTargetSize; ++x) {
            const bool inA = reddish(a, x, y);
            const bool inB = reddish(b, x, y);
            either += inA || inB ? 1 : 0;
            if (inA && inB) {
                ++both;
                const Pixel pa = pixelAt(a, x, y, ShadowScene::kTargetSize);
                const Pixel pb = pixelAt(b, x, y, ShadowScene::kTargetSize);
                result.meanA += Vec3(linearOf(pa[0]), linearOf(pa[1]), linearOf(pa[2]));
                result.meanB += Vec3(linearOf(pb[0]), linearOf(pb[1]), linearOf(pb[2]));
            }
        }
    }
    result.mismatch = either > 0 ? 1.0f - static_cast<float>(both) / static_cast<float>(either) : 1.0f;
    if (both > 0) {
        result.meanA /= static_cast<float>(both);
        result.meanB /= static_cast<float>(both);
    }

    return result;
}

TEST_CASE("OpenGL: an impostor in place of the model matches its silhouette and brightness")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    ImpostorScene impostor;
    impostor.scene.frame.lights = {shadowSun(Vec3(-0.3f, -1.0f, -0.5f), ShadowMode::None)};
    // Коробка 1 x 3 x 1, повёрнутая, чтобы сбоку было видно две грани.
    impostor.model = makeCube();
    const auto turn = [](float x, float z) {
        constexpr float kAngle = 0.4f;
        return Vec2(x * std::cos(kAngle) - z * std::sin(kAngle), x * std::sin(kAngle) + z * std::cos(kAngle));
    };
    for (Vertex& vertex : impostor.model.vertices) {
        vertex.position.y = vertex.position.y * 3.0f + 1.5f;
        const Vec2 turned = turn(vertex.position.x, vertex.position.z);
        vertex.position.x = turned.x;
        vertex.position.z = turned.y;
        const Vec2 normal = turn(vertex.normal.x, vertex.normal.z);
        vertex.normal.x = normal.x;
        vertex.normal.z = normal.y;
    }
    impostor.model.bounds = {Vec3(-0.75f, 0.0f, -0.75f), Vec3(0.75f, 3.0f, 0.75f)};
    impostor.modelMaterial = impostor.cache.addRuntime(
        MaterialData{.values = {{"baseColor", {0.8f, 0.1f, 0.1f, 1.0f}}}}
    );
    impostor.impostorMaterial = loadedImpostor(
        *gl->renderer,
        impostor.cache,
        impostor.model,
        910011,
        {impostor.modelMaterial},
        {.frames = 16, .frameSize = 64, .hemisphere = true}
    );

    // С нескольких сторон, и между кадрами: силуэт и цвет те же с допуском.
    for (const Vec3& eye : {Vec3(7.0f, 2.5f, 1.0f), Vec3(-3.0f, 5.0f, 6.0f), Vec3(2.0f, 8.0f, -3.0f)}) {
        CAPTURE(eye);
        impostor.place(eye, Vec3(0.0f, 1.5f, 0.0f));
        const auto model = impostor.render(*gl->renderer, false);
        const auto quad = impostor.render(*gl->renderer, true);
        const MaskCompare compared = compareMasks(model, quad);
        CHECK(compared.mismatch < 0.2f);
        CHECK(compared.meanB.r == doctest::Approx(compared.meanA.r).epsilon(0.2));
    }
}

TEST_CASE("OpenGL: turning around an impostor blends frames without jumps and it casts a shadow like the model")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    ImpostorScene impostor;
    impostor.scene.frame.lights = {shadowSun(Vec3(-1.0f, -1.0f, 0.0f), ShadowMode::Hard)};
    impostor.model = makeSphere();
    for (Vertex& vertex : impostor.model.vertices) {
        vertex.position = vertex.position * 2.0f + Vec3(0.0f, 1.5f, 0.0f);
    }
    impostor.model.bounds = {Vec3(-1.0f, 0.5f, -1.0f), Vec3(1.0f, 2.5f, 1.0f)};
    impostor.modelMaterial = impostor.cache.addRuntime(
        MaterialData{.values = {{"baseColor", {0.8f, 0.1f, 0.1f, 1.0f}}}}
    );
    impostor.impostorMaterial = loadedImpostor(
        *gl->renderer,
        impostor.cache,
        impostor.model,
        910021,
        {impostor.modelMaterial},
        {.frames = 12, .frameSize = 48, .hemisphere = true}
    );

    // Шар со всех сторон одинаков: средний цвет импостера при обходе почти
    // не меняется, соседние шаги - без скачка.
    std::optional<float> previous;
    for (int step = 0; step <= 30; ++step) {
        const float angle = glm::radians(3.0f * static_cast<float>(step));
        impostor.place(Vec3(std::cos(angle) * 8.0f, 3.0f, std::sin(angle) * 8.0f), Vec3(0.0f, 1.5f, 0.0f));
        const auto quad = impostor.render(*gl->renderer, true);
        const MaskCompare self = compareMasks(quad, quad);
        if (previous) {
            CHECK(std::abs(self.meanA.r - *previous) < 0.05f * *previous + 0.01f);
        }
        previous = self.meanA.r;
    }

    // Сверху: тень импостера на плоскости - там же, где тень шара.
    impostor.place(Vec3(0.0f, 10.0f, 0.001f), Vec3(0.0f));
    const auto model = impostor.render(*gl->renderer, false);
    const auto quad = impostor.render(*gl->renderer, true);
    // Солнце светит к -X и вниз: тень шара - около x = -1.5.
    const Vec3 shadowed(-1.5f, 0.0f, 0.0f);
    const Vec3 lit(-3.0f, 0.0f, 3.0f);
    CHECK(colourAt(impostor.scene, model, shadowed).g < 0.5f * colourAt(impostor.scene, model, lit).g);
    CHECK(colourAt(impostor.scene, quad, shadowed).g < 0.5f * colourAt(impostor.scene, quad, lit).g);
}

TEST_CASE(
    "OpenGL: the editor bakes impostors of a model with the setting, again when it changes, and drops them without it"
)
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    using namespace yqlora::editor;
    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    EditorSession session{services, serializer, gameModule};
    std::string error;
    const auto created = createProject(test::freshDirectory("impostor_baking"), "Game", serializer, error);
    REQUIRE(created);
    const fs::path directory = created->directory();
    // Пирамида: видна со всех сторон.
    const auto writeModel = [&](float height) {
        test::GltfBuilder gltf;
        const int positions = gltf.positions({-1, 0, -1, 1, 0, -1, 1, 0, 1, -1, 0, 1, 0, height, 0});
        const int indices = gltf.accessor(
            gltf.view(std::vector<std::uint16_t>{0, 4, 1, 1, 4, 2, 2, 4, 3, 3, 4, 0}),
            0,
            5123,
            12,
            "SCALAR"
        );
        gltf.json["meshes"] = {
            {{"name", "Tree"}, {"primitives", {{{"attributes", {{"POSITION", positions}}}, {"indices", indices}}}}}
        };
        gltf.json["nodes"] = {{{"name", "Tree"}, {"mesh", 0}}};
        gltf.writeGltf(directory / "tree.gltf");
    };
    writeModel(2.0f);
    REQUIRE(session.open(*Project::open(directory, registry)));
    ResourceDatabase& database = session.project()->resources();
    const ResourceId model = database.id("tree.gltf");
    REQUIRE(model != 0);
    ImpostorBaking& baking = session.impostorBaking();
    // Кадров редактора, пока импостеры модели не запекутся.
    const auto bake = [&] {
        for (int frame = 0; frame < 64; ++frame) {
            baking.update(*gl->renderer);
        }
        CHECK_FALSE(baking.baking(model));
    };
    const auto setImpostor = [&](std::optional<ImpostorSettings> settings) {
        const auto inspection = inspectModel(session, model);
        REQUIRE(inspection);
        ModelImport import = inspection->import;
        import.impostor = settings;
        REQUIRE(applyModelImport(session, model, import));
    };
    const fs::path file = "tree.gltf.yimpostor";
    const auto impostors = [&]() -> const ImpostorSetData* {
        const ResourceId id = database.id(file);

        return id != 0 ? session.resources().get<ImpostorSetData>(id).data : nullptr;
    };

    // Без настройки ничего не печётся.
    bake();
    CHECK_FALSE(fs::exists(directory / file));

    setImpostor(ImpostorSettings{.frames = 4, .frameSize = 16});
    bake();
    REQUIRE(fs::exists(directory / file));
    const ImpostorSetData* set = impostors();
    REQUIRE(set);
    REQUIRE(set->meshes.size() == 1);
    const std::uint64_t first = set->source;
    const auto framesOf = [&] {
        const ImpostorSetData* current = impostors();
        REQUIRE(current);
        const ImpostorData* data = session.resources().get<ImpostorData>(current->meshes.begin()->second).data;
        REQUIRE(data);

        return data->frames;
    };
    CHECK(framesOf() == 4);
    // Ничего не сменилось - не перепекается.
    bake();
    CHECK(impostors()->source == first);

    // Сменились настройки - перепеклось.
    setImpostor(ImpostorSettings{.frames = 5, .frameSize = 16});
    bake();
    CHECK(framesOf() == 5);
    const std::uint64_t second = impostors()->source;
    CHECK(second != first);

    // Сменилась модель - перепеклось.
    writeModel(3.0f);
    session.resources().reloadChanged();
    baking.check(model);
    bake();
    CHECK(impostors()->source != second);

    // В Файлах импостеров не видно, а при переименовании модели они едут следом.
    ProjectFiles files(*session.project());
    const ProjectFiles::Entry root = files.scan();
    CHECK(std::ranges::none_of(root.children, [](const ProjectFiles::Entry& entry) {
        return entry.name.ends_with(".yimpostor");
    }));
    REQUIRE(files.rename("tree.gltf", "oak.gltf"));
    CHECK(fs::exists(directory / "oak.gltf.yimpostor"));
    CHECK(database.id("oak.gltf.yimpostor") != 0);
    REQUIRE(files.rename("oak.gltf", "tree.gltf"));

    // Уровень с мешем модели: в пакет игры импостеры идут вместе с моделью.
    {
        Scene level{services};
        auto& root = level.createRoot<Node3D>("Level");
        root.addComponent<MeshRenderer>().setMesh(ResourceRef{database.subresources(model).at("mesh:Tree")});
        REQUIRE(serializer.save(level, directory / "level.yscene"));
        const ResourceId levelId = database.add("level.yscene");
        session.project()->settings().get<GeneralSettings>().startupScene = {levelId};
        const PackageContents contents = collectPackageFiles(session.resources(), *session.project(), registry);
        CHECK(std::ranges::find(contents.files, database.id(file)) != contents.files.end());
    }

    // Настройку сняли - файл удаляется.
    setImpostor(std::nullopt);
    bake();
    CHECK_FALSE(fs::exists(directory / file));
    CHECK(database.id(file) == 0);
}

TEST_CASE("OpenGL: foliage instances stand where they are placed and cast shadows")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    const fs::path directory = test::freshDirectory("foliage_render");
    REQUIRE(Project::create(directory, "Game", registry));
    auto project = Project::open(directory, registry);
    REQUIRE(project);
    services.setProject(&*project);
    // Префаб - красный куб 0.6 м на корне.
    const ResourceId red = services.resources().addRuntime(
        MaterialData{.values = {{"baseColor", {1.0f, 0.0f, 0.0f, 1.0f}}}}
    );
    {
        Scene prefab{services};
        auto& root = prefab.createRoot<Node3D>("Bush");
        auto& body = root.addChild<Node3D>("Body");
        body.transform().setPosition(Vec3(0.0f, 0.3f, 0.0f));
        body.transform().setScale(Vec3(0.6f));
        auto& renderer = body.addComponent<MeshRenderer>();
        renderer.setMesh(ResourceRef{builtin::kCubeMesh});
        renderer.setMaterials({ResourceRef{red}});
        REQUIRE(writeJsonFile(directory / "bush.yprefab", nlohmann::json::parse(serializer.toJson(prefab))));
    }
    const ResourceId bush = project->resources().add("bush.yprefab");
    FoliageData data{.kinds = {{.prefab = {bush}}}};
    const std::array<Vec3, 3> places{Vec3(-2.0f, 0.0f, 0.0f), Vec3(1.0f, 0.0f, 2.0f), Vec3(2.0f, 0.0f, -2.0f)};
    for (const Vec3& place : places) {
        data.instances.push_back({.position = place});
    }
    REQUIRE(writeFoliageFile(directory / "bushes.yfoliage", data));
    Scene scene{services};
    scene.createRoot<Node3D>("Garden").addComponent<Foliage>().data = {project->resources().add("bushes.yfoliage")};
    scene.updateTransforms();

    ShadowScene shadows;
    shadows.frame.lights = {shadowSun(Vec3(-1.0f, -1.0f, 0.0f), ShadowMode::Hard)};
    FrameMaterials materials(services.resources(), shadows.frame);
    extractFoliage(scene, materials, &shadows.frame.views.front().camera, 1.0f, shadows.frame);
    const auto pixels = shadows.render(*gl->renderer);
    for (const Vec3& place : places) {
        CAPTURE(place);
        const Vec3 top = colourAt(shadows, pixels, place + Vec3(0.0f, 0.6f, 0.0f));
        CHECK(top.r > 4.0f * top.g);
        // Тень - к -X от куба (солнце светит к -X и вниз): от -0.3 до -0.9.
        const Vec3 shade = colourAt(shadows, pixels, place + Vec3(-0.6f, 0.0f, 0.0f));
        const Vec3 open = colourAt(shadows, pixels, place + Vec3(0.0f, 0.0f, 0.9f));
        CHECK(shade.g < 0.5f * open.g);
    }
}

TEST_CASE("OpenGL: a frame counts its draws and objects; GPU pass times come frames later, without waiting")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Плоскость и три куба перед камерой, четвёртый куб вне её пирамиды.
    ShadowScene scene;
    scene.frame.lights = {shadowSun(Vec3(0.0f, -1.0f, 0.0f), ShadowMode::None)};
    for (const float x : {-2.0f, 0.0f, 2.0f}) {
        scene.add(Vec3(x, 0.5f, 0.0f), Vec3(1.0f), 0);
    }
    scene.add(Vec3(0.0f, 0.5f, 50.0f), Vec3(1.0f), 0);
    Renderer& renderer = *gl->renderer;
    FrameSample discarded;
    renderer.collectStats(discarded);

    scene.render(renderer);
    FrameSample sample;
    renderer.collectStats(sample);
    CHECK(sample.objectsDrawn == 4);
    CHECK(sample.objectsCulled == 1);
    CHECK(sample.drawCalls >= 4);
    CHECK(sample.triangles >= 4 * 12);
    CHECK(sample.gpuPasses.empty());

    renderer.setGpuZones(true);
    std::vector<GpuPassTime> passes;
    for (int frame = 0; frame < 10 && passes.empty(); ++frame) {
        scene.render(renderer);
        renderer.present();
        FrameSample timed;
        renderer.collectStats(timed);
        passes = timed.gpuPasses;
    }
    REQUIRE_FALSE(passes.empty());
    for (const GpuPassTime& pass : passes) {
        CHECK_FALSE(pass.name.empty());
        CHECK(pass.milliseconds >= 0.0f);
    }
    renderer.setGpuZones(false);
}

TEST_CASE("OpenGL: two levels of detail in their fade band cover each pixel once, in colour and in shadow")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Красная плита 1.6 x 1.6 м на высоте 2 м над белой плоскостью; солнце
    // сбоку кладёт её тень на 2 м левее, где плита её не закрывает от камеры.
    ShadowScene scene;
    scene.frame.lights = {shadowSun(Vec3(-1.0f, -1.0f, 0.0f), ShadowMode::Hard)};
    const std::size_t red = scene.materials
                                .add(scene.frame, Vec4(1.0f, 0.0f, 0.0f, 1.0f), MaterialBlend::Opaque, kRough);
    DrawItem& slab = scene.add(Vec3(0.0f, 2.0f, 0.0f), Vec3(1.6f, 0.1f, 1.6f), 0);
    slab.material = red;
    // Доли красных точек плиты и тёмных точек её тени по сетке 32 x 32.
    const auto shares = [&](const std::vector<std::byte>& pixels) {
        constexpr int kGrid = 32;
        const float lit = scene.at(pixels, 2.5f, 0.0f);
        int redPoints = 0;
        int dark = 0;
        for (int z = 0; z < kGrid; ++z) {
            for (int x = 0; x < kGrid; ++x) {
                const float u = -0.7f + 1.4f * static_cast<float>(x) / static_cast<float>(kGrid - 1);
                const float v = -0.7f + 1.4f * static_cast<float>(z) / static_cast<float>(kGrid - 1);
                const Vec3 colour = colourAt(scene, pixels, Vec3(u, 2.05f, v));
                redPoints += colour.r > 4.0f * colour.g ? 1 : 0;
                dark += scene.at(pixels, u - 2.0f, v) < lit * 0.5f ? 1 : 0;
            }
        }
        constexpr float kPoints = kGrid * kGrid;

        return std::pair(static_cast<float>(redPoints) / kPoints, static_cast<float>(dark) / kPoints);
    };

    // Один уровень, проявленный на 30 %: красна и тёмна примерно треть.
    slab.lodFade = 0.3f;
    const auto [partRed, partDark] = shares(scene.render(*gl->renderer));
    CHECK(partRed == doctest::Approx(0.3f).epsilon(0.35));
    CHECK(partDark == doctest::Approx(0.3f).epsilon(0.35));

    // Второй уровень растворяется на те же 30 %: вместе - вся плита и вся тень.
    DrawItem other = scene.frame.drawItems.back();
    other.lodFade = -0.3f;
    scene.frame.drawItems.push_back(other);
    const auto [fullRed, fullDark] = shares(scene.render(*gl->renderer));
    CHECK(fullRed > 0.99f);
    CHECK(fullDark > 0.99f);
}

TEST_CASE("OpenGL: an instance casts its shadow where it stands and fades out with the distance")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Как коробка над плоскостью: экземпляр на высоте 2, тень на x = -2.
    ShadowScene scene;
    scene.frame.lights = {shadowSun(Vec3(-1.0f, -1.0f, 0.0f), ShadowMode::Hard)};
    const std::vector<MeshInstance> instances{meshInstance(glm::translate(Mat4(1.0f), Vec3(0.0f, 2.0f, 0.0f)))};
    DrawItem& item = addInstanced(scene, instances, 78);
    auto pixels = scene.render(*gl->renderer);
    const float lit = scene.at(pixels, 2.0f, 0.0f);
    CHECK(lit > 0.2f);
    CHECK(scene.at(pixels, -2.0f, 0.0f) < lit * 0.1f);

    // Камера в 8 м от экземпляра: до начала исчезания он целый, за концом -
    // нет ни его, ни тени.
    item.fade = Vec2(20.0f, 30.0f);
    pixels = scene.render(*gl->renderer);
    CHECK(scene.at(pixels, -2.0f, 0.0f) < lit * 0.1f);
    CHECK(scene.at(pixels, 0.0f, 0.0f) == doctest::Approx(lit).epsilon(0.05));
    item.fade = Vec2(3.0f, 6.0f);
    pixels = scene.render(*gl->renderer);
    CHECK(scene.at(pixels, -2.0f, 0.0f) == doctest::Approx(lit).epsilon(0.05));
    CHECK(scene.at(pixels, 0.0f, 0.0f) == doctest::Approx(lit).epsilon(0.05));
}

TEST_CASE("OpenGL: a point light casts shadows in every direction")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    ShadowScene scene;
    LightData point{
        .kind = LightKind::Point,
        .position = Vec3(0.0f, 1.0f, 0.0f),
        .color = Vec3(ShadowScene::kLux),
        .range = 50.0f,
        .shadows = ShadowMode::Hard,
        .shadowBias = 0.5f,
        .shadowNormalBias = 1.0f,
        .firstShadowTile = 0,
    };
    scene.frame.lights = {point};
    for (int face = 0; face < kPointShadowFaces; ++face) {
        scene.frame.shadowTiles.push_back({.viewProjection = shadowTileMatrix(point, face), .light = 0});
    }
    // Коробки по +X и -Z от источника: тени падают за ними, в разные грани куба.
    scene.add(Vec3(1.5f, 0.25f, 0.0f), Vec3(0.5f));
    scene.add(Vec3(0.0f, 0.25f, -1.5f), Vec3(0.5f));

    const auto pixels = scene.render(*gl->renderer);
    const float litX = scene.at(pixels, -2.5f, 0.0f);
    const float litZ = scene.at(pixels, 0.0f, 2.5f);
    CHECK(litX > 0.01f);
    CHECK(scene.at(pixels, 2.5f, 0.0f) < litX * 0.1f);
    CHECK(scene.at(pixels, 0.0f, -2.5f) < litZ * 0.1f);
}

TEST_CASE("OpenGL: a soft shadow is sharper near its caster and softer for a larger sun")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    ShadowScene scene;
    // Коробки 1 x 1 м: низкая - на 0.3 м над плоскостью, высокая - на 4 м.
    scene.add(Vec3(-2.0f, 0.8f, 0.0f), Vec3(1.0f));
    scene.add(Vec3(2.0f, 4.5f, 0.0f), Vec3(1.0f));
    const auto penumbras = [&](float angularDiameter) {
        scene.frame.lights = {shadowSun(Vec3(0.0f, -1.0f, 0.0f), ShadowMode::Soft, angularDiameter)};
        const auto pixels = scene.render(*gl->renderer);
        // От середины тени наружу.
        return std::pair(scene.penumbra(pixels, -2.0f, -1.0f), scene.penumbra(pixels, 2.0f, 3.0f));
    };
    constexpr float kLargeSun = 10.0f;
    const auto [lowLarge, highLarge] = penumbras(kLargeSun);
    const auto [lowSmall, highSmall] = penumbras(kLargeSun / 5.0f);
    // Ширина полутени - 2 tg(радиуса) * расстояние: у высокой около 0.7 м.
    CHECK(highLarge > lowLarge * 3.0f);
    CHECK(highLarge == doctest::Approx(2.0f * std::tan(glm::radians(kLargeSun * 0.5f)) * 4.0f).epsilon(0.5));
    CHECK(highLarge > highSmall * 2.0f);
}

TEST_CASE("OpenGL: a soft shadow of a low caster keeps its width beside a tall one")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Низкая коробка как в сцене выше, рядом столб 6 м в 1.1 м от её края:
    // он не затеняет её полутень, но попадает в круг поиска заслоняющих
    // (как стена рядом с ногами).
    ShadowScene scene;
    scene.add(Vec3(-2.0f, 0.8f, 0.0f), Vec3(1.0f));
    scene.frame.lights = {shadowSun(Vec3(0.0f, -1.0f, 0.0f), ShadowMode::Soft, 10.0f)};
    const auto widthAndShadow = [&] {
        const auto pixels = scene.render(*gl->renderer);

        return std::pair(scene.penumbra(pixels, -2.0f, -1.0f), scene.at(pixels, -2.0f, 0.0f));
    };
    const auto [alone, shadowAlone] = widthAndShadow();
    scene.add(Vec3(-2.0f, 3.0f, 1.15f), Vec3(4.0f, 6.0f, 0.3f));
    const auto [beside, shadowBeside] = widthAndShadow();
    CHECK(beside == doctest::Approx(alone).epsilon(0.3));
    CHECK(shadowBeside == doctest::Approx(shadowAlone).epsilon(0.1));
}

TEST_CASE("OpenGL: a soft shadow keeps its width with any cascade map size, the limit is in metres")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    ShadowScene scene;
    scene.add(Vec3(2.0f, 4.5f, 0.0f), Vec3(1.0f));
    scene.frame.lights = {shadowSun(Vec3(0.0f, -1.0f, 0.0f), ShadowMode::Soft, 10.0f)};
    const auto widthWith = [&](int cascadeSize, float maxPenumbra) {
        scene.frame.shadows.cascadeSize = cascadeSize;
        scene.frame.shadows.maxPenumbra = maxPenumbra;
        const auto pixels = scene.render(*gl->renderer);

        return scene.penumbra(pixels, 2.0f, 3.0f);
    };
    // Полутень около 0.7 м - меньше предела по умолчанию.
    const float small = widthWith(1024, ShadowSettings{}.maxPenumbra);
    const float large = widthWith(4096, ShadowSettings{}.maxPenumbra);
    CHECK(small > 0.4f);
    CHECK(large == doctest::Approx(small).epsilon(0.25));
    // Предел в 0.2 м её срезает при любом размере карты.
    CHECK(widthWith(1024, 0.2f) < small * 0.5f);
    CHECK(widthWith(4096, 0.2f) < small * 0.5f);
}

TEST_CASE("OpenGL: a soft shadow on a surface almost along the rays keeps a close caster and no stripes")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Солнце около 18 градусов над плоскостью: коробка 1 м на полу
    // отбрасывает тень на 3 м влево, до x = -1.5. Плоскость почти вдоль
    // лучей, заслоняющий рядом - как стена под крышей.
    ShadowScene scene;
    scene.add(Vec3(2.0f, 0.5f, 0.0f), Vec3(1.0f));
    scene.frame.lights = {shadowSun(Vec3(-1.0f, -0.33f, 0.0f), ShadowMode::Soft)};
    const auto pixels = scene.render(*gl->renderer);

    const float lit = scene.at(pixels, 0.0f, 2.5f);
    CHECK(lit > 0.01f);
    for (const float x : {1.2f, 0.5f, -0.5f, -1.2f}) {
        CAPTURE(x);
        CHECK(scene.at(pixels, x, 0.0f) < lit * 0.1f);
    }
    CHECK(scene.at(pixels, -2.0f, 0.0f) == doctest::Approx(lit).epsilon(0.05));
    // Освещённая плоскость ровная: широкий диск не затеняет её саму.
    for (const float x : {-3.0f, -1.0f, 1.0f, 3.0f}) {
        CAPTURE(x);
        CHECK(scene.at(pixels, x, 2.5f) == doctest::Approx(lit).epsilon(0.05));
        CHECK(scene.at(pixels, 3.0f, x) == doctest::Approx(lit).epsilon(0.05));
    }
}

TEST_CASE("OpenGL: a terrain is drawn with its holes and takes the shadow of a box")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Вместо плоскости - плоский ландшафт 16 м с углом в (-8, 0, -8) и
    // дырой 1 x 1 м вокруг (2.5, 0, 2.5); солнце как в первой сцене теней:
    // тень коробки над началом координат падает на x = -2.
    ShadowScene scene;
    scene.frame.drawItems.clear();
    scene.add(Vec3(0.0f, 2.0f, 0.0f), Vec3(1.0f));
    scene.frame.lights = {shadowSun(Vec3(-1.0f, -1.0f, 0.0f), ShadowMode::Hard)};
    TerrainSettings settings;
    settings.size = 16.0f;
    settings.resolution = kMinTerrainResolution;
    settings.weightResolution = kMinTerrainWeightResolution;
    settings.layers = {{}};
    TerrainData data = makeTerrain(settings);
    const int samples = terrainSamples(settings);
    const float spacing = settings.size / static_cast<float>(settings.resolution);
    constexpr float kCorner = -8.0f;
    for (int z = 0; z < samples; ++z) {
        for (int x = 0; x < samples; ++x) {
            const Vec2 world = Vec2(static_cast<float>(x), static_cast<float>(z)) * spacing + kCorner;
            if (std::abs(world.x - 2.5f) <= 0.5f && std::abs(world.y - 2.5f) <= 0.5f) {
                data.holes[static_cast<std::size_t>(z * samples + x)] = kTerrainHole;
            }
        }
    }
    scene.frame.terrains.push_back({
        .data = &data,
        .id = builtin::kFirstProjectId + 1,
        .revision = 1,
        .world = glm::translate(Mat4(1.0f), Vec3(kCorner, 0.0f, kCorner)),
        .material = scene.materials.addWithShader(scene.frame, builtin::kTerrainShader),
        .layers = {FrameTerrainLayer{}},
        .lodDistance = kDefaultTerrainLodDistance,
        .lodError = kDefaultTerrainLodError,
    });
    const auto pixels = scene.render(*gl->renderer);

    const float lit = scene.at(pixels, 2.0f, 0.0f);
    CHECK(lit > 0.2f);
    CHECK(scene.at(pixels, -2.0f, -2.0f) == doctest::Approx(lit).epsilon(0.05));
    CHECK(scene.at(pixels, -2.0f, 0.0f) < lit * 0.1f);
    // В дыре земли нет: виден фон вида.
    CHECK(scene.at(pixels, 2.5f, 2.5f) < lit * 0.05f);
    CHECK(scene.at(pixels, 2.5f, 1.5f) == doctest::Approx(lit).epsilon(0.05));
}

TEST_CASE("OpenGL: a triplanar terrain layer on flat ground is lit as the layer from above, without broken pixels")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Ровная земля: нормаль строго вверх, у трипланарной проекции две оси из
    // трёх смотрят вдоль неё ровно ноль. Слой с ней светится так же, как
    // обычный, - без чёрных и пересвеченных точек.
    const auto litWith = [&](bool triplanar) {
        ShadowScene scene;
        scene.frame.drawItems.clear();
        scene.frame.lights = {shadowSun(Vec3(-1.0f, -1.0f, 0.0f), ShadowMode::Hard)};
        TerrainSettings settings;
        settings.size = 16.0f;
        settings.resolution = kMinTerrainResolution;
        settings.weightResolution = kMinTerrainWeightResolution;
        settings.layers = {{}};
        const TerrainData data = makeTerrain(settings);
        scene.frame.terrains.push_back({
            .data = &data,
            .id = builtin::kFirstProjectId + 1,
            .revision = 1,
            .world = glm::translate(Mat4(1.0f), Vec3(-8.0f, 0.0f, -8.0f)),
            .material = scene.materials.addWithShader(scene.frame, builtin::kTerrainShader),
            .layers = {FrameTerrainLayer{.id = builtin::kFirstProjectId + 2, .revision = 1, .triplanar = triplanar}},
            .lodDistance = kDefaultTerrainLodDistance,
            .lodError = kDefaultTerrainLodError,
        });
        const auto pixels = scene.render(*gl->renderer);
        std::vector<float> values;
        for (const float x : {-3.0f, -1.0f, 0.5f, 2.0f}) {
            for (const float z : {-2.0f, 0.0f, 1.5f}) {
                values.push_back(scene.at(pixels, x, z));
            }
        }

        return values;
    };
    const std::vector<float> plain = litWith(false);
    const std::vector<float> triplanar = litWith(true);
    REQUIRE(plain.front() > 0.2f);
    for (std::size_t i = 0; i < plain.size(); ++i) {
        CAPTURE(i);
        CHECK(triplanar[i] == doctest::Approx(plain[i]).epsilon(0.05));
    }
}

TEST_CASE("OpenGL: a material with alphaCutoff casts the shadow of its cut-out, without it the whole quad")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Квадрат 4 x 4 м на высоте 2 м: левая половина картинки прозрачная (u
    // растёт вдоль x), правая - нет. Солнце почти сверху сдвигает тень на
    // -0.4 м по x: тень правой половины - около x = 1, левой - около x = -1.4,
    // а x = 3 вне тени.
    constexpr float kHeight = 2.0f;
    constexpr float kSide = 4.0f;
    const MeshData plane = makePlane();
    TextureData cutOut{
        .width = 2,
        .height = 1,
        .pixels = {255, 255, 255, 0, 255, 255, 255, 255},
        .sampling = {.filter = TextureFilter::Nearest, .wrap = TextureWrap::Clamp, .mipmaps = false},
    };
    ShadowScene scene;
    scene.frame.lights = {shadowSun(Vec3(-0.2f, -1.0f, 0.0f), ShadowMode::Hard)};
    const auto addQuad = [&](float alphaCutoff) {
        const std::size_t material = scene.materials.add(
            scene.frame,
            Vec4(1.0f),
            MaterialBlend::Opaque,
            {{"alphaCutoff", {alphaCutoff}}},
            MaterialCull::None
        );
        FrameMaterial& frameMaterial = scene.frame.materials[material];
        const std::uint32_t baseBinding = frameMaterial.shader->findTexture("baseColorMap")->slot.binding;
        for (FrameTexture& texture : frameMaterial.textures) {
            if (texture.slot.binding == baseBinding) {
                texture = {.slot = texture.slot, .id = 901, .revision = 1, .data = &cutOut};
            }
        }
        const Mat4 world = glm::scale(glm::translate(Mat4(1.0f), Vec3(0.0f, kHeight, 0.0f)), Vec3(kSide));
        scene.frame.drawItems.push_back({
            .mesh = &plane,
            .meshId = 2,
            .indexCount = static_cast<std::uint32_t>(plane.indices.size()),
            .world = world,
            .bounds = transformBounds(plane.bounds, world),
            .material = material,
            .layer = ShadowScene::kHiddenLayer,
        });
    };

    addQuad(0.5f);
    auto pixels = scene.render(*gl->renderer);
    const float lit = scene.at(pixels, 3.0f, 0.0f);
    CHECK(lit > 0.2f);
    CHECK(scene.at(pixels, 1.0f, 0.0f) < lit * 0.1f);
    CHECK(scene.at(pixels, -1.4f, 0.0f) == doctest::Approx(lit).epsilon(0.05));

    scene.frame.drawItems.pop_back();
    addQuad(0.0f);
    pixels = scene.render(*gl->renderer);
    CHECK(scene.at(pixels, 1.0f, 0.0f) < lit * 0.1f);
    CHECK(scene.at(pixels, -1.4f, 0.0f) < lit * 0.1f);
}

namespace {

// Толщина линий кадров сетки, м: на кромке плиты видна только её
// внутренняя половина, середина видимого сдвинута на четверть толщины.
constexpr float kGridLineWidth = 0.1f;

// ID мешей кадров сетки: разные на весь прогон, ведь рендерер помнит
// копию меша по ID дольше одного кадра.
ResourceId nextMeshId()
{
    static ResourceId next = builtin::kFirstProjectId;

    return next++;
}

// Ширина картинки сетки: при 10 м на кадр клетка - 32 пикселя.
constexpr int kGridImage = 320;
// Пиксель линии светлее этого (белые линии на чёрных клетках).
constexpr int kLineBrightness = 100;

// Плита width x 1 м в плоскости XY, с левым нижним углом в начале своих
// осей, нормаль +Z; UV - положение в метрах, как у мешей блокаута.
MeshData metreQuad(float width)
{
    MeshData quad;
    const Vec3 normal(0.0f, 0.0f, 1.0f);
    for (const Vec2 corner : {Vec2(0.0f, 0.0f), Vec2(width, 0.0f), Vec2(width, 1.0f), Vec2(0.0f, 1.0f)}) {
        quad.vertices.push_back({.position = Vec3(corner, 0.0f), .normal = normal, .uv0 = corner});
    }
    quad.indices = {0, 1, 2, 0, 2, 3};
    finishSingleMaterial(quad);

    return quad;
}

// Кадр с плитами материала Blockout Grey: белые линии в 1 м на чёрном,
// без тонких линий; камера ортографическая и видит по X отрезок от left
// до left + span метров.
struct GridFrame {
    ResourceCache cache;
    FrameData frame;
    std::deque<MeshData> meshes;
    std::size_t material = 0;
    std::size_t overrides = 0;
    float left = 0.0f;
    float span = 1.0f;

    GridFrame(float viewLeft, float viewSpan, int projection)
        : left(viewLeft)
        , span(viewSpan)
    {
        const float middle = left + span * 0.5f;
        const Vec3 eye(middle, 0.5f, 5.0f);
        frame.views.push_back({
            .camera = {
                .view = glm::lookAt(eye, Vec3(middle, 0.5f, 0.0f), Vec3(0.0f, 1.0f, 0.0f)),
                .projection = glm::orthoRH_ZO(-span * 0.5f, span * 0.5f, -span * 0.5f, span * 0.5f, 0.1f, 10.0f),
                .position = eye,
            },
        });
        frame.lights = {kFrontLight};
        FrameMaterials materials(cache, frame);
        material = materials.surface(builtin::kBlockoutGreyMaterial);
        FrameOverrides grid{.textures = frame.materials[material].textures};
        grid.values.setColor("baseColor", Vec4(0.0f, 0.0f, 0.0f, 1.0f));
        grid.values.setColor("lineColor", Vec4(1.0f));
        grid.values.setFloat("lineWidth", kGridLineWidth);
        grid.values.setFloat("subdivisions", 1.0f);
        grid.values.setFloat("projection", static_cast<float>(projection));
        frame.overrides.push_back(grid);
        overrides = frame.overrides.size() - 1;
    }

    void addQuad(float width, const Vec3& corner)
    {
        const MeshData& quad = meshes.emplace_back(metreQuad(width));
        const Mat4 world = glm::translate(Mat4(1.0f), corner);
        frame.drawItems.push_back({
            .mesh = &quad,
            .meshId = nextMeshId(),
            .indexCount = static_cast<std::uint32_t>(quad.indices.size()),
            .world = world,
            .bounds = transformBounds(quad.bounds, world),
            .material = material,
            .overrides = overrides,
        });
    }

    // Середины линий на средней строке, в метрах мира по X.
    std::vector<float> lines(Renderer& renderer)
    {
        auto target = renderer.createRenderTarget(kGridImage, kGridImage);
        renderer.render(frame, *target);
        const auto pixels = renderer.device().readPixels(target->color());
        std::vector<float> centers;
        int runStart = -1;
        for (int x = 0; x <= kGridImage; ++x) {
            const bool line = x < kGridImage && pixelAt(pixels, x, kGridImage / 2, kGridImage)[0] > kLineBrightness;
            if (line && runStart < 0) {
                runStart = x;
            } else if (!line && runStart >= 0) {
                const float pixel = (static_cast<float>(runStart + x) * 0.5f);
                centers.push_back(left + pixel / kGridImage * span);
                runStart = -1;
            }
        }

        return centers;
    }

    // Пиксель мира по X: так близко середина линии к своему месту.
    float pixelMetres() const
    {
        return span / kGridImage;
    }
};

constexpr int kWorldProjection = 0;
constexpr int kUvProjection = 1;

// Каждая линия - на целом числе метров от origin, и их count; pixel -
// размер пикселя в метрах.
void checkLinesAt(const std::vector<float>& lines, float origin, std::size_t count, float pixel)
{
    CHECK(lines.size() == count);
    const float tolerance = kGridLineWidth * 0.25f + pixel;
    for (const float line : lines) {
        const float offset = line - origin;
        CHECK(std::abs(offset - std::round(offset)) <= tolerance);
    }
}

} // namespace

TEST_CASE("OpenGL: blockout materials are built in and draw with their own shader")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    ResourceCache cache;
    for (const ResourceId id :
         {builtin::kBlockoutGreyMaterial,
          builtin::kBlockoutDarkMaterial,
          builtin::kBlockoutFloorMaterial,
          builtin::kBlockoutWallMaterial,
          builtin::kBlockoutOrangeMaterial,
          builtin::kBlockoutGreenMaterial,
          builtin::kBlockoutBlueMaterial,
          builtin::kBlockoutRedMaterial}) {
        FrameData frame;
        FrameMaterials materials(cache, frame);
        const std::size_t slot = materials.surface(id);
        CHECK(frame.materials[slot].id == id);
        CHECK(frame.materials[slot].shaderId == builtin::kBlockoutShader);
        const Pixel center = cubeCenter(*gl->renderer, frame, slot);
        // Ни пурпурного шейдера ошибки, ни черноты.
        CHECK(int(center[0]) + int(center[1]) + int(center[2]) > 30);
        CHECK_FALSE((int(center[0]) > 200 && int(center[2]) > 200 && int(center[1]) < 60));
    }
    CHECK(cache.find<TextureData>(builtin::kGrid1mTexture)->width == kGridTextureSize);
    CHECK(cache.find<TextureData>(builtin::kGrid1mDarkTexture) != nullptr);
}

TEST_CASE("OpenGL: blockout Uv lines are 1 m apart on blocks of any size")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    for (const float width : {1.0f, 3.5f, 10.0f}) {
        CAPTURE(width);
        // Кадр чуть шире плиты: видны обе её кромки.
        GridFrame grid(-0.25f, width + 0.5f, kUvProjection);
        grid.addQuad(width, Vec3(0.0f));
        const auto lines = grid.lines(*gl->renderer);
        checkLinesAt(lines, 0.0f, static_cast<std::size_t>(std::floor(width)) + 1, grid.pixelMetres());
    }
}

TEST_CASE("OpenGL: blockout World lines continue across touching blocks, Uv ones follow each block")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Две плиты по 1.5 м вплотную: в мире линии на 0, 1, 2, 3 м.
    GridFrame world(-0.25f, 3.5f, kWorldProjection);
    world.addQuad(1.5f, Vec3(0.0f));
    world.addQuad(1.5f, Vec3(1.5f, 0.0f, 0.0f));
    checkLinesAt(world.lines(*gl->renderer), 0.0f, 4, world.pixelMetres());

    // Сдвинутая на 0.25 м плита: с Uv сетка едет с ней, с World остаётся на месте.
    GridFrame uv(-0.25f, 3.5f, kUvProjection);
    uv.addQuad(3.0f, Vec3(0.25f, 0.0f, 0.0f));
    checkLinesAt(uv.lines(*gl->renderer), 0.25f, 4, uv.pixelMetres());
    GridFrame fixed(-0.25f, 3.5f, kWorldProjection);
    fixed.addQuad(3.0f, Vec3(0.25f, 0.0f, 0.0f));
    // Видны линии мира на 1, 2, 3 м; кромки плиты на 0.25 и 3.25 - не линии.
    checkLinesAt(fixed.lines(*gl->renderer), 0.0f, 3, fixed.pixelMetres());
}

TEST_CASE("OpenGL: the interface lands where it is placed, the right way up, cut by its scissor")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    const float half = static_cast<float>(kSize) / 2.0f;
    const float quarter = half / 2.0f;
    // Красная полоса сверху на всю ширину, но обрезка оставляет её левую
    // половину. Ниже - заготовка-фон, окрашенная в зелёный.
    UiDrawList list;
    list.pushClip({Vec2(0.0f), Vec2(half, static_cast<float>(kSize))});
    list.addRect({Vec2(0.0f), Vec2(static_cast<float>(kSize), quarter)}, Vec4(1.0f, 0.0f, 0.0f, 1.0f));
    list.popClip();
    const TextureData rounded = makeRoundedSprite();
    list.addNineSlice(
        {Vec2(0.0f, half), Vec2(half)},
        Vec4(0.0f, 1.0f, 0.0f, 1.0f),
        builtin::kUiRoundedTexture,
        Vec2(static_cast<float>(rounded.width), static_cast<float>(rounded.height)),
        Vec4(static_cast<float>(rounded.slice.left))
    );
    FrameData frame;
    frame.ui.screenSize = Vec2(static_cast<float>(kSize));
    frame.ui.vertices.assign(list.vertices().begin(), list.vertices().end());
    for (const UiDrawBatch& batch : list.batches()) {
        FrameTexture texture{.id = batch.texture};
        if (batch.texture != 0) {
            texture.data = &rounded;
            texture.revision = 1;
        }
        frame.ui.batches.push_back(
            {.texture = texture, .clip = batch.clip, .firstVertex = batch.firstVertex, .vertexCount = batch.vertexCount}
        );
    }

    auto target = renderer.createRenderTarget(kSize, kSize);
    renderer.render(frame, *target);
    const std::vector<std::byte> pixels = renderer.device().readPixels(target->color());

    const int row = kSize / 8;
    CHECK(pixelAt(pixels, kSize / 4, row, kSize) == Pixel{255, 0, 0, 255});
    // Справа от обрезки и под полосой - чёрный кадр без камеры.
    CHECK(pixelAt(pixels, kSize * 3 / 4, row, kSize)[0] == 0);
    CHECK(pixelAt(pixels, kSize / 4, kSize * 3 / 8, kSize)[0] == 0);
    // Середина фона сплошная и зелёная, его угол срезан.
    CHECK(pixelAt(pixels, kSize / 4, kSize * 3 / 4, kSize) == Pixel{0, 255, 0, 255});
    CHECK(pixelAt(pixels, 0, kSize / 2, kSize)[1] == 0);
}

TEST_CASE("OpenGL: a label is drawn from the distance field, solid inside its glyphs")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    auto& canvas = scene.createRoot<UiCanvas>();
    canvas.setScaleMode(CanvasScale::ConstantPixelSize);
    scene.system<UiSystem>()->setScreenSize(Vec2(static_cast<float>(kSize)));
    // Буква на весь кадр: перекладина "H" посередине сплошная, углы кадра пусты.
    auto& label = canvas.addChild<Label>();
    label.setFontSize(static_cast<float>(kSize));
    label.setColor(Vec4(1.0f, 0.0f, 0.0f, 1.0f));
    label.setAlign(TextAlign::Center);
    label.setVerticalAlign(TextVerticalAlign::Center);
    label.setAnchorPreset(AnchorPreset::Full);
    label.setText("H");

    FrameData frame;
    extractUi(scene, frame);
    REQUIRE_FALSE(frame.ui.empty());
    auto target = gl->renderer->createRenderTarget(kSize, kSize);
    gl->renderer->render(frame, *target);
    const std::vector<std::byte> pixels = gl->renderer->device().readPixels(target->color());

    // Альфа итоговой картинки - 1 и под интерфейсом: окно игры редактора
    // показывает её со смешиванием.
    CHECK(pixelAt(pixels, kSize / 2, kSize / 2, kSize)[3] == 255);
    // Перекладина "H" посередине.
    int red = 0;
    for (int x = 0; x < kSize; ++x) {
        red += pixelAt(pixels, x, kSize / 2, kSize)[0] > 200 ? 1 : 0;
    }
    CHECK(red > kSize / 4);
    CHECK(pixelAt(pixels, 0, 0, kSize)[0] == 0);
    CHECK(pixelAt(pixels, kSize - 1, kSize - 1, kSize)[0] == 0);
}

TEST_CASE("OpenGL: a scene drawn at half size and brought up by FSR 1 keeps a flat colour and the frame size")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    const auto drawAt = [&](float scale) {
        FrameData frame;
        frame.views.push_back({.camera = cameraAtZ(3.0f), .background = Vec4(0.2f, 0.4f, 0.6f, 1.0f)});
        frame.renderScale = scale;
        frame.sharpness = 1.0f;
        auto target = renderer.createRenderTarget(kSize, kSize);
        renderer.render(frame, *target);

        return renderer.device().readPixels(target->color());
    };
    const std::vector<std::byte> full = drawAt(1.0f);
    const std::vector<std::byte> half = drawAt(0.5f);
    REQUIRE(half.size() == full.size());
    // Растягивание и резкость ровного цвета не меняют: ни краёв, ни звона.
    constexpr int kTolerance = 1;
    for (const auto& [x, y] : {std::pair{0, 0}, {kSize / 2, kSize / 2}, {kSize - 1, kSize - 1}, {3, kSize - 2}}) {
        const Pixel expected = pixelAt(full, x, y, kSize);
        const Pixel actual = pixelAt(half, x, y, kSize);
        for (std::size_t channel = 0; channel < 3; ++channel) {
            CHECK(std::abs(static_cast<int>(expected[channel]) - static_cast<int>(actual[channel])) <= kTolerance);
        }
    }
}

TEST_CASE("OpenGL: 100 instances of a quad give 100 squares at their offsets")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    rhi::Device& device = gl->renderer->device();
    constexpr int kTarget = 100;
    constexpr int kGrid = 10;
    // Квадрат 4 x 4 пикселя посередине своей клетки 10 x 10.
    const std::string
        vertex = "#version 450\n"
                 "layout(location = 0) in vec2 offset;\n"
                 "const vec2 kCorners[6] = vec2[](vec2(-1, -1), vec2(1, -1), vec2(1, 1),\n"
                 "                               vec2(-1, -1), vec2(1, 1), vec2(-1, 1));\n"
                 "void main() { gl_Position = vec4(offset + kCorners[gl_VertexIndex] * 0.04, 0.0, 1.0); }\n";
    const std::string fragment = "#version 450\n"
                                 "layout(location = 0) out vec4 fragColor;\n"
                                 "void main() { fragColor = vec4(1.0); }\n";
    ShaderCompiler compiler([&](const std::string& path) -> std::optional<std::string> {
        if (path == "test/instance.vert") {
            return vertex;
        }
        return path == "test/white.frag" ? std::optional(fragment) : std::nullopt;
    });
    auto shader = device.createShader(buildBuiltinShader(
        compiler,
        {.name = "instances", .vertexPath = "test/instance.vert", .fragmentPath = "test/white.frag"}
    ));
    auto pipeline = device.createPipeline({
        .shader = shader.get(),
        .instanceLayout =
            {.stride = sizeof(Vec2), .attributes = {{.location = 0, .format = rhi::VertexFormat::Float2}}},
        .depthTest = false,
        .depthWrite = false,
        .cull = rhi::CullMode::None,
        .depthFormat = rhi::Format::None,
    });
    std::vector<Vec2> offsets;
    const float cell = 2.0f / static_cast<float>(kGrid);
    for (int y = 0; y < kGrid; ++y) {
        for (int x = 0; x < kGrid; ++x) {
            offsets.emplace_back(
                -1.0f + cell * (static_cast<float>(x) + 0.5f),
                -1.0f + cell * (static_cast<float>(y) + 0.5f)
            );
        }
    }
    auto instances = device.createBuffer(
        {.size = offsets.size() * sizeof(Vec2), .usage = rhi::BufferUsage::Vertex},
        std::as_bytes(std::span(offsets))
    );
    auto target = device.createTexture(
        {.width = kTarget, .height = kTarget, .usage = rhi::kColorTarget | rhi::kSampled}
    );

    rhi::CommandList& commands = device.commands();
    commands.beginRenderPass({.color = target.get()});
    commands.bindPipeline(*pipeline);
    commands.setInstanceBuffer(*instances);
    commands.drawInstanced(6, static_cast<std::uint32_t>(offsets.size()));
    commands.endRenderPass();

    const std::vector<std::byte> pixels = device.readPixels(*target);
    int lit = 0;
    for (int y = 0; y < kGrid; ++y) {
        for (int x = 0; x < kGrid; ++x) {
            // Середина клетки закрашена, её угол - нет.
            const int left = x * kTarget / kGrid;
            const int top = y * kTarget / kGrid;
            lit += pixelAt(pixels, left + 5, top + 5, kTarget)[0] == 255 ? 1 : 0;
            CHECK(pixelAt(pixels, left + 1, top + 1, kTarget)[0] == 0);
        }
    }
    CHECK(lit == kGrid * kGrid);
}

namespace {

// Частицы кадра одним эмиттером материала material, камера camera; пиксели цели.
std::vector<std::byte> drawParticles(
    Renderer& renderer,
    ResourceId material,
    const std::vector<ParticleInstance>& instances,
    const CameraData& camera,
    ParticleRender render = ParticleRender::Billboard
)
{
    ResourceCache cache;
    FrameData frame;
    frame.views.push_back({.camera = camera});
    FrameMaterials materials(cache, frame);
    frame.particleInstances = instances;
    frame.particles.push_back({
        .material = materials.particle(material),
        .render = render,
        .bounds = {Vec3(-10.0f), Vec3(10.0f)},
        .instanceCount = static_cast<std::uint32_t>(instances.size()),
    });
    auto target = renderer.createRenderTarget(kSize, kSize);
    renderer.render(frame, *target);

    return renderer.device().readPixels(target->color());
}

ParticleInstance particleAt(const Vec3& position, const Vec4& color, float size = 1.0f)
{
    return {.positionSize = Vec4(position, size), .color = color};
}

} // namespace

TEST_CASE("OpenGL: an emitter with one particle draws one quad facing the camera")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    const std::vector<ParticleInstance> one{particleAt(Vec3(0.0f), Vec4(1.0f))};
    const auto front = drawParticles(*gl->renderer, builtin::kDefaultParticleMaterial, one, cameraAtZ(3.0f));
    CHECK(int(pixelAt(front, kSize / 2, kSize / 2, kSize)[0]) > 200);
    CHECK(int(pixelAt(front, 2, 2, kSize)[0]) == 0);
    CHECK(int(pixelAt(front, kSize / 2, kSize / 2 - kSize / 10, kSize)[0]) > 0);

    // С камеры сбоку квадрат в плоскости XY был бы ребром; частица - тот же круг.
    const CameraData side{
        .view = glm::lookAt(Vec3(3.0f, 0.0f, 0.0f), Vec3(0.0f), Vec3(0.0f, 1.0f, 0.0f)),
        .projection = math::perspective(glm::radians(60.0f), 1.0f, 0.1f, 100.0f),
        .position = Vec3(3.0f, 0.0f, 0.0f),
    };
    const auto fromSide = drawParticles(*gl->renderer, builtin::kDefaultParticleMaterial, one, side);
    CHECK(int(pixelAt(fromSide, kSize / 2, kSize / 2, kSize)[0]) > 200);
    // Квадрат со стороной 1 на расстоянии 3 при угле 60 - меньше трети кадра.
    const int edge = kSize / 2 + kSize / 3;
    CHECK(int(pixelAt(fromSide, edge, kSize / 2, kSize)[0]) == 0);
}

TEST_CASE("OpenGL: additive particles add up, alpha particles are drawn back to front")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    const Vec4 dim(0.25f, 0.25f, 0.25f, 1.0f);
    const auto single = drawParticles(
        *gl->renderer,
        builtin::kAdditiveParticleMaterial,
        {particleAt(Vec3(0.0f), dim)},
        cameraAtZ(3.0f)
    );
    const auto twice = drawParticles(
        *gl->renderer,
        builtin::kAdditiveParticleMaterial,
        {particleAt(Vec3(0.0f), dim), particleAt(Vec3(0.0f), dim)},
        cameraAtZ(3.0f)
    );
    const float one = linearOf(pixelAt(single, kSize / 2, kSize / 2, kSize)[0]);
    const float two = linearOf(pixelAt(twice, kSize / 2, kSize / 2, kSize)[0]);
    CHECK(one > 0.1f);
    CHECK(two == doctest::Approx(2.0f * one).epsilon(0.05));

    // Ближняя красная идёт в данных первой: без сортировки дальняя зелёная
    // легла бы поверх (прозрачное не пишет глубину).
    const auto sorted = drawParticles(
        *gl->renderer,
        builtin::kDefaultParticleMaterial,
        {particleAt(Vec3(0.0f, 0.0f, 1.0f), Vec4(1.0f, 0.0f, 0.0f, 1.0f)),
         particleAt(Vec3(0.0f, 0.0f, -1.0f), Vec4(0.0f, 1.0f, 0.0f, 1.0f), 2.0f)},
        cameraAtZ(3.0f)
    );
    const Pixel center = pixelAt(sorted, kSize / 2, kSize / 2, kSize);
    CHECK(int(center[0]) > 200);
    CHECK(int(center[1]) < 60);
}

TEST_CASE("OpenGL: a horizontal particle lies flat and is not seen edge on from the side")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    const std::vector<ParticleInstance> one{particleAt(Vec3(0.0f), Vec4(1.0f))};
    const auto edgeOn = drawParticles(
        *gl->renderer,
        builtin::kDefaultParticleMaterial,
        one,
        cameraAtZ(3.0f),
        ParticleRender::HorizontalBillboard
    );
    // Строка, где обычный квадрат лицом к камере был бы виден (его полуразмер
    // - почти треть половины кадра), а лежащий - ребро в средней строке.
    CHECK(int(pixelAt(edgeOn, kSize / 2, kSize / 2 - kSize / 10, kSize)[0]) == 0);
    const CameraData above{
        .view = glm::lookAt(Vec3(0.0f, 3.0f, 0.0f), Vec3(0.0f), Vec3(0.0f, 0.0f, -1.0f)),
        .projection = math::perspective(glm::radians(60.0f), 1.0f, 0.1f, 100.0f),
        .position = Vec3(0.0f, 3.0f, 0.0f),
    };
    const auto fromAbove = drawParticles(
        *gl->renderer,
        builtin::kDefaultParticleMaterial,
        one,
        above,
        ParticleRender::HorizontalBillboard
    );
    CHECK(int(pixelAt(fromAbove, kSize / 2, kSize / 2, kSize)[0]) > 200);
}

namespace {

// HDR-пиксели текстуры Rgba16Float по строкам сверху вниз.
std::vector<Vec4> hdrPixels(rhi::Device& device, rhi::Texture& texture)
{
    const std::vector<std::byte> bytes = device.readPixels(texture);
    std::vector<std::uint16_t> halves(bytes.size() / sizeof(std::uint16_t));
    std::memcpy(halves.data(), bytes.data(), bytes.size());
    std::vector<Vec4> pixels;
    for (std::size_t i = 0; i + 3 < halves.size(); i += 4) {
        pixels.emplace_back(
            math::fromHalf(halves[i]),
            math::fromHalf(halves[i + 1]),
            math::fromHalf(halves[i + 2]),
            math::fromHalf(halves[i + 3])
        );
    }

    return pixels;
}

} // namespace

TEST_CASE("OpenGL: a history texture keeps its contents to the next frame of the same view")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    rhi::Device& device = gl->renderer->device();
    TransientTextures transients(device);
    HistoryTextures history(device);
    const rhi::TextureDesc desc{.format = rhi::Format::R32Float, .usage = rhi::kColorTarget | rhi::kSampled};
    const HistoryKey key{.target = &device, .camera = 1, .name = "test"};
    // Мельче, чем различает половинный float: значение хранится полностью.
    constexpr float kValue = 2.5e-5f;

    {
        RenderGraph graph(transients);
        const RenderGraph::TextureId id = graph.import(history.acquire(key, desc).current);
        graph.addPass({.name = "write", .color = {id, rhi::LoadOp::Clear}, .clearColor = Vec4(kValue, 0, 0, 1)});
        graph.execute(device.commands());
    }
    history.endFrame();
    transients.endFrame();

    const HistoryTextures::Acquired next = history.acquire(key, desc);
    REQUIRE_FALSE(next.fresh);
    const std::vector<std::byte> pixels = device.readPixels(next.previous);
    REQUIRE(pixels.size() == sizeof(float));
    float value = 0.0f;
    std::memcpy(&value, pixels.data(), sizeof(float));
    CHECK(value == kValue);
}

TEST_CASE("OpenGL: the downsample chain halves down to 1 x 1 and keeps a flat colour")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    TransientTextures transients(renderer.device());
    const DownsamplePass downsample(renderer.context());
    RenderGraph graph(transients);
    const RenderGraph::TextureId source = graph.create({
        .width = 8,
        .height = 6,
        .format = kHdrColorFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
    const Vec4 color(0.5f, 0.25f, 0.75f, 1.0f);
    graph.addPass({.name = "fill", .color = {source, rhi::LoadOp::Clear}, .clearColor = color});
    const std::vector<RenderGraph::TextureId> chain = downsample.addTo(graph, source);
    REQUIRE(chain.size() == 3);
    CHECK(graph.desc(chain[0]).width == 4);
    CHECK(graph.desc(chain[0]).height == 3);
    CHECK(graph.desc(chain[1]).width == 2);
    CHECK(graph.desc(chain[1]).height == 1);
    CHECK(graph.desc(chain[2]).width == 1);
    CHECK(graph.desc(chain[2]).height == 1);
    CHECK(downsample.addTo(graph, source, 1).size() == 1);
    graph.execute(renderer.device().commands());

    for (const RenderGraph::TextureId level : chain) {
        for (const Vec4& pixel : hdrPixels(renderer.device(), graph.texture(level))) {
            for (int channel = 0; channel < 3; ++channel) {
                CHECK(pixel[channel] == doctest::Approx(color[channel]).epsilon(1e-3));
            }
        }
    }
}

namespace {

// Передняя грань белого куба на весь кадр под солнцем, кадр за кадром в
// одну цель: у неё своя история автоэкспозиции. Яркость середины - в
// линейном RGB, без тональной компрессии.
class LitWall {
public:
    explicit LitWall(Renderer& renderer)
        : m_renderer(renderer)
        , m_target(renderer.createRenderTarget(kSize, kSize))
    {
    }

    float frame(float lux, const AutoExposure& settings, float deltaTime = 0.0f)
    {
        FrameData frame;
        PostProcessEffects effects = noPostProcess();
        effects.autoExposure = settings;
        // Грань в половине метра от камеры закрывает весь кадр.
        frame.views.push_back({.camera = cameraAtZ(1.0f), .postProcess = effects});
        frame.drawItems.push_back({
            .mesh = &m_cube,
            .meshId = 1,
            .indexCount = static_cast<std::uint32_t>(m_cube.indices.size()),
            .bounds = m_cube.bounds,
            .material = m_materials.add(frame, Vec4(1.0f), MaterialBlend::Opaque, kRough),
        });
        frame.lights = {{.kind = LightKind::Directional, .direction = Vec3(0.0f, 0.0f, -1.0f), .color = Vec3(lux)}};
        frame.deltaTime = deltaTime;
        m_renderer.render(frame, *m_target);
        const std::vector<std::byte> pixels = m_renderer.device().readPixels(m_target->color());
        m_renderer.present();

        return linearOf(pixelAt(pixels, kSize / 2, kSize / 2, kSize)[0]);
    }

private:
    Renderer& m_renderer;
    std::unique_ptr<RenderTarget> m_target;
    MeshData m_cube = makeCube();
    test::TestMaterials m_materials;
};

// Скорость 0 - без привыкания: экспозиция встаёт за один кадр.
const AutoExposure kAuto{.enabled = true, .minEv = -10.0f, .maxEv = 20.0f, .speedUp = 0.0f, .speedDown = 0.0f};

} // namespace

TEST_CASE("OpenGL: auto exposure settles a scene twice as bright to an exposure half as large, within its limits")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    constexpr float kLux = 1000.0f;
    LitWall wall(*gl->renderer);
    // Первый кадр - с ручной экспозицией, дальше средняя яркость кадра
    // выходит в 1 / (1.2 * 8) при любом свете.
    wall.frame(kLux, kAuto);
    const float settled = wall.frame(kLux, kAuto);
    CHECK(settled == doctest::Approx(1.0f / 9.6f).epsilon(0.05));
    wall.frame(2.0f * kLux, kAuto);
    CHECK(wall.frame(2.0f * kLux, kAuto) == doctest::Approx(settled).epsilon(0.04));

    // EV стены около log2(1000 / pi * 8) = 11.3: предел 10 не даёт привыкнуть,
    // и вдвое более яркая стена вдвое ярче в кадре.
    AutoExposure limited = kAuto;
    limited.maxEv = 10.0f;
    wall.frame(kLux, limited);
    const float atLimit = wall.frame(kLux, limited);
    wall.frame(2.0f * kLux, limited);
    CHECK(wall.frame(2.0f * kLux, limited) == doctest::Approx(2.0f * atLimit).epsilon(0.05));

    // Поправка +1 - кадр вдвое светлее.
    AutoExposure brighter = kAuto;
    brighter.compensation = 1.0f;
    wall.frame(kLux, brighter);
    CHECK(wall.frame(kLux, brighter) == doctest::Approx(2.0f * settled).epsilon(0.05));
}

TEST_CASE("OpenGL: auto exposure adapts at its speed in EV per second")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    constexpr float kLux = 1000.0f;
    constexpr float kStep = 0.25f;
    AutoExposure settings = kAuto;
    settings.speedUp = 1.0f;
    LitWall wall(*gl->renderer);
    wall.frame(kLux, settings, kStep);
    const float settled = wall.frame(kLux, settings, kStep);

    // Свет вчетверо ярче - на 2 EV. Кадр рисуется с экспозицией прошлого:
    // после четырёх кадров по четверти секунды она прошла 1 EV из 2.
    std::vector<float> frames;
    for (int i = 0; i < 9; ++i) {
        frames.push_back(wall.frame(4.0f * kLux, settings, kStep));
    }
    CHECK(frames[0] == doctest::Approx(4.0f * settled).epsilon(0.05));
    CHECK(frames[4] == doctest::Approx(2.0f * settled).epsilon(0.05));
    CHECK(frames[8] == doctest::Approx(settled).epsilon(0.05));
}

namespace {

constexpr int kBloomSize = 64;

// Свечение картинки pixels (kBloomSize x kBloomSize, линейный RGB).
std::vector<Vec4> bloomOf(Renderer& renderer, const std::vector<Vec4>& pixels, const Bloom& settings)
{
    std::vector<std::uint16_t> halves;
    for (const Vec4& pixel : pixels) {
        for (int channel = 0; channel < 4; ++channel) {
            halves.push_back(math::toHalf(pixel[channel]));
        }
    }
    std::unique_ptr<rhi::Texture> source = renderer.device().createTexture(
        {.width = kBloomSize, .height = kBloomSize, .format = kHdrColorFormat},
        std::as_bytes(std::span(halves))
    );
    TransientTextures transients(renderer.device());
    const DownsamplePass downsample(renderer.context());
    const BloomPass bloom(renderer.context(), downsample);
    RenderGraph graph(transients);
    const RenderGraph::TextureId result = bloom.addTo(graph, graph.import(*source), settings);
    graph.execute(renderer.device().commands());

    return hdrPixels(renderer.device(), graph.texture(result));
}

float average(const std::vector<Vec4>& pixels)
{
    float sum = 0.0f;
    for (const Vec4& pixel : pixels) {
        sum += pixel.r;
    }

    return sum / static_cast<float>(pixels.size());
}

} // namespace

TEST_CASE("OpenGL: physical bloom keeps the energy, a very bright point glows around and white barely changes")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    constexpr float kBright = 1000.0f;
    constexpr int kCenter = kBloomSize / 2;
    std::vector<Vec4> point(kBloomSize * kBloomSize, Vec4(0.0f, 0.0f, 0.0f, 1.0f));
    point[kCenter * kBloomSize + kCenter] = Vec4(Vec3(kBright), 1.0f);
    const Bloom settings;
    const std::vector<Vec4> bloom = bloomOf(*gl->renderer, point, settings);
    REQUIRE(bloom.size() == std::size_t(kBloomSize * kBloomSize / 4));

    // Свечение - взвешенное среднее: средняя яркость кадра та же.
    CHECK(average(bloom) == doctest::Approx(average(point)).epsilon(0.1));
    // В выводе - mix(кадр, свечение, intensity). В четырёх пикселях от
    // точки, где кадр чёрный, свечение видно (больше 1/255 после экспозиции).
    const int half = kBloomSize / 2;
    const float around = bloom[(half / 2) * half + half / 2 + 2].r * settings.intensity;
    CHECK(around > 0.01f);

    // Белая картинка светится сама собой: mix оставляет её белой.
    const std::vector<Vec4> white(kBloomSize * kBloomSize, Vec4(1.0f));
    for (const Vec4& pixel : bloomOf(*gl->renderer, white, settings)) {
        CHECK(pixel.r == doctest::Approx(1.0f).epsilon(0.01));
    }
}

TEST_CASE("OpenGL: with a threshold a picture below it does not glow")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    const std::vector<Vec4> dim(kBloomSize * kBloomSize, Vec4(0.5f, 0.5f, 0.5f, 1.0f));
    const Bloom settings{.threshold = 1.0f, .knee = 0.5f};
    for (const Vec4& pixel : bloomOf(*gl->renderer, dim, settings)) {
        CHECK(pixel.r < 1e-3f);
    }
    // Выше порога - светится.
    const std::vector<Vec4> bright(kBloomSize * kBloomSize, Vec4(4.0f, 4.0f, 4.0f, 1.0f));
    CHECK(average(bloomOf(*gl->renderer, bright, settings)) > 1.0f);
}

namespace {

// Проход владельца вида, который запоминает текстуру векторов движения
// кадра: после кадра её можно прочитать (временная текстура графа живёт до
// следующего кадра).
class VelocityCapture final : public ViewPass {
public:
    void addTo(RenderGraph& graph, const ViewPassInput& input) override
    {
        texture = nullptr;
        if (!input.velocity) {
            return;
        }
        const RenderGraph::TextureId velocity = *input.velocity;
        graph.addPass({
            .name = "velocity capture",
            .color = {input.color, rhi::LoadOp::Load},
            .reads = {velocity},
            .record = [this, velocity](rhi::CommandList&, const RenderGraph& passes) {
                texture = &passes.texture(velocity);
            },
        });
    }

    rhi::Texture* texture = nullptr;
};

// Вектор движения пикселя (x, y) кадра (строки сверху вниз).
Vec2 velocityAt(rhi::Device& device, rhi::Texture& texture, int x, int y)
{
    const std::vector<std::byte> bytes = device.readPixels(texture);
    std::uint16_t halves[2]{};
    const std::size_t offset = (static_cast<std::size_t>(y) * texture.desc().width + x) * sizeof(halves);
    std::memcpy(halves, bytes.data() + offset, sizeof(halves));

    return {math::fromHalf(halves[0]), math::fromHalf(halves[1])};
}

// Белый куб узла 7 с мировой матрицей world, вид camera с эффектами
// effects; кадр в target. velocity - чем снять векторы (или nullptr).
// Без эффектов, кроме сглаживания mode.
PostProcessEffects antialiased(AntialiasingMode mode)
{
    PostProcessEffects effects = noPostProcess();
    effects.antialiasing.mode = mode;

    return effects;
}

void drawCubeFrame(
    Renderer& renderer,
    RenderTarget& target,
    const CameraData& camera,
    const Mat4& world,
    const PostProcessEffects& effects,
    std::uint64_t teleports = 0,
    ViewPass* velocity = nullptr,
    float lux = 1.0f,
    const std::function<void(FrameData&)>& adjust = {}
)
{
    static const MeshData cube = makeCube();
    test::TestMaterials materials;
    FrameData frame;
    frame.views.push_back({.camera = camera, .postProcess = effects});
    // Кадр собран без Extract: текстуру грязи ставим сами, встроенную.
    static const TextureData dirt = makeLensDirtTexture();
    frame.postProcessTextures.lensDirt = {.id = builtin::kLensDirtTexture, .revision = 1, .data = &dirt};
    if (velocity) {
        frame.views.front().passes.push_back(velocity);
    }
    frame.drawItems.push_back({
        .mesh = &cube,
        .meshId = 1,
        .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
        .world = world,
        .bounds = transformBounds(cube.bounds, world),
        .material = materials.add(frame, Vec4(1.0f), MaterialBlend::Opaque, kRough),
        .node = 7,
        .teleports = teleports,
    });
    frame.lights = {{.kind = LightKind::Directional, .direction = Vec3(0.0f, 0.0f, -1.0f), .color = Vec3(lux)}};
    if (adjust) {
        adjust(frame);
    }
    renderer.render(frame, target);
}

// Место точки world на экране камеры camera в долях экрана (как uv).
Vec2 screenOf(const CameraData& camera, const Vec3& world)
{
    const Vec4 clip = camera.projection * camera.view * Vec4(world, 1.0f);

    return Vec2(clip) / clip.w * 0.5f + 0.5f;
}

constexpr float kVelocityTolerance = 2e-3f;

} // namespace

TEST_CASE("OpenGL: motion vectors follow the camera, a moving object and nothing after a teleport")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kSize, kSize);
    VelocityCapture capture;
    const auto frameOf = [&](const CameraData& camera, const Mat4& world, std::uint64_t teleports = 0) {
        drawCubeFrame(renderer, *target, camera, world, antialiased(AntialiasingMode::Taa), teleports, &capture);
        REQUIRE(capture.texture);
        const Vec2 center = velocityAt(renderer.device(), *capture.texture, kSize / 2, kSize / 2);
        const Vec2 corner = velocityAt(renderer.device(), *capture.texture, 0, 0);
        renderer.present();

        return std::pair{center, corner};
    };

    // Камера сдвинулась по X: точка грани посередине экрана в прошлом кадре
    // была левее середины.
    const CameraData still = cameraAtZ(3.0f);
    frameOf(still, Mat4(1.0f));
    CameraData moved = still;
    constexpr float kStep = 0.2f;
    moved.view = glm::lookAt(Vec3(kStep, 0.0f, 3.0f), Vec3(kStep, 0.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f));
    moved.position = Vec3(kStep, 0.0f, 3.0f);
    const auto [cameraMotion, sky] = frameOf(moved, Mat4(1.0f));
    const Vec3 hit(kStep, 0.0f, 0.5f);
    const Vec2 expected = screenOf(moved, hit) - screenOf(still, hit);
    CHECK(cameraMotion.x == doctest::Approx(expected.x).epsilon(0.02));
    CHECK(std::abs(cameraMotion.y) < kVelocityTolerance);
    // Где ничего не нарисовано (фон), вектора нет: его считает TAA по камере.
    CHECK(sky.x == doctest::Approx(DepthPrepass::kNoVelocity));

    // Камера стоит, куб уехал вправо: вектор - его сдвиг на экране.
    frameOf(still, Mat4(1.0f));
    const Mat4 shifted = glm::translate(Mat4(1.0f), Vec3(kStep, 0.0f, 0.0f));
    const Vec2 objectMotion = frameOf(still, shifted).first;
    const Vec2 expectedObject = screenOf(still, Vec3(kStep, 0.0f, 0.5f)) - screenOf(still, Vec3(0.0f, 0.0f, 0.5f));
    CHECK(objectMotion.x == doctest::Approx(expectedObject.x).epsilon(0.02));

    // Тот же сдвиг скачком: в этом кадре куб стоит.
    frameOf(still, Mat4(1.0f));
    const Vec2 teleported = frameOf(still, shifted, 1).first;
    CHECK(std::abs(teleported.x) < kVelocityTolerance);
    CHECK(std::abs(teleported.y) < kVelocityTolerance);
}

TEST_CASE("OpenGL: TAA of a still scene converges to the coverage of the edge pixels")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    // Куб повёрнут: края идут наискось через пиксели.
    const Mat4 world = glm::rotate(Mat4(1.0f), glm::radians(30.0f), Vec3(0.0f, 0.0f, 1.0f));
    const CameraData camera = cameraAtZ(3.0f);

    // Образец: кадр в восемь раз больше, усреднённый по квадратам 8 x 8.
    constexpr int kScale = 8;
    auto large = renderer.createRenderTarget(kSize * kScale, kSize * kScale);
    drawCubeFrame(renderer, *large, camera, world, antialiased(AntialiasingMode::None));
    const std::vector<std::byte> fine = renderer.device().readPixels(large->color());
    renderer.present();
    const auto reference = [&](int x, int y) {
        float sum = 0.0f;
        for (int dy = 0; dy < kScale; ++dy) {
            for (int dx = 0; dx < kScale; ++dx) {
                sum += linearOf(pixelAt(fine, x * kScale + dx, y * kScale + dy, kSize * kScale)[0]);
            }
        }

        return sum / float(kScale * kScale);
    };

    auto target = renderer.createRenderTarget(kSize, kSize);
    std::vector<std::byte> pixels;
    for (std::uint32_t i = 0; i < 4 * MotionHistory::kJitterPhases; ++i) {
        drawCubeFrame(renderer, *target, camera, world, antialiased(AntialiasingMode::Taa));
        pixels = renderer.device().readPixels(target->color());
        renderer.present();
    }
    // Пиксели края (образец между 0.15 и 0.85 яркости грани) близки к своей
    // доле покрытия; без сглаживания они были бы 0 или 1.
    const float face = reference(kSize / 2, kSize / 2);
    int edges = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const float expected = reference(x, y) / face;
            if (expected < 0.15f || expected > 0.85f) {
                continue;
            }
            ++edges;
            CAPTURE(x);
            CAPTURE(y);
            CHECK(linearOf(pixelAt(pixels, x, y, kSize)[0]) / face == doctest::Approx(expected).epsilon(0.25));
        }
    }
    CHECK(edges > 10);
}

TEST_CASE("OpenGL: FXAA leaves a flat colour alone and puts in-between shades on a hard edge")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    const Mat4 world = glm::rotate(Mat4(1.0f), glm::radians(30.0f), Vec3(0.0f, 0.0f, 1.0f));
    auto target = renderer.createRenderTarget(kSize, kSize);
    const auto inBetween = [&](AntialiasingMode mode, std::uint8_t& center) {
        drawCubeFrame(renderer, *target, cameraAtZ(3.0f), world, antialiased(mode));
        const std::vector<std::byte> pixels = renderer.device().readPixels(target->color());
        renderer.present();
        center = pixelAt(pixels, kSize / 2, kSize / 2, kSize)[0];
        int count = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const int value = pixelAt(pixels, x, y, kSize)[0];
                count += value > 10 && value < int(center) - 10 ? 1 : 0;
            }
        }

        return count;
    };
    std::uint8_t plainCenter = 0;
    std::uint8_t smoothCenter = 0;
    const int plain = inBetween(AntialiasingMode::None, plainCenter);
    const int smooth = inBetween(AntialiasingMode::Fxaa, smoothCenter);
    CHECK(smoothCenter == plainCenter);
    CHECK(smooth > plain + 20);
}

namespace {

// Ширина перехода края грани в средней строке: пиксели между 10 и 90
// процентами яркости середины грани, справа от середины.
int edgeWidth(const std::vector<std::byte>& pixels, int size)
{
    const int y = size / 2;
    const float face = linearOf(pixelAt(pixels, size / 2, y, size)[0]);
    int width = 0;
    for (int x = size / 2; x < size; ++x) {
        const float value = linearOf(pixelAt(pixels, x, y, size)[0]) / face;
        width += value > 0.1f && value < 0.9f ? 1 : 0;
    }

    return width;
}

} // namespace

TEST_CASE("OpenGL: depth of field keeps the focus sharp and blurs the rest by the circle of confusion of the lens")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    constexpr int kLarge = 256;
    auto target = renderer.createRenderTarget(kLarge, kLarge);
    const auto frameWith = [&](const DepthOfField& settings) {
        PostProcessEffects effects = noPostProcess();
        effects.depthOfField = settings;
        drawCubeFrame(renderer, *target, cameraAtZ(3.0f), Mat4(1.0f), effects);
        std::vector<std::byte> pixels = renderer.device().readPixels(target->color());
        renderer.present();

        return pixels;
    };
    // Передняя грань куба - в 2.5 м от камеры.
    constexpr float kFace = 2.5f;
    DepthOfField focused{.enabled = true, .focusDistance = kFace, .aperture = 1.4f, .maxBlur = kMaxBlurLimit};
    CHECK(edgeWidth(frameWith(focused), kLarge) <= 2);

    DepthOfField near = focused;
    // Объектив 21 мм (угол 60 градусов на полном кадре) размывает заметно
    // только при близком фокусе.
    near.focusDistance = 0.3f;
    const float tanHalfFov = std::tan(glm::radians(30.0f));
    const float radius = circleOfConfusionScale(near, tanHalfFov, float(kLarge)) * (kFace - near.focusDistance) / kFace;
    REQUIRE(radius > 3.0f);
    const int blurred = edgeWidth(frameWith(near), kLarge);
    CAPTURE(radius);
    // Край, размытый кругом радиуса r, переходит от 10 до 90 процентов
    // примерно на 1.6 r.
    CHECK(float(blurred) > 1.0f * radius);
    CHECK(float(blurred) < 2.5f * radius);
}

TEST_CASE("OpenGL: motion blur with a closed shutter changes nothing, an open one smears a moving cube")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kSize, kSize);
    const auto movedFrame = [&](const PostProcessEffects& effects) {
        drawCubeFrame(renderer, *target, cameraAtZ(3.0f), Mat4(1.0f), effects);
        renderer.present();
        const Mat4 moved = glm::translate(Mat4(1.0f), Vec3(0.3f, 0.0f, 0.0f));
        drawCubeFrame(renderer, *target, cameraAtZ(3.0f), moved, effects);
        std::vector<std::byte> pixels = renderer.device().readPixels(target->color());
        renderer.present();

        return pixels;
    };
    const std::vector<std::byte> still = movedFrame(noPostProcess());
    PostProcessEffects closed = noPostProcess();
    closed.motionBlur = {.enabled = true, .shutterAngle = 0.0f};
    CHECK(movedFrame(closed) == still);

    PostProcessEffects open = noPostProcess();
    open.motionBlur = {.enabled = true, .shutterAngle = kMaxShutterAngle, .samples = 32, .maxBlur = 0.25f};
    const std::vector<std::byte> smeared = movedFrame(open);
    // Куб сдвинулся примерно на 6 пикселей за кадр: затвор на весь кадр
    // смазывает край на столько же.
    CHECK(edgeWidth(smeared, kSize) > edgeWidth(still, kSize) + 2);
}

TEST_CASE("OpenGL: each look effect at intensity 0 changes nothing, and does its work above 0")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kSize, kSize);
    const auto frameWith = [&](const PostProcessEffects& effects) {
        drawCubeFrame(renderer, *target, cameraAtZ(3.0f), Mat4(1.0f), effects);
        std::vector<std::byte> pixels = renderer.device().readPixels(target->color());
        renderer.present();

        return pixels;
    };
    const std::vector<std::byte> plain = frameWith(noPostProcess());

    PostProcessEffects zero = noPostProcess();
    zero.vignette = {.enabled = true, .intensity = 0.0f};
    zero.filmGrain = {.enabled = true, .intensity = 0.0f};
    zero.chromaticAberration = {.enabled = true, .intensity = 0.0f};
    zero.lensDistortion = {.enabled = true, .intensity = 0.0f};
    CHECK(frameWith(zero) == plain);

    // Виньетка: угол грани темнее её середины; без виньетки они равны.
    PostProcessEffects vignette = noPostProcess();
    vignette.vignette = {.enabled = true, .intensity = 1.0f};
    const std::vector<std::byte> dark = frameWith(vignette);
    const int quarter = kSize / 2 - kSize / 8;
    CHECK(pixelAt(dark, quarter, quarter, kSize)[0] < pixelAt(plain, quarter, quarter, kSize)[0]);
    CHECK(pixelAt(dark, kSize / 2, kSize / 2, kSize)[0] == pixelAt(plain, kSize / 2, kSize / 2, kSize)[0]);

    // Зерно: ровная грань становится неровной.
    PostProcessEffects grain = noPostProcess();
    grain.filmGrain = {.enabled = true, .intensity = 1.0f, .response = 0.0f};
    const std::vector<std::byte> grainy = frameWith(grain);
    int changed = 0;
    for (int x = kSize / 2 - 4; x < kSize / 2 + 4; ++x) {
        changed += pixelAt(grainy, x, kSize / 2, kSize)[0] != pixelAt(plain, x, kSize / 2, kSize)[0] ? 1 : 0;
    }
    CHECK(changed > 4);

    // Кайма: у правого края грани красный и синий расходятся.
    PostProcessEffects fringe = noPostProcess();
    fringe.chromaticAberration = {.enabled = true, .intensity = 1.0f};
    const std::vector<std::byte> fringed = frameWith(fringe);
    int split = 0;
    for (int x = kSize / 2; x < kSize; ++x) {
        const Pixel pixel = pixelAt(fringed, x, kSize / 2, kSize);
        split = std::max(split, std::abs(int(pixel[0]) - int(pixel[2])));
    }
    CHECK(split > 20);

    // Бочка: края грани ближе к середине, середина на месте. Грань крупнее,
    // её край ближе к краю кадра, где изгиб сильнее.
    const auto nearFrame = [&](const PostProcessEffects& effects) {
        drawCubeFrame(renderer, *target, cameraAtZ(1.6f), Mat4(1.0f), effects);
        std::vector<std::byte> pixels = renderer.device().readPixels(target->color());
        renderer.present();

        return pixels;
    };
    PostProcessEffects barrel = noPostProcess();
    barrel.lensDistortion = {.enabled = true, .intensity = 1.0f};
    const std::vector<std::byte> bent = nearFrame(barrel);
    const std::vector<std::byte> straight = nearFrame(noPostProcess());
    const auto rightEdge = [&](const std::vector<std::byte>& pixels) {
        int x = kSize / 2;
        while (x < kSize - 1 && pixelAt(pixels, x + 1, kSize / 2, kSize)[0] > 20) {
            ++x;
        }

        return x;
    };
    CHECK(rightEdge(bent) < rightEdge(straight));
    CHECK(pixelAt(bent, kSize / 2, kSize / 2, kSize) == pixelAt(straight, kSize / 2, kSize / 2, kSize));
}

namespace {

// Сколько разных значений красного канала в кадре pixels.
std::size_t redLevels(const std::vector<std::byte>& pixels)
{
    std::set<std::byte> levels;
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
        levels.insert(pixels[i]);
    }

    return levels.size();
}

// Сколько пикселей средней строки кадров a и b (сторона size) различаются.
int changedInMiddleRow(const std::vector<std::byte>& a, const std::vector<std::byte>& b, int size)
{
    int changed = 0;
    for (int x = 0; x < size; ++x) {
        changed += pixelAt(a, x, size / 2, size) != pixelAt(b, x, size / 2, size) ? 1 : 0;
    }

    return changed;
}

} // namespace

TEST_CASE("OpenGL: an outline is drawn on a depth step and on a crease, not across a flat face")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kSize, kSize);
    const auto frameWith = [&](const PostProcessEffects& effects, const Mat4& world) {
        drawCubeFrame(renderer, *target, cameraAtZ(3.0f), world, effects);
        std::vector<std::byte> pixels = renderer.device().readPixels(target->color());
        renderer.present();

        return pixels;
    };
    PostProcessEffects outlined = noPostProcess();
    outlined.outline = {.enabled = true};

    // Грань лицом к камере: линия только на краях, по одному пикселю с
    // каждой стороны, середина грани та же.
    const std::vector<std::byte> plain = frameWith(noPostProcess(), Mat4(1.0f));
    const std::vector<std::byte> lined = frameWith(outlined, Mat4(1.0f));
    const Pixel background = pixelAt(plain, 0, kSize / 2, kSize);
    int lastFace = kSize / 2;
    while (lastFace < kSize - 1 && pixelAt(plain, lastFace + 1, kSize / 2, kSize) != background) {
        ++lastFace;
    }
    REQUIRE(lastFace < kSize - 1);
    CHECK(pixelAt(lined, lastFace, kSize / 2, kSize)[0] < pixelAt(plain, lastFace, kSize / 2, kSize)[0] / 2);
    CHECK(changedInMiddleRow(plain, lined, kSize) == 2);

    // Сила 0 ничего не меняет.
    PostProcessEffects zero = outlined;
    zero.outline.intensity = 0.0f;
    CHECK(frameWith(zero, Mat4(1.0f)) == plain);

    // Повёрнутый куб: две грани под углом к камере и ребро между ними -
    // линии на двух краях и на ребре, на самих гранях нет.
    const Mat4 turned = glm::rotate(Mat4(1.0f), glm::radians(35.0f), Vec3(0.0f, 1.0f, 0.0f));
    const std::vector<std::byte> turnedPlain = frameWith(noPostProcess(), turned);
    const std::vector<std::byte> turnedLined = frameWith(outlined, turned);
    const int changed = changedInMiddleRow(turnedPlain, turnedLined, kSize);
    CHECK(changed >= 3);
    CHECK(changed <= 5);
}

TEST_CASE("OpenGL: posterize leaves no more values per channel than its bands, in either colour space")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kSize, kSize);
    const auto frameWith = [&](const PostProcessEffects& effects) {
        drawCubeFrame(renderer, *target, cameraAtZ(3.0f), Mat4(1.0f), effects);
        std::vector<std::byte> pixels = renderer.device().readPixels(target->color());
        renderer.present();

        return pixels;
    };
    // Виньетка даёт плавный переход яркости по грани.
    PostProcessEffects gradient = noPostProcess();
    gradient.vignette = {.enabled = true, .intensity = 1.0f};
    const std::vector<std::byte> smooth = frameWith(gradient);
    REQUIRE(redLevels(smooth) > 8);

    constexpr int kBands = 4;
    for (const PosterizeSpace space : {PosterizeSpace::Display, PosterizeSpace::LinearLight}) {
        CAPTURE(enumName(space));
        PostProcessEffects banded = gradient;
        banded.posterize = {.enabled = true, .bands = kBands, .colorSpace = space};
        const std::size_t levels = redLevels(frameWith(banded));
        CHECK(levels <= std::size_t{kBands});
        CHECK(levels >= 2);
    }
    PostProcessEffects zero = gradient;
    zero.posterize = {.enabled = true, .intensity = 0.0f, .bands = kBands};
    CHECK(frameWith(zero) == smooth);
}

TEST_CASE("OpenGL: pixelate makes blocks of equal pixels of its size")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kSize, kSize);
    const auto frameWith = [&](const PostProcessEffects& effects) {
        drawCubeFrame(renderer, *target, cameraAtZ(3.0f), Mat4(1.0f), effects);
        std::vector<std::byte> pixels = renderer.device().readPixels(target->color());
        renderer.present();

        return pixels;
    };
    const std::vector<std::byte> plain = frameWith(noPostProcess());
    PostProcessEffects one = noPostProcess();
    one.pixelate = {.enabled = true, .size = 1};
    CHECK(frameWith(one) == plain);

    constexpr int kBlock = 8;
    PostProcessEffects coarse = noPostProcess();
    coarse.pixelate = {.enabled = true, .size = kBlock};
    const std::vector<std::byte> blocks = frameWith(coarse);
    std::set<Pixel> colours;
    int unequal = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const Pixel corner = pixelAt(blocks, x / kBlock * kBlock, y / kBlock * kBlock, kSize);
            unequal += pixelAt(blocks, x, y, kSize) != corner ? 1 : 0;
            colours.insert(corner);
        }
    }
    CHECK(unequal == 0);
    // Куб и фон - разные блоки.
    CHECK(colours.size() >= 2);
}

TEST_CASE("OpenGL: a Toon sphere has no more levels of brightness from one light than its bands")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    constexpr int kLarge = 128;
    auto target = renderer.createRenderTarget(kLarge, kLarge);
    static const MeshData sphere = makeSphere();
    test::TestMaterials materials;
    const auto sphereFrame = [&](const std::optional<ResourceId> shader) {
        const auto toSphere = [&](FrameData& frame) {
            DrawItem& item = frame.drawItems.front();
            item.mesh = &sphere;
            item.meshId = 2;
            item.indexCount = static_cast<std::uint32_t>(sphere.indices.size());
            item.bounds = sphere.bounds;
            if (shader) {
                item.material = materials.addWithShader(frame, *shader, {{"bands", {3.0f}}, {"bandSoftness", {0.0f}}});
            }
            frame.lights.front().direction = glm::normalize(Vec3(1.0f, -1.0f, -1.0f));
        };
        drawCubeFrame(renderer, *target, cameraAtZ(1.5f), Mat4(1.0f), noPostProcess(), 0, nullptr, 3.0f, toSphere);
        std::vector<std::byte> pixels = renderer.device().readPixels(target->color());
        renderer.present();

        return pixels;
    };
    // Тот же шар в Standard освещён плавно; фон - ещё один уровень.
    CHECK(redLevels(sphereFrame(std::nullopt)) > 8);
    const std::size_t levels = redLevels(sphereFrame(builtin::kToonShader));
    CHECK(levels <= 3 + 1);
    CHECK(levels >= 3);
}

namespace {

// Блики картинки pixels (kBloomSize x kBloomSize, линейный RGB).
std::vector<Vec4> flareOf(Renderer& renderer, const std::vector<Vec4>& pixels, const LensFlare& settings)
{
    std::vector<std::uint16_t> halves;
    for (const Vec4& pixel : pixels) {
        for (int channel = 0; channel < 4; ++channel) {
            halves.push_back(math::toHalf(pixel[channel]));
        }
    }
    std::unique_ptr<rhi::Texture> source = renderer.device().createTexture(
        {.width = kBloomSize, .height = kBloomSize, .format = kHdrColorFormat},
        std::as_bytes(std::span(halves))
    );
    TransientTextures transients(renderer.device());
    const DownsamplePass downsample(renderer.context());
    const LensPass lens(renderer.context(), downsample);
    RenderGraph graph(transients);
    const RenderGraph::TextureId result = lens.addFlare(graph, graph.import(*source), settings);
    graph.execute(renderer.device().commands());

    return hdrPixels(renderer.device(), graph.texture(result));
}

// Средняя точка света картинки size x size (строки сверху вниз), в долях
// стороны с y вверх, как uv.
Vec2 lightCenter(const std::vector<Vec4>& pixels, int size)
{
    Vec2 sum(0.0f);
    float total = 0.0f;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float value = pixels[static_cast<std::size_t>(y * size + x)].g;
            sum += Vec2((float(x) + 0.5f) / float(size), 1.0f - (float(y) + 0.5f) / float(size)) * value;
            total += value;
        }
    }

    return total > 0.0f ? sum / total : Vec2(-1.0f);
}

} // namespace

TEST_CASE("OpenGL: a lens flare of a bright point lies on the line through the centre and moves with the point")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Точка (в долях кадра, y вверх) и её блики: по другую сторону середины,
    // на линии через неё.
    const auto flareCenter = [&](Vec2 point) {
        std::vector<Vec4> pixels(kBloomSize * kBloomSize, Vec4(0.0f, 0.0f, 0.0f, 1.0f));
        const int x = int(point.x * kBloomSize);
        // Строка 0 загруженной картинки - при v = 0, внизу.
        const int y = int(point.y * kBloomSize);
        for (int dy = 0; dy < 2; ++dy) {
            for (int dx = 0; dx < 2; ++dx) {
                pixels[static_cast<std::size_t>((y + dy) * kBloomSize + x + dx)] = Vec4(Vec3(100.0f), 1.0f);
            }
        }
        const LensFlare settings{.enabled = true, .haloWidth = 0.0f, .chromaticShift = 0.0f};
        const std::vector<Vec4> flare = flareOf(*gl->renderer, pixels, settings);

        return lightCenter(flare, kBloomSize / 4);
    };
    const Vec2 right = flareCenter(Vec2(0.8f, 0.5f));
    CHECK(right.x < 0.5f);
    CHECK(right.y == doctest::Approx(0.5f).epsilon(0.1));
    const Vec2 below = flareCenter(Vec2(0.5f, 0.2f));
    CHECK(below.y > 0.5f);
    CHECK(below.x == doctest::Approx(0.5f).epsilon(0.1));
}

// Блик со сжатием кадра около нуля увеличивает источник в середине во
// много раз; его свет растекается по большей площади, поэтому такой блик
// несёт не больше света, чем остальные, а не сплошной диск на полкадра.
TEST_CASE("OpenGL: a ghost that magnifies a bright point in the centre is no brighter in total than the others")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    std::vector<Vec4> pixels(kBloomSize * kBloomSize, Vec4(0.0f, 0.0f, 0.0f, 1.0f));
    for (int dy = 0; dy < 2; ++dy) {
        for (int dx = 0; dx < 2; ++dx) {
            const int at = (kBloomSize / 2 - 1 + dy) * kBloomSize + kBloomSize / 2 - 1 + dx;
            pixels[static_cast<std::size_t>(at)] = Vec4(Vec3(100.0f), 1.0f);
        }
    }
    const auto totalLight = [&](int ghosts) {
        // Шаг 0.3: у четвёртого блика сжатие 0.1 - источник в нём вдесятеро больше.
        const LensFlare settings{
            .enabled = true,
            .ghosts = ghosts,
            .spacing = 0.3f,
            .haloIntensity = 0.0f,
            .chromaticShift = 0.0f,
        };
        float total = 0.0f;
        for (const Vec4& pixel : flareOf(*gl->renderer, pixels, settings)) {
            total += pixel.g;
        }

        return total;
    };
    const float three = totalLight(3);
    const float four = totalLight(4);
    REQUIRE(three > 0.0f);
    CHECK(four - three < three / 3.0f * 1.5f);
}

TEST_CASE("OpenGL: lens dirt shows where bright light comes through and not on a dark frame")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kSize, kSize);
    const auto frameWith = [&](bool dirt, float lux) {
        PostProcessEffects effects = noPostProcess();
        effects.bloom = {.enabled = true, .intensity = 0.2f};
        effects.lensDirt = {.enabled = dirt, .intensity = 10.0f};
        drawCubeFrame(renderer, *target, cameraAtZ(3.0f), Mat4(1.0f), effects, 0, nullptr, lux);
        std::vector<std::byte> pixels = renderer.device().readPixels(target->color());
        renderer.present();

        return pixels;
    };
    CHECK(frameWith(true, 0.0f) == frameWith(false, 0.0f));
    // Грань во много раз ярче белого: её свечение подсвечивает грязь.
    constexpr float kBright = 100.0f;
    const std::vector<std::byte> dirty = frameWith(true, kBright);
    const std::vector<std::byte> clean = frameWith(false, kBright);
    int lit = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize / 4; ++x) {
            lit += pixelAt(dirty, x, y, kSize)[0] > pixelAt(clean, x, y, kSize)[0] ? 1 : 0;
        }
    }
    CHECK(lit > 10);
}

namespace {

// Чёрный куб перед светлым фоном, солнце в направлении toSun от камеры
// cameraAtZ(3); шахты settings. Яркость пикселя в долях стороны (y вверх).
std::vector<std::byte> shaftsFrame(
    Renderer& renderer,
    RenderTarget& target,
    const Vec3& toSun,
    const LightShafts& settings
)
{
    static const MeshData cube = makeCube();
    test::TestMaterials materials;
    FrameData frame;
    PostProcessEffects effects = noPostProcess();
    effects.lightShafts = settings;
    frame.views.push_back(
        {.camera = cameraAtZ(3.0f), .background = Vec4(0.2f, 0.2f, 0.2f, 1.0f), .postProcess = effects}
    );
    frame.drawItems.push_back({
        .mesh = &cube,
        .meshId = 1,
        .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
        .bounds = cube.bounds,
        .material = materials.add(frame, Vec4(0.0f, 0.0f, 0.0f, 1.0f)),
    });
    frame.lights = {
        {.kind = LightKind::Directional, .direction = -glm::normalize(toSun), .color = Vec3(1.0f), .sun = true}
    };
    renderer.render(frame, target);
    std::vector<std::byte> pixels = renderer.device().readPixels(target.color());
    renderer.present();

    return pixels;
}

float brightnessAt(const std::vector<std::byte>& pixels, Vec2 uv)
{
    return linearOf(pixelAt(pixels, int(uv.x * kSize), int((1.0f - uv.y) * kSize), kSize)[0]);
}

} // namespace

TEST_CASE("OpenGL: light shafts go from the sun, an object leaves a dark streak behind it, a sun behind gives none")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kSize, kSize);
    const LightShafts shafts{.enabled = true, .intensity = 4.0f, .length = 1.0f, .decay = 1.0f};
    // Солнце слева от середины кадра, на её высоте.
    const Vec3 toSun(-0.3f, 0.0f, -1.0f);
    const std::vector<std::byte> lit = shaftsFrame(renderer, *target, toSun, shafts);
    FrameData sunFrame;
    sunFrame.lights = {{.kind = LightKind::Directional, .direction = -glm::normalize(toSun), .sun = true}};
    const std::optional<SunOnScreen> sun = sunOnScreen(sunFrame, ViewData{.camera = cameraAtZ(3.0f)});
    REQUIRE(sun);
    CHECK(sun->uv.x < 0.5f);
    // Справа от куба путь к солнцу идёт сквозь куб; на том же расстоянии
    // от солнца вверх-вправо - мимо.
    const float reach = 0.85f - sun->uv.x;
    const Vec2 behind(0.85f, 0.5f);
    const Vec2 clear = sun->uv + reach * Vec2(0.70710678f, 0.70710678f);
    CHECK(brightnessAt(lit, behind) < brightnessAt(lit, clear));
    // Шахты добавляют свет к фону.
    const std::vector<std::byte> plain = shaftsFrame(renderer, *target, toSun, {});
    CHECK(brightnessAt(lit, clear) > brightnessAt(plain, clear));

    // Солнце позади камеры: кадр как без шахт.
    const Vec3 behindCamera(0.0f, 0.0f, 1.0f);
    CHECK(shaftsFrame(renderer, *target, behindCamera, shafts) == shaftsFrame(renderer, *target, behindCamera, {}));
}

namespace {

// Шейдер своего эффекта из исходника в памяти: фрагмент main с post.glsl.
ShaderData postShader(const std::string& body)
{
    const std::string source = "#version 450\n#include <yqlora/post.glsl>\n#ifdef YQLORA_FRAGMENT\n" + body
                               + "\n#endif\n";
    ShaderCompiler compiler([&](const std::string& path) -> std::optional<std::string> {
        return path == "post.yshader" ? std::optional(source) : std::nullopt;
    });
    ShaderDataResult result = buildShaderData(compiler, "post.yshader", "post", kEngineBlocks);
    REQUIRE(result.data);

    return std::move(*result.data);
}

// Свои эффекты кадра: материалы шейдеров по одному на эффект.
struct PostEffects {
    const ShaderData invert = postShader(
        "void main() { vec4 c = postInput(postUv()); postOutput(vec4(1.0 - c.rgb, c.a)); }"
    );
    const ShaderData half = postShader(
        "void main() { vec4 c = postInput(postUv()); postOutput(vec4(c.rgb * 0.5, c.a)); }"
    );
    const MaterialData material{};

    // Эффект шейдера shader в кадр frame.
    void add(FrameData& frame, const ShaderData& shader, PostEffectPoint point, int order, float intensity = 1.0f) const
    {
        // ID вне ресурсов проекта и разные у шейдеров: кэш конвейеров
        // различает их по ID.
        const ResourceId id = &shader == &invert ? 0x70000001 : 0x70000002;
        frame.materials.push_back({
            .id = id,
            .revision = 1,
            .data = &material,
            .shaderId = id,
            .shaderRevision = 1,
            .shader = &shader,
        });
        frame.postEffects.push_back({frame.materials.size() - 1, point, order, intensity});
    }
};

} // namespace

TEST_CASE("OpenGL: colour grading with saturation 0 gives grey, a .cube table applies over it")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kSize, kSize);
    std::string error;
    const std::optional<ColorLutData> invert = parseCubeLut(
        "LUT_3D_SIZE 2\n1 1 1\n0 1 1\n1 0 1\n0 0 1\n1 1 0\n0 1 0\n1 0 0\n0 0 0\n",
        error
    );
    REQUIRE(invert);
    const auto center = [&](const ColorGrading& grading, const ColorLutData* lut) {
        PostProcessEffects effects = noPostProcess();
        effects.colorGrading = grading;
        drawCubeFrame(renderer, *target, cameraAtZ(3.0f), Mat4(1.0f), effects, 0, nullptr, 1.0f, [&](FrameData& frame) {
            // Рыжий свет: у грани разные каналы, серое видно.
            frame.lights.front().color = Vec3(1.0f, 0.4f, 0.1f);
            if (lut) {
                frame.postProcessTextures.colorLut = {.id = 9, .revision = 1, .data = lut};
            }
        });
        const Pixel pixel = pixelAt(renderer.device().readPixels(target->color()), kSize / 2, kSize / 2, kSize);
        renderer.present();

        return pixel;
    };
    const Pixel plain = center({}, nullptr);
    const Pixel grey = center({.enabled = true, .saturation = 0.0f}, nullptr);
    CHECK(std::abs(int(grey[0]) - int(grey[1])) <= 1);
    CHECK(std::abs(int(grey[1]) - int(grey[2])) <= 1);
    const Pixel inverted = center({.enabled = true, .lut = {9}}, &*invert);
    for (std::size_t channel = 0; channel < 3; ++channel) {
        CHECK(std::abs(int(inverted[channel]) - (255 - int(plain[channel]))) <= 2);
    }
}

TEST_CASE("OpenGL: own effects run at their point and in their order, mixed by their intensity")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kSize, kSize);
    const PostEffects shaders;
    const auto center = [&](const std::function<void(FrameData&)>& effects) {
        drawCubeFrame(renderer, *target, cameraAtZ(3.0f), Mat4(1.0f), noPostProcess(), 0, nullptr, 1.0f, effects);
        const Pixel pixel = pixelAt(renderer.device().readPixels(target->color()), kSize / 2, kSize / 2, kSize);
        renderer.present();

        return float(pixel[0]) / 255.0f;
    };
    // Грань без эффектов: значение в sRGB и линейное.
    const float plain = center({});
    const float linear = math::srgbToLinear(plain);
    constexpr float kByte = 1.5f / 255.0f;

    const float after = center([&](FrameData& frame) {
        shaders.add(frame, shaders.invert, PostEffectPoint::AfterToneMap, 0);
    });
    CHECK(after == doctest::Approx(1.0f - plain).epsilon(kByte));
    // До тональной компрессии обращается линейный свет.
    const float before = center([&](FrameData& frame) {
        shaders.add(frame, shaders.invert, PostEffectPoint::BeforeToneMap, 0);
    });
    CHECK(before == doctest::Approx(math::linearToSrgb(1.0f - linear)).epsilon(kByte));

    // Порядок: сначала обратить, потом половина - и наоборот.
    const float invertThenHalf = center([&](FrameData& frame) {
        shaders.add(frame, shaders.half, PostEffectPoint::AfterToneMap, 1);
        shaders.add(frame, shaders.invert, PostEffectPoint::AfterToneMap, 0);
        std::ranges::stable_sort(frame.postEffects, {}, &FramePostEffect::order);
    });
    CHECK(invertThenHalf == doctest::Approx((1.0f - plain) * 0.5f).epsilon(kByte));
    const float halfThenInvert = center([&](FrameData& frame) {
        shaders.add(frame, shaders.half, PostEffectPoint::AfterToneMap, 0);
        shaders.add(frame, shaders.invert, PostEffectPoint::AfterToneMap, 1);
    });
    CHECK(halfThenInvert == doctest::Approx(1.0f - plain * 0.5f).epsilon(kByte));

    // Доля: половина обращения - середина, 0 - кадр как был.
    CHECK(
        center([&](FrameData& frame) {
            shaders.add(frame, shaders.invert, PostEffectPoint::AfterToneMap, 0, 0.5f);
        })
        == doctest::Approx(0.5f).epsilon(kByte)
    );
    CHECK(
        center([&](FrameData& frame) {
            shaders.add(frame, shaders.invert, PostEffectPoint::AfterToneMap, 0, 0.0f);
        })
        == doctest::Approx(plain).epsilon(1e-6)
    );
}

namespace {

constexpr int kOcclusionSize = 128;
// Яркость ровного белого неба, нит.
constexpr float kOcclusionSky = 1000.0f;
// Альбедо обычного материала (бетон, дерево).
constexpr float kOcclusionAlbedo = 0.3f;

// Серые коробки под ровным белым небом: без затенения окружением любая
// грань одной яркости, с какой стороны её ни освещай. Белая почти не
// темнела бы: свет между белыми стенками складки отражается почти весь.
struct OcclusionScene {
    ResourceCache cache;
    test::TestMaterials materials;
    FrameData frame;
    std::size_t grey = 0;

    OcclusionScene(const Vec3& eye, const Vec3& target)
    {
        frame.views.push_back({
            .camera =
                {
                    .view = glm::lookAt(eye, target, Vec3(0.0f, 1.0f, 0.0f)),
                    .projection = math::perspective(glm::radians(60.0f), 1.0f, 0.1f, 100.0f),
                    .position = eye,
                },
            .exposure = {.factor = 0.5f / (kOcclusionSky * kOcclusionAlbedo)},
        });
        setSky(kOcclusionSky);
        grey = materials.add(
            frame,
            Vec4(kOcclusionAlbedo, kOcclusionAlbedo, kOcclusionAlbedo, 1.0f),
            MaterialBlend::Opaque,
            kRough
        );
    }

    void setSky(float luminance)
    {
        FrameMaterials frameMaterials(cache, frame);
        frame.environment.ambientSky = frameMaterials.sky(builtin::kGradientSkyMaterial);
        MaterialOverrides colors;
        colors.setColor("skyColor", kWhite);
        colors.setColor("equatorColor", kWhite);
        colors.setColor("groundColor", kWhite);
        colors.setFloat("luminance", luminance);
        frame.environment.ambientOverrides = frameMaterials.addOverrides(*frame.environment.ambientSky, colors);
    }

    // Только прямой свет: небо тёмное, солнце вдоль direction даёт
    // повёрнутой к нему грани ту же яркость, что давало небо.
    void lightOnly(const Vec3& direction)
    {
        setSky(0.0f);
        frame.lights = {{
            .kind = LightKind::Directional,
            .direction = glm::normalize(direction),
            .color = Vec3(glm::pi<float>() * kOcclusionSky),
        }};
    }

    void addBox(const Vec3& center, const Vec3& size)
    {
        static const MeshData cube = makeCube();
        const Mat4 world = glm::scale(glm::translate(Mat4(1.0f), center), size);
        frame.drawItems.push_back({
            .mesh = &cube,
            .meshId = 1,
            .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
            .world = world,
            .bounds = transformBounds(cube.bounds, world),
            .material = grey,
        });
    }

    // Две стены, сходящиеся в угол по оси Y: задняя лицом к +Z (x от 0 до
    // 4), боковая лицом к +X (z от 0 до 4).
    void addCorner()
    {
        addBox(Vec3(2.0f, 0.0f, -0.05f), Vec3(4.0f, 4.0f, 0.1f));
        addBox(Vec3(-0.05f, 0.0f, 2.0f), Vec3(0.1f, 4.0f, 4.0f));
    }

    std::vector<std::byte> draw(Renderer& renderer, const PostProcessEffects& effects)
    {
        frame.views.front().postProcess = effects;
        auto target = renderer.createRenderTarget(kOcclusionSize, kOcclusionSize);
        renderer.render(frame, *target);
        std::vector<std::byte> pixels = renderer.device().readPixels(target->color());
        renderer.present();

        return pixels;
    }

    // Средняя линейная яркость 3 x 3 пикселей вокруг точки world.
    float brightnessAt(const std::vector<std::byte>& pixels, const Vec3& world) const
    {
        const Vec2 uv = screenOf(frame.views.front().camera, world);
        const int x = static_cast<int>(uv.x * kOcclusionSize);
        // Строки снимка - сверху вниз.
        const int y = static_cast<int>((1.0f - uv.y) * kOcclusionSize);
        REQUIRE(x >= 1);
        REQUIRE(y >= 1);
        REQUIRE(x < kOcclusionSize - 1);
        REQUIRE(y < kOcclusionSize - 1);
        float sum = 0.0f;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                sum += linearOf(pixelAt(pixels, x + dx, y + dy, kOcclusionSize)[0]);
            }
        }

        return sum / 9.0f;
    }
};

PostProcessEffects withOcclusion(const AmbientOcclusion& settings = {})
{
    PostProcessEffects effects = noPostProcess();
    effects.ambientOcclusion = settings;

    return effects;
}

// Серая стена в 15 см от другой, к ней поперёк, темнеет хотя бы настолько.
constexpr float kCornerDarkening = 0.92f;
// Точки задней стены угла: у самого угла и дальше радиуса затенения.
const Vec3 kNearCorner(0.15f, 0.0f, 0.0f);
const Vec3 kAwayFromCorner(1.6f, 0.0f, 0.0f);
// Камера смотрит в угол по диагонали, на distance метров от него.
const Vec3 kCornerTarget(0.75f, 0.0f, 0.75f);

Vec3 cornerEye(float distance)
{
    return kCornerTarget + glm::normalize(Vec3(1.0f, 0.15f, 1.0f)) * distance;
}

// Во сколько раз у угла темнее, чем вдали от него.
float cornerRatio(Renderer& renderer, float distance, const AmbientOcclusion& settings)
{
    OcclusionScene scene(cornerEye(distance), kCornerTarget);
    scene.addCorner();
    const std::vector<std::byte> pixels = scene.draw(renderer, withOcclusion(settings));

    return scene.brightnessAt(pixels, kNearCorner) / scene.brightnessAt(pixels, kAwayFromCorner);
}

} // namespace

TEST_CASE("OpenGL: ambient occlusion leaves an open plane alone and darkens an inner corner by sky light only")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;

    OcclusionScene plane(Vec3(0.0f, 3.0f, 3.0f), Vec3(0.0f));
    plane.addBox(Vec3(0.0f, -0.05f, 0.0f), Vec3(8.0f, 0.1f, 8.0f));
    const float open = plane.brightnessAt(plane.draw(renderer, noPostProcess()), Vec3(0.0f));
    CHECK(plane.brightnessAt(plane.draw(renderer, withOcclusion()), Vec3(0.0f)) == doctest::Approx(open).epsilon(0.02));

    OcclusionScene corner(cornerEye(3.0f), kCornerTarget);
    corner.addCorner();
    const std::vector<std::byte> flat = corner.draw(renderer, noPostProcess());
    CHECK(
        corner.brightnessAt(flat, kNearCorner)
        == doctest::Approx(corner.brightnessAt(flat, kAwayFromCorner)).epsilon(0.03)
    );
    const std::vector<std::byte> occluded = corner.draw(renderer, withOcclusion());
    const float near = corner.brightnessAt(occluded, kNearCorner);
    const float away = corner.brightnessAt(occluded, kAwayFromCorner);
    CAPTURE(near);
    CAPTURE(away);
    CHECK(near < kCornerDarkening * away);
    CHECK(away == doctest::Approx(corner.brightnessAt(flat, kAwayFromCorner)).epsilon(0.03));

    // Прямой свет на заднюю стену затенение не гасит.
    corner.lightOnly(Vec3(0.0f, 0.0f, -1.0f));
    const std::vector<std::byte> lit = corner.draw(renderer, withOcclusion());
    CHECK(
        corner.brightnessAt(lit, kNearCorner)
        == doctest::Approx(corner.brightnessAt(lit, kAwayFromCorner)).epsilon(0.03)
    );
}

TEST_CASE("OpenGL: a box on a plane darkens the plane near its base and not a radius away")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    OcclusionScene scene(Vec3(0.0f, 2.5f, 2.5f), Vec3(0.0f));
    scene.addBox(Vec3(0.0f, -0.05f, 0.0f), Vec3(8.0f, 0.1f, 8.0f));
    constexpr float kBox = 0.5f;
    scene.addBox(Vec3(0.0f, kBox / 2.0f, 0.0f), Vec3(kBox));
    const std::vector<std::byte> plain = scene.draw(renderer, noPostProcess());
    const std::vector<std::byte> occluded = scene.draw(renderer, withOcclusion());

    const Vec3 nearBase(kBox / 2.0f + 0.08f, 0.0f, 0.0f);
    const Vec3 beyondRadius(kBox / 2.0f + kDefaultAmbientOcclusionRadius + 0.3f, 0.0f, 0.0f);
    CHECK(scene.brightnessAt(occluded, nearBase) < 0.9f * scene.brightnessAt(plain, nearBase));
    CHECK(
        scene.brightnessAt(occluded, beyondRadius)
        == doctest::Approx(scene.brightnessAt(plain, beyondRadius)).epsilon(0.02)
    );
}

TEST_CASE("OpenGL: ambient occlusion switched off or at intensity 0 draws the picture without it")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    OcclusionScene scene(cornerEye(3.0f), kCornerTarget);
    scene.addCorner();
    const std::vector<std::byte> plain = scene.draw(renderer, noPostProcess());
    CHECK(scene.draw(renderer, withOcclusion({.enabled = false})) == plain);
    CHECK(scene.draw(renderer, withOcclusion({.intensity = 0.0f})) == plain);
    CHECK(scene.draw(renderer, withOcclusion()) != plain);
}

TEST_CASE("OpenGL: ambient occlusion of a corner does not depend on the distance of the camera or the resolution")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    const float close = cornerRatio(renderer, 3.0f, {});
    const float far = cornerRatio(renderer, 6.0f, {});
    const float half = cornerRatio(renderer, 3.0f, {.halfResolution = true});
    CAPTURE(close);
    CAPTURE(far);
    CAPTURE(half);
    CHECK(close < kCornerDarkening);
    CHECK(far == doctest::Approx(close).epsilon(0.08));
    CHECK(half == doctest::Approx(close).epsilon(0.08));
}

namespace {

constexpr int kFogSize = 64;
// Густой туман: заметная разница на десятке метров.
constexpr float kThickFog = 0.05f;

// Камера в eye смотрит вдоль -Z на стену поперёк, лицом к +Z, на z = 0
// (стена - коробка wallSize в центре wallCenter). Неба и атмосферы нет.
struct FogScene {
    test::TestMaterials materials;
    FrameData frame;

    FogScene(const Vec3& eye, const Vec4& wallColor)
    {
        frame.views.push_back({
            .camera = {
                .view = glm::lookAt(eye, eye - Vec3(0.0f, 0.0f, 1.0f), Vec3(0.0f, 1.0f, 0.0f)),
                .projection = math::perspective(glm::radians(60.0f), 1.0f, 0.1f, 200.0f),
                .position = eye,
            },
        });
        addBox(
            Vec3(eye.x, eye.y, -0.05f),
            Vec3(100.0f, 100.0f, 0.1f),
            materials.add(frame, wallColor, MaterialBlend::Opaque, kRough)
        );
    }

    void addBox(const Vec3& center, const Vec3& size, std::size_t material)
    {
        static const MeshData cube = makeCube();
        const Mat4 world = glm::scale(glm::translate(Mat4(1.0f), center), size);
        frame.drawItems.push_back({
            .mesh = &cube,
            .meshId = 1,
            .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
            .world = world,
            .bounds = transformBounds(cube.bounds, world),
            .material = material,
        });
    }

    std::vector<std::byte> draw(Renderer& renderer, const PostProcessEffects& effects)
    {
        frame.views.front().postProcess = effects;
        auto target = renderer.createRenderTarget(kFogSize, kFogSize);
        renderer.render(frame, *target);
        std::vector<std::byte> pixels = renderer.device().readPixels(target->color());
        renderer.present();

        return pixels;
    }
};

// Линейная яркость (красный канал) пикселя (x, y) снимка kFogSize.
float fogPixel(const std::vector<std::byte>& pixels, int x, int y)
{
    return linearOf(pixelAt(pixels, x, y, kFogSize)[0]);
}

PostProcessEffects withFog(const VolumetricFog& settings)
{
    PostProcessEffects effects = noPostProcess();
    effects.volumetricFog = settings;

    return effects;
}

// Ровный туман без рассеяния: только ослабляет.
const VolumetricFog kAbsorbingFog{.density = kThickFog, .albedo = Vec3(0.0f), .heightFalloff = 0.0f};

} // namespace

TEST_CASE("OpenGL: an object behind volumetric fog of density d at distance x keeps exp(-d x) of its light")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    constexpr float kDistance = 10.0f;
    FogScene scene(Vec3(0.0f, 0.0f, kDistance), Vec4(1.0f));
    // Белая стена в свете спереди: в половину предела цели.
    scene.frame.lights = {directional(Vec3(0.0f, 0.0f, -1.0f))};
    scene.frame.views.front().exposure.factor = 0.5f;
    const float clear = fogPixel(scene.draw(renderer, noPostProcess()), kFogSize / 2, kFogSize / 2);
    const float fogged = fogPixel(scene.draw(renderer, withFog(kAbsorbingFog)), kFogSize / 2, kFogSize / 2);
    CAPTURE(clear);
    CAPTURE(fogged);
    CHECK(fogged / clear == doctest::Approx(std::exp(-kThickFog * kDistance)).epsilon(0.06));
}

TEST_CASE("OpenGL: volumetric fog lit by the sun glows in front of a black wall, unlit fog does not")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    FogScene scene(Vec3(0.0f, 0.0f, 10.0f), Vec4(0.0f, 0.0f, 0.0f, 1.0f));
    const VolumetricFog lit{.density = kThickFog, .albedo = Vec3(1.0f), .anisotropy = 0.0f, .heightFalloff = 0.0f};
    CHECK(fogPixel(scene.draw(renderer, withFog(lit)), kFogSize / 2, kFogSize / 2) < 0.01f);
    scene.frame.lights = {directional(Vec3(1.0f, 0.0f, 0.0f))};
    CHECK(fogPixel(scene.draw(renderer, withFog(lit)), kFogSize / 2, kFogSize / 2) > 0.03f);
    // Без тумана чёрная стена в боковом свете остаётся чёрной.
    CHECK(fogPixel(scene.draw(renderer, noPostProcess()), kFogSize / 2, kFogSize / 2) < 0.01f);
}

TEST_CASE("OpenGL: a slab between the sun and volumetric fog leaves the fog under it dark")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    FogScene scene(Vec3(0.0f, 0.0f, 10.0f), Vec4(0.0f, 0.0f, 0.0f, 1.0f));
    // Солнце сверху; плита над левой половиной пути.
    scene.frame.lights = {{
        .kind = LightKind::Directional,
        .direction = Vec3(0.0f, -1.0f, 0.0f),
        .color = Vec3(glm::pi<float>()),
        .sun = true,
        .shadows = ShadowMode::Hard,
    }};
    scene.addBox(Vec3(-20.0f, 6.0f, 5.0f), Vec3(40.0f, 0.2f, 12.0f), scene.materials.add(scene.frame));
    const VolumetricFog lit{.density = kThickFog, .albedo = Vec3(1.0f), .anisotropy = 0.0f, .heightFalloff = 0.0f};
    const std::vector<std::byte> pixels = scene.draw(renderer, withFog(lit));
    const float shaded = fogPixel(pixels, kFogSize / 4, kFogSize / 2);
    const float sunlit = fogPixel(pixels, kFogSize * 3 / 4, kFogSize / 2);
    CAPTURE(shaded);
    CAPTURE(sunlit);
    CHECK(sunlit > 0.03f);
    CHECK(shaded < 0.5f * sunlit);
}

TEST_CASE("OpenGL: volumetric fog thins with height by its falloff")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    VolumetricFog thinning = kAbsorbingFog;
    thinning.heightFalloff = 0.1f;
    const auto passed = [&](float height) {
        FogScene scene(Vec3(0.0f, height, 10.0f), Vec4(1.0f));
        scene.frame.lights = {directional(Vec3(0.0f, 0.0f, -1.0f))};
        scene.frame.views.front().exposure.factor = 0.5f;
        const float clear = fogPixel(scene.draw(renderer, noPostProcess()), kFogSize / 2, kFogSize / 2);

        return fogPixel(scene.draw(renderer, withFog(thinning)), kFogSize / 2, kFogSize / 2) / clear;
    };
    const float low = passed(0.0f);
    const float high = passed(30.0f);
    CAPTURE(low);
    CAPTURE(high);
    CHECK(low == doctest::Approx(std::exp(-kThickFog * 10.0f)).epsilon(0.06));
    CHECK(high > 0.95f);
}

TEST_CASE("OpenGL: volumetric fog switched off or of density 0 draws the picture without it")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    FogScene scene(Vec3(0.0f, 0.0f, 10.0f), Vec4(1.0f));
    scene.frame.lights = {directional(Vec3(0.0f, 0.0f, -1.0f))};
    const std::vector<std::byte> plain = scene.draw(renderer, noPostProcess());
    VolumetricFog off = kAbsorbingFog;
    off.enabled = false;
    CHECK(scene.draw(renderer, withFog(off)) == plain);
    VolumetricFog empty = kAbsorbingFog;
    empty.density = 0.0f;
    CHECK(scene.draw(renderer, withFog(empty)) == plain);
    CHECK(scene.draw(renderer, withFog(kAbsorbingFog)) != plain);
}

namespace {

// Ровный туман, который рассеивает весь забранный свет во все стороны.
const VolumetricFog
    kScatteringFog{.density = kThickFog, .albedo = Vec3(1.0f), .anisotropy = 0.0f, .heightFalloff = 0.0f};

// Прожектор в (-5, 0, 5), светит вдоль +X поперёк взгляда камеры FogScene с
// z = 10: его ось пересекает средний луч камеры в 5 м от неё.
LightData fogSpot()
{
    LightData spot{
        .kind = LightKind::Spot,
        .position = Vec3(-5.0f, 0.0f, 5.0f),
        .direction = Vec3(1.0f, 0.0f, 0.0f),
        .color = Vec3(300.0f),
        .range = 20.0f,
        .cosInner = std::cos(glm::radians(10.0f)),
        .cosOuter = std::cos(glm::radians(15.0f)),
        .shadows = ShadowMode::Hard,
        .firstShadowTile = 0,
    };

    return spot;
}

} // namespace

TEST_CASE("OpenGL: the cone of a spot light is seen in volumetric fog and a caster cuts it")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    FogScene scene(Vec3(0.0f, 0.0f, 10.0f), Vec4(0.0f, 0.0f, 0.0f, 1.0f));
    const LightData spot = fogSpot();
    scene.frame.lights = {spot};
    scene.frame.shadowTiles.push_back({.viewProjection = shadowTileMatrix(spot, 0), .light = 0});
    // Середина кадра - на оси конуса, верх - выше конуса.
    const auto cone = [&](const std::vector<std::byte>& pixels) {
        return fogPixel(pixels, kFogSize / 2, kFogSize / 2);
    };
    const auto above = [&](const std::vector<std::byte>& pixels) {
        return fogPixel(pixels, kFogSize / 2, kFogSize / 8);
    };
    const std::vector<std::byte> open = scene.draw(renderer, withFog(kScatteringFog));
    CAPTURE(cone(open));
    CAPTURE(above(open));
    CHECK(cone(open) > 0.03f);
    CHECK(above(open) < 0.3f * cone(open));

    // Коробка у прожектора на его оси: конус за ней в тени.
    scene.addBox(Vec3(-4.0f, 0.0f, 5.0f), Vec3(0.3f, 1.0f, 1.0f), scene.materials.add(scene.frame));
    const std::vector<std::byte> cut = scene.draw(renderer, withFog(kScatteringFog));
    CAPTURE(cone(cut));
    CHECK(cone(cut) < 0.3f * cone(open));
}

TEST_CASE("OpenGL: a light with volumetric 0 does not light the fog")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    FogScene scene(Vec3(0.0f, 0.0f, 10.0f), Vec4(0.0f, 0.0f, 0.0f, 1.0f));
    LightData side = directional(Vec3(1.0f, 0.0f, 0.0f));
    side.volumetric = 0.0f;
    LightData spot = fogSpot();
    spot.shadows = ShadowMode::None;
    spot.firstShadowTile = -1;
    spot.volumetric = 0.0f;
    scene.frame.lights = {side, spot};
    CHECK(fogPixel(scene.draw(renderer, withFog(kScatteringFog)), kFogSize / 2, kFogSize / 2) < 0.01f);
}

TEST_CASE("OpenGL: a fog volume thickens the fog only inside its shape")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    FogScene scene(Vec3(0.0f, 0.0f, 10.0f), Vec4(1.0f));
    scene.frame.lights = {directional(Vec3(0.0f, 0.0f, -1.0f))};
    scene.frame.views.front().exposure.factor = 0.5f;
    // Коробка тумана над левой половиной пути, без своего тумана у камеры:
    // включённый туман без плотности сгущают одни объёмы.
    scene.frame.fogVolumes = {{
        .worldToLocal = glm::translate(Mat4(1.0f), -Vec3(-5.0f, 0.0f, 5.0f)),
        .localToWorld = glm::translate(Mat4(1.0f), Vec3(-5.0f, 0.0f, 5.0f)),
        .shape = {.type = ZoneShapeType::Box, .size = Vec3(10.0f, 10.0f, 8.0f), .blendDistance = 0.0f},
        .density = kThickFog,
        .albedo = Vec3(0.0f),
    }};
    VolumetricFog volumesOnly = kAbsorbingFog;
    volumesOnly.density = 0.0f;
    const std::vector<std::byte> plain = scene.draw(renderer, noPostProcess());
    const std::vector<std::byte> fogged = scene.draw(renderer, withFog(volumesOnly));
    const int left = kFogSize / 8;
    const int right = kFogSize * 7 / 8;
    const float inside = fogPixel(fogged, left, kFogSize / 2) / fogPixel(plain, left, kFogSize / 2);
    const float outside = fogPixel(fogged, right, kFogSize / 2) / fogPixel(plain, right, kFogSize / 2);
    CAPTURE(inside);
    CAPTURE(outside);
    CHECK(inside < 0.85f);
    CHECK(outside > 0.98f);
}

namespace {

// Снимок для глаз в temp/name.png (пропускаемые тесты-снимки).
void writeSnapshot(const std::string& name, const std::vector<std::byte>& pixels, int size)
{
    std::vector<char> png;
    const auto append = [](void* context, void* data, int count) {
        auto& bytes = *static_cast<std::vector<char>*>(context);
        bytes.insert(bytes.end(), static_cast<char*>(data), static_cast<char*>(data) + count);
    };
    constexpr int kRgba = 4;
    REQUIRE(stbi_write_png_to_func(append, &png, size, size, kRgba, pixels.data(), size * kRgba) != 0);
    const std::filesystem::path file = std::filesystem::temp_directory_path() / (name + ".png");
    std::ofstream(file, std::ios::binary).write(png.data(), static_cast<std::streamsize>(png.size()));
    MESSAGE("written " << file.string());
}

} // namespace

namespace {

// Небо с облаками: камера смотрит в направлении look, у неба - облака с
// покрытием coverage и замены extra.
struct CloudFrame : SkyFrame {
    CloudFrame(const Vec3& toSun, const Vec3& look, float coverage, float exposure = kDaylightExposure)
        : SkyFrame(toSun, exposure)
    {
        CameraData& camera = frame.views.front().camera;
        const Vec3 up = std::abs(glm::normalize(look).y) > 0.99f ? Vec3(0.0f, 0.0f, -1.0f) : Vec3(0.0f, 1.0f, 0.0f);
        camera.view = glm::lookAt(camera.position, camera.position + look, up);
        setClouds(coverage);
    }

    void setClouds(float coverage, const std::function<void(MaterialOverrides&)>& extra = {})
    {
        MaterialOverrides values;
        values.setFloat("clouds", 1.0f);
        values.setFloat("cloudCoverage", coverage);
        if (extra) {
            extra(values);
        }
        setSky(values);
    }
};

// Средний линейный цвет квадрата пикселей вокруг (x, y) снимка size.
Vec3 averageColor(const std::vector<std::byte>& pixels, int x, int y, int size, int radius)
{
    Vec3 sum(0.0f);
    int count = 0;
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            const Pixel pixel = pixelAt(pixels, x + dx, y + dy, size);
            sum += Vec3(linearOf(pixel[0]), linearOf(pixel[1]), linearOf(pixel[2]));
            ++count;
        }
    }

    return sum / static_cast<float>(count);
}

const Vec3 kNorth(0.0f, 0.0f, -1.0f);
// Вверх и немного к северу: в кадре - облака над головой.
const Vec3 kUpNorth = glm::normalize(Vec3(0.0f, 1.0f, -0.6f));

} // namespace

TEST_CASE("OpenGL: clouds with coverage 0 or switched off leave the sky as it was")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    CloudFrame sky(sunAt(45.0f, kNorth), kUpNorth, 0.0f);
    const std::vector<std::byte> none = sky.render(*gl->renderer);
    MaterialOverrides off;
    off.setFloat("clouds", 0.0f);
    off.setFloat("cloudCoverage", 0.5f);
    sky.setSky(off);
    CHECK(sky.render(*gl->renderer) == none);
    sky.setClouds(0.5f);
    CHECK(sky.render(*gl->renderer) != none);
}

TEST_CASE("OpenGL: an overcast sky hides the sun disc")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Солнце невысоко на севере - в середине кадра.
    const Vec3 toSun = sunAt(20.0f, kNorth);
    CloudFrame sky(toSun, toSun, 0.0f);
    const float clear = averageColor(sky.render(*gl->renderer), kSize / 2, kSize / 2, kSize, 1).r;
    sky.setClouds(1.0f);
    const float overcast = averageColor(sky.render(*gl->renderer), kSize / 2, kSize / 2, kSize, 1).r;
    CAPTURE(clear);
    CAPTURE(overcast);
    CHECK(overcast < 0.3f * clear);
}

TEST_CASE("OpenGL: at sunset the side of the clouds facing the sun is redder than the far side")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    const Vec3 toSun = sunAt(2.0f, kNorth);
    const auto redness = [&](const Vec3& look) {
        CloudFrame sky(toSun, look, 0.8f, kDaylightExposure * 4.0f);
        const Vec3 color = averageColor(sky.render(*gl->renderer), kSize / 2, kSize / 2, kSize, 4);

        return color.r / std::max(color.b, 1e-4f);
    };
    const float towards = redness(glm::normalize(Vec3(0.0f, 0.5f, -1.0f)));
    const float away = redness(glm::normalize(Vec3(0.0f, 0.5f, 1.0f)));
    CAPTURE(towards);
    CAPTURE(away);
    CHECK(towards > 1.2f * away);
}

TEST_CASE("OpenGL: clouds move with the wind by its speed and direction")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    const auto at = [&](float speed, float direction, float time) {
        CloudFrame sky(sunAt(45.0f, kNorth), kUpNorth, 0.5f);
        sky.setClouds(0.5f, [&](MaterialOverrides& values) {
            values.setFloat("windSpeed", speed);
            values.setFloat("windDirection", direction);
        });
        sky.frame.time = time;

        return sky.render(*gl->renderer);
    };
    const std::vector<std::byte> start = at(20.0f, 90.0f, 0.0f);
    const std::vector<std::byte> later = at(20.0f, 90.0f, 50.0f);
    CHECK(later != start);
    // Сдвиг - скорость на время: вдвое быстрее за вдвое меньшее время - то же.
    CHECK(at(40.0f, 90.0f, 25.0f) == later);
    CHECK(at(20.0f, 270.0f, 50.0f) != later);
    // Без ветра облака стоят.
    CHECK(at(0.0f, 90.0f, 50.0f) == at(0.0f, 90.0f, 0.0f));
}

TEST_CASE("OpenGL: a cloud between the sun and a plane shades the plane")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    // Солнце высоко; камера смотрит на землю - белую плиту под собой.
    const auto ground = [&](float coverage) {
        CloudFrame sky(sunAt(70.0f, kNorth), Vec3(0.0f, -1.0f, -0.3f), coverage);
        sky.addCube(
            glm::scale(glm::translate(Mat4(1.0f), Vec3(0.0f, -0.05f, 0.0f)), Vec3(40.0f, 0.1f, 40.0f)),
            sky.materials.add(sky.frame, Vec4(1.0f), MaterialBlend::Opaque, kRough)
        );
        if (coverage <= 0.0f) {
            MaterialOverrides clear;
            clear.setFloat("clouds", 0.0f);
            sky.setSky(clear);
        }

        return averageColor(sky.render(*gl->renderer), kSize / 2, kSize / 2, kSize, 4).r;
    };
    const float sunlit = ground(0.0f);
    const float overcast = ground(1.0f);
    CAPTURE(sunlit);
    CAPTURE(overcast);
    CHECK(overcast < 0.3f * sunlit);
}

// Небо с облаками для глаз (по умолчанию пропущен): /tmp/clouds-*.png - день
// и закат к солнцу и от него, ясно и пасмурно.
TEST_CASE("OpenGL: cloud snapshots" * doctest::skip())
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    constexpr int kShot = 256;
    struct Shot {
        const char* name;
        float elevation;
        Vec3 look;
        float coverage;
        float exposure;
    };
    const Vec3 towards = glm::normalize(Vec3(0.0f, 0.35f, -1.0f));
    const Vec3 away = glm::normalize(Vec3(0.0f, 0.35f, 1.0f));
    for (const Shot& shot : {
             Shot{"noon", 50.0f, towards, 0.25f, kDaylightExposure},
             Shot{"noon-overcast", 50.0f, towards, 0.8f, kDaylightExposure},
             Shot{"sunset-towards", 2.0f, towards, 0.4f, kDaylightExposure * 8.0f},
             Shot{"sunset-away", 2.0f, away, 0.4f, kDaylightExposure * 8.0f},
         }) {
        CloudFrame sky(sunAt(shot.elevation, kNorth), shot.look, shot.coverage, shot.exposure);
        const std::vector<std::byte> pixels = sky.render(*gl->renderer, kShot);
        writeSnapshot(std::string("clouds-") + shot.name, pixels, kShot);
    }
}

namespace {

constexpr int kGiSize = 64;

// Сцена для GI: без неба, солнце вдоль sunDirection (пи люкс: белая
// поверхность к нему - 1 нит), камера в eye смотрит на target.
struct GiScene {
    test::TestMaterials materials;
    FrameData frame;
    std::size_t white = 0;

    GiScene(const Vec3& eye, const Vec3& target, const Vec3& sunDirection)
    {
        frame.views.push_back({
            .camera =
                {
                    .view = glm::lookAt(eye, target, Vec3(0.0f, 1.0f, 0.0f)),
                    .projection = math::perspective(glm::radians(60.0f), 1.0f, 0.1f, 100.0f),
                    .position = eye,
                },
            .exposure = {.factor = 0.5f},
        });
        setSun(sunDirection, ShadowMode::None);
        white = materials.add(frame, Vec4(1.0f), MaterialBlend::Opaque, kRough);
    }

    void setSun(const Vec3& direction, ShadowMode shadows)
    {
        frame.lights = {{
            .kind = LightKind::Directional,
            .direction = glm::normalize(direction),
            .color = Vec3(glm::pi<float>()),
            .sun = true,
            .shadows = shadows,
        }};
    }

    void addBox(const Vec3& center, const Vec3& size, std::size_t material, int layer = 0)
    {
        static const MeshData cube = makeCube();
        const Mat4 world = glm::scale(glm::translate(Mat4(1.0f), center), size);
        frame.drawItems.push_back({
            .mesh = &cube,
            .meshId = 1,
            .indexCount = static_cast<std::uint32_t>(cube.indices.size()),
            .world = world,
            .bounds = transformBounds(cube.bounds, world),
            .material = material,
            .layer = layer,
        });
    }

    // Сетка GI над коробкой от low до high, шаг spacing.
    void setGi(const Vec3& low, const Vec3& high, float spacing, int probesPerFrame, bool multipleBounces = true)
    {
        const IVec3 counts = glm::max(IVec3(glm::round((high - low) / spacing)) + 1, IVec3(2));
        frame.gi = GiVolumeData{
            .node = 1,
            .origin = low,
            .spacing = (high - low) / Vec3(counts - 1),
            .counts = counts,
            .probesPerFrame = probesPerFrame,
            .multipleBounces = multipleBounces,
        };
    }

    // Кадров frames подряд в одну цель; снимок последнего.
    std::vector<std::byte> draw(Renderer& renderer, RenderTarget& target, int frames)
    {
        std::vector<std::byte> pixels;
        for (int i = 0; i < frames; ++i) {
            renderer.render(frame, target);
            pixels = renderer.device().readPixels(target.color());
            renderer.present();
        }

        return pixels;
    }

    Vec3 colorAt(const std::vector<std::byte>& pixels, const Vec3& world) const
    {
        const Vec2 uv = screenOf(frame.views.front().camera, world);

        return averageColor(
            pixels,
            static_cast<int>(uv.x * kGiSize),
            static_cast<int>((1.0f - uv.y) * kGiSize),
            kGiSize,
            1
        );
    }
};

// Белый пол и красная стена при x = 1 лицом к -X; солнце светит на стену и
// пол сверху-слева. Камера смотрит на пол у основания стены.
struct RedWall : GiScene {
    RedWall()
        : GiScene(Vec3(-3.0f, 3.0f, 0.0f), Vec3(0.0f), Vec3(1.0f, -1.0f, 0.0f))
    {
        addBox(Vec3(0.0f, -0.05f, 0.0f), Vec3(20.0f, 0.1f, 20.0f), white);
        addBox(
            Vec3(1.1f, 2.0f, 0.0f),
            Vec3(0.2f, 4.0f, 10.0f),
            materials.add(frame, Vec4(1.0f, 0.05f, 0.05f, 1.0f), MaterialBlend::Opaque, kRough)
        );
    }
};

const Vec3 kNearRedWall(0.6f, 0.0f, 0.0f);

} // namespace

TEST_CASE("OpenGL: GI tints a white floor beside a sunlit red wall")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kGiSize, kGiSize);
    RedWall plain;
    const Vec3 without = plain.colorAt(plain.draw(renderer, *target, 1), kNearRedWall);
    RedWall bounced;
    bounced.setGi(Vec3(-4.0f, 0.0f, -4.0f), Vec3(4.0f, 3.0f, 4.0f), 1.0f, 64);
    const Vec3 with = bounced.colorAt(bounced.draw(renderer, *target, 8), kNearRedWall);
    CAPTURE(without);
    CAPTURE(with);
    CHECK(without.r == doctest::Approx(without.g).epsilon(0.02));
    CHECK(with.r > 1.1f * with.g);
    CHECK(with.r > without.r);
}

TEST_CASE("OpenGL: GI switched off or of intensity 0 draws the picture without it")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kGiSize, kGiSize);
    RedWall plain;
    const std::vector<std::byte> without = plain.draw(renderer, *target, 1);
    RedWall dark;
    dark.setGi(Vec3(-4.0f, 0.0f, -4.0f), Vec3(4.0f, 3.0f, 4.0f), 1.0f, 64);
    dark.frame.gi->intensity = 0.0f;
    CHECK(dark.draw(renderer, *target, 3) == without);
}

TEST_CASE("OpenGL: GI with multiple bounces is brighter than one bounce and settles")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kGiSize, kGiSize);
    const auto brightness = [&](bool multiple, int frames) {
        RedWall scene;
        // Белая стена напротив: свет ходит между стенами.
        scene.addBox(Vec3(-1.1f, 2.0f, 0.0f), Vec3(0.2f, 4.0f, 10.0f), scene.white);
        scene.setGi(Vec3(-4.0f, 0.0f, -4.0f), Vec3(4.0f, 3.0f, 4.0f), 1.0f, 512, multiple);
        const Vec3 color = scene.colorAt(scene.draw(renderer, *target, frames), kNearRedWall);

        return color.r + color.g + color.b;
    };
    const float single = brightness(false, 10);
    const float multiple = brightness(true, 10);
    CAPTURE(single);
    CAPTURE(multiple);
    CHECK(multiple > single * 1.01f);
    CHECK(brightness(true, 20) == doctest::Approx(multiple).epsilon(0.02));
}

TEST_CASE("OpenGL: GI does not leak the light of the sunlit side through a thin wall")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kGiSize, kGiSize);
    // Тонкая стена при x = 0, над правой стороной крыша; солнце почти сверху
    // светит на левую. Стена и крыша - на слое, которого камера сверху не
    // рисует: тени и пробы их видят, кадр - только пол.
    constexpr int kHidden = 1;
    const auto sides = [&](bool gi) {
        const Vec3 sun(0.0f, -1.0f, 0.2f);
        GiScene scene(Vec3(0.0f, 8.0f, 2.0f), Vec3(0.0f), sun);
        scene.frame.views.front().mask = LayerMask{1} << 0;
        scene.setSun(sun, ShadowMode::Hard);
        scene.addBox(Vec3(0.0f, -0.05f, 0.0f), Vec3(20.0f, 0.1f, 20.0f), scene.white);
        scene.addBox(Vec3(0.0f, 1.5f, 0.0f), Vec3(0.1f, 3.0f, 20.0f), scene.white, kHidden);
        scene.addBox(Vec3(5.0f, 3.05f, 0.0f), Vec3(10.0f, 0.1f, 20.0f), scene.white, kHidden);
        if (gi) {
            // Пробы по обе стороны стены, ни одной в ней.
            scene.setGi(Vec3(-3.0f, 0.0f, -3.0f), Vec3(3.0f, 2.0f, 3.0f), 2.0f, 512);
        }
        const std::vector<std::byte> pixels = scene.draw(renderer, *target, 3);

        return std::pair{
            scene.colorAt(pixels, Vec3(-0.6f, 0.0f, 0.0f)).r,
            scene.colorAt(pixels, Vec3(0.6f, 0.0f, 0.0f)).r
        };
    };
    const auto [litWithout, darkWithout] = sides(false);
    const auto [litWith, darkWith] = sides(true);
    CAPTURE(litWithout);
    CAPTURE(darkWithout);
    CAPTURE(litWith);
    CAPTURE(darkWith);
    // Под крышей прямого солнца нет; отражённый свет сквозь стену не идёт.
    CHECK(darkWithout < 0.05f * litWithout);
    CHECK(darkWith < 0.1f * litWith);
}

TEST_CASE("OpenGL: GI follows a moved sun within the frames of its update budget")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kGiSize, kGiSize);
    RedWall scene;
    constexpr int kBudget = 16;
    scene.setGi(Vec3(-4.0f, 0.0f, -4.0f), Vec3(4.0f, 3.0f, 4.0f), 2.0f, kBudget);
    const int probes = scene.frame.gi->counts.x * scene.frame.gi->counts.y * scene.frame.gi->counts.z;
    const int cycle = (probes + kBudget - 1) / kBudget;
    const std::vector<std::byte> before = scene.draw(renderer, *target, cycle * 2);
    // Солнце светит на стену почти вдоль неё: красного отражения меньше.
    scene.setSun(Vec3(0.2f, -1.0f, 0.0f), ShadowMode::None);
    const std::vector<std::byte> settled = scene.draw(renderer, *target, cycle);
    const std::vector<std::byte> later = scene.draw(renderer, *target, cycle);
    const Vec3 was = scene.colorAt(before, kNearRedWall);
    const Vec3 now = scene.colorAt(settled, kNearRedWall);
    const Vec3 then = scene.colorAt(later, kNearRedWall);
    CAPTURE(was);
    CAPTURE(now);
    CAPTURE(then);
    // За круг бюджета пробы сняты заново, дальше свет почти не меняется.
    CHECK(glm::length(now - was) > 0.02f);
    CHECK(glm::length(then - now) < 0.01f);
}

TEST_CASE("OpenGL: GI probes, once all captured, follow a light change over their refresh time, not every frame")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kGiSize, kGiSize);
    RedWall scene;
    constexpr int kBudget = 16;
    constexpr float kRefreshSeconds = 60.0f;
    scene.setGi(Vec3(-4.0f, 0.0f, -4.0f), Vec3(4.0f, 3.0f, 4.0f), 2.0f, kBudget);
    scene.frame.gi->refreshSeconds = kRefreshSeconds;
    scene.frame.deltaTime = 1.0f / 60.0f;
    const int probes = scene.frame.gi->counts.x * scene.frame.gi->counts.y * scene.frame.gi->counts.z;
    const int cycle = (probes + kBudget - 1) / kBudget;
    // Первый круг - полным бюджетом: пробы ещё не сняты.
    const std::vector<std::byte> before = scene.draw(renderer, *target, cycle * 2);
    scene.setSun(Vec3(0.2f, -1.0f, 0.0f), ShadowMode::None);
    // За круг бюджета при 60 к/с переснимается доля проб cycle / 3600: свет почти прежний.
    const std::vector<std::byte> soon = scene.draw(renderer, *target, cycle);
    // Секундные кадры: круг за 60 с проходит за 60 кадров.
    scene.frame.deltaTime = 1.0f;
    const std::vector<std::byte> later = scene.draw(renderer, *target, static_cast<int>(kRefreshSeconds) + cycle);
    const Vec3 was = scene.colorAt(before, kNearRedWall);
    const Vec3 then = scene.colorAt(soon, kNearRedWall);
    const Vec3 now = scene.colorAt(later, kNearRedWall);
    CAPTURE(was);
    CAPTURE(then);
    CAPTURE(now);
    // Прямой свет сменился сразу, отражённый - только когда пробы пересняты:
    // за круг бюджета (как без передышки) он ещё не догнал.
    CHECK(glm::length(now - then) > 0.02f);
    const std::vector<std::byte> after = scene.draw(renderer, *target, cycle);
    CHECK(glm::length(scene.colorAt(after, kNearRedWall) - now) < 0.01f);
}

TEST_CASE("OpenGL: screen-space GI adds the light of a near sunlit wall that the coarse probe grid misses")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kGiSize, kGiSize);
    const auto redness = [&](float screen) {
        RedWall scene;
        // Крупная сетка: проба на два метра.
        scene.setGi(Vec3(-4.0f, 0.0f, -4.0f), Vec3(4.0f, 4.0f, 4.0f), 4.0f, 64);
        scene.frame.gi->screenIntensity = screen;
        scene.frame.gi->screenRadius = kDefaultScreenGiRadius;
        const Vec3 color = scene.colorAt(scene.draw(renderer, *target, 12), kNearRedWall);

        return std::pair{color.r / std::max(color.g, 1e-4f), color};
    };
    const auto [probesOnly, probesColor] = redness(0.0f);
    const auto [withScreen, screenColor] = redness(1.0f);
    CAPTURE(probesOnly);
    CAPTURE(withScreen);
    CHECK(withScreen > probesOnly * 1.05f);
}

TEST_CASE("OpenGL: screen-space GI does not take the light of what was in front of a surface a frame ago")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    auto target = renderer.createRenderTarget(kGiSize, kGiSize);
    // Белые пол и стена при x = 1; перед стеной - жёлтая коробка, она
    // закрывает от камеры пол и низ стены. Коробку убирают: открывшееся не
    // должно взять жёлтый свет прошлого кадра с её места.
    const Vec3 floorBehind(0.6f, 0.0f, 0.0f);
    const Vec3 wallBehind(1.0f, 1.0f, 0.0f);
    const auto blueShare = [&](bool box) {
        GiScene scene(Vec3(-3.0f, 3.0f, 0.0f), Vec3(0.0f), Vec3(1.0f, -1.0f, 0.0f));
        scene.addBox(Vec3(0.0f, -0.05f, 0.0f), Vec3(20.0f, 0.1f, 20.0f), scene.white);
        scene.addBox(Vec3(1.1f, 2.0f, 0.0f), Vec3(0.2f, 4.0f, 10.0f), scene.white);
        scene.setGi(Vec3(-4.0f, 0.0f, -4.0f), Vec3(4.0f, 4.0f, 4.0f), 1.0f, 512);
        scene.frame.gi->screenIntensity = 1.0f;
        scene.frame.gi->screenRadius = kDefaultScreenGiRadius;
        if (box) {
            const std::size_t
                yellow = scene.materials.add(scene.frame, Vec4(1.0f, 1.0f, 0.02f, 1.0f), MaterialBlend::Opaque, kRough);
            scene.addBox(Vec3(0.3f, 0.75f, 0.0f), Vec3(0.6f, 1.5f, 1.5f), yellow);
            scene.draw(renderer, *target, 12);
            scene.frame.drawItems.pop_back();
        } else {
            scene.draw(renderer, *target, 12);
        }
        const std::vector<std::byte> pixels = scene.draw(renderer, *target, 1);
        const auto share = [&](const Vec3& world) {
            const Vec3 color = scene.colorAt(pixels, world);

            return color.b / std::max(0.5f * (color.r + color.g), 1e-4f);
        };

        return std::pair{share(floorBehind), share(wallBehind)};
    };
    const auto [floorPlain, wallPlain] = blueShare(false);
    const auto [floorRevealed, wallRevealed] = blueShare(true);
    CAPTURE(floorPlain);
    CAPTURE(wallPlain);
    CAPTURE(floorRevealed);
    CAPTURE(wallRevealed);
    CHECK(floorRevealed == doctest::Approx(floorPlain).epsilon(0.03));
    CHECK(wallRevealed == doctest::Approx(wallPlain).epsilon(0.03));
}

// GI для глаз (по умолчанию пропущен): /tmp/gi-off.png, gi-probes.png и
// gi-screen.png - белый пол и стены у красной стены на солнце.
TEST_CASE("OpenGL: GI snapshots" * doctest::skip())
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    Renderer& renderer = *gl->renderer;
    constexpr int kShot = 256;
    auto target = renderer.createRenderTarget(kShot, kShot);
    for (const int gi : {0, 1, 2}) {
        RedWall scene;
        scene.addBox(Vec3(-1.1f, 2.0f, 0.0f), Vec3(0.2f, 4.0f, 10.0f), scene.white);
        // Камера в коридоре между стенами смотрит вдоль него.
        const Vec3 eye(0.0f, 1.6f, 4.5f);
        scene.frame.views.front().camera.view = glm::lookAt(eye, Vec3(0.0f, 0.8f, 0.0f), Vec3(0.0f, 1.0f, 0.0f));
        scene.frame.views.front().camera.position = eye;
        if (gi > 0) {
            scene.setGi(Vec3(-4.0f, 0.0f, -4.0f), Vec3(4.0f, 3.0f, 4.0f), 1.0f, 512);
            scene.frame.gi->screenIntensity = gi == 2 ? 1.0f : 0.0f;
            scene.frame.gi->screenRadius = kDefaultScreenGiRadius;
        }
        constexpr std::array<const char*, 3> kNames{"gi-off", "gi-probes", "gi-screen"};
        writeSnapshot(kNames[static_cast<std::size_t>(gi)], scene.draw(renderer, *target, 12), kShot);
    }
}

namespace {

// Декаль кадра: коробка size с серединой center, повёрнутая rotation;
// проецирует вдоль своей -Z. Материал - шейдер Decal со значениями values.
DecalData decalOf(
    FrameData& frame,
    test::TestMaterials& materials,
    const Vec3& center,
    const Vec3& size,
    const std::map<std::string, std::vector<float>>& values,
    const Quat& rotation = Quat(1.0f, 0.0f, 0.0f, 0.0f)
)
{
    const Mat4 box = glm::translate(Mat4(1.0f), center) * glm::mat4_cast(rotation) * glm::scale(Mat4(1.0f), size);

    return {
        .worldToDecal = glm::inverse(box),
        .bounds = transformBounds({.min = Vec3(-0.5f), .max = Vec3(0.5f)}, box),
        .material = materials.addWithShader(frame, builtin::kDecalShader, values),
    };
}

// Красная декаль, меняющая только цвет.
const std::map<std::string, std::vector<float>> kRedDecal{
    {"baseColor", {1.0f, 0.0f, 0.0f, 1.0f}},
    {"affectsNormal", {0.0f}},
    {"affectsRoughness", {0.0f}},
};

// Белый куб перед камерой cameraAtZ(3), освещённый в лицевую грань, с
// декалями, которые ставит decals; картинка кадра.
std::vector<std::byte> decalFrame(
    Renderer& renderer,
    RenderTarget& target,
    const std::function<void(FrameData&, test::TestMaterials&)>& decals,
    float lux = 1.0f
)
{
    test::TestMaterials materials;
    drawCubeFrame(
        renderer,
        target,
        cameraAtZ(3.0f),
        Mat4(1.0f),
        noPostProcess(),
        0,
        nullptr,
        lux,
        [&](FrameData& frame) {
            decals(frame, materials);
            buildDecalGrid(frame);
        }
    );
    std::vector<std::byte> pixels = renderer.device().readPixels(target.color());
    renderer.present();

    return pixels;
}

// Пиксель картинки kSize x kSize, на который камера cameraAtZ(3) видит
// точку world (строки сверху вниз).
Pixel pixelOf(const std::vector<std::byte>& pixels, const Vec3& world)
{
    const Vec2 uv = screenOf(cameraAtZ(3.0f), world);

    return pixelAt(pixels, static_cast<int>(uv.x * kSize), static_cast<int>((1.0f - uv.y) * kSize), kSize);
}

bool reddish(const Pixel& pixel)
{
    return pixel[0] > pixel[1] + kDominantMargin && pixel[0] > pixel[2] + kDominantMargin;
}

bool neutral(const Pixel& pixel)
{
    constexpr int kNeutralMargin = 8;

    return std::abs(pixel[0] - pixel[1]) <= kNeutralMargin && std::abs(pixel[0] - pixel[2]) <= kNeutralMargin;
}

} // namespace

TEST_CASE("OpenGL: a red decal on a white surface colours exactly its box")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    auto target = gl->renderer->createRenderTarget(kSize, kSize);
    // Коробка - правая верхняя четверть лицевой грани куба (z = 0.5).
    const std::vector<std::byte> pixels = decalFrame(*gl->renderer, *target, [](FrameData& frame, auto& materials) {
        frame.decals.push_back(decalOf(frame, materials, {0.25f, 0.25f, 0.5f}, {0.4f, 0.4f, 0.4f}, kRedDecal));
    });
    CHECK(reddish(pixelOf(pixels, {0.25f, 0.25f, 0.5f})));
    CHECK(reddish(pixelOf(pixels, {0.1f, 0.4f, 0.5f})));
    // Снаружи коробки грань белая.
    CHECK(neutral(pixelOf(pixels, {-0.25f, -0.25f, 0.5f})));
    CHECK(neutral(pixelOf(pixels, {0.25f, -0.1f, 0.5f})));
    CHECK(neutral(pixelOf(pixels, {-0.1f, 0.25f, 0.5f})));
}

TEST_CASE("OpenGL: every one of many decals on one face is drawn")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    auto target = gl->renderer->createRenderTarget(kSize, kSize);
    // 7 x 7 красных пятен на лицевой грани куба (прежде на меш ложилось не
    // больше 16), между ними грань белая.
    constexpr int kSide = 7;
    constexpr float kStep = 0.12f;
    const auto spotAt = [](int i, int j) {
        return Vec3(
            (static_cast<float>(i) - (kSide - 1) * 0.5f) * kStep,
            (static_cast<float>(j) - (kSide - 1) * 0.5f) * kStep,
            0.5f
        );
    };
    const std::vector<std::byte> pixels = decalFrame(*gl->renderer, *target, [&](FrameData& frame, auto& materials) {
        for (int j = 0; j < kSide; ++j) {
            for (int i = 0; i < kSide; ++i) {
                frame.decals.push_back(decalOf(frame, materials, spotAt(i, j), {0.06f, 0.06f, 0.2f}, kRedDecal));
            }
        }
    });
    for (int j = 0; j < kSide; ++j) {
        for (int i = 0; i < kSide; ++i) {
            CAPTURE(i);
            CAPTURE(j);
            CHECK(reddish(pixelOf(pixels, spotAt(i, j))));
        }
    }
    CHECK(neutral(pixelOf(pixels, spotAt(0, 0) + Vec3(kStep * 0.5f, kStep * 0.5f, 0.0f))));
}

TEST_CASE("OpenGL: a decal that changes only roughness keeps the colour and makes the surface glossy")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    auto target = gl->renderer->createRenderTarget(kSize, kSize);
    const Vec3 middle(0.0f, 0.0f, 0.5f);
    const std::vector<std::byte> plain = decalFrame(*gl->renderer, *target, [](FrameData&, auto&) {
    });
    // Цвет декали красный, но цвет она не меняет; шероховатость - гладкая.
    const std::vector<std::byte> glossy = decalFrame(*gl->renderer, *target, [&](FrameData& frame, auto& materials) {
        frame.decals.push_back(decalOf(
            frame,
            materials,
            middle,
            Vec3(0.6f),
            {{"baseColor", {1.0f, 0.0f, 0.0f, 1.0f}},
             {"affectsColor", {0.0f}},
             {"affectsNormal", {0.0f}},
             {"roughness", {0.1f}}}
        ));
    });
    const Pixel before = pixelOf(plain, middle);
    const Pixel after = pixelOf(glossy, middle);
    CHECK(neutral(after));
    // Свет и камера прямо перед гранью: гладкая поверхность отражает их в глаз.
    CHECK(after[1] > before[1]);
}

TEST_CASE("OpenGL: a surface across the projection gets the decal only without the angle fade")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    auto target = gl->renderer->createRenderTarget(kSize, kSize);
    const Vec3 middle(0.0f, 0.0f, 0.5f);
    // Декаль проецирует вдоль -X: лицевая грань (нормаль +Z) - под 90 градусов.
    const Quat across = glm::angleAxis(glm::radians(90.0f), Vec3(0.0f, 1.0f, 0.0f));
    const auto withFade = [&](float fade) {
        return decalFrame(*gl->renderer, *target, [&](FrameData& frame, auto& materials) {
            DecalData decal = decalOf(frame, materials, middle, Vec3(0.6f), kRedDecal, across);
            decal.angleFade = fade;
            frame.decals.push_back(decal);
        });
    };
    CHECK(neutral(pixelOf(withFade(kDefaultDecalAngleFade), middle)));
    CHECK(reddish(pixelOf(withFade(0.0f), middle)));
}

TEST_CASE("OpenGL: an object outside the decal's layers gets nothing")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    auto target = gl->renderer->createRenderTarget(kSize, kSize);
    const Vec3 middle(0.0f, 0.0f, 0.5f);
    constexpr int kCharacterLayer = 3;
    const std::vector<std::byte> pixels = decalFrame(*gl->renderer, *target, [&](FrameData& frame, auto& materials) {
        frame.drawItems.front().layer = kCharacterLayer;
        DecalData decal = decalOf(frame, materials, middle, Vec3(0.6f), kRedDecal);
        decal.layers = kAllLayers & ~(LayerMask{1} << kCharacterLayer);
        frame.decals.push_back(decal);
    });
    CHECK(neutral(pixelOf(pixels, middle)));
}

TEST_CASE("OpenGL: a decal is lit as the surface: its brightness follows the light")
{
    const auto gl = openGl();
    if (!gl) {
        return;
    }
    auto target = gl->renderer->createRenderTarget(kSize, kSize);
    const Vec3 middle(0.0f, 0.0f, 0.5f);
    const auto redUnder = [&](float lux) {
        const std::vector<std::byte> pixels = decalFrame(
            *gl->renderer,
            *target,
            [&](FrameData& frame, auto& materials) {
                frame.decals.push_back(decalOf(frame, materials, middle, Vec3(0.6f), kRedDecal));
            },
            lux
        );

        return pixelOf(pixels, middle);
    };
    const Pixel dim = redUnder(0.5f);
    const Pixel bright = redUnder(2.0f);
    CHECK(reddish(bright));
    CHECK(dim[1] < kDominantMargin / 2);
    CHECK(bright[0] > dim[0] + kDominantMargin / 2);
}
