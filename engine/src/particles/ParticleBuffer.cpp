#include "yqlora/particles/ParticleBuffer.hpp"

#include <algorithm>
#include <tuple>

namespace yqlora {

namespace {

// Все массивы частиц одним списком: добавить поле - дописать его здесь, и
// рост, удаление и очистка его учтут.
auto fieldsOf(ParticleBuffer& buffer)
{
    return std::tie(
        buffer.positions,
        buffer.velocities,
        buffer.ages,
        buffer.lifetimes,
        buffer.startSizes,
        buffer.sizes,
        buffer.rotations,
        buffer.startColors,
        buffer.colors,
        buffer.frames,
        buffer.seeds
    );
}

template <typename Action>
void forEachField(ParticleBuffer& buffer, Action&& action)
{
    std::apply(
        [&](auto&... fields) {
            (action(fields), ...);
        },
        fieldsOf(buffer)
    );
}

} // namespace

void ParticleBuffer::grow(std::size_t count)
{
    const std::size_t total = size() + count;
    forEachField(*this, [&](auto& field) {
        field.resize(total);
    });
}

void ParticleBuffer::remove(std::size_t index)
{
    forEachField(*this, [&](auto& field) {
        field[index] = field.back();
        field.pop_back();
    });
}

void ParticleBuffer::clear()
{
    forEachField(*this, [](auto& field) {
        field.clear();
    });
}

float ParticleBuffer::lifeFraction(std::size_t index) const
{
    const float lifetime = lifetimes[index];

    return lifetime > 0.0f ? std::clamp(ages[index] / lifetime, 0.0f, 1.0f) : 1.0f;
}

} // namespace yqlora
