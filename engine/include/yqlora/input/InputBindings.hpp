#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/input/InputControl.hpp"
#include "yqlora/input/InputSettings.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

class EngineServices;
class InputFeeder;
class Project;

// Чем кончилось последнее переназначение (InputBindings::rebind).
enum class RebindStatus : std::uint8_t {
    // Переназначений ещё не было.
    None,
    // Ждёт нажатия.
    Waiting,
    Bound,
    // Элемент занят другим действием той же группы (RebindResult::conflict).
    Refused,
    // Escape или cancel().
    Cancelled,
};

struct RebindResult {
    RebindStatus status = RebindStatus::None;
    std::string action;
    std::size_t index = 0;
    // Пойманный элемент (у Bound и Refused).
    std::string control;
    // Действие, которое уже держит элемент (у Refused).
    std::string conflict;
};

// Привязки ввода игры: действия раздела Input проекта с выбором игрока
// поверх. Меню настроек показывает и меняет их здесь (Script::inputBindings()),
// действия кадра считаются по ним (actions()), владелец окна хранит выбор
// в папке данных пользователя, когда revision меняется.
class YQLORA_API InputBindings {
public:
    // Выбор игрока: элемент привязки index действия по имени действия;
    // пустой элемент - привязка снята.
    using Choices = std::map<std::string, std::map<std::size_t, std::string>, std::less<>>;

    explicit InputBindings(const EngineServices& services);

    // Действия, как их видит игра. Пересчитываются, когда меняется проект,
    // его настройки или выбор игрока.
    const InputSettings& actions() const;

    // Привязки действия, как их видит игра; пусто - такого действия нет.
    std::vector<InputBinding> bindings(std::string_view action) const;

    // Ждать следующую клавишу, кнопку мыши или элемент геймпада для
    // привязки index действия action (index = числу привязок - новая
    // привязка в конце). Принимается элемент того же рода, что был у
    // привязки: клавиатура и мышь или геймпад; Escape отменяет. false - нет
    // такого действия или привязки.
    bool rebind(std::string_view action, std::size_t index);
    void cancel();

    bool waiting() const
    {
        return m_result.status == RebindStatus::Waiting;
    }

    const RebindResult& result() const
    {
        return m_result;
    }

    // Снять привязку: действие ей больше не срабатывает.
    bool clear(std::string_view action, std::size_t index);
    // Вернуть привязки действия или всех действий к проекту.
    void reset(std::string_view action);
    void resetAll();

    // Начало кадра, до подсчёта действий: ловит элемент для ждущей привязки
    // и забирает его нажатие, чтобы оно не сработало в игре.
    void update(InputFeeder& feeder);

    const Choices& choices() const
    {
        return m_choices;
    }

    // Выбор из файла. Его читают до открытия проекта, поэтому выбор для
    // действий, которых в проекте нет, хранится, но не действует.
    void setChoices(Choices choices);

    // Растёт с каждым изменением выбора игрока.
    std::uint64_t revision() const
    {
        return m_revision;
    }

private:
    const InputAction* findAction(std::string_view action) const;
    void changed();

    const EngineServices& m_services;
    Choices m_choices;
    RebindResult m_result;
    // Род элемента, который ждёт привязка: nullopt - любой.
    std::optional<bool> m_waitGamepad;
    // Пойманный элемент, пока его держат: иначе отпущенное в кадре поимки
    // нажатие сработало бы в игре кадром позже.
    std::optional<InputControl> m_holding;
    std::uint64_t m_revision = 0;
    // Пересчитанные действия и для чего они посчитаны.
    mutable InputSettings m_actions;
    mutable const Project* m_actionsProject = nullptr;
    mutable std::uint64_t m_actionsSettingsRevision = 0;
    mutable std::optional<std::uint64_t> m_actionsRevision;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::RebindStatus, "None", "Waiting", "Bound", "Refused", "Cancelled")
