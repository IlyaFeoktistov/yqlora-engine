#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/gameplay/Checkpoint.hpp>
#include <yqlora/gameplay/DamageZone.hpp>
#include <yqlora/gameplay/Health.hpp>
#include <yqlora/gameplay/KillZone.hpp>
#include <yqlora/gameplay/Pickup.hpp>
#include <yqlora/gameplay/PlayerController.hpp>
#include <yqlora/gameplay/Respawner.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/CharacterController.hpp>
#include <yqlora/physics/RigidBody.hpp>
#include <yqlora/physics/SphereCollider.hpp>
#include <yqlora/scene/Layers.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>

#include <cmath>
#include <string>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;

int framesOf(float seconds, float frame = kFrame)
{
    return static_cast<int>(std::lround(seconds / frame));
}

// Пол на y = 0, игрок - персонаж в начале координат, без своего ввода.
struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
        box("Floor", {0.0f, -0.5f, 0.0f}, {100.0f, 1.0f, 100.0f});
        player = &scene.root()->addChild<Node3D>("Player");
        player->addComponent<CharacterController>();
        walker = &player->addComponent<PlayerController>();
        walker->setInputEnabled(false);
    }

    Node3D& box(const std::string& name, const Vec3& center, const Vec3& size)
    {
        auto& node = scene.root()->addChild<Node3D>(name);
        node.transform().setPosition(center);
        node.addComponent<BoxCollider>().setSize(size);

        return node;
    }

    // Зона-триггер 2 x 2 x 2 с центром в center.
    Node3D& zone(const std::string& name, const Vec3& center)
    {
        Node3D& node = box(name, center, Vec3(2.0f));
        node.getComponent<BoxCollider>()->setTrigger(true);

        return node;
    }

    void run(float seconds, float frame = kFrame)
    {
        for (int i = 0; i < framesOf(seconds, frame); ++i) {
            scene.advance(frame);
        }
    }

    void place(Node3D& node, const Vec3& position)
    {
        node.setWorldPosition(position);
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    Node3D* player = nullptr;
    PlayerController* walker = nullptr;
};

// Здоровье без физики: узел в сцене, время идёт кадрами.
struct HealthFixture {
    HealthFixture()
    {
        scene.setPlaying(true);
        health = &scene.createRoot<Node3D>("Root").addComponent<Health>();
        health->onDied
            .connect(
                *health,
                [this] {
                    ++deaths;
                }
            )
            .release();
        scene.advance(kFrame);
    }

    void run(float seconds)
    {
        for (int i = 0; i < framesOf(seconds); ++i) {
            scene.advance(kFrame);
        }
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    Health* health = nullptr;
    int deaths = 0;
};

} // namespace

TEST_CASE_FIXTURE(HealthFixture, "Health: damage within invulnerableTime does not get through")
{
    health->setInvulnerableTime(0.5f);
    CHECK(health->damage(10.0f, {}));
    CHECK_FALSE(health->damage(10.0f, {}));
    CHECK(health->health() == doctest::Approx(90.0f));
    run(0.6f);
    CHECK(health->damage(10.0f, {}));
    CHECK(health->health() == doctest::Approx(80.0f));
}

TEST_CASE_FIXTURE(HealthFixture, "Health: regeneration starts only after regenDelay")
{
    health->setInvulnerableTime(0.0f);
    health->setRegenPerSecond(10.0f);
    health->setRegenDelay(2.0f);
    health->damage(50.0f, {});
    run(1.5f);
    CHECK(health->health() == doctest::Approx(50.0f));
    run(1.5f);
    // Секунда после задержки - десять единиц.
    CHECK(health->health() == doctest::Approx(60.0f).epsilon(0.02));
    run(10.0f);
    CHECK(health->health() == doctest::Approx(100.0f));
}

TEST_CASE_FIXTURE(HealthFixture, "Health: stays between 0 and maxHealth, dies once, comes back full")
{
    float taken = 0.0f;
    health->onDamaged
        .connect(
            *health,
            [&](float amount, const NodeRef& /*source*/) {
                taken = amount;
            }
        )
        .release();
    health->setInvulnerableTime(0.0f);
    health->heal(50.0f);
    CHECK(health->health() == doctest::Approx(100.0f));
    CHECK(health->damage(250.0f, {}));
    CHECK(taken == doctest::Approx(100.0f));
    CHECK(health->health() == 0.0f);
    CHECK(health->isDead());
    CHECK_FALSE(health->damage(10.0f, {}));
    health->kill();
    CHECK(deaths == 1);
    health->heal(10.0f);
    CHECK(health->health() == 0.0f);

    health->revive();
    CHECK_FALSE(health->isDead());
    CHECK(health->health() == doctest::Approx(100.0f));
    health->setMaxHealth(40.0f);
    CHECK(health->health() == doctest::Approx(40.0f));
}

