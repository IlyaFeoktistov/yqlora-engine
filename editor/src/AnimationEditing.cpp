#include "yqlora/editor/AnimationEditing.hpp"

#include "yqlora/animation/AnimationFile.hpp"
#include "yqlora/animation/AnimationPlayer.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ProjectFiles.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/reflection/ComponentLookup.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/NodeTree.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>
#include <cmath>
#include <ranges>
#include <set>
#include <utility>

namespace yqlora::editor {

namespace {

constexpr float kFullTurnDegrees = 360.0f;
constexpr char kPathSeparator = '/';
constexpr char kComponentIndexMark = '#';
constexpr std::string_view kAnimationsProperty = "animations";

// Угол value по каждой оси ближе всего к reference с точностью до полного оборота.
Vec3 unwrapDegrees(Vec3 value, const Vec3& reference)
{
    for (glm::length_t i = 0; i < 3; ++i) {
        value[i] += kFullTurnDegrees * std::round((reference[i] - value[i]) / kFullTurnDegrees);
    }

    return value;
}

AnimationTrack& trackAt(AnimationData& animation, const TrackAddress& address, PropertyType type)
{
    if (const auto found = findTrack(animation, address)) {
        return animation.tracks[*found];
    }
    animation.tracks.push_back(
        {.node = address.node, .component = address.component, .property = address.property, .type = type}
    );

    return animation.tracks.back();
}

TrackAddress addressOfTrack(const AnimationTrack& track)
{
    return {.node = track.node, .component = track.component, .property = track.property};
}

// Ключи по дорожкам, от последнего к первому: удаление по номерам не сдвигает ещё не удалённые.
std::vector<KeyRef> sortedDescending(std::span<const KeyRef> keys)
{
    std::vector<KeyRef> sorted(keys.begin(), keys.end());
    std::ranges::sort(sorted, std::greater<>());
    sorted.erase(std::ranges::unique(sorted).begin(), sorted.end());

    return sorted;
}

bool validRef(const AnimationData& animation, const KeyRef& ref)
{
    return ref.track < animation.tracks.size() && ref.key < animation.tracks[ref.track].keys.size();
}

PropertyValue readProperty(const Property& property, Node& node, Component* component)
{
    return component ? property.get(*component) : property.get(node);
}

} // namespace

float snapTime(float time, float step)
{
    return step > 0.0f ? std::round(time / step) * step : time;
}

std::optional<std::size_t> findTrack(const AnimationData& animation, const TrackAddress& address)
{
    const auto found = std::ranges::find_if(animation.tracks, [&](const AnimationTrack& track) {
        return track.unknownSource.empty() && addressOfTrack(track) == address;
    });
    if (found == animation.tracks.end()) {
        return std::nullopt;
    }

    return static_cast<std::size_t>(found - animation.tracks.begin());
}

KeyRef setKey(
    AnimationData& animation,
    const TrackAddress& address,
    PropertyType type,
    float time,
    PropertyValue value,
    bool angle
)
{
    AnimationTrack& track = trackAt(animation, address, type);
    const std::size_t trackIndex = static_cast<std::size_t>(&track - animation.tracks.data());
    auto& keys = track.keys;
    const auto same = std::ranges::find_if(keys, [&](const AnimationKey& key) {
        return std::abs(key.time - time) < kKeyTimeEpsilon;
    });
    if (angle && std::holds_alternative<Vec3>(value)) {
        // Сосед: ключ раньше, а у первого - следующий.
        const auto after = std::ranges::upper_bound(keys, time, {}, &AnimationKey::time);
        const AnimationKey* neighbour = nullptr;
        for (auto it = keys.begin(); it != after; ++it) {
            if (it != same) {
                neighbour = &*it;
            }
        }
        if (!neighbour) {
            for (auto it = after; it != keys.end() && !neighbour; ++it) {
                if (it != same) {
                    neighbour = &*it;
                }
            }
        }
        if (neighbour && std::holds_alternative<Vec3>(neighbour->value)) {
            value = unwrapDegrees(std::get<Vec3>(value), std::get<Vec3>(neighbour->value));
        }
    }
    if (same != keys.end()) {
        same->value = std::move(value);

        return {trackIndex, static_cast<std::size_t>(same - keys.begin())};
    }
    AnimationKey key{.time = time, .value = std::move(value)};
    const auto at = std::ranges::upper_bound(keys, time, {}, &AnimationKey::time);
    const auto inserted = keys.insert(at, std::move(key));

    return {trackIndex, static_cast<std::size_t>(inserted - keys.begin())};
}

void deleteKeys(AnimationData& animation, std::span<const KeyRef> keys)
{
    for (const KeyRef& ref : sortedDescending(keys)) {
        if (validRef(animation, ref)) {
            auto& list = animation.tracks[ref.track].keys;
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(ref.key));
        }
    }
}

