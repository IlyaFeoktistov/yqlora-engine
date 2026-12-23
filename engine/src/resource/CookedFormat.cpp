#include "yqlora/resource/CookedFormat.hpp"

#include <cassert>

namespace yqlora {

void CookedFormats::add(const CookedFormat& format)
{
    assert(format.write && format.read && "CookedFormats::add: a format writes and reads");
    m_formats[format.kind] = format;
}

const CookedFormat* CookedFormats::find(std::string_view kind) const
{
    const auto found = m_formats.find(kind);

    return found != m_formats.end() ? &found->second : nullptr;
}

void addEngineCookedFormats(CookedFormats& formats)
{
    formats.add(sceneCookedFormat());
    formats.add(prefabCookedFormat());
    formats.add(meshCookedFormat());
    formats.add(modelCookedFormat());
    formats.add(materialCookedFormat());
    formats.add(textureCookedFormat());
    formats.add(shaderCookedFormat());
}

} // namespace yqlora
