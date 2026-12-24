#include <doctest/doctest.h>

#include <yqlora/project/GeneralSettings.hpp>
#include <yqlora/runtime/Player.hpp>
#include <yqlora/runtime/Splash.hpp>

#include <vector>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;
constexpr ResourceId kStudio = 0x1001;
constexpr ResourceId kPublisher = 0x1002;

// Кадры по kFrame, пока заставки не кончатся или не пройдёт limit секунд;
// сколько секунд прошло.
float runUntilFinished(SplashSequence& sequence, bool loaded, float limit)
{
    float elapsed = 0.0f;
    while (!sequence.finished() && elapsed < limit) {
        sequence.advance(kFrame, false, loaded);
        elapsed += kFrame;
    }

    return elapsed;
}

} // namespace

TEST_CASE("Splash: the engine splash goes first, the game's pictures follow in order")
{
    GeneralSettings general;
    general.splashScreens = {
        {.picture = Ref<TextureAsset>{kStudio}, .seconds = 3.0f},
        {.picture = Ref<TextureAsset>{}, .seconds = 3.0f},
        {.picture = Ref<TextureAsset>{kPublisher}, .seconds = 100.0f},
    };
    const std::vector<SplashItem> items = splashItems(general);
    // Пустая картинка пропускается, длительность - в пределах.
    REQUIRE(items.size() == 3);
    CHECK(items[0] == SplashItem{});
    CHECK(items[1] == SplashItem{.picture = kStudio, .seconds = 3.0f});
    CHECK(items[2] == SplashItem{.picture = kPublisher, .seconds = kMaxSplashSeconds});

    general.engineSplash = false;
    CHECK(splashItems(general).size() == 2);
    general.splashScreens.clear();
    CHECK(splashItems(general).empty());
}

TEST_CASE("Splash: the engine splash lasts its time with the fade in and the fade out")
{
    SplashSequence sequence({SplashItem{}});
    CHECK(sequence.opacity() == 0.0f);
    sequence.advance(kSplashFadeSeconds * 0.5f, false, true);
    CHECK(sequence.opacity() == doctest::Approx(0.5f));
    sequence.advance(kSplashFadeSeconds, false, true);
    CHECK(sequence.opacity() == 1.0f);

    const float elapsed = runUntilFinished(sequence, true, kEngineSplashSeconds * 2.0f);
    CHECK(sequence.finished());
    CHECK(sequence.current() == nullptr);
    CHECK(elapsed + kSplashFadeSeconds * 1.5f == doctest::Approx(kEngineSplashSeconds).epsilon(0.02));
}

TEST_CASE("Splash: a key skips a splash only after the first second")
{
    SplashSequence sequence({SplashItem{}, SplashItem{.picture = kStudio, .seconds = 3.0f}});
    // До первой секунды нажатие ничего не делает.
    sequence.advance(kSplashSkipAfterSeconds * 0.5f, true, true);
    sequence.advance(kSplashSkipAfterSeconds * 0.4f, true, true);
    CHECK(sequence.opacity() == 1.0f);
    sequence.advance(kSplashFadeSeconds, false, true);
    CHECK(sequence.opacity() == 1.0f);

    // После неё заставка сразу начинает исчезать, следующая - своим чередом.
    sequence.advance(kFrame, true, true);
    CHECK(sequence.opacity() == doctest::Approx(1.0f));
    sequence.advance(kSplashFadeSeconds * 0.5f, false, true);
    CHECK(sequence.opacity() == doctest::Approx(0.5f).epsilon(0.05));
    sequence.advance(kSplashFadeSeconds * 0.5f + kFrame, false, true);
    REQUIRE(sequence.current());
    CHECK(sequence.current()->picture == kStudio);
    CHECK(sequence.time() == 0.0f);
}

TEST_CASE("Splash: the last splash stays while the startup scene is still loading")
{
    SplashSequence sequence({SplashItem{}, SplashItem{.picture = kStudio, .seconds = 1.0f}});
    // Не последняя не ждёт загрузки.
    while (sequence.current() && sequence.current()->picture == 0) {
        sequence.advance(kFrame, false, false);
    }
    REQUIRE(sequence.current());
    CHECK(sequence.current()->picture == kStudio);

    // Последняя держится и после своего времени, нажатие её не убирает.
    runUntilFinished(sequence, false, kMaxSplashSeconds);
    sequence.advance(kFrame, true, false);
    REQUIRE(sequence.current());
    CHECK(sequence.opacity() == 1.0f);

    // Сцена прочитана: исчезает и кончается.
    const float elapsed = runUntilFinished(sequence, true, kMaxSplashSeconds);
    CHECK(sequence.finished());
    CHECK(elapsed == doctest::Approx(kSplashFadeSeconds).epsilon(0.1));
}

TEST_CASE("Splash: a built game and --splash show it, a project folder does not")
{
    PlayerOptions packaged;
    packaged.package = "game.ypak";
    CHECK(playerShowsSplash(packaged));
    PlayerOptions folder;
    folder.project = "game";
    CHECK_FALSE(playerShowsSplash(folder));
    folder.splash = true;
    CHECK(playerShowsSplash(folder));
}
