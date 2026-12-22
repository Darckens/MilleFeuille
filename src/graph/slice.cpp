#include "graph/slice.h"

#include <map>
#include <set>
#include <tuple>

#include "graph/areas.h"
#include "graph/reach.h"

// the index in Sheet::cells, -1 when the place holds a constant or nothing
static int find_cell(const std::vector<Columns> &columns, const CellPlace &place)
{
    auto found = columns[place.sheet].find(place.column);
    if (found == columns[place.sheet].end())
        return -1;
    const Column &column = found->second;
    int i = place_of(column, place.row);
    return i < int(column.rows.size()) && column.rows[i] == place.row ? column.cells[i] : -1;
}

static bool in_array(const Workbook &workbook, const CellPlace &place)
{
    Range cell = {place.row, place.column, place.row, place.column};
    for (const Spill &spill : workbook.sheets[place.sheet].spills)
        if (overlap(spill.range, cell))
            return true;
    return false;
}

static std::vector<Diagnostic> check_places(const Workbook &workbook,
                                            const std::vector<Columns> &columns,
                                            const std::vector<CellPlace> &inputs,
                                            const std::vector<CellPlace> &outputs)
{
    std::set<std::tuple<int, int, int>> given, wanted;
    std::vector<Diagnostic> wrong;

    for (const CellPlace &input : inputs) {
        bool twice = !given.insert({input.sheet, input.row, input.column}).second;
        if (in_array(workbook, input))
            wrong.push_back(at_place(workbook, input, DiagnosticCode::InputInArray));
        else if (twice)
            wrong.push_back(at_place(workbook, input, DiagnosticCode::InputTwice));
    }
    for (const CellPlace &output : outputs) {
        std::tuple<int, int, int> key = {output.sheet, output.row, output.column};
        bool twice = !wanted.insert(key).second;
        if (in_array(workbook, output))
            wrong.push_back(at_place(workbook, output, DiagnosticCode::OutputInArray));
        else if (twice)
            wrong.push_back(at_place(workbook, output, DiagnosticCode::OutputTwice));
        else if (given.count(key) != 0)
            wrong.push_back(at_place(workbook, output, DiagnosticCode::OutputIsInput));
        else if (find_cell(columns, output) == -1)
            wrong.push_back(at_place(workbook, output, DiagnosticCode::OutputNoFormula));
    }
    return wrong;
}

// the inputs whose cell the sheet does not hold: a typo inside a range would change the result
static std::vector<size_t> find_empty(const Workbook &workbook,
                                      const std::vector<CellPlace> &inputs)
{
    std::set<std::tuple<int, int, int>> missing;
    for (const CellPlace &input : inputs)
        missing.insert({input.sheet, input.row, input.column});
    for (size_t s = 0; s < workbook.sheets.size(); s++)
        for (const Cell &cell : workbook.sheets[s].cells)
            missing.erase({int(s), cell.row, cell.column});

    std::vector<size_t> empty;
    for (size_t i = 0; i < inputs.size(); i++)
        if (missing.count({inputs[i].sheet, inputs[i].row, inputs[i].column}) != 0)
            empty.push_back(i);
    return empty;
}

// rows of some cells, by sheet and column; no column is left empty
using Rows = std::map<std::pair<int, int>, std::set<int>>;

// visits counts the columns looked at: read_order has not counted those that hold inputs only
static bool holds_any(const Rows &rows, const Area &area, size_t &visits)
{
    auto i = rows.lower_bound({area.sheet, area.range.left});
    for (; i != rows.end() && i->first <= std::pair(area.sheet, area.range.right); ++i) {
        visits++;
        auto row = i->second.lower_bound(area.range.top);
        if (row != i->second.end() && *row <= area.range.bottom)
            return true;
    }
    return false;
}

static void remove_area(Rows &rows, const Area &area, size_t &visits)
{
    auto i = rows.lower_bound({area.sheet, area.range.left});
    while (i != rows.end() && i->first <= std::pair(area.sheet, area.range.right)) {
        visits++;
        auto row = i->second.lower_bound(area.range.top);
        while (row != i->second.end() && *row <= area.range.bottom)
            row = i->second.erase(row);
        i = i->second.empty() ? rows.erase(i) : std::next(i);
    }
}