std::vector<KeyRef> moveKeys(AnimationData& animation, std::span<const KeyRef> keys, float delta, float step)
{
    struct Moved {
        std::size_t track;
        AnimationKey key;
    };
    std::vector<Moved> moved;
    for (const KeyRef& ref : sortedDescending(keys)) {
        if (!validRef(animation, ref)) {
            continue;
        }
        auto& list = animation.tracks[ref.track].keys;
        AnimationKey key = list[ref.key];
        key.time = std::max(0.0f, snapTime(key.time + delta, step));
        moved.push_back({ref.track, std::move(key)});
        list.erase(list.begin() + static_cast<std::ptrdiff_t>(ref.key));
    }
    std::vector<KeyRef> result;
    for (Moved& item : moved | std::views::reverse) {
        auto& list = animation.tracks[item.track].keys;
        // Ключ, на чьё время встал сдвинутый, уходит.
        std::erase_if(list, [&](const AnimationKey& key) {
            return std::abs(key.time - item.key.time) < kKeyTimeEpsilon;
        });
        const auto at = std::ranges::upper_bound(list, item.key.time, {}, &AnimationKey::time);
        list.insert(at, std::move(item.key));
    }
    // Ссылки - после всех вставок: номера внутри дорожки сдвигаются.
    for (const Moved& item : moved) {
        const auto& list = animation.tracks[item.track].keys;
        const auto found = std::ranges::find_if(list, [&](const AnimationKey& key) {
            return std::abs(key.time - item.key.time) < kKeyTimeEpsilon;
        });
        if (found != list.end()) {
            result.push_back({item.track, static_cast<std::size_t>(found - list.begin())});
        }
    }
    std::ranges::sort(result);

    return result;
}

void setTangent(AnimationData& animation, std::span<const KeyRef> keys, CurveTangent tangent)
{
    for (const KeyRef& ref : keys) {
        if (validRef(animation, ref)) {
            animation.tracks[ref.track].keys[ref.key].tangent = tangent;
        }
    }
}

CopiedKeys copyKeys(const AnimationData& animation, std::span<const KeyRef> keys)
{
    CopiedKeys copied;
    float earliest = 0.0f;
    bool first = true;
    for (const KeyRef& ref : keys) {
        if (validRef(animation, ref)) {
            const float time = animation.tracks[ref.track].keys[ref.key].time;
            earliest = first ? time : std::min(earliest, time);
            first = false;
        }
    }
    for (const KeyRef& ref : keys) {
        if (!validRef(animation, ref)) {
            continue;
        }
        const AnimationTrack& track = animation.tracks[ref.track];
        const AnimationKey& key = track.keys[ref.key];
        copied.keys.push_back(
            {.address = addressOfTrack(track), .type = track.type, .offset = key.time - earliest, .key = key}
        );
    }

    return copied;
}

