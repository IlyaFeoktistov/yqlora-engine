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
    effects.ambientOcclusion.enabled = false;
    effects.volumetricFog.enabled = false;
    effects.depthOfField.enabled = false;
    effects.motionBlur.enabled = false;
    effects.vignette.enabled = false;
    effects.filmGrain.enabled = false;
    effects.chromaticAberration.enabled = false;
    effects.lensDistortion.enabled = false;
    effects.lensFlare.enabled = false;
    effects.lensDirt.enabled = false;
    effects.lightShafts.enabled = false;
    effects.outline.enabled = false;
    effects.posterize.enabled = false;
    effects.pixelate.enabled = false;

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

void PostProcessSettings::overrideFrom(std::string_view path, const PostProcessEffects& below)
{
    const std::optional<FieldIndex> index = fieldIndex(path);
    if (!index || overridden(path)) {
        return;
    }
    using Storage = PropertyStorage<PostProcessEffects>;
    RecordValue values = Storage::store(effects);
    const RecordValue source = Storage::store(below);
    std::get<RecordValue>(values.fields[index->effect])
        .fields[index->field] = std::get<RecordValue>(source.fields[index->effect]).fields[index->field];
    effects = Storage::load(values);
    setOverridden(path, true);
}

namespace {

// Свои эффекты слоя поверх тех, что под ним: того же материала - доля
// смешивается, нового - доля растёт от нуля по весу.
void blendCustom(std::vector<PostProcessEffect>& below, const std::vector<PostProcessEffect>& above, float weight)
{
    const float t = std::clamp(weight, 0.0f, 1.0f);
    for (const PostProcessEffect& effect : above) {
        const auto same = std::ranges::find(below, effect.material, &PostProcessEffect::material);
        if (same == below.end()) {
            below.push_back(effect);
            below.back().intensity = effect.intensity * t;
            continue;
        }
        same->intensity += (effect.intensity - same->intensity) * t;
        // Где и когда рисуется - от слоя, который весит больше половины.
        if (t >= 0.5f) {
            same->point = effect.point;
            same->order = effect.order;
        }
    }
}

} // namespace

PostProcessEffects blendPostProcess(const PostProcessEffects& defaults, std::span<const PostProcessLayer> layers)
{
    using Storage = PropertyStorage<PostProcessEffects>;
    std::vector<PostProcessEffect> custom = defaults.custom;
    for (const PostProcessLayer& layer : layers) {
        if (layer.settings && layer.weight > 0.0f) {
            blendCustom(custom, layer.settings->effects.custom, layer.weight);
        }
    }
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

    PostProcessEffects effects = Storage::load(result);
    effects.custom = std::move(custom);

    return effects;
}

} // namespace yqlora