// order holds every needed formula after those it reads
// false past limit, with the formula where it happened in problem
static bool split(const Links &links, const std::vector<CellIndex> &order,
                  const std::vector<CellPlace> &inputs, const std::vector<CellPlace> &outputs,
                  size_t limit, Slice &slice, Diagnostic &problem)
{
    std::vector<std::vector<bool>> needed;
    for (const std::vector<int> &trees : links.tree_of)
        needed.push_back(std::vector<bool>(trees.size()));
    std::vector<CellPlace> arrays; // none: an output that reads one is blocked
    for (const CellIndex &i : reach(links, outputs, arrays))
        needed[i.sheet][i.cell] = true;

    // changing: the inputs and the live formulas; unread: the inputs that no needed formula reads
    Rows changing, unread;
    for (const CellPlace &input : inputs) {
        changing[{input.sheet, input.column}].insert(input.row);
        unread[{input.sheet, input.column}].insert(input.row);
    }

    std::vector<Area> areas;
    size_t visits = 0;
    for (const CellIndex &i : order) {
        if (!needed[i.sheet][i.cell])
            continue;
        const Cell &cell = links.workbook.sheets[i.sheet].cells[i.cell];
        // cannot fail: the formula is in the order
        read_areas(links.directory, links.formulas[i.sheet].trees[links.tree_of[i.sheet][i.cell]],
                   i.sheet, cell.row, cell.column, areas, problem);
        bool changes = false;
        for (const Area &area : areas) {
            remove_area(unread, area, visits);
            changes = changes || holds_any(changing, area, visits);
            if (visits > limit) {
                CellPlace place = {i.sheet, cell.row, cell.column};
                problem = at_place(links.workbook, place, DiagnosticCode::TooManyReads);
                return false;
            }
        }
        if (changes)
            changing[{i.sheet, cell.column}].insert(cell.row);
        (changes ? slice.live : slice.once).push_back(i);
    }

    for (size_t i = 0; i < inputs.size(); i++) {
        auto found = unread.find({inputs[i].sheet, inputs[i].column});
        if (found != unread.end() && found->second.count(inputs[i].row) != 0)
            slice.idle.push_back(i);
    }
    return true;
}

bool read_slice(const Workbook &workbook, const Directory &directory,
                std::vector<SheetFormulas> &formulas, const std::vector<CellPlace> &inputs,
                const std::vector<CellPlace> &outputs, Slice &slice,
                std::vector<Diagnostic> &refusals, size_t limit)
{
    Links links = {workbook, directory, formulas, {}, read_all_columns(workbook, formulas)};

    slice = Slice();
    std::vector<Diagnostic> wrong = check_places(workbook, links.columns, inputs, outputs);
    if (!wrong.empty()) {
        refusals = wrong;
        return false;
    }

    slice.empty = find_empty(workbook, inputs);

    // an input replaces the formula of its cell, so that nothing there blocks or closes a cycle
    std::vector<CellIndex> taken;
    for (size_t i = 0; i < inputs.size(); i++) {
        int cell = find_cell(links.columns, inputs[i]);
        if (cell == -1)
            continue;
        slice.replaced.push_back(i);
        formulas[inputs[i].sheet].tree_of[cell] = no_formula;
        const CellPlace &p = inputs[i];
        take_area(links.columns, {p.sheet, {p.row, p.column, p.row, p.column}}, taken);
    }
    for (const SheetFormulas &sheet : formulas)
        links.tree_of.push_back(sheet.tree_of);

    std::vector<CellIndex> order;
    read_order(workbook, directory, formulas, order, refusals, limit);

    std::vector<CellPlace> blocked;
    for (const CellPlace &output : outputs)
        if (formulas[output.sheet].tree_of[find_cell(links.columns, output)] < 0)
            blocked.push_back(output);
    if (!blocked.empty()) {
        refusals = explain(links, blocked, refusals);
        slice = Slice();
        return false;
    }
    Diagnostic problem;
    if (split(links, order, inputs, outputs, limit, slice, problem))
        return true;
    refusals.clear();
    for (const CellPlace &output : outputs)
        refusals.push_back(at_place(workbook, output, DiagnosticCode::OutputBlocked));
    refusals.push_back(problem);
    slice = Slice();
    return false;
}