std::vector<KeyRef> pasteKeys(AnimationData& animation, const CopiedKeys& copied, float time)
{
    std::vector<std::pair<TrackAddress, float>> placed;
    for (const CopiedKeys::Key& item : copied.keys) {
        const float at = std::max(0.0f, time + item.offset);
        const KeyRef ref = setKey(animation, item.address, item.type, at, item.key.value, false);
        AnimationKey& key = animation.tracks[ref.track].keys[ref.key];
        key.tangent = item.key.tangent;
        key.inSlope = item.key.inSlope;
        key.outSlope = item.key.outSlope;
        placed.emplace_back(item.address, at);
    }
    // Ссылки - после всех вставок: номера внутри дорожки сдвигаются.
    std::vector<KeyRef> result;
    for (const auto& [address, at] : placed) {
        const auto track = findTrack(animation, address);
        const auto& keys = animation.tracks[*track].keys;
        const auto found = std::ranges::find_if(keys, [&](const AnimationKey& key) {
            return std::abs(key.time - at) < kKeyTimeEpsilon;
        });
        result.push_back({*track, static_cast<std::size_t>(found - keys.begin())});
    }
    std::ranges::sort(result);
    result.erase(std::ranges::unique(result).begin(), result.end());

    return result;
}

Curve componentCurve(const AnimationTrack& track, int component)
{
    Curve curve;
    const auto c = static_cast<glm::length_t>(component);
    for (const AnimationKey& key : track.keys) {
        curve.keys.push_back({
            .time = key.time,
            .value = animatedComponents(key.value)[c],
            .tangent = key.tangent,
            .inSlope = key.inSlope[c],
            .outSlope = key.outSlope[c],
        });
    }

    return curve;
}

std::size_t moveTrackKey(AnimationTrack& track, std::size_t key, int component, float time, float value)
{
    AnimationKey moved = track.keys.at(key);
    Vec4 components = animatedComponents(moved.value);
    components[static_cast<glm::length_t>(component)] = value;
    moved.value = animatedValue(track.type, components);
    moved.time = std::max(time, 0.0f);
    track.keys.erase(track.keys.begin() + static_cast<std::ptrdiff_t>(key));
    std::erase_if(track.keys, [&](const AnimationKey& other) {
        return std::abs(other.time - moved.time) < kKeyTimeEpsilon;
    });
    const auto at = std::ranges::upper_bound(track.keys, moved.time, {}, &AnimationKey::time);

    return static_cast<std::size_t>(track.keys.insert(at, std::move(moved)) - track.keys.begin());
}

std::size_t addTrackKey(AnimationTrack& track, int component, float time, float value)
{
    Vec4 components(0.0f);
    for (int i = 0; i < interpolatedComponents(track.type); ++i) {
        components[static_cast<glm::length_t>(i)] = evaluate(componentCurve(track, i), time);
    }
    components[static_cast<glm::length_t>(component)] = value;
    AnimationData single;
    single.tracks.push_back(track);
    const TrackAddress address{.node = track.node, .component = track.component, .property = track.property};
    const KeyRef
        ref = setKey(single, address, track.type, std::max(time, 0.0f), animatedValue(track.type, components), false);
    track = std::move(single.tracks.front());

    return ref.key;
}

void setTrackKeyTangent(AnimationTrack& track, std::size_t key, CurveTangent tangent)
{
    AnimationKey& changed = track.keys.at(key);
    if (tangent == CurveTangent::Free) {
        for (int i = 0; i < interpolatedComponents(track.type); ++i) {
            const Curve curve = componentCurve(track, i);
            changed.inSlope[static_cast<glm::length_t>(i)] = inSlopeOf(curve, key);
            changed.outSlope[static_cast<glm::length_t>(i)] = outSlopeOf(curve, key);
        }
    }
    changed.tangent = tangent;
}

