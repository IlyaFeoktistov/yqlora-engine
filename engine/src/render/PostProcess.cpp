#include "yqlora/render/PostProcess.hpp"

#include "yqlora/reflection/PropertyBlend.hpp"

#include <algorithm>
#include <optional>

namespace yqlora {

namespace {

// Место поля в RecordValue эффектов: номер эффекта и номер поля в нём.
struct FieldIndex {
    std::size_t effect = 0;
    std::size_t field = 0;
};

std::optional<FieldIndex> fieldIndex(std::string_view path)
{
    const std::size_t separator = path.find(PostProcessSettings::kPathSeparator);
    if (separator == std::string_view::npos) {
        return std::nullopt;
    }
    const std::string_view effectName = path.substr(0, separator);
    const std::string_view fieldName = path.substr(separator + 1);
    const std::vector<Property>& effects = recordProperty<PostProcessEffects>().fields();
    for (std::size_t effect = 0; effect < effects.size(); ++effect) {
        if (effects[effect].name() != effectName) {
            continue;
        }
        const std::vector<Property>& fields = effects[effect].fields();
        for (std::size_t field = 0; field < fields.size(); ++field) {
            if (fields[field].name() == fieldName) {
                return FieldIndex{effect, field};
            }
        }
    }

    return std::nullopt;
}

} // namespace

PostProcessEffects noPostProcess()
{
    PostProcessEffects effects;
    effects.autoExposure.enabled = false;
    effects.bloom.enabled = false;
    effects.antialiasing.mode = AntialiasingMode::None;
    effects.depthOfField.enabled = false;
    effects.motionBlur.enabled = false;
    effects.vignette.enabled = false;
    effects.filmGrain.enabled = false;
    effects.chromaticAberration.enabled = false;
    effects.lensDistortion.enabled = false;
    effects.lensFlare.enabled = false;
    effects.lensDirt.enabled = false;
    effects.lightShafts.enabled = false;

    return effects;
}

bool PostProcessSettings::overridden(std::string_view path) const
{
    return std::ranges::find(overrides, path) != overrides.end();
}

void PostProcessSettings::setOverridden(std::string_view path, bool on)
{
    if (on == overridden(path)) {
        return;
    }
    if (on) {
        overrides.emplace_back(path);
    } else {
        std::erase(overrides, path);
    }
}

PostProcessEffects blendPostProcess(const PostProcessEffects& defaults, std::span<const PostProcessLayer> layers)
{
    using Storage = PropertyStorage<PostProcessEffects>;
    RecordValue result = Storage::store(defaults);
    for (const PostProcessLayer& layer : layers) {
        if (!layer.settings || layer.weight <= 0.0f || layer.settings->overrides.empty()) {
            continue;
        }
        const RecordValue values = Storage::store(layer.settings->effects);
        for (const std::string& path : layer.settings->overrides) {
            const std::optional<FieldIndex> index = fieldIndex(path);
            if (!index) {
                continue;
            }
            PropertyValue& below = std::get<RecordValue>(result.fields[index->effect]).fields[index->field];
            const PropertyValue& above = std::get<RecordValue>(values.fields[index->effect]).fields[index->field];
            below = blendProperty(below, above, layer.weight);
        }
    }

    return Storage::load(result);
}

} // namespace yqlora