TEST_CASE_FIXTURE(HealthFixture, "Health: destroyOnDeath removes the node after onDied")
{
    health->setDestroyOnDeath(true);
    const NodeId id = health->owner()->id();
    health->kill();
    CHECK(deaths == 1);
    scene.advance(kFrame);
    CHECK(scene.find(id) == nullptr);
}

TEST_CASE("DamageZone: damage per second follows time, not frames")
{
    const auto lost = [](float frame, float invulnerable) {
        Fixture world;
        auto& health = world.player->addComponent<Health>();
        health.setInvulnerableTime(invulnerable);
        auto& lava = world.zone("Lava", {0.0f, 1.0f, 0.0f}).addComponent<DamageZone>();
        lava.setDamageOnEnter(0.0f);
        lava.setDamagePerSecond(20.0f);
        world.run(2.0f, frame);

        return 100.0f - health.health();
    };
    CHECK(lost(1.0f / 30.0f, 0.0f) == doctest::Approx(40.0f).epsilon(0.05));
    CHECK(lost(1.0f / 120.0f, 0.0f) == doctest::Approx(40.0f).epsilon(0.05));
    // Неуязвимость не съедает урон: он копится и доходит после неё, так что
    // не дошло не больше, чем накопилось за последние полсекунды.
    const float slow = lost(1.0f / 30.0f, 0.5f);
    CHECK(slow == doctest::Approx(lost(1.0f / 120.0f, 0.5f)).epsilon(0.05));
    CHECK(slow >= 40.0f - 20.0f * 0.5f - 1.0f);
}

TEST_CASE_FIXTURE(Fixture, "DamageZone: damage on enter once, only for its layers")
{
    auto& health = player->addComponent<Health>();
    health.setInvulnerableTime(0.0f);
    auto& spikes = zone("Spikes", {5.0f, 1.0f, 0.0f}).addComponent<DamageZone>();
    spikes.setDamageOnEnter(25.0f);
    run(0.1f);
    CHECK(health.health() == doctest::Approx(100.0f));

    place(*player, {5.0f, 0.0f, 0.0f});
    run(0.5f);
    CHECK(health.health() == doctest::Approx(75.0f));

    // Вышел и вошёл снова - ещё раз.
    place(*player, {0.0f, 0.0f, 0.0f});
    run(0.1f);
    place(*player, {5.0f, 0.0f, 0.0f});
    run(0.1f);
    CHECK(health.health() == doctest::Approx(50.0f));

    place(*player, {0.0f, 0.0f, 0.0f});
    run(0.1f);
    spikes.setLayers(LayerMask{1} << 3);
    place(*player, {5.0f, 0.0f, 0.0f});
    run(0.1f);
    CHECK(health.health() == doctest::Approx(50.0f));
}

TEST_CASE_FIXTURE(Fixture, "KillZone: kills those with Health and respawns those without it")
{
    auto& respawner = player->addComponent<Respawner>();
    zone("Pit", {10.0f, 1.0f, 0.0f}).addComponent<KillZone>();
    run(0.1f);
    place(*player, {10.0f, 0.0f, 0.0f});
    run(0.1f);
    // Без Health - сразу обратно к началу.
    CHECK(glm::length(player->worldPosition()) < 0.1f);

    auto& health = player->addComponent<Health>();
    respawner.setDelay(0.5f);
    run(0.1f);
    place(*player, {10.0f, 0.0f, 0.0f});
    run(0.1f);
    CHECK(health.isDead());
    CHECK(respawner.isWaiting());
    run(0.6f);
    CHECK_FALSE(health.isDead());
    CHECK(glm::length(player->worldPosition()) < 0.1f);
}

