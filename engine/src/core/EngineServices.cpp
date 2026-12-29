#include "yqlora/core/EngineServices.hpp"

#include "yqlora/debug/FrameStats.hpp"

#include "yqlora/audio/AudioChoice.hpp"
#include "yqlora/audio/AudioRuntime.hpp"

#include "yqlora/core/Display.hpp"
#include "yqlora/core/SaveData.hpp"
#include "yqlora/i18n/GameLanguage.hpp"
#include "yqlora/input/Cursor.hpp"
#include "yqlora/input/Input.hpp"
#include "yqlora/input/InputBindings.hpp"
#include "yqlora/input/InputContexts.hpp"
#include "yqlora/physics/PhysicsRuntime.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/render/GraphicsChoice.hpp"
#include "yqlora/resource/EngineLoaders.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/PrefabBases.hpp"
#include "yqlora/text/FontCache.hpp"

namespace yqlora {

EngineServices::EngineServices(const Input& input, const TypeRegistry& registry)
    : m_input(input)
    , m_registry(registry)
    , m_cursor(std::make_shared<Cursor>())
    , m_display(std::make_shared<Display>())
    , m_graphics(std::make_shared<GraphicsChoice>())
    , m_audioChoice(std::make_shared<AudioChoice>())
    , m_inputBindings(std::make_shared<InputBindings>(*this))
    , m_language(std::make_shared<GameLanguage>(*this))
    , m_inputContexts(std::make_shared<InputContexts>())
    , m_resources(std::make_shared<ResourceCache>())
    , m_prefabBases(std::make_shared<PrefabBases>())
    , m_fonts(std::make_shared<FontCache>(*m_resources))
    , m_physics(std::make_shared<PhysicsRuntime>())
    , m_audio(std::make_shared<AudioRuntime>())
    , m_saveData(std::make_shared<SaveData>())
    , m_stats(std::make_shared<FrameStats>())
{
    addEngineLoaders(*m_resources);
}

EngineServices::EngineServices(const Input& input, const EngineServices& shared)
    : m_input(input)
    , m_registry(shared.m_registry)
    , m_project(shared.m_project)
    , m_cursor(std::make_shared<Cursor>())
    , m_display(std::make_shared<Display>())
    , m_graphics(std::make_shared<GraphicsChoice>())
    , m_audioChoice(std::make_shared<AudioChoice>())
    , m_inputBindings(std::make_shared<InputBindings>(*this))
    , m_language(std::make_shared<GameLanguage>(*this))
    , m_inputContexts(std::make_shared<InputContexts>())
    , m_resources(shared.m_resources)
    , m_prefabBases(shared.m_prefabBases)
    , m_fonts(shared.m_fonts)
    , m_physics(shared.m_physics)
    , m_audio(shared.m_audio)
    , m_saveData(shared.m_saveData)
    , m_stats(shared.m_stats)
{
}

EngineServices::~EngineServices() = default;

void EngineServices::setProject(Project* project)
{
    m_project = project;
    m_resources->setProject(project);
}

const EngineServices& EngineServices::none()
{
    // Неизменяемый пустой объект, а не общее состояние: изменить его нельзя.
    static const Input input;
    static const TypeRegistry registry;
    static const EngineServices services(input, registry);

    return services;
}

} // namespace yqlora