CurveView fitTrackView(const AnimationTrack& track, float from, float to)
{
    CurveView view{.timeMin = from, .timeMax = to};
    bool first = true;
    for (int i = 0; i < interpolatedComponents(track.type); ++i) {
        const CurveView fitted = fitCurveView(componentCurve(track, i), from, to);
        view.valueMin = first ? fitted.valueMin : std::min(view.valueMin, fitted.valueMin);
        view.valueMax = first ? fitted.valueMax : std::max(view.valueMax, fitted.valueMax);
        first = false;
    }

    return view;
}

std::optional<std::string> nodePath(const Node& root, const Node& node)
{
    std::vector<const Node*> chain;
    for (const Node* current = &node; current != &root; current = current->parent()) {
        if (!current) {
            return std::nullopt;
        }
        chain.push_back(current);
    }
    std::string path;
    for (const Node* step : chain | std::views::reverse) {
        if (!path.empty()) {
            path += kPathSeparator;
        }
        path += step->name();
    }

    return path;
}

std::string componentAddress(const Node& node, const Component& component, const TypeRegistry& registry)
{
    const std::string type(component.typeName());
    const std::vector<Component*> same = componentsOfType(node, type, registry);
    const auto found = std::ranges::find(same, &component);
    const auto index = found != same.end() ? found - same.begin() : 0;

    return index == 0 ? type : type + kComponentIndexMark + std::to_string(index);
}

PropertyValue keyValueOf(const PropertyValue& value, const Property& property, const Node& root, const Scene& scene)
{
    if (const auto* enumValue = std::get_if<EnumValue>(&value)) {
        const auto& names = property.enumNames();
        const auto index = static_cast<std::size_t>(enumValue->value);

        return enumValue->value >= 0 && index < names.size() ? names[index] : std::string();
    }
    if (const auto* nodeRef = std::get_if<NodeRef>(&value)) {
        const Node* target = scene.find(*nodeRef);
        const auto path = target ? nodePath(root, *target) : std::nullopt;

        return path.value_or(std::string());
    }

    return value;
}

void AnimationEditing::choosePlayer(const Node* selected)
{
    const AnimationPlayer* found = nullptr;
    for (const Node* node = selected; node && !found; node = node->parent()) {
        found = node->getComponent<AnimationPlayer>();
    }
    const NodeId node = found ? found->owner()->id() : 0;
    const ComponentId component = found ? found->id() : 0;
    if (node == m_playerNode && component == m_playerComponent) {
        return;
    }
    stopPreview();
    m_playerNode = node;
    m_playerComponent = component;
    m_selection.clear();
    m_recording = false;
    // Первая анимация нового проигрывателя, если прежняя не его.
    const auto& animations = found ? found->animations : std::vector<Ref<AnimationData>>{};
    const bool owned = std::ranges::any_of(animations, [&](const Ref<AnimationData>& ref) {
        return ref.id == m_animation;
    });
    if (!owned) {
        m_animation = animations.empty() ? 0 : animations.front().id;
        m_time = 0.0f;
    }
}

AnimationPlayer* AnimationEditing::player() const
{
    if (m_playerNode == 0) {
        return nullptr;
    }
    Component* component = m_session.scene().find(ComponentRef<>{m_playerNode, m_playerComponent});

    return dynamic_cast<AnimationPlayer*>(component);
}

Node* AnimationEditing::root() const
{
    AnimationPlayer* found = player();
    if (!found) {
        return nullptr;
    }
    if (found->root.id != 0) {
        return m_session.scene().find(found->root);
    }

    return found->owner();
}

