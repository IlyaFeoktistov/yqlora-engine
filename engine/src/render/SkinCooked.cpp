#include "yqlora/render/SkinData.hpp"
#include "yqlora/resource/CookedFormat.hpp"

namespace yqlora {

namespace {

constexpr std::uint32_t kSkinVersion = 1;

void writeSkin(const SkinData& skin, ByteWriter& out)
{
    out.writeArray(std::span<const Mat4>(skin.inverseBindMatrices));
    out.writeSize(skin.boneNames.size());
    for (const std::string& name : skin.boneNames) {
        out.writeString(name);
    }
}

void readSkin(ByteReader& in, SkinData& skin)
{
    skin.inverseBindMatrices = in.readArray<Mat4>();
    skin.boneNames.resize(in.readSize());
    for (std::string& name : skin.boneNames) {
        name = in.readString();
    }
}

} // namespace

CookedFormat skinCookedFormat()
{
    return cookedFormat<SkinData, writeSkin, readSkin>(kSkinVersion);
}

} // namespace yqlora
