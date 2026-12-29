#include "yqlora/import/ModelLods.hpp"

#include <algorithm>
#include <charconv>
#include <map>
#include <string_view>

namespace yqlora {

namespace {

constexpr const char* kKeepKey = "keep";
constexpr const char* kScreenSizeKey = "screenSize";
// Порог первого уровня из файла без настройки и шаг к следующему.
constexpr float kFileLodScreenStep = 0.5f;

// Основное имя и номер уровня узла: "Rock_LOD2" - {"Rock", 2}; без суффикса
// - уровень 0.
std::pair<std::string_view, int> splitLodName(std::string_view name)
{
    const std::size_t at = name.rfind(kLodNodeSuffix);
    if (at == std::string_view::npos) {
        return {name, 0};
    }
    const std::string_view digits = name.substr(at + kLodNodeSuffix.size());
    int level = 0;
    const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), level);
    if (digits.empty() || error != std::errc{} || end != digits.data() + digits.size() || level < 0) {
        return {name, 0};
    }

    return {name.substr(0, at), level};
}

void eraseChild(std::vector<std::size_t>& list, std::size_t node)
{
    std::erase(list, node);
}

} // namespace

std::vector<LodSetting> readLodSettings(const nlohmann::json& import)
{
    const auto found = import.find(kLodsSetting);
    if (found == import.end() || !found->is_array()) {
        return defaultLodSettings();
    }
    std::vector<LodSetting> levels;
    for (const nlohmann::json& level : *found) {
        if (level.is_object()) {
            levels.push_back({
                .keep = level.value(kKeepKey, LodSetting{}.keep),
                .screenSize = level.value(kScreenSizeKey, kAutoLodScreenSize),
            });
        }
    }

    return levels;
}

void writeLodSettings(nlohmann::json& import, std::span<const LodSetting> levels)
{
    if (std::ranges::equal(levels, defaultLodSettings())) {
        import.erase(kLodsSetting);

        return;
    }
    nlohmann::json list = nlohmann::json::array();
    for (const LodSetting& level : levels) {
        nlohmann::json entry{{kKeepKey, level.keep}};
        if (level.screenSize != kAutoLodScreenSize) {
            entry[kScreenSizeKey] = level.screenSize;
        }
        list.push_back(std::move(entry));
    }
    import[kLodsSetting] = std::move(list);
}

std::vector<bool> attachFileLods(ModelData& model, std::vector<MeshData>& meshes, std::span<const LodSetting> levels)
{
    std::vector<bool> attached(meshes.size(), false);
    // Узлы с мешем по основному имени: уровень -> узел.
    std::map<std::string_view, std::map<int, std::size_t>> groups;
    for (std::size_t n = 0; n < model.nodes.size(); ++n) {
        if (model.nodes[n].mesh) {
            const auto [base, level] = splitLodName(model.nodes[n].name);
            groups[base].try_emplace(level, n);
        }
    }
    for (const auto& [base, nodes] : groups) {
        const auto first = nodes.find(0);
        if (first == nodes.end() || nodes.size() < 2) {
            continue;
        }
        const std::size_t target = *model.nodes[first->second].mesh;
        float screenSize = 1.0f;
        for (const auto& [level, node] : nodes) {
            if (level == 0) {
                continue;
            }
            const std::size_t source = *model.nodes[node].mesh;
            const auto setting = static_cast<std::size_t>(level - 1);
            // Пороги убывают от уровня к уровню, иначе уровень не наступил бы.
            screenSize = setting < levels.size() && levels[setting].screenSize > 0.0f
                             ? std::min(levels[setting].screenSize, screenSize)
                             : screenSize * kFileLodScreenStep;
            if (source != target && source < meshes.size() && target < meshes.size()) {
                appendLod(meshes[target], meshes[source], screenSize);
                attached[target] = true;
            }
            eraseChild(model.roots, node);
            for (ModelNode& parent : model.nodes) {
                eraseChild(parent.children, node);
            }
        }
    }

    return attached;
}

} // namespace yqlora