bool AnimationEditing::animate(Node& node, const std::filesystem::path& folder, std::string_view name)
{
    auto& project = m_session.project();
    const TypeRegistry& registry = m_session.registry();
    const TypeInfo* type = registry.find(AnimationPlayer::staticTypeName());
    if (!project || !type || m_session.playing()) {
        return false;
    }
    const auto created = ProjectFiles(*project).createAnimation(folder, name, AnimationData{});
    const ResourceId id = created ? project->resources().id(*created) : 0;
    if (id == 0) {
        return false;
    }
    m_session.finishEdit();
    auto* player = node.getComponent<AnimationPlayer>();
    if (!player) {
        player = dynamic_cast<AnimationPlayer*>(m_session.editing().addComponent(node, *type));
    }
    const auto properties = registry.properties(*type);
    const auto list = std::ranges::find(properties, kAnimationsProperty, &Property::name);
    if (!player || list == properties.end()) {
        return false;
    }
    ListValue animations = std::get<ListValue>((*list)->get(*player));
    animations.items.push_back(ResourceRef{id});
    m_session.editing().setProperty(*player, **list, animations);
    m_session.finishEdit();
    choosePlayer(&node);
    setAnimation(id);

    return true;
}

void AnimationEditing::setAnimation(ResourceId animation)
{
    if (animation == m_animation) {
        return;
    }
    stopPreview();
    m_animation = animation;
    m_selection.clear();
    m_time = 0.0f;
}

const AnimationData* AnimationEditing::data() const
{
    return m_animation != 0 ? m_session.resources().find<AnimationData>(m_animation) : nullptr;
}

void AnimationEditing::setTime(float time)
{
    const AnimationData* animation = data();
    m_time = std::clamp(time, 0.0f, animation ? animation->length : 0.0f);
    m_previewActive = true;
    applyPreview();
}

void AnimationEditing::playPreview()
{
    if (data()) {
        m_previewPlaying = true;
        m_previewActive = true;
    }
}

void AnimationEditing::pausePreview()
{
    m_previewPlaying = false;
}

void AnimationEditing::stopPreview()
{
    m_previewPlaying = false;
    m_previewActive = false;
    Scene& scene = m_session.m_document.scene();
    for (const auto& [target, value] : m_originals) {
        if (target.component == 0) {
            if (Node* node = scene.find(target.node)) {
                target.property->set(*node, value);
            }
        } else if (Component* component = scene.find(ComponentRef<>{target.node, target.component})) {
            target.property->set(*component, value);
        }
    }
    m_originals.clear();
}

void AnimationEditing::update(float deltaSeconds)
{
    const AnimationData* animation = data();
    if (!m_previewPlaying || !animation || m_session.playing()) {
        return;
    }
    float time = m_time + deltaSeconds;
    if (time >= animation->length) {
        if (animation->loop == AnimationLoop::None) {
            time = animation->length;
            m_previewPlaying = false;
        } else {
            time = std::fmod(time, animation->length);
        }
    }
    m_time = time;
    applyPreview();
}

void AnimationEditing::applyPreview()
{
    const AnimationData* animation = data();
    Node* from = root();
    if (!m_previewActive || !animation || !from || m_session.playing()) {
        return;
    }
    Scene& scene = m_session.m_document.scene();
    const AnimationBinding binding(*animation, *from, m_session.registry());
    for (const AnimationTarget& target : binding.targets()) {
        const bool known = std::ranges::any_of(m_originals, [&](const auto& original) {
            return original.first == target;
        });
        if (known) {
            continue;
        }
        if (target.component == 0) {
            if (Node* node = scene.find(target.node)) {
                m_originals.emplace_back(target, target.property->get(*node));
            }
        } else if (Component* component = scene.find(ComponentRef<>{target.node, target.component})) {
            m_originals.emplace_back(target, target.property->get(*component));
        }
    }
    binding.apply(m_time, scene);
}

void AnimationEditing::withoutPreview(const std::function<void()>& action)
{
    if (m_originals.empty()) {
        action();

        return;
    }
    const bool active = m_previewActive;
    const bool playing = m_previewPlaying;
    stopPreview();
    action();
    m_previewActive = active;
    m_previewPlaying = playing;
    applyPreview();
}

void AnimationEditing::setRecording(bool recording)
{
    m_recording = recording && data() && root();
}

