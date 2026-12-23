#include "yqlora/ui/Grid.hpp"

#include "yqlora/ui/RowLayout.hpp"

#include <algorithm>
#include <cstddef>

namespace yqlora {

namespace {

// Столбцы и строки таблицы: минимумы и растяжение по детям в них.
struct GridTracks {
    std::vector<RowPart> columns;
    std::vector<RowPart> rows;
};

GridTracks measure(const std::vector<Control*>& children, int columnCount)
{
    GridTracks tracks;
    if (children.empty()) {
        return tracks;
    }
    const std::size_t columns = std::min(static_cast<std::size_t>(columnCount), children.size());
    tracks.columns.resize(columns, RowPart{.expand = false});
    tracks.rows.resize((children.size() + columns - 1) / columns, RowPart{.expand = false});
    for (std::size_t i = 0; i < children.size(); ++i) {
        const Control& child = *children[i];
        RowPart& column = tracks.columns[i % columns];
        RowPart& row = tracks.rows[i / columns];
        column.minimum = std::max(column.minimum, child.minimumSize().x);
        row.minimum = std::max(row.minimum, child.minimumSize().y);
        column.expand = column.expand || child.rectTransform().horizontalExpand();
        row.expand = row.expand || child.rectTransform().verticalExpand();
    }

    return tracks;
}

float total(const std::vector<RowPart>& tracks, float separation)
{
    float sum = 0.0f;
    for (const RowPart& track : tracks) {
        sum += track.minimum;
    }

    return tracks.empty() ? 0.0f : sum + separation * static_cast<float>(tracks.size() - 1);
}

// Начала дорожек длины sizes от start через separation.
std::vector<float> starts(const std::vector<float>& sizes, float start, float separation)
{
    std::vector<float> result;
    for (const float size : sizes) {
        result.push_back(start);
        start += size + separation;
    }

    return result;
}

} // namespace

void Grid::setColumns(int columns)
{
    m_columns = std::max(columns, 1);
    invalidateLayout();
}

void Grid::setSeparation(const Vec2& separation)
{
    m_separation = glm::max(separation, Vec2(0.0f));
    invalidateLayout();
}

Vec2 Grid::contentMinimumSize() const
{
    const GridTracks tracks = measure(controlsUnder(*this), m_columns);

    return {total(tracks.columns, m_separation.x), total(tracks.rows, m_separation.y)};
}

void Grid::layoutChildren()
{
    const std::vector<Control*> children = controlsUnder(*this);
    if (children.empty()) {
        return;
    }
    const GridTracks tracks = measure(children, m_columns);
    const auto separations = [](const std::vector<RowPart>& parts, float separation) {
        return separation * static_cast<float>(parts.size() - 1);
    };
    const std::vector<float> widths = distributeRow(
        tracks.columns,
        rect().size.x - separations(tracks.columns, m_separation.x)
    );
    const std::vector<float> heights = distributeRow(
        tracks.rows,
        rect().size.y - separations(tracks.rows, m_separation.y)
    );
    const std::vector<float> lefts = starts(widths, rect().position.x, m_separation.x);
    const std::vector<float> tops = starts(heights, rect().position.y, m_separation.y);
    const std::size_t columns = tracks.columns.size();
    for (std::size_t i = 0; i < children.size(); ++i) {
        const std::size_t column = i % columns;
        const std::size_t row = i / columns;
        const Rect cell{{lefts[column], tops[row]}, {widths[column], heights[row]}};
        arrange(*children[i], fittedRect(*children[i], cell));
    }
}

} // namespace yqlora
