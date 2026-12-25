#include "yqlora/animation/AnimationFile.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/resource/CookedFormat.hpp"

namespace yqlora {

namespace {

constexpr std::uint32_t kAnimationCookedVersion = 1;

// Вложенная анимация модели в кэше - тем же JSON, что файл .yanim: один
// формат на оба, без второго описания дорожек.
void writeAnimation(const AnimationData& animation, ByteWriter& out)
{
    out.writeString(animationToJson(animation).dump());
}

void readAnimation(ByteReader& in, AnimationData& animation)
{
    const auto json = nlohmann::json::parse(in.readString(), nullptr, false);
    std::string error;
    auto read = json.is_discarded() ? std::nullopt : animationFromJson(json, error);
    if (read) {
        animation = std::move(*read);
    } else {
        log::warn("A cooked animation is not readable: {}", error);
    }
}

} // namespace

CookedFormat animationCookedFormat()
{
    return cookedFormat<AnimationData, writeAnimation, readAnimation>(kAnimationCookedVersion);
}

} // namespace yqlora