bool AnimationEditing::replace(ResourceId id, const AnimationData& data)
{
    ResourceCache& cache = m_session.resources();
    if (!m_saved.contains(id)) {
        const AnimationData* current = cache.find<AnimationData>(id);
        if (!current) {
            return false;
        }
        m_saved.emplace(id, *current);
    }
    if (!cache.replace(id, data)) {
        return false;
    }
    applyPreview();

    return true;
}

bool AnimationEditing::change(const std::function<void(AnimationData&)>& edit, bool mergeable)
{
    const AnimationData* current = data();
    const auto& project = m_session.project();
    if (!current || !project || !project->resources().path(m_animation)) {
        return false;
    }
    AnimationData changed = *current;
    edit(changed);
    changed = sanitized(std::move(changed));
    if (changed == *current) {
        return false;
    }

    return m_session.execute(
        std::make_unique<AnimationChangeCommand>(m_animation, *current, std::move(changed), mergeable)
    );
}

std::optional<TrackAddress> AnimationEditing::addressOf(
    const Node& node,
    const Component* component,
    const Property& property
) const
{
    const Node* from = root();
    const auto path = from ? nodePath(*from, node) : std::nullopt;
    if (!path) {
        return std::nullopt;
    }

    return TrackAddress{
        .node = *path,
        .component = component ? componentAddress(node, *component, m_session.registry()) : std::string(),
        .property = property.name(),
    };
}

bool AnimationEditing::addKey(const Node& node, const Component* component, const Property& property)
{
    const auto address = addressOf(node, component, property);
    const Node* from = root();
    if (!address || !from || !isAnimatable(property.type())) {
        return false;
    }
    const PropertyValue value = component ? property.get(*component) : property.get(node);
    const PropertyValue key = keyValueOf(value, property, *from, m_session.scene());
    const bool angle = property.hint() == PropertyHint::Angle;

    return change([&](AnimationData& animation) {
        setKey(animation, *address, property.type(), m_time, key, angle);
    });
}

KeyState AnimationEditing::keyState(const Node& node, const Component* component, const Property& property) const
{
    const AnimationData* animation = data();
    const auto address = animation ? addressOf(node, component, property) : std::nullopt;
    const auto track = address ? findTrack(*animation, *address) : std::nullopt;
    if (!track) {
        return KeyState::None;
    }
    const auto& keys = animation->tracks[*track].keys;
    const bool atTime = std::ranges::any_of(keys, [&](const AnimationKey& key) {
        return std::abs(key.time - m_time) < kKeyTimeEpsilon;
    });

    return atTime ? KeyState::Key : KeyState::Track;
}

std::unique_ptr<Command> AnimationEditing::recorded(
    std::unique_ptr<Command> command,
    std::vector<RecordedTarget> targets
)
{
    if (!m_recording || !data() || !root() || m_session.playing() || targets.empty()) {
        return command;
    }

    return std::make_unique<RecordedCommand>(std::move(command), std::move(targets), m_animation, m_time);
}

bool AnimationEditing::modified() const
{
    return std::ranges::any_of(m_saved, [&](const auto& entry) {
        const AnimationData* current = m_session.resources().find<AnimationData>(entry.first);

        return current && *current != entry.second;
    });
}

bool AnimationEditing::save()
{
    const auto& project = m_session.project();
    if (!project) {
        return false;
    }
    bool written = true;
    for (auto& [id, saved] : m_saved) {
        const AnimationData* current = m_session.resources().find<AnimationData>(id);
        if (!current || *current == saved) {
            continue;
        }
        const auto path = project->resources().path(id);
        if (!path || !writeAnimationFile(project->directory() / *path, *current)) {
            log::error("Animation '{}' is not written", path ? path->generic_string() : std::to_string(id));
            written = false;
            continue;
        }
        saved = *current;
    }

    return written;
}

