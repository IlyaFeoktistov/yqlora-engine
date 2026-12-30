#include "yqlora/editor/ui/panels/ResourceInspector.hpp"

#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/inspectors/AudioClipInspector.hpp"
#include "yqlora/editor/ui/inspectors/FoliageInspector.hpp"
#include "yqlora/editor/ui/inspectors/FontInspector.hpp"
#include "yqlora/editor/ui/inspectors/MaterialInspector.hpp"
#include "yqlora/editor/ui/inspectors/ModelInspector.hpp"
#include "yqlora/editor/ui/inspectors/ParticleEffectInspector.hpp"
#include "yqlora/editor/ui/inspectors/RecordResourceInspector.hpp"
#include "yqlora/editor/ui/inspectors/ShaderInspector.hpp"
#include "yqlora/editor/ui/inspectors/TerrainInspector.hpp"
#include "yqlora/editor/ui/inspectors/TextureInspector.hpp"
#include "yqlora/editor/ui/inspectors/ThemeInspector.hpp"
#include "yqlora/editor/ui/inspectors/TranslationInspector.hpp"
#include "yqlora/editor/ui/style/ResourceIcons.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"

#include "yqlora/audio/AudioClip.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/ui/inspectors/NoiseInspectors.hpp"
#include "yqlora/foliage/FoliageData.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/i18n/Translation.hpp"
#include "yqlora/material/MaterialData.hpp"
#include "yqlora/model/ModelData.hpp"
#include "yqlora/noise/NoiseFile.hpp"
#include "yqlora/noise/NoiseTexture.hpp"
#include "yqlora/particles/ParticleEffect.hpp"
#include "yqlora/physics/PhysicsMaterialData.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/shader/ShaderData.hpp"
#include "yqlora/terrain/TerrainLayerData.hpp"
#include "yqlora/text/FontData.hpp"
#include "yqlora/ui/Theme.hpp"

#include <imgui.h>

#include <string>

namespace yqlora::editor {

ResourceInspector::ResourceInspector()
{
    m_inspectors.emplace(ModelData::kResourceKind, std::make_unique<ModelInspector>());
    m_inspectors.emplace(TextureData::kResourceKind, std::make_unique<TextureInspector>());
    m_inspectors.emplace(MaterialData::kResourceKind, std::make_unique<MaterialInspector>());
    m_inspectors.emplace(ShaderData::kResourceKind, std::make_unique<ShaderInspector>());
    m_inspectors.emplace(
        PhysicsMaterialData::kResourceKind,
        std::make_unique<RecordResourceInspector<PhysicsMaterialData>>()
    );
    m_inspectors.emplace(
        TerrainLayerData::kResourceKind,
        std::make_unique<RecordResourceInspector<TerrainLayerData>>()
    );
    m_inspectors.emplace(TerrainData::kResourceKind, std::make_unique<TerrainInspector>());
    m_inspectors.emplace(FoliageData::kResourceKind, std::make_unique<FoliageInspector>());
    m_inspectors.emplace(FontData::kResourceKind, std::make_unique<FontInspector>());
    m_inspectors.emplace(ThemeData::kResourceKind, std::make_unique<ThemeInspector>());
    m_inspectors.emplace(TranslationData::kResourceKind, std::make_unique<TranslationInspector>());
    m_inspectors.emplace(ParticleEffectData::kResourceKind, std::make_unique<ParticleEffectInspector>());
    m_inspectors.emplace(AudioClipData::kResourceKind, std::make_unique<AudioClipInspector>());
    m_inspectors.emplace(NoiseData::kResourceKind, std::make_unique<NoiseInspector>());
    m_fileInspectors.emplace(kNoiseTextureFileExtension, std::make_unique<NoiseTextureInspector>());
}

ResourceInspector::~ResourceInspector() = default;

void ResourceInspector::draw(EditorContext& context, const ResourceInspection& inspection)
{
    ResourceKindInspector* inspector = nullptr;
    if (const auto byFile = m_fileInspectors.find(toGenericUtf8(inspection.path.extension()));
        byFile != m_fileInspectors.end() && inspection.nestedKey.empty()) {
        inspector = byFile->second.get();
    } else if (const auto byKind = m_inspectors.find(inspection.kind); byKind != m_inspectors.end()) {
        inspector = byKind->second.get();
    }
    if (inspection.id != m_id) {
        m_id = inspection.id;
        for (auto* inspectors : {&m_inspectors, &m_fileInspectors}) {
            for (auto& [kind, each] : *inspectors) {
                each->reset();
            }
        }
    }
    const bool nested = !inspection.nestedKey.empty();
    ImGui::Text("%s  %s", resourceIcon(inspection.kind), inspection.name.c_str());
    const std::string kindName = inspection.kind.empty() ? tr("editor.resource.file")
                                                         : tr("editor.resourceKind." + std::string(inspection.kind));
    ImGui::TextDisabled("%s", kindName.c_str());
    if (inspection.path.empty()) {
        ImGui::TextDisabled("%s", tr("editor.resource.builtin").c_str());
    } else {
        ImGui::SetItemTooltip("%s", toGenericUtf8(inspection.path).c_str());
    }
    if (nested) {
        ImGui::TextDisabled("%s: %s", tr("editor.resource.nested").c_str(), toGenericUtf8(inspection.path).c_str());
    }

    if (inspection.status && inspection.status->state != ResourceState::Ready) {
        const char* key = inspection.status->state == ResourceState::Missing ? "editor.resource.missing"
                                                                             : "editor.resource.notLoaded";
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(
            toImVec4(context.theme.colors().errorText),
            "%s: %s",
            tr(key).c_str(),
            inspection.status->message.c_str()
        );
        ImGui::PopTextWrapPos();
    }
    if (inspector) {
        inspector->draw(context, inspection.id);
    }
}

} // namespace yqlora::editor
