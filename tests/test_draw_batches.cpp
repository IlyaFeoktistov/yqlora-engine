#include "yqlora/render/DrawBatches.hpp"

#include <doctest/doctest.h>

#include <vector>

using namespace yqlora;

namespace {

constexpr std::uint32_t kCubeIndices = 36;

MeshData& cubeMesh()
{
    static MeshData mesh;

    return mesh;
}

DrawItem cubeAt(float x, std::size_t material = 0)
{
    return {
        .mesh = &cubeMesh(),
        .meshId = 1,
        .indexCount = kCubeIndices,
        .world = glm::translate(Mat4(1.0f), Vec3(x, 0.0f, 0.0f)),
        .material = material,
    };
}

std::vector<const DrawItem*> pointersTo(const std::vector<DrawItem>& items)
{
    std::vector<const DrawItem*> pointers;
    for (const DrawItem& item : items) {
        pointers.push_back(&item);
    }

    return pointers;
}

} // namespace

TEST_CASE("Draw batches: a thousand identical cubes are one call with their matrices in order")
{
    constexpr int kCubes = 1000;
    std::vector<DrawItem> items;
    for (int i = 0; i < kCubes; ++i) {
        items.push_back(cubeAt(static_cast<float>(i)));
    }
    const DrawBatches draws = batchDraws(pointersTo(items), BatchBy::Surface);

    REQUIRE(draws.batches.size() == 1);
    CHECK(draws.batches.front().item == &items.front());
    CHECK(draws.batches.front().firstInstance == 0);
    CHECK(draws.batches.front().instanceCount == kCubes);
    REQUIRE(draws.instances.size() == kCubes);
    CHECK(draws.instances[0].rows[0].w == 0.0f);
    CHECK(draws.instances[kCubes - 1].rows[0].w == static_cast<float>(kCubes - 1));
}

TEST_CASE("Draw batches: overrides, another material, mesh or index range split the groups")
{
    std::vector<DrawItem> items = {cubeAt(0.0f), cubeAt(1.0f), cubeAt(2.0f), cubeAt(3.0f, 1), cubeAt(4.0f, 1)};
    items[1].overrides = 0;
    items.push_back(cubeAt(5.0f));
    items.back().firstIndex = kCubeIndices / 2;
    items.back().indexCount = kCubeIndices / 2;
    items.push_back(cubeAt(6.0f));
    items.back().meshId = 2;

    const DrawBatches draws = batchDraws(pointersTo(items), BatchBy::Surface);

    // Группа 0 и 2, одиночка с заменой, группа материала 1, два одиночки.
    REQUIRE(draws.batches.size() == 5);
    CHECK(draws.batches[0].item == &items[0]);
    CHECK(draws.batches[0].instanceCount == 2);
    CHECK(draws.instances[draws.batches[0].firstInstance + 1].rows[0].w == 2.0f);
    CHECK(draws.batches[1].item == &items[1]);
    CHECK(draws.batches[1].instanceCount == 0);
    CHECK(draws.batches[2].item == &items[3]);
    CHECK(draws.batches[2].instanceCount == 2);
    CHECK(draws.batches[3].instanceCount == 0);
    CHECK(draws.batches[4].instanceCount == 0);
    CHECK(draws.instances.size() == 4);
}

TEST_CASE("Draw batches: shape groups ignore the material, a filter keeps subsets alone")
{
    std::vector<DrawItem> items = {cubeAt(0.0f, 0), cubeAt(1.0f, 1), cubeAt(2.0f, 2)};
    items[2].receiveShadows = false;

    CHECK(batchDraws(pointersTo(items), BatchBy::Surface).batches.size() == 3);
    const DrawBatches shapes = batchDraws(pointersTo(items), BatchBy::Shape);
    REQUIRE(shapes.batches.size() == 1);
    CHECK(shapes.batches.front().instanceCount == 3);

    const DrawBatches filtered = batchDraws(pointersTo(items), BatchBy::Shape, [&](const DrawItem& item) {
        return &item != &items[1];
    });
    REQUIRE(filtered.batches.size() == 2);
    CHECK(filtered.batches[0].instanceCount == 2);
    CHECK(filtered.batches[1].item == &items[1]);
    CHECK(filtered.batches[1].instanceCount == 0);
}

TEST_CASE("Draw batches: skinned, own-instanced and fading submeshes draw alone; separate draws keep the order")
{
    const std::vector<MeshInstance> own(3);
    std::vector<DrawItem> items = {cubeAt(0.0f), cubeAt(1.0f), cubeAt(2.0f), cubeAt(3.0f)};
    items[0].skinCount = 2;
    items[1].instances = &own;
    items[2].lodFade = 0.5f;

    const DrawBatches draws = batchDraws(pointersTo(items), BatchBy::Surface);
    REQUIRE(draws.batches.size() == 4);
    for (std::size_t i = 0; i < items.size(); ++i) {
        CHECK(draws.batches[i].item == &items[i]);
        CHECK(draws.batches[i].instanceCount == 0);
    }
    CHECK(draws.instances.empty());

    const DrawBatches separate = separateDraws(pointersTo(items));
    REQUIRE(separate.batches.size() == items.size());
    CHECK(separate.batches[3].item == &items[3]);
    CHECK(separate.instances.empty());
}
