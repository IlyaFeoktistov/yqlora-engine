#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <map>
#include <string_view>
#include <vector>

namespace yqlora {

class ResourceCache;
class ResourceDatabase;
class TypeRegistry;

// Что нужно, чтобы найти ссылки в данных ресурса: префабы сцены
// разворачиваются из кэша, свойства узлов и компонентов описывает реестр.
struct ReferenceContext {
    ResourceCache& cache;
    const ResourceDatabase& resources;
    const TypeRegistry& registry;
};

// Дописывает в out ресурсы, на которые ссылаются данные data вида своего
// ресурса. Встроенные и нулевые ID тоже попадают: отсеивает тот, кто обходит.
using ReferenceFinder = void (*)(const void* data, const ReferenceContext& context, std::vector<ResourceId>& out);

// Ссылки по видам ресурсов: по ним сборка пакета находит всё, что нужно
// игре, от сцен и настроек. У вида без функции ссылок нет (меш, текстура).
class YQLORA_API ResourceReferences {
public:
    void add(std::string_view kind, ReferenceFinder finder);
    // nullptr - у вида ссылок нет.
    ReferenceFinder find(std::string_view kind) const;

private:
    std::map<std::string_view, ReferenceFinder, std::less<>> m_finders;
};

// Ссылки видов движка: сцены и префабы, материалы, темы, шрифты, эффекты
// частиц, анимации, деревья поведения, ландшафты и их слои, растительность.
YQLORA_API void addEngineResourceReferences(ResourceReferences& references);

// Ресурсы в значении свойства, и в списках и записях внутри него.
YQLORA_API void collectResourceIds(const PropertyValue& value, std::vector<ResourceId>& out);

// Функции видов, каждая у своих данных.
void sceneReferences(const void* data, const ReferenceContext& context, std::vector<ResourceId>& out);
void prefabReferences(const void* data, const ReferenceContext& context, std::vector<ResourceId>& out);
void terrainReferences(const void* data, const ReferenceContext& context, std::vector<ResourceId>& out);
void terrainLayerReferences(const void* data, const ReferenceContext& context, std::vector<ResourceId>& out);
void materialReferences(const void* data, const ReferenceContext& context, std::vector<ResourceId>& out);
void themeReferences(const void* data, const ReferenceContext& context, std::vector<ResourceId>& out);
void fontReferences(const void* data, const ReferenceContext& context, std::vector<ResourceId>& out);
void particleEffectReferences(const void* data, const ReferenceContext& context, std::vector<ResourceId>& out);
void animationReferences(const void* data, const ReferenceContext& context, std::vector<ResourceId>& out);
void behaviorTreeReferences(const void* data, const ReferenceContext& context, std::vector<ResourceId>& out);

} // namespace yqlora
