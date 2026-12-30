#pragma once

#include "yqlora/noise/NoiseTexture.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <filesystem>
#include <optional>

namespace yqlora::editor {

class EditorSession;

inline constexpr int kNoisePreviewSize = 256;

// Превью шума в инспекторе: kNoisePreviewSize в квадрате, растянутое от
// чёрного до белого.
TextureData noisePreview(const NoiseSettings& settings);

// Правка настроек текстуры шума в инспекторе. В кэше ресурсов у неё готовая
// картинка, а не настройки, поэтому настройки читаются из файла и пишутся в
// него, а картинку кэш строит заново после записи. Файл пишется, когда
// правка закончена, и не чаще ResourceEditing::kWritesPerSecond раз в
// секунду при долгом перетаскивании: большая картинка строится не мгновенно.
class NoiseTextureEditing {
public:
    explicit NoiseTextureEditing(EditorSession& session)
        : m_session(session)
    {
    }

    // Настройки текстуры шума id: правленые или из её файла. nullptr - id не
    // текстура шума проекта или файл не читается. Другой id дописывает
    // правку прежнего.
    const NoiseTextureSettings* settings(ResourceId id);

    void change(ResourceId id, const NoiseTextureSettings& settings);

    // Правка закончена: файл пишется, если менялся. false, если не записался.
    bool finish();

    void update(float deltaSeconds);

    bool pending() const
    {
        return m_pending;
    }

private:
    std::optional<std::filesystem::path> fileOf(ResourceId id) const;
    bool write();

    EditorSession& m_session;
    ResourceId m_id = 0;
    std::optional<NoiseTextureSettings> m_settings;
    bool m_pending = false;
    float m_sinceWrite = 0.0f;
};

} // namespace yqlora::editor
