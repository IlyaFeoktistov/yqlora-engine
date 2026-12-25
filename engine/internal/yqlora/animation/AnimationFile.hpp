#pragma once

#include "yqlora/animation/Animation.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace yqlora {

// Анимация из документа .yanim (формат "Animation" версии 1): "length",
// "loop", "tracks" (у дорожки "node", "component", "property", "type" и
// "keys", у ключа "time", "value", "tangent", у Free "inSlope" и "outSlope"),
// "events". Дорожка, которая не читается (тип не анимируется, ключ не того
// типа), сохраняется как была, с одним сообщением в лог. nullopt и текст в
// error, если документ не анимация или его версия не читается.
YQLORA_API std::optional<AnimationData> animationFromJson(const nlohmann::json& document, std::string& error);

YQLORA_API nlohmann::json animationToJson(const AnimationData& animation);

// Атомарно (platform::writeFileAtomically).
YQLORA_API bool writeAnimationFile(const std::filesystem::path& file, const AnimationData& animation);

class YQLORA_API AnimationLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
