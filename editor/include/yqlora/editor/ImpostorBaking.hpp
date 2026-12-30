#pragma once

#include "yqlora/import/ImpostorFile.hpp"
#include "yqlora/render/ImpostorData.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace yqlora {
class Renderer;
} // namespace yqlora

namespace yqlora::editor {

class EditorSession;

// Настройка импорта модели "Импостер": объект с полями ImpostorSettings;
// нет ключа - импостеров у модели нет.
inline constexpr const char* kImpostorSetting = "impostor";

// Настройки импостера из настроек импорта модели; значения вне пределов
// прижимаются к ним. nullopt - импостеров нет.
std::optional<ImpostorSettings> readImpostorSetting(const nlohmann::json& import);
// nullopt убирает ключ.
void writeImpostorSetting(nlohmann::json& import, const std::optional<ImpostorSettings>& settings);

// Импостеры моделей проекта с настройкой "Импостер": редактор печёт их сам,
// по мешу за кадр в главном потоке (рисует видеокарта), и пишет файл
// импостеров рядом с моделью (oak.glb.yimpostor), когда запечены все её
// меши. За кадр проверяется одна модель: печётся заново, если её меши,
// материалы, текстуры или настройки сменились (ключ содержимого в файле,
// ImpostorSetData::source), а файл модели без настройки удаляется.
class ImpostorBaking {
public:
    explicit ImpostorBaking(EditorSession& session);

    // Каждый кадр редактора.
    void update(Renderer& renderer);

    // Импостеры модели сейчас пекутся; progress - доля запечённых мешей.
    bool baking(ResourceId model) const;
    float progress() const;

    // Модель проверить в следующем кадре, не дожидаясь очереди (настройку
    // только что поменяли).
    void check(ResourceId model);

private:
    struct Mesh {
        std::string key;
        ResourceId id = 0;
        std::vector<ResourceId> materials;
    };
    struct Job {
        ResourceId model = 0;
        std::uint64_t source = 0;
        ImpostorSettings settings{};
        std::vector<Mesh> meshes;
        std::vector<ImpostorFileEntry> baked;
    };

    void checkModel(ResourceId model);
    void bakeNext(Renderer& renderer);
    void finish();

    EditorSession& m_session;
    std::optional<Job> m_job;
    // Модели проекта по кругу; список - до смены файлов проекта.
    std::vector<ResourceId> m_models;
    std::uint64_t m_filesRevision = 0;
    std::size_t m_next = 0;
    std::optional<ResourceId> m_urgent;
    // Что проверено: сумма ревизий кэша всего, из чего печётся модель. Та же
    // сумма - содержимое не трогали, ключ не считается заново.
    std::map<ResourceId, std::uint64_t> m_checked;
};

} // namespace yqlora::editor
