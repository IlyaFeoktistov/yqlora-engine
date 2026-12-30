#include "yqlora/editor/ImpostorBaking.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ResourceInspection.hpp"
#include "yqlora/material/MaterialData.hpp"
#include "yqlora/model/ModelData.hpp"
#include "yqlora/platform/Files.hpp"
#include "yqlora/render/ImpostorBaker.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/Renderer.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/resource/ResourceDatabase.hpp"

#include <algorithm>
#include <span>
#include <string_view>

#define XXH_INLINE_ALL
#include <xxhash.h>

namespace yqlora::editor {

namespace fs = std::filesystem;

namespace {

constexpr const char* kFramesField = "frames";
constexpr const char* kFrameSizeField = "frameSize";
constexpr const char* kHemisphereField = "hemisphere";
constexpr const char* kScreenSizeField = "screenSize";
// Порог доли экрана: больше единицы меш уже занимает весь экран.
constexpr float kMaxScreenSize = 1.0f;

// Файл импостеров модели: рядом, с тем же именем и расширением импостеров.
fs::path impostorFileOf(const fs::path& model)
{
    return fromUtf8(toGenericUtf8(model) + std::string(kImpostorFileExtension));
}

// Хеш всего, из чего печётся модель: настройки, меши, материалы подмешей и их
// текстуры. Сменилось что угодно из этого - импостеры устарели.
class SourceHash {
public:
    SourceHash()
        : m_state(XXH3_createState())
    {
        XXH3_64bits_reset(m_state);
    }

    ~SourceHash()
    {
        XXH3_freeState(m_state);
    }

    SourceHash(const SourceHash&) = delete;
    SourceHash& operator=(const SourceHash&) = delete;

    template <typename T>
    void add(const T& value)
    {
        XXH3_64bits_update(m_state, &value, sizeof(T));
    }

    template <typename T>
    void addSpan(std::span<const T> values)
    {
        add(values.size());
        XXH3_64bits_update(m_state, values.data(), values.size_bytes());
    }

    void addText(std::string_view text)
    {
        add(text.size());
        XXH3_64bits_update(m_state, text.data(), text.size());
    }

