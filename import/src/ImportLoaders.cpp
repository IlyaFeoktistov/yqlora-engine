#include "yqlora/import/ImportLoaders.hpp"

#include "yqlora/import/GltfLoader.hpp"
#include "yqlora/import/ImageLoader.hpp"
#include "yqlora/import/ShaderLoader.hpp"
#include "yqlora/resource/ImportLibrary.hpp"
#include "yqlora/resource/ResourceCache.hpp"

#include <memory>
#include <type_traits>

namespace yqlora {

void addImportLoaders(ResourceCache& cache)
{
    cache.addLoader(std::make_unique<GltfLoader>());
    cache.addLoader(std::make_unique<ImageLoader>());
    cache.addLoader(std::make_unique<ShaderLoader>());
}

} // namespace yqlora

// Вход для того, кто подгружает библиотеку сам (проигрыватель): имя без
// искажения C++, тип - ImportEntry.
extern "C" YQLORA_IMPORT_API void yqloraAddImportLoaders(yqlora::ResourceCache& cache)
{
    yqlora::addImportLoaders(cache);
}

static_assert(std::is_same_v<decltype(&yqloraAddImportLoaders), yqlora::ImportEntry>);
