#include "graph/order.h"

#include <algorithm>

#include "graph/areas.h"
#include "graph/columns.h"
#include "model/cell_ref.h"

// the cells that have begun and are not finished are the path: each one reads the next one
// a chain of formulas can be as long as a column, so the path is a vector rather than calls of a
// recursive function, which would fill the stack

static const size_t most_named = 10;   // cells in the message of a cycle
static const size_t most_cycles = 100; // reported one by one

struct Step {
    int sheet = 0;
    Column *column = nullptr;
    int place = 0;
    // where to resume in what the formula reads: a node of its tree, then a column of its area
    size_t node = 0;
    int area_column = 0;
    // the path is refused from this depth down to this step
    int refused_from = off_path;
};

struct Walk {
    const Workbook &workbook;
    const Directory &directory;
    std::vector<SheetFormulas> &formulas;
    std::vector<CellIndex> &order;
    std::vector<Diagnostic> &refusals;
    size_t limit;
    size_t reads = 0; // compared with the limit
    bool given_up = false;
    size_t cycles = 0;
    std::vector<Columns> columns = {}; // for each sheet
    std::vector<Step> path = {};
};

static const Cell &cell_of(const Walk &walk, const Step &step)
{
    return walk.workbook.sheets[step.sheet].cells[step.column->cells[step.place]];
}

static const Tree &tree_of(const Walk &walk, const Step &step)
{
    const SheetFormulas &formulas = walk.formulas[step.sheet];
    return formulas.trees[formulas.tree_of[step.column->cells[step.place]]];
}

static void begin(Walk &walk, int sheet, Column &column, int place)
{
    column.next[place] = place + 1;
    set_depth(column, place, int(walk.path.size()));
    walk.path.push_back({sheet, &column, place});
}

// begins the next cell that the last step reads, false when they have all begun or when the limit
// is passed
static bool begin_next(Walk &walk)
{
    Step &step = walk.path.back();
    const Cell &cell = cell_of(walk, step);
    const Tree &tree = tree_of(walk, step);
    std::vector<Area> areas;
    Diagnostic problem;

    // from the node where it stopped: reading a long formula again for each cell of a long column
    // would be slow, and keeping the areas of a whole path could fill the memory
    for (; step.node < tree.size(); step.node++, step.area_column = 0) {
        areas.clear();
        // what cannot be read is refused in finish
        if (!add_node(walk.directory, tree[step.node], step.sheet, cell.row, cell.column, areas,
                      problem) ||
            areas.empty())
            continue;
        const Area &area = areas[0];
        Columns &columns = walk.columns[area.sheet];
        auto i = columns.lower_bound(std::max(area.range.left, step.area_column));
        for (walk.reads++; i != columns.end() && i->first <= area.range.right; ++i) {
            if (++walk.reads > walk.limit)
                return false;
            Column &column = i->second;
            int place = next_waiting(column, place_of(column, area.range.top));
            if (place == int(column.rows.size()) || column.rows[place] > area.range.bottom)
                continue;
            step.area_column = i->first;
            begin(walk, area.sheet, column, place);
            return true;
        }
    }
    return false;
}

// the last step reads the cell at this depth, which reads the next one, and so on to the last step
static void refuse_cycle(Walk &walk, int first)
{
    if (++walk.cycles > most_cycles)
        return;
    std::string names;
    for (size_t i = first; i < walk.path.size(); i++) {
        if (i - first == most_named) {
            names += ", ...";
            break;
        }
        const Cell &cell = cell_of(walk, walk.path[i]);
        names += (names.empty() ? "" : ", ") + walk.workbook.sheets[walk.path[i].sheet].name + "!" +
                 write_cell_ref(cell.row, cell.column);
    }
    const Step &start = walk.path[first];
    const Cell &cell = cell_of(walk, start);
    walk.refusals.push_back({DiagnosticCode::CircularReference,
                             walk.workbook.sheets[start.sheet].name, cell.row, cell.column, names});
}

static bool overlap(const Range &a, const Range &b)
{
    return a.top <= b.bottom && b.top <= a.bottom && a.left <= b.right && b.left <= a.right;
}

