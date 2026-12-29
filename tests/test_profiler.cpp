#include <doctest/doctest.h>

#include <yqlora/debug/Profiler.hpp>
#include <yqlora/editor/ProfilerReport.hpp>

#include <algorithm>
#include <chrono>
#include <thread>

using namespace yqlora;
using namespace yqlora::editor;

namespace {

void spin(std::chrono::microseconds duration)
{
    const auto until = std::chrono::steady_clock::now() + duration;
    while (std::chrono::steady_clock::now() < until) {
    }
}

const ProfileTrack* trackOf(const ProfileCapture& capture, std::string_view thread)
{
    const auto found = std::ranges::find(capture.tracks, thread, &ProfileTrack::thread);

    return found != capture.tracks.end() ? &*found : nullptr;
}

// Выключает профайлер программы и в конце теста.
struct Recording {
    Recording()
    {
        profiler().setEnabled(true);
        profiler().nameThread("Test");
    }

    ~Recording()
    {
        profiler().setEnabled(false);
    }
};

} // namespace

TEST_CASE("Profiler: nested zones keep their order and times, another thread has its own track")
{
    const Recording recording;
    profiler().endFrame();
    {
        YQLORA_PROFILE_ZONE("Outer");
        spin(std::chrono::microseconds(200));
        {
            const ProfileZone inner(std::string_view("Inner"));
            spin(std::chrono::microseconds(300));
        }
    }
    std::thread other([] {
        profiler().nameThread("Other");
        YQLORA_PROFILE_ZONE("Elsewhere");
    });
    other.join();
    profiler().endFrame();

    const ProfileCapture capture = profiler().capture(0);
    const ProfileTrack* own = trackOf(capture, "Test");
    REQUIRE(own);
    REQUIRE(own->events.size() == 2);
    const ProfileEvent& outer = own->events[0];
    const ProfileEvent& inner = own->events[1];
    CHECK(std::string_view(outer.name) == "Outer");
    CHECK(outer.depth == 0);
    CHECK(std::string_view(inner.name) == "Inner");
    CHECK(inner.depth == 1);
    CHECK(inner.start >= outer.start);
    CHECK(inner.end <= outer.end);
    CHECK(inner.end - inner.start >= 300'000);
    const ProfileTrack* elsewhere = trackOf(capture, "Other");
    REQUIRE(elsewhere);
    REQUIRE(elsewhere->events.size() == 1);
    CHECK(elsewhere->events[0].depth == 0);

    // Своё время внешней зоны - без внутренней.
    const std::vector<ProfileZoneRow> table = profileZoneTable(capture);
    const auto row = [&](std::string_view name) {
        return *std::ranges::find(table, name, &ProfileZoneRow::name);
    };
    CHECK(row("Outer").totalMs > row("Inner").totalMs);
    CHECK(row("Outer").selfMs == doctest::Approx(row("Outer").totalMs - row("Inner").totalMs));
    CHECK(row("Inner").selfMs == doctest::Approx(row("Inner").totalMs));
    CHECK(row("Inner").calls == 1);
}

TEST_CASE("Profiler: nothing is written while off, the history keeps only the last frames")
{
    {
        const Recording recording;
        for (std::size_t i = 0; i < kProfileFrames + 10; ++i) {
            profiler().endFrame();
        }
        CHECK(profiler().frames() == kProfileFrames);
    }
    const ProfileFrame last = profiler().frame(0);
    {
        YQLORA_PROFILE_ZONE("Unseen");
    }
    profiler().endFrame();
    CHECK(profiler().frame(0).end == last.end);
}
