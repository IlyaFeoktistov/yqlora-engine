#pragma once

#include "yqlora/ai/BehaviorNode.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

class Blackboard;
class TypeRegistry;

inline constexpr std::string_view kBehaviorTreeFileExtension = ".ybehavior";

// Ключ доски, объявленный деревом: имя и начальное значение, оно же задаёт
// тип ключа (один из blackboardKeyTypes()).
struct BlackboardKey {
    std::string name;
    PropertyValue value;

    bool operator==(const BlackboardKey&) const = default;
};

// Узел в файле дерева: имя типа, значения полей и дети. Поля - объект JSON
// как в файле: типы узлов знает только реестр (вместе с модулем игры),
// поэтому поля читаются, когда дерево строится (buildBehaviorTree), а
// узел неизвестного типа хранится и пишется обратно как был.
struct BehaviorNodeData {
    std::string type;
    std::string fields = "{}";
    std::vector<BehaviorNodeData> children;

    bool operator==(const BehaviorNodeData&) const = default;
};

// Ресурс дерева поведения (.ybehavior): ключи доски и корень. О сцене не
// знает: дерево узлов для агента строит buildBehaviorTree.
struct BehaviorTreeData {
    static constexpr std::string_view kResourceKind = kinds::kBehaviorTree;

    std::vector<BlackboardKey> keys;
    std::optional<BehaviorNodeData> root;

    bool operator==(const BehaviorTreeData&) const = default;
};

// Тип значения ключа доски и его имя в файле.
struct BlackboardKeyType {
    PropertyType type;
    std::string_view name;
};

// Типы, которые бывают у ключей доски: да/нет, целое, число, строка, вектор
// и ссылка на узел.
YQLORA_API std::span<const BlackboardKeyType> blackboardKeyTypes();

// nullptr - у доски такого типа не бывает.
YQLORA_API const BlackboardKeyType* findBlackboardKeyType(PropertyType type);
YQLORA_API const BlackboardKeyType* findBlackboardKeyType(std::string_view name);

// Узел файла с полями объекта node и детьми children: так дерево собирают
// из кода (игра, тесты, генератор витрины).
YQLORA_API BehaviorNodeData
behaviorNodeData(const TypeRegistry& registry, const BehaviorNode& node, std::vector<BehaviorNodeData> children = {});

// Узел типа data.type с полями из data, без детей: его поля показывает и
// правит редактор. nullptr - тип неизвестен или это не узел дерева; поле
// не того типа остаётся по умолчанию.
YQLORA_API std::unique_ptr<BehaviorNode> behaviorNodeObject(const TypeRegistry& registry, const BehaviorNodeData& data);

// Объявить на доске ключи дерева (прежние ключи забываются).
YQLORA_API void declareBlackboardKeys(Blackboard& blackboard, const BehaviorTreeData& tree);

// Дерево узлов агента по файлу. nullptr и причина в error, если файл
// построить нельзя: тип не узел дерева, у узла не то число детей, поле не
// того типа, узел читает ключ доски, которого дерево не объявляет, ключ
// объявлен дважды или с типом, которого у доски не бывает. Узел
// неизвестного типа (модуль игры не загружен, опечатка) строится как узел,
// который не удаётся, с одним сообщением в лог при первом запуске.
YQLORA_API std::unique_ptr<BehaviorNode> buildBehaviorTree(
    const TypeRegistry& registry,
    const BehaviorTreeData& tree,
    std::string& error
);

} // namespace yqlora
