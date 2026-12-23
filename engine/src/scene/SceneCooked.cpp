#include "yqlora/resource/CookedFormat.hpp"
#include "yqlora/scene/SceneBranches.hpp"

namespace yqlora {

namespace {

// Дерево сцены или префаба - то же JSON-дерево в MessagePack: читается без
// разбора текста, а исходником для редактора и контроля версий остаётся JSON.
constexpr std::uint32_t kSceneTreeVersion = 1;

void writeTree(const SceneTree& tree, ByteWriter& out)
{
    out.writeJson(tree.root);
}

void readTree(ByteReader& in, SceneTree& tree)
{
    tree.root = in.readJson();
}

template <typename T>
void writeOf(const T& tree, ByteWriter& out)
{
    writeTree(tree, out);
}

template <typename T>
void readOf(ByteReader& in, T& tree)
{
    readTree(in, tree);
}

} // namespace

CookedFormat sceneCookedFormat()
{
    return cookedFormat<SceneData, writeOf<SceneData>, readOf<SceneData>>(kSceneTreeVersion);
}

CookedFormat prefabCookedFormat()
{
    return cookedFormat<PrefabData, writeOf<PrefabData>, readOf<PrefabData>>(kSceneTreeVersion);
}

} // namespace yqlora