TEST_CASE_FIXTURE(Fixture, "Respawner: back at the last checkpoint passed, without speed")
{
    auto& respawner = player->addComponent<Respawner>();
    auto& health = player->addComponent<Health>();
    respawner.setDelay(0.0f);
    int respawns = 0;
    respawner.onRespawned
        .connect(
            respawner,
            [&] {
                ++respawns;
            }
        )
        .release();
    Node3D& first = zone("First", {5.0f, 1.0f, 0.0f});
    first.addComponent<Checkpoint>();
    Node3D& second = zone("Second", {10.0f, 1.0f, 5.0f});
    second.addComponent<Checkpoint>();
    run(0.1f);
    place(*player, {5.0f, 0.0f, 0.0f});
    run(0.1f);
    place(*player, {10.0f, 0.0f, 5.0f});
    run(0.1f);
    CHECK(respawner.checkpoint().id == second.id());

    place(*player, {20.0f, 0.0f, 0.0f});
    run(0.1f);
    walker->setVelocity({0.0f, -12.0f, 3.0f});
    health.kill();
    run(0.05f);
    CHECK(respawns == 1);
    CHECK(glm::length(Vec2(player->worldPosition().x, player->worldPosition().z) - Vec2(10.0f, 5.0f)) < 0.1f);
    CHECK(glm::length(walker->velocity()) < 1.0f);
    CHECK_FALSE(health.isDead());
}

TEST_CASE_FIXTURE(Fixture, "Respawner: a body is moved and stopped")
{
    auto& crate = box("Crate", {0.0f, 3.0f, 3.0f}, Vec3(0.5f));
    auto& body = crate.addComponent<RigidBody>();
    auto& respawner = crate.addComponent<Respawner>();
    const Vec3 start = crate.worldPosition();
    run(0.1f);
    body.teleport({20.0f, 10.0f, 0.0f}, Quat(1.0f, 0.0f, 0.0f, 0.0f));
    body.setVelocity({5.0f, 0.0f, 0.0f});
    respawner.respawn();
    CHECK(glm::length(crate.worldPosition() - start) < 0.01f);
    CHECK(glm::length(body.velocity()) < 0.01f);
}

TEST_CASE_FIXTURE(Fixture, "Checkpoint: once works only the first time")
{
    player->addComponent<Respawner>();
    auto& point = zone("Point", {5.0f, 1.0f, 0.0f}).addComponent<Checkpoint>();
    point.setOnce(true);
    int reached = 0;
    point.onReached
        .connect(
            point,
            [&](const NodeRef& node) {
                CHECK(node.id == player->id());
                ++reached;
            }
        )
        .release();
    run(0.1f);
    for (int i = 0; i < 2; ++i) {
        place(*player, {5.0f, 0.0f, 0.0f});
        run(0.1f);
        place(*player, {0.0f, 0.0f, 0.0f});
        run(0.1f);
    }
    CHECK(reached == 1);
    CHECK(point.isReached());
}

TEST_CASE("Pickup: a node of the picker group takes it once and the item goes, others pass by")
{
    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    scene.setPlaying(true);
    auto& root = scene.createRoot<Node3D>("Root");
    auto& coin = root.addChild<Node3D>("Coin");
    coin.addComponent<SphereCollider>().setTrigger(true);
    auto& pickup = coin.addComponent<Pickup>();
    int picks = 0;
    pickup.setItem("coin");
    pickup.setAmount(5);
    std::string picked;
    int amount = 0;
    pickup.onPicked
        .connect(
            pickup,
            [&](NodeRef, const std::string& item, int count) {
                ++picks;
                picked = item;
                amount = count;
            }
        )
        .release();

    // Ящик не из группы проходит сквозь, игрок подбирает.
    auto& crate = root.addChild<Node3D>("Crate");
    crate.transform().setPosition({0.0f, 3.0f, 0.0f});
    crate.addComponent<RigidBody>();
    crate.addComponent<BoxCollider>().setSize(Vec3(0.3f));
    for (int i = 0; i < framesOf(1.5f); ++i) {
        scene.advance(kFrame);
    }
    CHECK(picks == 0);
    CHECK(root.find("Coin") != nullptr);

    auto& player = root.addChild<Node3D>("Player");
    player.setGroups({std::string(kDefaultPickerGroup)});
    player.transform().setPosition({3.0f, 0.0f, 0.0f});
    player.addComponent<CharacterController>();
    for (int i = 0; i < framesOf(0.2f); ++i) {
        scene.advance(kFrame);
    }
    player.setWorldPosition({0.0f, 0.0f, 0.0f});
    for (int i = 0; i < framesOf(0.5f); ++i) {
        scene.advance(kFrame);
    }
    CHECK(picks == 1);
    CHECK(picked == "coin");
    CHECK(amount == 5);
    CHECK(root.find("Coin") == nullptr);
}
