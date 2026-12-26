#include "yqlora/ai/BehaviorNodes.hpp"

#include "yqlora/ai/Blackboard.hpp"

#include <algorithm>
#include <numeric>
#include <optional>
#include <random>
#include <type_traits>
#include <variant>

namespace yqlora::behavior {

namespace {

// Число из значения доски: у чисел - оно само, у да/нет - 1 или 0.
std::optional<float> numberOf(const PropertyValue& value)
{
    if (const auto* flag = std::get_if<bool>(&value)) {
        return *flag ? 1.0f : 0.0f;
    }
    if (const auto* number = std::get_if<int>(&value)) {
        return static_cast<float>(*number);
    }
    if (const auto* number = std::get_if<float>(&value)) {
        return *number;
    }

    return std::nullopt;
}

bool truthy(const PropertyValue& value)
{
    return std::visit(
        [](const auto& held) {
            using Held = std::decay_t<decltype(held)>;
            if constexpr (std::is_same_v<Held, bool>) {
                return held;
            } else if constexpr (std::is_same_v<Held, int> || std::is_same_v<Held, float>) {
                return held != Held{};
            } else if constexpr (std::is_same_v<Held, std::string>) {
                return !held.empty();
            } else if constexpr (std::is_same_v<Held, NodeRef>) {
                return held.id != 0;
            } else if constexpr (
                std::is_same_v<Held, Vec2> || std::is_same_v<Held, Vec3> || std::is_same_v<Held, Vec4>
            ) {
                return held != Held{0.0f};
            } else {
                return false;
            }
        },
        value
    );
}

} // namespace

void Sequence::onStart(BehaviorContext& /*context*/)
{
    m_current = 0;
}

BehaviorStatus Sequence::tick(BehaviorContext& context)
{
    while (m_current < childCount()) {
        const BehaviorStatus status = child(m_current).run(context);
        if (status != BehaviorStatus::Success) {
            return status;
        }
        ++m_current;
    }

    return BehaviorStatus::Success;
}

BehaviorStatus Selector::tick(BehaviorContext& context)
{
    for (std::size_t index = 0; index < childCount(); ++index) {
        const BehaviorStatus status = child(index).run(context);
        if (status == BehaviorStatus::Failure) {
            continue;
        }
        // Ветка раньше взяла управление: та, что шла дальше, прерывается.
        for (std::size_t later = index + 1; later < childCount(); ++later) {
            child(later).abort(context);
        }

        return status;
    }

    return BehaviorStatus::Failure;
}

void Parallel::onStart(BehaviorContext& /*context*/)
{
    m_results.assign(childCount(), BehaviorStatus::Running);
}

BehaviorStatus Parallel::tick(BehaviorContext& context)
{
    const BehaviorStatus decisive = succeedWhen == ParallelSuccess::All ? BehaviorStatus::Failure
                                                                        : BehaviorStatus::Success;
    bool anyRunning = false;
    for (std::size_t index = 0; index < childCount(); ++index) {
        if (m_results[index] != BehaviorStatus::Running) {
            continue;
        }
        m_results[index] = child(index).run(context);
        if (m_results[index] == decisive) {
            for (std::size_t other = 0; other < childCount(); ++other) {
                child(other).abort(context);
            }

            return decisive;
        }
        anyRunning = anyRunning || m_results[index] == BehaviorStatus::Running;
    }
    if (anyRunning) {
        return BehaviorStatus::Running;
    }

    // Никто не дал решающего итога: все удались (All) или все не удались (Any).
    return decisive == BehaviorStatus::Failure ? BehaviorStatus::Success : BehaviorStatus::Failure;
}

RandomSelector::RandomSelector()
    : m_random(std::random_device{}())
{
}

void RandomSelector::onStart(BehaviorContext& /*context*/)
{
    m_order.resize(childCount());
    std::iota(m_order.begin(), m_order.end(), std::size_t{0});
    std::ranges::shuffle(m_order, m_random);
    m_current = 0;
}

BehaviorStatus RandomSelector::tick(BehaviorContext& context)
{
    while (m_current < m_order.size()) {
        const BehaviorStatus status = child(m_order[m_current]).run(context);
        if (status != BehaviorStatus::Failure) {
            return status;
        }
        ++m_current;
    }

    return BehaviorStatus::Failure;
}

BehaviorStatus Invert::tick(BehaviorContext& context)
{
    switch (child(0).run(context)) {
    case BehaviorStatus::Success: return BehaviorStatus::Failure;
    case BehaviorStatus::Failure: return BehaviorStatus::Success;
    case BehaviorStatus::Running: break;
    }

    return BehaviorStatus::Running;
}

void Repeat::onStart(BehaviorContext& /*context*/)
{
    m_done = 0;
}

BehaviorStatus Repeat::tick(BehaviorContext& context)
{
    const BehaviorStatus status = child(0).run(context);
    if (status != BehaviorStatus::Success) {
        return status;
    }
    ++m_done;

    return count > 0 && m_done >= count ? BehaviorStatus::Success : BehaviorStatus::Running;
}

BehaviorStatus Cooldown::tick(BehaviorContext& context)
{
    if (m_waiting && context.time < m_readyAt) {
        return BehaviorStatus::Failure;
    }
    m_waiting = false;
    const BehaviorStatus status = child(0).run(context);
    if (status != BehaviorStatus::Running) {
        m_waiting = true;
        m_readyAt = context.time + seconds;
    }

    return status;
}

void TimeLimit::onStart(BehaviorContext& context)
{
    m_startedAt = context.time;
}

BehaviorStatus TimeLimit::tick(BehaviorContext& context)
{
    if (context.time - m_startedAt >= seconds) {
        child(0).abort(context);

        return BehaviorStatus::Failure;
    }

    return child(0).run(context);
}

bool Condition::passes(const Blackboard& blackboard) const
{
    const auto held = blackboard.get(key);
    if (!held) {
        return false;
    }
    if (test == ConditionTest::IsTrue || test == ConditionTest::IsFalse) {
        return truthy(*held) == (test == ConditionTest::IsTrue);
    }
    const auto number = numberOf(*held);
    if (!number) {
        return false;
    }
    switch (test) {
    case ConditionTest::Equal: return *number == value;
    case ConditionTest::NotEqual: return *number != value;
    case ConditionTest::Greater: return *number > value;
    case ConditionTest::Less: return *number < value;
    case ConditionTest::IsTrue:
    case ConditionTest::IsFalse: break;
    }

    return false;
}

BehaviorStatus Condition::tick(BehaviorContext& context)
{
    if (!passes(context.blackboard)) {
        child(0).abort(context);

        return BehaviorStatus::Failure;
    }

    return child(0).run(context);
}

} // namespace yqlora::behavior
