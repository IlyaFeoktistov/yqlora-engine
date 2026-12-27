#include "yqlora/editor/PostProcessEditing.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/Snapping.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/render/FogVolume.hpp"
#include "yqlora/render/GiVolume.hpp"
#include "yqlora/render/GraphicsSettings.hpp"
#include "yqlora/render/PostProcessVolume.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <array>
#include <string>

namespace yqlora::editor {

PostProcessEffects postProcessBelow(const Scene& scene, PostProcessLayerOwner owner)
{
    const PostProcessEffects& project = graphicsSettingsOf(scene.services()).postProcess;
    const RenderSystem* render = scene.system<RenderSystem>();
    const Camera3D* main = render ? render->mainCamera() : nullptr;
    if (owner == PostProcessLayerOwner::Camera || !main) {
        return project;
    }
    const std::array layers{PostProcessLayer{&main->postProcess()}};

    return blendPostProcess(project, layers);
}

std::span<const std::string_view> volumeTypes()
{
    static const std::array types{
        PostProcessVolume::staticTypeName(),
        FogVolume::staticTypeName(),
        GiVolume::staticTypeName(),
    };

    return types;
}

std::unique_ptr<Node3D> makeVolumeNode(const TypeRegistry& registry, std::string_view typeName)
{
    const TypeInfo* type = registry.find(typeName);
    std::unique_ptr<Component> component = type ? type->createComponent() : nullptr;
    if (!component) {
        return nullptr;
    }
    auto node = std::make_unique<Node3D>();
    node->setName(std::string(typeName));
    node->addComponent(std::move(component));

    return node;
}

Node3D* createVolume(EditorSession& session, std::string_view typeName, const SnapSettings& snap)
{
    Scene& scene = session.scene();
    std::unique_ptr<Node3D> node = makeVolumeNode(scene.services().registry(), typeName);
    if (!node) {
        return nullptr;
    }
    scene.updateTransforms();
    const Vec3 point = dropPoint(scene, session.viewRay(), snap);
    if (const auto* parent = dynamic_cast<const Node3D*>(scene.root())) {
        node->transform().setPosition(parent->toLocal(point));
    } else {
        node->transform().setPosition(point);
    }

    return dynamic_cast<Node3D*>(session.editing().addBranch(std::move(node), nullptr));
}

} // namespace yqlora::editor