// what the last step reads: first becomes the lowest depth among the cells still on the path, and
// stopped tells whether one is refused, blocked or the result of a refused array
static bool look_at_reads(Walk &walk, int &first, bool &stopped, Diagnostic &problem)
{
    const Step &step = walk.path.back();
    const Cell &cell = cell_of(walk, step);
    std::vector<Area> areas;

    if (!read_areas(walk.directory, tree_of(walk, step), step.sheet, cell.row, cell.column, areas,
                    problem))
        return false;
    for (const Area &area : areas) {
        // the cells of a spill may be missing from the sheet, and so from the columns
        const std::vector<Range> &spills = walk.workbook.sheets[area.sheet].spills;
        for (const Range &spill : spills)
            stopped = stopped || overlap(spill, area.range);
        walk.reads += 1 + spills.size();

        const Columns &columns = walk.columns[area.sheet];
        auto i = columns.lower_bound(area.range.left);
        for (; i != columns.end() && i->first <= area.range.right; ++i) {
            first = std::min(first, lowest_depth(i->second, area.range));
            stopped = stopped || holds_stopped(i->second, area.range);
            walk.reads++;
        }
        if (walk.reads > walk.limit) {
            problem.code = DiagnosticCode::TooManyReads;
            return false;
        }
    }
    return true;
}

// takes the last step off the path, once all the cells it reads have begun
static void finish(Walk &walk)
{
    const Step step = walk.path.back();
    int depth = int(walk.path.size()) - 1;
    int first = off_path;
    // once the limit is passed, nothing more is read: what is not finished is blocked
    bool stopped = walk.given_up;
    Diagnostic problem;

    if (!walk.given_up && !look_at_reads(walk, first, stopped, problem)) {
        const Cell &cell = cell_of(walk, step);
        problem.sheet = walk.workbook.sheets[step.sheet].name;
        problem.row = cell.row;
        problem.column = cell.column;
        walk.refusals.push_back(problem);
        walk.given_up = problem.code == DiagnosticCode::TooManyReads;
        first = depth;
    } else if (first != off_path) {
        // the step closes a cycle with each cell it reads that is still on the path; the cycle that
        // starts at the lowest depth holds the others, and is the only one reported
        refuse_cycle(walk, first);
    }

    walk.path.pop_back();
    set_depth(*step.column, step.place, off_path);
    first = std::min(first, step.refused_from);
    // each cell passes the refusal to the one before it, up to the start of the cycle: going back
    // over the whole cycle from each cell that closes one would be too slow
    if (first < depth)
        walk.path.back().refused_from = std::min(walk.path.back().refused_from, first);

    int cell = step.column->cells[step.place];
    if (first == off_path && !stopped) {
        walk.order.push_back({step.sheet, cell});
        return;
    }
    int mark = first == off_path ? blocked_formula : refused_formula;
    walk.formulas[step.sheet].tree_of[cell] = mark;
    step.column->stopped.insert(step.column->rows[step.place]);
}

void read_order(const Workbook &workbook, const Directory &directory,
                std::vector<SheetFormulas> &formulas, std::vector<CellIndex> &order,
                std::vector<Diagnostic> &refusals, size_t limit)
{
    Walk walk = {workbook, directory, formulas, order, refusals, limit};

    order.clear();
    for (size_t s = 0; s < workbook.sheets.size(); s++)
        walk.columns.push_back(read_columns(workbook.sheets[s], formulas[s].tree_of));

    for (size_t s = 0; s < workbook.sheets.size(); s++) {
        const std::vector<Cell> &cells = workbook.sheets[s].cells;
        for (size_t c = 0; c < cells.size(); c++) {
            if (formulas[s].tree_of[c] < 0)
                continue;
            Column &column = walk.columns[s].at(cells[c].column);
            int place = place_of(column, cells[c].row);
            // already in the order when a formula before it reads it
            if (column.next[place] != place)
                continue;
            if (walk.given_up) {
                formulas[s].tree_of[c] = blocked_formula;
                continue;
            }
            begin(walk, int(s), column, place);
            while (!walk.path.empty())
                if (!begin_next(walk))
                    finish(walk);
        }
    }
    if (walk.cycles > most_cycles)
        refusals.push_back(
            {DiagnosticCode::MoreCycles, "", 0, 0, std::to_string(walk.cycles - most_cycles)});
}
