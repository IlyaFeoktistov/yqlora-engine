#pragma once

#include "yqlora/ai/BehaviorNode.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/EnumNames.hpp"

#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

// Составные узлы и декораторы движка. Короткие имена (Sequence, Wait) -
// имена типов в файлах .ybehavior, поэтому классы в своём пространстве имён.
namespace yqlora::behavior {

inline constexpr float kDefaultCooldownSeconds = 1.0f;
inline constexpr float kDefaultTimeLimitSeconds = 5.0f;

// Дети по очереди, пока они удаются: первая неудача - неудача всего узла.
// Выполняющийся ребёнок продолжается со следующего тика, уже удавшиеся до
// него не повторяются.
class YQLORA_API Sequence final : public BehaviorComposite {
public:
    YQLORA_TYPE(Sequence, BehaviorComposite)

protected:
    BehaviorStatus tick(BehaviorContext& context) override;
    void onStart(BehaviorContext& context) override;

private:
    std::size_t m_current = 0;
};

// Дети по очереди до первого удавшегося. Каждый тик начинает с первого
// ребёнка: ветка раньше выполняющейся, которая начала удаваться или
// выполняться, перехватывает управление, а выполнявшаяся прерывается. Так
// селектор веток с Condition - машина состояний с приоритетами.
class YQLORA_API Selector final : public BehaviorComposite {
public:
    YQLORA_TYPE(Selector, BehaviorComposite)

protected:
    BehaviorStatus tick(BehaviorContext& context) override;
};

// Когда параллельный узел удаётся: когда удались все дети или первый из них.
enum class ParallelSuccess : std::uint8_t {
    All,
    Any,
};

// Все дети в каждом тике. All: неудача любого - неудача узла; Any: удача
// любого - удача узла. Как только итог ясен, остальные дети прерываются.
class YQLORA_API Parallel final : public BehaviorComposite {
public:
    YQLORA_TYPE(Parallel, BehaviorComposite)

    ParallelSuccess succeedWhen = ParallelSuccess::All;

protected:
    BehaviorStatus tick(BehaviorContext& context) override;
    void onStart(BehaviorContext& context) override;

private:
    // Итог закончивших детей; Running - ребёнок ещё идёт.
    std::vector<BehaviorStatus> m_results;
};

// Селектор со случайным порядком детей, новым при каждом запуске; порядок
// держится, пока узел выполняется.
class YQLORA_API RandomSelector final : public BehaviorComposite {
public:
    YQLORA_TYPE(RandomSelector, BehaviorComposite)

    RandomSelector();

protected:
    BehaviorStatus tick(BehaviorContext& context) override;
    void onStart(BehaviorContext& context) override;

private:
    std::vector<std::size_t> m_order;
    std::size_t m_current = 0;
    std::minstd_rand m_random;
};

// Удача ребёнка - неудача, неудача - удача.
class YQLORA_API Invert final : public BehaviorDecorator {
public:
    YQLORA_TYPE(Invert, BehaviorDecorator)

protected:
    BehaviorStatus tick(BehaviorContext& context) override;
};

// Ребёнок заново после каждой удачи, count раз (0 - без конца); неудача
// ребёнка - неудача узла. Не больше одного прохода ребёнка за тик.
class YQLORA_API Repeat final : public BehaviorDecorator {
public:
    YQLORA_TYPE(Repeat, BehaviorDecorator)

    int count = 0;

protected:
    BehaviorStatus tick(BehaviorContext& context) override;
    void onStart(BehaviorContext& context) override;

private:
    int m_done = 0;
};

// После того как ребёнок закончил, seconds секунд узел сразу неудача, не
// запуская его: удар не чаще раза в секунду.
class YQLORA_API Cooldown final : public BehaviorDecorator {
public:
    YQLORA_TYPE(Cooldown, BehaviorDecorator)

    float seconds = kDefaultCooldownSeconds;

protected:
    BehaviorStatus tick(BehaviorContext& context) override;

private:
    double m_readyAt = 0.0;
    bool m_waiting = false;
};

// Ребёнок, который выполняется дольше seconds, прерывается, узел - неудача.
class YQLORA_API TimeLimit final : public BehaviorDecorator {
public:
    YQLORA_TYPE(TimeLimit, BehaviorDecorator)

    float seconds = kDefaultTimeLimitSeconds;

protected:
    BehaviorStatus tick(BehaviorContext& context) override;
    void onStart(BehaviorContext& context) override;

private:
    double m_startedAt = 0.0;
};

// Что проверяет Condition у значения ключа. IsTrue: да, не ноль, не пустая
// строка, узел задан, вектор не нулевой. Сравнения - с числом value у
// чисел и да/нет (да - 1).
enum class ConditionTest : std::uint8_t {
    IsTrue,
    IsFalse,
    Equal,
    NotEqual,
    Greater,
    Less,
};

// Ветка, которая выполняется, пока значение ключа доски проходит проверку.
// Проверка - в каждом тике, и пока ветка выполняется: значение перестало
// проходить - ветка прерывается, узел - неудача.
class YQLORA_API Condition final : public BehaviorDecorator {
public:
    YQLORA_TYPE(Condition, BehaviorDecorator)

    std::string key;
    ConditionTest test = ConditionTest::IsTrue;
    float value = 0.0f;

    // Проверка сейчас, без ребёнка.
    bool passes(const Blackboard& blackboard) const;

protected:
    BehaviorStatus tick(BehaviorContext& context) override;
};

} // namespace yqlora::behavior

YQLORA_ENUM_NAMES(yqlora::behavior::ParallelSuccess, "All", "Any")
YQLORA_ENUM_NAMES(yqlora::behavior::ConditionTest, "IsTrue", "IsFalse", "Equal", "NotEqual", "Greater", "Less")
