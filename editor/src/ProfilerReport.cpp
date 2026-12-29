#include "yqlora/editor/ProfilerReport.hpp"

#include <algorithm>
#include <map>

namespace yqlora::editor {

namespace {

constexpr double kNanosecondsPerMillisecond = 1.0e6;

double milliseconds(std::int64_t nanoseconds)
{
    return static_cast<double>(nanoseconds) / kNanosecondsPerMillisecond;
}

} // namespace

std::vector<ProfileZoneRow> profileZoneTable(const ProfileCapture& capture)
{
    std::map<std::string, ProfileZoneRow, std::less<>> rows;
    for (const ProfileTrack& track : capture.tracks) {
        // События потока по началу: зона глубины d+1 сразу после зоны
        // глубины d и до её конца - вложенная в неё.
        std::vector<std::int64_t> children(track.events.size(), 0);
        std::vector<std::size_t> open;
        for (std::size_t i = 0; i < track.events.size(); ++i) {
            const ProfileEvent& event = track.events[i];
            while (!open.empty() && track.events[open.back()].depth >= event.depth) {
                open.pop_back();
            }
            if (!open.empty() && event.depth == track.events[open.back()].depth + 1) {
                children[open.back()] += event.end - event.start;
            }
            open.push_back(i);
        }
        for (std::size_t i = 0; i < track.events.size(); ++i) {
            const ProfileEvent& event = track.events[i];
            ProfileZoneRow& row = rows[event.name];
            row.name = event.name;
            ++row.calls;
            row.totalMs += milliseconds(event.end - event.start);
            row.selfMs += milliseconds(event.end - event.start - children[i]);
        }
    }
    std::vector<ProfileZoneRow> table;
    for (auto& [name, row] : rows) {
        table.push_back(std::move(row));
    }
    std::ranges::stable_sort(table, std::ranges::greater{}, &ProfileZoneRow::totalMs);

    return table;
}

double frameMilliseconds(const ProfileFrame& frame)
{
    return milliseconds(frame.end - frame.start);
}

} // namespace yqlora::editor
