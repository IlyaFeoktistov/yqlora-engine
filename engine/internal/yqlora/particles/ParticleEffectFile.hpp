#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/particles/ParticleEffect.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace yqlora {

// Эффект частиц из документа .yparticles (формат "ParticleEffect" версии
// 1): поля записи ParticleEffectData и список "modules", где у каждого
// модуля "type", "enabled" и поля его записи. Недостающее - по умолчанию,
// модуль неизвестного типа сохраняется как был (одно сообщение в лог на
// тип). nullopt и текст в error, если документ не эффект, его версия не
// читается или поле не того типа.
YQLORA_API std::optional<ParticleEffectData> particleEffectFromJson(const nlohmann::json& document, std::string& error);

YQLORA_API nlohmann::json particleEffectToJson(const ParticleEffectData& effect);

// Атомарно (platform::writeFileAtomically).
YQLORA_API bool writeParticleEffectFile(const std::filesystem::path& file, const ParticleEffectData& effect);

class YQLORA_API ParticleEffectLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
