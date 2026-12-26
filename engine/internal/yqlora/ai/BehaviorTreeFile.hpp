#pragma once

#include "yqlora/ai/BehaviorTree.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace yqlora {

// Дерево из документа .ybehavior (формат "BehaviorTree" версии 1): "keys" -
// список ключей доски ("name", "type" - Bool, Int, Float, String, Vector3
// или Node, "value"), "root" - узел: "type", "fields" (объект) и "children".
// Поля узлов здесь не проверяются: это делает buildBehaviorTree по реестру.
// nullopt и текст в error, если документ не дерево, версия не читается или
// ключ не того вида.
YQLORA_API std::optional<BehaviorTreeData> behaviorTreeFromJson(const nlohmann::json& document, std::string& error);

YQLORA_API nlohmann::json behaviorTreeToJson(const BehaviorTreeData& tree);

// Атомарно (platform::writeFileAtomically).
YQLORA_API bool writeBehaviorTreeFile(const std::filesystem::path& file, const BehaviorTreeData& tree);

class YQLORA_API BehaviorTreeLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
