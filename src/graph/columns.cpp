#include "graph/columns.h"

#include <algorithm>
#include <compare>

#include "formula/workbook_formulas.h"

struct Place {
    int row = 0;
    int column = 0;
    int cell = 0; // index in Sheet::cells

    auto operator<=>(const Place &) const = default;
};

Columns read_columns(const Sheet &sheet, const std::vector<int> &tree_of)
{
    std::vector<Place> places;
    for (size_t c = 0; c < sheet.cells.size(); c++)
        if (tree_of[c] != no_formula)
            places.push_back({sheet.cells[c].row, sheet.cells[c].column, int(c)});
    std::sort(places.begin(), places.end());

    Columns columns;
    for (const Place &place : places) {
        Column &column = columns[place.column];
        if (tree_of[place.cell] < 0) {
            column.stopped.insert(place.row);
            continue;
        }
        column.rows.push_back(place.row);
        column.cells.push_back(place.cell);
    }
    for (auto &[number, column] : columns) {
        for (size_t i = 0; i <= column.rows.size(); i++)
            column.next.push_back(int(i));
        column.depths.assign(2 * column.rows.size(), off_path);
    }
    return columns;
}

int place_of(const Column &column, int row)
{
    return int(std::lower_bound(column.rows.begin(), column.rows.end(), row) - column.rows.begin());
}

int next_waiting(Column &column, int place)
{
    std::vector<int> &next = column.next;

    while (next[place] != place) {
        // shortens the way for the following searches
        next[place] = next[next[place]];
        place = next[place];
    }
    return place;
}

void set_depth(Column &column, int place, int depth)
{
    size_t node = column.rows.size() + place;

    column.depths[node] = depth;
    for (; node > 1; node /= 2)
        column.depths[node / 2] = std::min(column.depths[node], column.depths[node ^ 1]);
}

int lowest_depth(const Column &column, const Range &range)
{
    size_t first = column.rows.size() + place_of(column, range.top);
    size_t end = column.rows.size() + place_of(column, range.bottom + 1);
    int depth = off_path;

    // from the places up: a node at either end is taken alone when its parent covers a row too many
    for (; first < end; first /= 2, end /= 2) {
        if (first % 2 == 1)
            depth = std::min(depth, column.depths[first++]);
        if (end % 2 == 1)
            depth = std::min(depth, column.depths[--end]);
    }
    return depth;
}

bool holds_stopped(const Column &column, const Range &range)
{
    auto found = column.stopped.lower_bound(range.top);
    return found != column.stopped.end() && *found <= range.bottom;
}
