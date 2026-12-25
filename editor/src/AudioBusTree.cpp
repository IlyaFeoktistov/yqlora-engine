#include "yqlora/editor/AudioBusTree.hpp"

#include "yqlora/audio/AudioSettings.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/SettingsEditing.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"

#include <algorithm>
#include <format>
#include <map>

namespace yqlora::editor {

namespace {

constexpr std::string_view kBusesProperty = "buses";
constexpr std::string_view kNewBusName = "Bus";

} // namespace

std::vector<BusRow> audioBusTree(const std::vector<AudioBus>& buses)
{
    // Шина по имени - первая с таким именем, как у движка.
    const auto find = [&](std::string_view name) -> const AudioBus* {
        const auto found = std::ranges::find(buses, name, &AudioBus::name);

        return found != buses.end() ? &*found : nullptr;
    };
    std::map<std::string, std::vector<std::size_t>, std::less<>> children;
    std::vector<std::size_t> roots;
    for (std::size_t i = 0; i < buses.size(); ++i) {
        const std::string parent = audioBusParent(buses[i], find);
        const AudioBus* parentBus = parent.empty() ? nullptr : find(parent);
        if (find(buses[i].name) != &buses[i] || !parentBus) {
            roots.push_back(i);
        } else {
            children[parent].push_back(i);
        }
    }
    std::vector<BusRow> rows;
    const auto visit = [&](const auto& self, std::size_t index, int depth) -> void {
        rows.push_back({index, depth});
        const auto found = children.find(buses[index].name);
        if (found == children.end() || find(buses[index].name) != &buses[index]) {
            return;
        }
        for (const std::size_t child : found->second) {
            self(self, child, depth + 1);
        }
    };
    for (const std::size_t root : roots) {
        visit(visit, root, 0);
    }

    return rows;
}

std::vector<AudioBus> projectAudioBuses(const EditorSession& session)
{
    const auto& project = session.project();

    return project ? project->settings().get<AudioSettings>().buses() : std::vector<AudioBus>{};
}

const Property* audioBusesProperty(const EditorSession& session)
{
    const TypeInfo* type = session.registry().find<AudioSettings>();
    if (!type) {
        return nullptr;
    }
    const auto properties = session.registry().properties(*type);
    const auto found = std::ranges::find(properties, kBusesProperty, &Property::name);

    return found != properties.end() ? *found : nullptr;
}

bool setAudioBuses(EditorSession& session, const std::vector<AudioBus>& buses)
{
    auto& project = session.project();
    const Property* property = audioBusesProperty(session);
    if (!project || !property || projectAudioBuses(session) == buses) {
        return false;
    }

    return session.settingsEditing().setProperty(
        project->settings().get<AudioSettings>(),
        *property,
        PropertyValue{PropertyStorage<std::vector<AudioBus>>::store(buses)}
    );
}

bool setAudioBus(EditorSession& session, std::size_t index, const AudioBus& bus)
{
    std::vector<AudioBus> buses = projectAudioBuses(session);
    if (index >= buses.size()) {
        return false;
    }
    buses[index] = bus;

    return setAudioBuses(session, buses);
}

std::string newAudioBusName(const std::vector<AudioBus>& buses)
{
    std::string name(kNewBusName);
    for (int number = 2; std::ranges::find(buses, name, &AudioBus::name) != buses.end(); ++number) {
        name = std::format("{} {}", kNewBusName, number);
    }

    return name;
}

} // namespace yqlora::editor
