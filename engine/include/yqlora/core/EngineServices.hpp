#pragma once

#include "yqlora/core/Export.hpp"

#include <memory>

namespace yqlora {

class AudioRuntime;
class Cursor;
class Display;
class GameLanguage;
class AudioChoice;
class GraphicsChoice;
class InputBindings;
class FontCache;
class Input;
class InputContexts;
class PhysicsRuntime;
class PrefabBases;
class Project;
class FrameStats;
class SaveData;
class ResourceCache;
class TypeRegistry;

// Службы движка, общие для всех сцен процесса. Их даёт сцене её владелец:
// игра, редактор или тест. Глобальной точки доступа нет: компонент берёт
// службы у своей сцены.
class YQLORA_API EngineServices {
public:
    EngineServices(const Input& input, const TypeRegistry& registry);
    // Те же реестр, проект и кэш ресурсов, но свой ввод, свой курсор и свой
    // стек контекстов ввода: так
    // живёт копия сцены для Play. Кэш общий, файлы не читаются второй раз.
    EngineServices(const Input& input, const EngineServices& shared);
    ~EngineServices();

    EngineServices(const EngineServices&) = delete;
    EngineServices& operator=(const EngineServices&) = delete;

    // Пустые службы: ничего не нажато, реестр без типов, проекта нет (из
    // ресурсов только встроенные). Для сцен,
    // которые только читают и пишут файлы. В игре компоненты такой сцены не
    // вызываются: без реестра сцена не знает их фаз.
    static const EngineServices& none();

    const Input& input() const
    {
        return m_input;
    }

    // Какой курсор просит игра (итог стека контекстов ввода); выполняет
    // просьбу владелец окна.
    Cursor& cursor() const
    {
        return *m_cursor;
    }

    // Стек контекстов ввода сцен этих служб: его итог - курсор и заглушённые
    // действия ввода.
    InputContexts& inputContexts() const
    {
        return *m_inputContexts;
    }

    const TypeRegistry& registry() const
    {
        return m_registry;
    }

    // nullptr, пока проект не открыт.
    const Project* project() const
    {
        return m_project;
    }

    // Кэш ресурсов получает тот же проект (и у служб, которые его делят).
    void setProject(Project* project);

    // Загруженные ресурсы: встроенные и файлы открытого проекта. Кэш грузит
    // файлы при обращении, поэтому меняется и у неизменяемых служб.
    ResourceCache& resources() const
    {
        return *m_resources;
    }

    // Развёрнутые деревья префабов, общие для сцен с тем же кэшем ресурсов.
    PrefabBases& prefabBases() const
    {
        return *m_prefabBases;
    }

    // Экран игры: выбор игрока поверх раздела Display, см. Display. Свой у
    // каждых служб: копия Play не меняет окно редактора.
    Display& display() const
    {
        return *m_display;
    }

    // Графика игры: выбор игрока поверх раздела Graphics, см. GraphicsChoice.
    // Своя у каждых служб: копия Play не меняет вид редактора.
    GraphicsChoice& graphics() const
    {
        return *m_graphics;
    }

    // Громкости шин, которые выбрал игрок, см. AudioChoice. Свои у каждых
    // служб: копия Play не меняет выбор редактора.
    AudioChoice& audioChoice() const
    {
        return *m_audioChoice;
    }

    // Привязки ввода игры: раздел Input с переназначением игрока поверх, см.
    // InputBindings. Свои у каждых служб, как экран.
    InputBindings& inputBindings() const
    {
        return *m_inputBindings;
    }

    // Язык игры и её переводы, см. GameLanguage. Свой у каждых служб.
    GameLanguage& language() const
    {
        return *m_language;
    }

    // Открытые шрифты и атлас глифов текста интерфейса игрока; общие с
    // копией Play, как и кэш ресурсов, из которого они читаются.
    FontCache& fonts() const
    {
        return *m_fonts;
    }

    // Среда Jolt для физических миров сцен этих служб (и копии Play).
    PhysicsRuntime& physics() const
    {
        return *m_physics;
    }

    // Звуковой движок, один на программу (см. AudioRuntime): общий с копией
    // Play, как среда физики.
    AudioRuntime& audio() const
    {
        return *m_audio;
    }

    // Сохранения игры; папку задаёт владелец (см. SaveData). Общие с копией
    // Play: она пишет туда же, куда редактор.
    SaveData& saveData() const
    {
        return *m_saveData;
    }

    // Статистика кадров программы: одна на программу, общая с копией Play
    // (окно Game показывает те же кадры).
    FrameStats& stats() const
    {
        return *m_stats;
    }

private:
    const Input& m_input;
    const TypeRegistry& m_registry;
    Project* m_project = nullptr;
    std::shared_ptr<Cursor> m_cursor;
    std::shared_ptr<Display> m_display;
    std::shared_ptr<GraphicsChoice> m_graphics;
    std::shared_ptr<AudioChoice> m_audioChoice;
    std::shared_ptr<InputBindings> m_inputBindings;
    std::shared_ptr<GameLanguage> m_language;
    std::shared_ptr<InputContexts> m_inputContexts;
    std::shared_ptr<ResourceCache> m_resources;
    std::shared_ptr<PrefabBases> m_prefabBases;
    // После кэша ресурсов: шрифты читают его и уходят раньше него.
    std::shared_ptr<FontCache> m_fonts;
    std::shared_ptr<PhysicsRuntime> m_physics;
    std::shared_ptr<AudioRuntime> m_audio;
    std::shared_ptr<SaveData> m_saveData;
    std::shared_ptr<FrameStats> m_stats;
};

} // namespace yqlora