void AnimationEditing::clear()
{
    m_originals.clear();
    m_saved.clear();
    m_selection.clear();
    m_playerNode = 0;
    m_playerComponent = 0;
    m_animation = 0;
    m_time = 0.0f;
    m_recording = false;
    m_previewPlaying = false;
    m_previewActive = false;
}

AnimationChangeCommand::AnimationChangeCommand(
    ResourceId animation,
    AnimationData before,
    AnimationData after,
    bool mergeable
)
    : m_animation(animation)
    , m_before(std::move(before))
    , m_after(std::move(after))
    , m_mergeable(mergeable)
{
}

bool AnimationChangeCommand::apply(EditorSession& session)
{
    return session.animationEditing().replace(m_animation, m_after);
}

void AnimationChangeCommand::revert(EditorSession& session)
{
    session.animationEditing().replace(m_animation, m_before);
}

bool AnimationChangeCommand::merge(const Command& next)
{
    const auto* other = dynamic_cast<const AnimationChangeCommand*>(&next);
    if (!other || !m_mergeable || !other->m_mergeable || other->m_animation != m_animation) {
        return false;
    }
    m_after = other->m_after;

    return true;
}

RecordedCommand::RecordedCommand(
    std::unique_ptr<Command> command,
    std::vector<RecordedTarget> targets,
    ResourceId animation,
    float time
)
    : m_command(std::move(command))
    , m_targets(std::move(targets))
    , m_animation(animation)
    , m_time(time)
{
}

bool RecordedCommand::apply(EditorSession& session)
{
    AnimationEditing& editing = session.animationEditing();
    const AnimationData* current = session.resources().find<AnimationData>(m_animation);
    if (!current || !m_command) {
        return false;
    }
    if (m_after) {
        // Повтор после отмены: то же, что в первый раз.
        if (!m_command->apply(session)) {
            return false;
        }

        return editing.replace(m_animation, *m_after);
    }
    // Значения до правки: ключи получают только изменённые ею свойства.
    std::vector<std::optional<PropertyValue>> before;
    for (const RecordedTarget& target : m_targets) {
        Node* node = session.findNode(target.node);
        Component* component = node && target.component ? componentAt(*node, *target.component) : nullptr;
        before.push_back(
            node && (!target.component || component) ? std::optional(readProperty(*target.property, *node, component))
                                                     : std::nullopt
        );
    }
    if (!m_command->apply(session)) {
        return false;
    }
    m_before = *current;
    AnimationData after = *current;
    const Node* from = editing.root();
    for (std::size_t i = 0; i < m_targets.size() && from; ++i) {
        const RecordedTarget& target = m_targets[i];
        Node* node = session.findNode(target.node);
        Component* component = node && target.component ? componentAt(*node, *target.component) : nullptr;
        if (!node || (target.component && !component) || !isAnimatable(target.property->type())) {
            continue;
        }
        const PropertyValue value = readProperty(*target.property, *node, component);
        const auto address = editing.addressOf(*node, component, *target.property);
        if (!address || (before[i] && *before[i] == value)) {
            continue;
        }
        const PropertyValue key = keyValueOf(value, *target.property, *from, session.scene());
        setKey(after, *address, target.property->type(), m_time, key, target.property->hint() == PropertyHint::Angle);
    }
    m_after = sanitized(std::move(after));

    return editing.replace(m_animation, *m_after);
}

void RecordedCommand::revert(EditorSession& session)
{
    if (m_before) {
        session.animationEditing().replace(m_animation, *m_before);
    }
    m_command->revert(session);
}

bool RecordedCommand::merge(const Command& next)
{
    const auto* other = dynamic_cast<const RecordedCommand*>(&next);
    if (!other || other->m_animation != m_animation || other->m_time != m_time
        || !m_command->merge(*other->m_command)) {
        return false;
    }
    m_after = other->m_after;

    return true;
}

} // namespace yqlora::editor
