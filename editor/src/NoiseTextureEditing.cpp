#include "yqlora/editor/NoiseTextureEditing.hpp"

#include "yqlora/core/JsonFile.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ResourceEditing.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/resource/ResourceCache.hpp"

#include <string>

namespace yqlora::editor {

TextureData noisePreview(const NoiseSettings& settings)
{
    return buildNoiseTexture({.width = kNoisePreviewSize, .height = kNoisePreviewSize}, Noise(settings));
}

std::optional<std::filesystem::path> NoiseTextureEditing::fileOf(ResourceId id) const
{
    const auto& project = m_session.project();
    const auto path = project ? project->resources().path(id) : std::nullopt;
    if (!path || path->extension() != kNoiseTextureFileExtension) {
        return std::nullopt;
    }

    return project->directory() / *path;
}

const NoiseTextureSettings* NoiseTextureEditing::settings(ResourceId id)
{
    if (id != m_id) {
        finish();
        m_id = id;
        m_settings.reset();
        const auto file = fileOf(id);
        const auto json = file ? readJsonFile(*file) : std::nullopt;
        std::string error;
        if (json) {
            m_settings = noiseTextureFromJson(*json, error);
        }
    }

    return m_settings ? &*m_settings : nullptr;
}

void NoiseTextureEditing::change(ResourceId id, const NoiseTextureSettings& settings)
{
    if (!this->settings(id)) {
        return;
    }
    if (!m_pending) {
        m_sinceWrite = 0.0f;
    }
    m_settings = settings;
    m_pending = true;
}

bool NoiseTextureEditing::finish()
{
    return !m_pending || write();
}

void NoiseTextureEditing::update(float deltaSeconds)
{
    if (!m_pending) {
        return;
    }
    m_sinceWrite += deltaSeconds;
    if (m_sinceWrite >= 1.0f / ResourceEditing::kWritesPerSecond) {
        write();
    }
}

bool NoiseTextureEditing::write()
{
    m_pending = false;
    m_sinceWrite = 0.0f;
    const auto file = fileOf(m_id);
    if (!file || !m_settings || !writeNoiseTextureFile(*file, *m_settings)) {
        log::error("Noise texture '{}' is not written", file ? toGenericUtf8(*file) : std::to_string(m_id));

        return false;
    }
    m_session.resources().reload(m_id);

    return true;
}

} // namespace yqlora::editor