    std::uint64_t digest() const
    {
        return XXH3_64bits_digest(m_state);
    }

private:
    XXH3_state_t* m_state;
};

} // namespace

std::optional<ImpostorSettings> readImpostorSetting(const nlohmann::json& import)
{
    const auto found = import.find(kImpostorSetting);
    if (found == import.end() || !found->is_object()) {
        return std::nullopt;
    }
    ImpostorSettings settings;
    settings.frames = std::clamp(found->value(kFramesField, settings.frames), kMinImpostorFrames, kMaxImpostorFrames);
    settings.frameSize = std::clamp(
        found->value(kFrameSizeField, settings.frameSize),
        kMinImpostorFrameSize,
        kMaxImpostorFrameSize
    );
    settings.hemisphere = found->value(kHemisphereField, settings.hemisphere);
    settings.screenSize = std::clamp(found->value(kScreenSizeField, settings.screenSize), 0.0f, kMaxScreenSize);

    return settings;
}

void writeImpostorSetting(nlohmann::json& import, const std::optional<ImpostorSettings>& settings)
{
    if (!settings) {
        import.erase(kImpostorSetting);

        return;
    }
    import[kImpostorSetting] = {
        {kFramesField, settings->frames},
        {kFrameSizeField, settings->frameSize},
        {kHemisphereField, settings->hemisphere},
        {kScreenSizeField, settings->screenSize},
    };
}

ImpostorBaking::ImpostorBaking(EditorSession& session)
    : m_session(session)
{
}

bool ImpostorBaking::baking(ResourceId model) const
{
    return m_job && m_job->model == model;
}

float ImpostorBaking::progress() const
{
    if (!m_job || m_job->meshes.empty()) {
        return 0.0f;
    }

    return static_cast<float>(m_job->baked.size()) / static_cast<float>(m_job->meshes.size());
}

void ImpostorBaking::check(ResourceId model)
{
    m_checked.erase(model);
    m_urgent = model;
}

void ImpostorBaking::update(Renderer& renderer)
{
    const auto& project = m_session.project();
    if (!project) {
        m_job.reset();

        return;
    }
    if (m_job) {
        bakeNext(renderer);

        return;
    }
    const ResourceDatabase& database = project->resources();
    if (database.filesRevision() != m_filesRevision || m_models.empty()) {
        m_filesRevision = database.filesRevision();
        m_models.clear();
        for (const auto& [id, path] : database.paths()) {
            if (m_session.resources().kindOf(path) == kinds::kModel) {
                m_models.push_back(id);
            }
        }
    }
    if (m_urgent) {
        const ResourceId model = *m_urgent;
        m_urgent.reset();
        checkModel(model);

        return;
    }
    if (!m_models.empty()) {
        checkModel(m_models[m_next++ % m_models.size()]);
    }
}

void ImpostorBaking::checkModel(ResourceId model)
{
    std::optional<Project>& project = m_session.project();
    ResourceDatabase& database = project->resources();
    ResourceCache& cache = m_session.resources();
    const auto path = database.path(model);
    if (!path) {
        return;
    }
    const fs::path file = impostorFileOf(*path);
    const std::optional<ImpostorSettings> settings = readImpostorSetting(importSettingsOf(m_session, model));
    if (!settings) {
        // Настройку сняли: файл модели больше не нужен.
        if (database.id(file) != 0) {
            std::error_code ec;
            fs::remove(project->directory() / file, ec);
            database.removed(file);
        }
        m_checked.erase(model);

        return;
    }
    const LoadedData<ModelData> data = cache.get<ModelData>(model);
    if (!data) {
        return;
    }
    // Меши модели с материалами их подмешей по слотам.
    const auto& nested = database.subresources(model);
    const auto idOf = [&](const std::string& key) {
        const auto found = nested.find(key);

        return found != nested.end() ? found->second : ResourceId{0};
    };
    Job job{.model = model, .settings = *settings};
    std::uint64_t revisions = data.revision;
    SourceHash hash;
    hash.add(settings->frames);
    hash.add(settings->frameSize);
    hash.add(settings->hemisphere);
    hash.add(settings->screenSize);
    for (const std::string& key : data.data->meshes) {
        const ResourceId id = idOf(key);
        const LoadedData<MeshData> mesh = cache.get<MeshData>(id);
        // Меш со скином гнётся: картинка одной позы ему не годится.
        if (!mesh || !mesh.data->skin.empty()) {
            continue;
        }
        Mesh entry{.key = key, .id = id};
        revisions += mesh.revision;
        hash.addText(key);
        hash.addSpan(std::span<const Vertex>(mesh.data->vertices));
        hash.addSpan(std::span<const std::uint32_t>(mesh.data->indices));
        for (const SubMesh& submesh : mesh.data->submeshes) {
            const ResourceId material = submesh.sourceMaterial ? idOf(data.data->materials.at(
                                                                     static_cast<std::size_t>(*submesh.sourceMaterial)
                                                                 ))
                                                               : ResourceId{0};
            entry.materials.push_back(material);
            hash.add(submesh.firstIndex);
            hash.add(submesh.indexCount);
            const LoadedData<MaterialData> values = cache.get<MaterialData>(material);
            if (!values) {
                continue;
            }
            revisions += values.revision;
            hash.add(values.data->shader);
            hash.add(values.data->blend);
            hash.add(values.data->cull);
            for (const auto& [name, numbers] : values.data->values) {
                hash.addText(name);
                hash.addSpan(std::span<const float>(numbers));
            }
            for (const auto& [name, texture] : values.data->textures) {
                hash.addText(name);
                const LoadedData<TextureData> pixels = cache.get<TextureData>(texture);
                if (pixels) {
                    revisions += pixels.revision;
                    hash.add(pixels.data->width);
                    hash.add(pixels.data->height);
                    hash.addSpan(std::span<const std::uint8_t>(pixels.data->pixels));
                }
            }
        }
        job.meshes.push_back(std::move(entry));
    }
    // TODO: правка своего шейдера материала (файла .yshader) импостер не
    // перепекает: ключ берёт ID шейдера, а не его код; перепечь - снять и
    // поставить настройку.
    const auto checked = m_checked.find(model);
    if (checked != m_checked.end() && checked->second == revisions) {
        return;
    }
    m_checked[model] = revisions;
    job.source = hash.digest();
    const ResourceId existing = database.id(file);
    const LoadedData<ImpostorSetData> set = existing != 0 ? cache.get<ImpostorSetData>(existing)
                                                          : LoadedData<ImpostorSetData>{};
    if ((set && set.data->source == job.source) || job.meshes.empty()) {
        return;
    }
    m_job = std::move(job);
}

void ImpostorBaking::bakeNext(Renderer& renderer)
{
    Job& job = *m_job;
    if (job.baked.size() == job.meshes.size()) {
        finish();

        return;
    }
    const Mesh& mesh = job.meshes[job.baked.size()];
    ResourceCache& cache = m_session.resources();
    const LoadedData<MeshData> data = cache.get<MeshData>(mesh.id);
    ImpostorBaker baker(renderer.context());
    std::optional<ImpostorBake> bake = data ? baker.bake(
                                                  {
                                                      .mesh = data.data,
                                                      .meshId = mesh.id,
                                                      .meshRevision = data.revision,
                                                      .materials = mesh.materials,
                                                      .settings = job.settings,
                                                  },
                                                  cache
                                              )
                                            : std::nullopt;
    if (!bake) {
        // Меш без непрозрачных подмешей: импостера у него нет, остальные пекутся.
        job.meshes.erase(job.meshes.begin() + static_cast<std::ptrdiff_t>(job.baked.size()));

        return;
    }
    job.baked.push_back({mesh.key, std::move(*bake)});
}

void ImpostorBaking::finish()
{
    Job job = std::move(*m_job);
    m_job.reset();
    std::optional<Project>& project = m_session.project();
    if (!project || job.baked.empty()) {
        return;
    }
    ResourceDatabase& database = project->resources();
    const auto path = database.path(job.model);
    if (!path) {
        return;
    }
    const fs::path file = impostorFileOf(*path);
    const auto bytes = impostorFileBytes(std::move(job.baked), job.source);
    if (!bytes
        || !platform::writeFileAtomically(
            project->directory() / file,
            {reinterpret_cast<const char*>(bytes->data()), bytes->size()}
        )) {
        log::error("Cannot write impostors '{}'", toUtf8(file));

        return;
    }
    const ResourceId id = database.add(file);
    m_session.resources().reload(id);
    log::info("Impostors baked: '{}'", toUtf8(file));
}

} // namespace yqlora::editor
