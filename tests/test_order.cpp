#include <algorithm>
#include <chrono>
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "check.h"
#include "formula/workbook_formulas.h"
#include "graph/areas.h"
#include "graph/directory.h"
#include "graph/order.h"
#include "model/cell_ref.h"
#include "reader/xlsx_reader.h"
#include "trees.h"

struct Book {
    Workbook workbook;
    Directory directory;
    std::vector<SheetFormulas> formulas;
    std::vector<CellIndex> order;
    std::vector<Diagnostic> refusals; // of read_order only
};

// the cells of one column that are not constants, sorted by row
struct Rows {
    std::vector<int> rows;
    std::vector<int> calculated; // how many are: a fenwick tree, to add over a range of rows
};

// by sheet, then column
using Grid = std::map<std::pair<int, int>, Rows>;

static Grid read_grid(const Book &book)
{
    Grid grid;
    for (size_t s = 0; s < book.workbook.sheets.size(); s++) {
        const std::vector<Cell> &cells = book.workbook.sheets[s].cells;
        for (size_t c = 0; c < cells.size(); c++)
            if (book.formulas[s].tree_of[c] != no_formula)
                grid[{int(s), cells[c].column}].rows.push_back(cells[c].row);
    }
    for (auto &[place, column] : grid) {
        std::sort(column.rows.begin(), column.rows.end());
        column.calculated.assign(column.rows.size() + 1, 0);
    }
    return grid;
}

static size_t rows_before(const Rows &column, int row)
{
    return std::lower_bound(column.rows.begin(), column.rows.end(), row) - column.rows.begin();
}

static void calculate(Rows &column, int row)
{
    for (size_t i = rows_before(column, row) + 1; i < column.calculated.size(); i += i & -i)
        column.calculated[i]++;
}

static size_t calculated_before(const Rows &column, size_t end)
{
    size_t sum = 0;
    for (size_t i = end; i > 0; i -= i & -i)
        sum += column.calculated[i];
    return sum;
}

static bool overlap(const Range &a, const Range &b)
{
    return std::max(a.top, b.top) <= std::min(a.bottom, b.bottom) &&
           std::max(a.left, b.left) <= std::min(a.right, b.right);
}

// the cells that this formula reads and that are not calculated yet, constants aside, and the
// spills that it reads
static size_t missing_for(const Book &book, const Grid &grid, int sheet, int cell, int tree)
{
    const Cell &reader = book.workbook.sheets[sheet].cells[cell];
    std::vector<Area> areas;
    Diagnostic problem;
    size_t missing = 0;

    CHECK(read_areas(book.directory, book.formulas[sheet].trees[tree], sheet, reader.row,
                     reader.column, areas, problem));
    for (const Area &area : areas) {
        for (const Range &spill : book.workbook.sheets[area.sheet].spills)
            missing += overlap(spill, area.range);
        auto i = grid.lower_bound({area.sheet, area.range.left});
        for (; i != grid.end() && i->first <= std::pair(area.sheet, area.range.right); ++i) {
            size_t from = rows_before(i->second, area.range.top);
            size_t to = rows_before(i->second, area.range.bottom + 1);
            missing += to - from;
            missing -= calculated_before(i->second, to) - calculated_before(i->second, from);
        }
    }
    return missing;
}

// the formula at which the limit of reads was passed, nullptr when it was not
static const Diagnostic *given_up_at(const Book &book)
{
    for (const Diagnostic &d : book.refusals)
        if (d.code == DiagnosticCode::TooManyReads)
            return &d;
    return nullptr;
}

struct PlainCell {
    const Sheet *sheet;
    const Cell *cell;
    int before, after;
    std::vector<int> reads; // every cell of every area
    bool reads_spill = false;
};

static std::vector<PlainCell> list_cells(const Book &book,
                                         const std::vector<std::vector<int>> &before)
{
    std::vector<PlainCell> all;
    for (size_t s = 0; s < before.size(); s++)
        for (size_t c = 0; c < before[s].size(); c++) {
            const Sheet &sheet = book.workbook.sheets[s];
            all.push_back({&sheet, &sheet.cells[c], before[s][c], book.formulas[s].tree_of[c], {}});
        }
    for (PlainCell &one : all) {
        if (one.before < 0)
            continue;
        int s = int(one.sheet - book.workbook.sheets.data());
        std::vector<Area> areas;
        Diagnostic problem;
        read_areas(book.directory, book.formulas[s].trees[one.before], s, one.cell->row,
                   one.cell->column, areas, problem);
        for (const Area &area : areas) {
            const Sheet *sheet = &book.workbook.sheets[area.sheet];
            for (const Range &spill : sheet->spills)
                one.reads_spill = one.reads_spill || overlap(spill, area.range);
            for (size_t i = 0; i < all.size(); i++) {
                const Cell &cell = *all[i].cell;
                if (all[i].sheet == sheet &&
                    overlap({cell.row, cell.column, cell.row, cell.column}, area.range))
                    one.reads.push_back(int(i));
            }
        }
    }
    return all;
}

// a formula refused here must be in a cycle, and a blocked one must read, directly or not, a
// refused cell or a spill
static void check_reasons(const Book &book, const std::vector<std::vector<int>> &before)
{
    std::vector<PlainCell> all = list_cells(book, before);
    const Diagnostic *given_up = given_up_at(book);

    for (size_t i = 0; i < all.size(); i++) {
        const PlainCell &one = all[i];
        bool blocked = one.after == blocked_formula;
        if (one.before < 0 || one.after >= 0 || (given_up && blocked))
            continue;
        if (given_up && given_up->sheet == one.sheet->name && given_up->row == one.cell->row &&
            given_up->column == one.cell->column)
            continue;
        std::vector<bool> seen(all.size());
        std::vector<int> waiting = {int(i)};
        bool reason = false;
        while (!waiting.empty() && !reason) {
            const PlainCell &reached = all[waiting.back()];
            waiting.pop_back();
            reason = blocked && (reached.after == refused_formula || reached.reads_spill);
            for (int next : reached.reads) {
                reason = reason || (!blocked && next == int(i));
                if (!seen[next])
                    waiting.push_back(next);
                seen[next] = true;
            }
        }
        if (!reason) {
            printf("%s!%s is %s without a reason\n", one.sheet->name.c_str(),
                   write_cell_ref(one.cell->row, one.cell->column).c_str(),
                   blocked ? "blocked" : "refused");
            failures++;
        }
    }
}

// each formula is once in the order, after all it reads, or marked; before is tree_of without order
static void check_order(const Book &book, const std::vector<std::vector<int>> &before)
{
    Grid grid = read_grid(book);
    std::vector<std::vector<bool>> placed;
    for (const std::vector<int> &trees : before)
        placed.push_back(std::vector<bool>(trees.size()));

    int misplaced = 0, badly_marked = 0;
    for (const CellIndex &i : book.order) {
        if (size_t(i.sheet) >= before.size() || size_t(i.cell) >= before[i.sheet].size()) {
            misplaced++;
            continue;
        }
        int tree = before[i.sheet][i.cell];
        if (placed[i.sheet][i.cell] || tree < 0 ||
            missing_for(book, grid, i.sheet, i.cell, tree) != 0)
            misplaced++;
        placed[i.sheet][i.cell] = true;
        const Cell &cell = book.workbook.sheets[i.sheet].cells[i.cell];
        calculate(grid[{i.sheet, cell.column}], cell.row);
    }

    size_t cells = 0;
    for (size_t s = 0; s < before.size(); s++) {
        cells += before[s].size();
        for (size_t c = 0; c < before[s].size(); c++) {
            int tree = book.formulas[s].tree_of[c];
            if (placed[s][c] != (tree >= 0))
                misplaced++;
            // all that could be calculated has been: what is missing is refused or blocked
            int old = before[s][c];
            bool good = tree == old || tree == refused_formula;
            if (tree == blocked_formula)
                good = old >= 0 &&
                       (given_up_at(book) || missing_for(book, grid, int(s), int(c), old) > 0);
            badly_marked += !good;
        }
    }
    if (misplaced + badly_marked != 0) {
        printf("%d formulas misplaced, %d badly marked\n", misplaced, badly_marked);
        failures++;
    }
    // compares each formula with each cell
    if (cells <= 2000)
        check_reasons(book, before);
}

// fills the order and returns the seconds it took
static double order_book(Book &book, size_t limit = most_reads)
{
    std::vector<std::vector<int>> before;
    for (const SheetFormulas &sheet : book.formulas)
        before.push_back(sheet.tree_of);
    // the order must be emptied and the refusals kept
    book.order = {{7, 7}};
    book.refusals = {{DiagnosticCode::NoSheet, "kept", 0, 0, ""}};

    auto start = std::chrono::steady_clock::now();
    read_order(book.workbook, book.directory, book.formulas, book.order, book.refusals, limit);
    std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;

    CHECK(!book.refusals.empty() && book.refusals[0].sheet == "kept");
    book.refusals.erase(book.refusals.begin());
    int failed = failures;
    check_order(book, before);
    if (failures != failed)
        printf("  in a workbook whose first sheet is %s\n", book.workbook.sheets[0].name.c_str());
    return elapsed.count();
}

static void read_trees(Book &book)
{
    std::vector<Diagnostic> refusals;
    read_formulas(book.workbook, book.formulas, refusals);
    book.directory = read_directory(book.workbook);
    refuse_unresolved(book.workbook, book.directory, book.formulas, refusals);
}

// "B3" in the first sheet, "Deux!B3" in another
static std::string show_cell(const Book &book, size_t sheet, size_t cell)
{
    const Sheet &s = book.workbook.sheets[sheet];
    return (sheet == 0 ? "" : s.name + "!") +
           write_cell_ref(s.cells[cell].row, s.cells[cell].column);
}

static std::string show_order(const Book &book)
{
    std::string shown;
    for (const CellIndex &i : book.order)
        shown += (shown.empty() ? "" : " ") + show_cell(book, i.sheet, i.cell);
    return shown;
}

static std::string show_marked(const Book &book, int mark)
{
    std::string shown;
    for (size_t s = 0; s < book.formulas.size(); s++)
        for (size_t c = 0; c < book.formulas[s].tree_of.size(); c++)
            if (book.formulas[s].tree_of[c] == mark)
                shown += (shown.empty() ? "" : " ") + show_cell(book, s, c);
    return shown;
}

static std::string show_problems(const Book &book)
{
    std::string shown;
    for (const Diagnostic &d : book.refusals) {
        shown += (shown.empty() ? "" : "; ") + d.sheet + "!" + write_cell_ref(d.row, d.column);
        if (d.code == DiagnosticCode::CircularReference)
            shown += " cycle " + d.detail;
        else if (d.code == DiagnosticCode::TooManyReads)
            shown += " too many" + d.detail;
        else
            shown += " code " + std::to_string(int(d.code)) + " " + d.detail;
        CHECK(d.position == 0);
    }
    return shown;
}

struct Given {
    const char *ref;
    const char *formula; // "" for a constant, "{}" for a cell of an array
};

static Sheet sheet_of(const char *name, const std::vector<Given> &given,
                      const std::vector<Range> &spills = {})
{
    Sheet sheet = {name, {}, spills};
    for (const Given &g : given) {
        Cell cell;
        CHECK(read_cell_ref(g.ref, cell.row, cell.column) != nullptr);
        cell.formula = g.formula;
        cell.kind = cell.formula.empty() ? CellKind::Constant : CellKind::Formula;
        if (cell.formula == "{}") {
            cell.kind = CellKind::Refused;
            cell.formula.clear();
        }
        sheet.cells.push_back(cell);
    }
    return sheet;
}

struct Expected {
    const char *order;
    const char *refused = "";
    const char *blocked = "";
    const char *problems = "";
};

static void check_sheets(const std::vector<Sheet> &sheets, const Expected &expected,
                         const std::vector<DefinedName> &names = {}, size_t limit = most_reads)
{
    Book book;
    book.workbook.sheets = sheets;
    book.workbook.names = names;
    read_trees(book);
    int failed = failures;
    order_book(book, limit);

    std::pair<std::string, const char *> compared[] = {
        {show_order(book), expected.order},
        {show_marked(book, refused_formula), expected.refused},
        {show_marked(book, blocked_formula), expected.blocked},
        {show_problems(book), expected.problems},
    };
    for (const auto &[got, wanted] : compared) {
        if (got != wanted) {
            printf("got [%s], expected [%s]\n", got.c_str(), wanted);
            failures++;
        }
    }
    if (failures == failed)
        return;
    for (const Cell &cell : sheets[0].cells)
        printf("  %s =%s\n", write_cell_ref(cell.row, cell.column).c_str(), cell.formula.c_str());
}

static void check_cells(const std::vector<Given> &given, const Expected &expected)
{
    check_sheets({sheet_of("Un", given)}, expected);
}

static void check_places()
{
    check_cells({}, {""});
    check_cells({{"A1", ""}}, {""});
    check_cells({{"A1", ""}, {"B1", "A1+Z9"}}, {"B1"});
    // written backwards in the file
    check_cells({{"A1", "A2"}, {"A2", "A3"}, {"A3", "A4"}, {"A4", "1"}}, {"A4 A3 A2 A1"});
    check_cells({{"A4", "1"}, {"A3", "A4"}, {"A2", "A3"}, {"A1", "A2"}}, {"A4 A3 A2 A1"});
    // constants between formulas
    check_cells({{"A1", ""}, {"A2", "A1"}, {"A3", ""}, {"A4", "A3+A2"}, {"A5", "SUM(A1:A4)"}},
                {"A2 A4 A5"});
    // a diamond
    check_cells({{"A1", "B1+C1"}, {"B1", "D1"}, {"C1", "D1"}, {"D1", "1"}}, {"D1 B1 C1 A1"});
    check_cells({{"A1", "B1+B1+SUM(B1:B2)+B1"}, {"B1", "1"}, {"B2", "B1"}}, {"B1 B2 A1"});

    // depth first, then the areas in turn, each column by column from top to bottom
    check_cells({{"D1", "SUM(B1:C2)+A1"},
                 {"C2", "1"},
                 {"A1", "1"},
                 {"B2", "1"},
                 {"C1", "E1"},
                 {"B1", "1"},
                 {"E1", "1"}},
                {"B1 B2 E1 C1 C2 A1 D1"});
    // cells that nothing links keep the order of the file
    check_cells({{"B2", "1"}, {"A1", "1"}, {"C1", "1"}, {"B1", "1"}}, {"B2 A1 C1 B1"});
    check_sheets({sheet_of("Un", {{"A2", "1"}, {"A1", "Deux!B2"}}),
                  sheet_of("Deux", {{"A1", "1"}, {"B2", "1"}})},
                 {"A2 Deux!B2 A1 Deux!A1"});

    // the corners and beyond
    std::vector<Given> corners = {
        {"XFD1048576", "1"}, {"A1", "1"}, {"C5", ""}, {"XFD1", "1"}, {"A1048576", "1"}};
    check_sheets({sheet_of("Un", {{"A1", "SUM(Deux!A1:XFD1048576)"}}), sheet_of("Deux", corners)},
                 {"Deux!A1 Deux!A1048576 Deux!XFD1 Deux!XFD1048576 A1"});
}

static void check_cycles()
{
    check_cells({{"A1", "A1"}}, {"", "A1", "", "Un!A1 cycle Un!A1"});
    check_cells({{"A1", "A1+A1+SUM(A1:A3)"}}, {"", "A1", "", "Un!A1 cycle Un!A1"});
    check_cells({{"C3", "C4+1"}, {"C4", "C3+1"}}, {"", "C3 C4", "", "Un!C3 cycle Un!C3, Un!C4"});
    // named from the cell reached first, which is not always the first in the sheet
    check_cells({{"C4", "C3+1"}, {"C3", "C4+1"}}, {"", "C4 C3", "", "Un!C4 cycle Un!C4, Un!C3"});
    check_cells({{"A1", "B1"}, {"B1", "C1"}, {"C1", "A1"}},
                {"", "A1 B1 C1", "", "Un!A1 cycle Un!A1, Un!B1, Un!C1"});

    // through a range, a defined name, another sheet
    check_cells({{"A1", "SUM(B1:B3)"}, {"B1", "1"}, {"B2", "A1"}, {"B3", "1"}},
                {"B1 B3", "A1 B2", "", "Un!A1 cycle Un!A1, Un!B2"});
    check_sheets({sheet_of("Un", {{"A1", "retour"}, {"A2", "A1"}})},
                 {"", "A1 A2", "", "Un!A1 cycle Un!A1, Un!A2"}, {{"retour", "Un!$A$2", -1}});
    check_sheets({sheet_of("Un", {{"A1", "Deux!A1"}}), sheet_of("Deux", {{"A1", "Un!A1"}})},
                 {"", "A1 Deux!A1", "", "Un!A1 cycle Un!A1, Deux!A1"});
    // the same places in another sheet are no cycle
    check_sheets({sheet_of("Un", {{"A1", "Deux!A1"}}), sheet_of("Deux", {{"A1", "1"}})},
                 {"Deux!A1 A1"});

    // a cell read before the cycle is not in it
    check_cells({{"A1", "A2"}, {"A2", "A3"}, {"A3", "A2"}},
                {"", "A2 A3", "A1", "Un!A2 cycle Un!A2, Un!A3"});
    check_cells({{"A1", "A2+A3"}, {"A2", "A2"}, {"A3", "1"}},
                {"A3", "A2", "A1", "Un!A2 cycle Un!A2"});
}

// A1 reads A2 and so on, and the last one reads A1
static void check_long_cycle(int size, const char *problems)
{
    Sheet sheet = {"Un", {}};
    std::string refused;
    for (int row = 1; row <= size; row++) {
        std::string next = write_cell_ref(row < size ? row + 1 : 1, 1);
        sheet.cells.push_back({row, 1, CellKind::Formula, {}, next, -1});
        refused += (row == 1 ? "" : " ") + write_cell_ref(row, 1);
    }
    check_sheets({sheet}, {"", refused.c_str(), "", problems});
}

static void check_several_cycles()
{
    const char *ten = "Un!A1 cycle Un!A1, Un!A2, Un!A3, Un!A4, Un!A5, Un!A6, Un!A7, Un!A8, Un!A9, "
                      "Un!A10";
    check_long_cycle(10, ten);
    check_long_cycle(11, (std::string(ten) + ", ...").c_str());
    check_long_cycle(12, (std::string(ten) + ", ...").c_str());

    check_cells({{"A1", "A2"}, {"A2", "A1"}, {"B1", "B2"}, {"B2", "B1"}},
                {"", "A1 A2 B1 B2", "", "Un!A1 cycle Un!A1, Un!A2; Un!B1 cycle Un!B1, Un!B2"});
    // two cycles with a cell in common
    check_cells({{"A1", "B1+C1"}, {"B1", "A1"}, {"C1", "A1"}},
                {"", "A1 B1 C1", "", "Un!A1 cycle Un!A1, Un!B1; Un!A1 cycle Un!A1, Un!C1"});
    // one inside the other
    check_cells({{"A1", "A2"}, {"A2", "A3+A1"}, {"A3", "A1"}},
                {"", "A1 A2 A3", "", "Un!A1 cycle Un!A1, Un!A2, Un!A3; Un!A1 cycle Un!A1, Un!A2"});
    // both go through A3, and the longer one is found first
    check_cells({{"A1", "A2"}, {"A2", "A3"}, {"A3", "B1+B2"}, {"B1", "A1"}, {"B2", "A2"}},
                {"", "A1 A2 A3 B1 B2", "",
                 "Un!A1 cycle Un!A1, Un!A2, Un!A3, Un!B1; Un!A2 cycle Un!A2, Un!A3, Un!B2"});
    // B1 closes three cycles at once: the longest holds the two others
    check_cells({{"C1", "A1"}, {"A1", "B1"}, {"B1", "SUM(A1:C1)"}},
                {"", "C1 A1 B1", "", "Un!C1 cycle Un!C1, Un!A1, Un!B1"});
    check_cells({{"C1", "A1"}, {"A1", "B1"}, {"B1", "B1+A1+C1"}},
                {"", "C1 A1 B1", "", "Un!C1 cycle Un!C1, Un!A1, Un!B1"});
    // the way back from A3 goes through A2, already refused: A3 is blocked by it
    check_cells({{"A1", "A2+A3"}, {"A2", "A1"}, {"A3", "A2"}},
                {"", "A1 A2", "A3", "Un!A1 cycle Un!A1, Un!A2"});
}

static void check_blocked()
{
    // a cycle, a refused function, the cell of an array that looks like a constant
    check_cells({{"A1", "A1"}, {"B1", "A1"}, {"C1", "B1"}, {"D1", "1"}},
                {"D1", "A1", "B1 C1", "Un!A1 cycle Un!A1"});
    check_cells({{"C1", "B1"}, {"B1", "A1"}, {"A1", "NOW()"}, {"D1", "1"}},
                {"D1", "A1", "C1 B1", ""});
    check_cells({{"A1", "{}"}, {"A2", "{}"}, {"B1", "A2"}, {"B2", "A3"}, {"B3", "SUM(A1:A9)"}},
                {"B2", "A1 A2", "B1 B3", ""});
    // a cycle is refused even when it also reads a refused cell
    check_cells({{"A1", "NOW()"}, {"B1", "A1+C1"}, {"C1", "B1"}},
                {"", "A1 B1 C1", "", "Un!B1 cycle Un!B1, Un!C1"});
    check_sheets({sheet_of("Un", {{"A1", "Deux!A1"}, {"A2", "Deux!A2"}}),
                  sheet_of("Deux", {{"A1", "NOW()"}, {"A2", "1"}})},
                 {"Deux!A2 A2", "Deux!A1", "A1", ""});
    check_sheets({sheet_of("Un", {{"A1", "SUM(Deux!A1:XFD1048576)"}}),
                  sheet_of("Deux", {{"XFD1048576", "{}"}})},
                 {"", "Deux!XFD1048576", "A1", ""});

    // just outside the area, then just inside each corner
    check_cells({{"F9", "SUM(B2:C3)"},
                 {"A2", "NOW()"},
                 {"A3", "{}"},
                 {"D2", "{}"},
                 {"D3", "NOW()"},
                 {"B1", "{}"},
                 {"C1", "NOW()"},
                 {"B4", "NOW()"},
                 {"C4", "{}"}},
                {"F9", "A2 A3 D2 D3 B1 C1 B4 C4", "", ""});
    for (const char *corner : {"B2", "C2", "B3", "C3"})
        check_cells({{"F9", "SUM(B2:C3)"}, {corner, "{}"}}, {"", corner, "F9", ""});
    // the same for formulas: those outside wait for their turn
    check_cells({{"F9", "SUM(B2:C3)"},
                 {"B1", "1"},
                 {"A2", "1"},
                 {"C3", "1"},
                 {"B2", "1"},
                 {"B4", "1"},
                 {"D3", "1"}},
                {"B2 C3 F9 B1 A2 B4 D3"});
}

// the cells of these ranges are not in the sheet, as when the file leaves them out
static void check_spills()
{
    const std::vector<Range> middle = {{9, 9, 9, 9}, {2, 2, 3, 3}}; // I9 and B2:C3
    check_sheets({sheet_of("Un", {{"F1", "B2"}, {"F2", "F1"}, {"F3", "1"}}, middle)},
                 {"F3", "", "F1 F2", ""});
    // around it, then each corner and more
    for (const char *formula : {"SUM(A1:E1)", "SUM(A1:A9)", "SUM(D1:E9)", "SUM(A4:E8)", "I8+I10"})
        check_sheets({sheet_of("Un", {{"F1", formula}}, middle)}, {"F1"});
    for (const char *formula : {"C2", "B3", "C3", "SUM(A1:B2)", "SUM(C3:D4)", "SUM(A1:E9)",
                                "SUM(B1:B9)", "SUM(A3:E3)", "D4+I9"})
        check_sheets({sheet_of("Un", {{"F1", formula}}, middle)}, {"", "", "F1", ""});

    // the sheet of the area counts, not the one of the formula
    check_sheets({sheet_of("Un", {{"F1", "Deux!B2"}, {"F2", "B2"}}), sheet_of("Deux", {}, middle)},
                 {"F2", "", "F1", ""});
    check_sheets({sheet_of("Un", {{"F1", "Deux!B2"}, {"F2", "B2"}}, middle), sheet_of("Deux", {})},
                 {"F1", "", "F2", ""});
    // the formulas it also reads are calculated, and its cycles are found
    check_sheets({sheet_of("Un", {{"F1", "B2+G1"}, {"G1", "1"}}, middle)}, {"G1", "", "F1", ""});
    check_sheets({sheet_of("Un", {{"F1", "B2+G1"}, {"G1", "F1"}, {"H1", "G1"}}, middle)},
                 {"", "F1 G1", "H1", "Un!F1 cycle Un!F1, Un!G1"});
}

// this many cells that read themselves, one below the other
static void check_cycle_count(int size, const char *left_out)
{
    Book book;
    book.workbook.sheets = {{"Un", {}}};
    for (int row = 1; row <= size; row++)
        book.workbook.sheets[0].cells.push_back(
            {row, 1, CellKind::Formula, {}, write_cell_ref(row, 1), -1});
    read_trees(book);
    order_book(book);

    bool more = *left_out != '\0';
    CHECK(book.order.empty() && show_marked(book, blocked_formula) == "");
    CHECK(book.refusals.size() == size_t(std::min(size, 100) + more));
    for (size_t i = 0; i < book.refusals.size(); i++) {
        const Diagnostic &d = book.refusals[i];
        if (i < 100)
            CHECK(d.code == DiagnosticCode::CircularReference && d.row == int(i) + 1);
        else
            CHECK(d.code == DiagnosticCode::MoreCycles && d.detail == left_out && d.sheet == "" &&
                  d.row == 0 && d.column == 0);
    }
}

// whatever the limit, what is in the order is right: check_order looks at it each time
static void check_every_limit(const std::vector<Given> &given, size_t least_refused)
{
    Book book;
    book.workbook.sheets = {sheet_of("Un", given)};
    read_trees(book);
    Book whole = book;
    order_book(whole);

    size_t refused = 0;
    for (size_t limit = 0; limit < 200; limit++) {
        Book part = book;
        order_book(part, limit);
        CHECK(show_order(whole).rfind(show_order(part), 0) == 0);
        if (given_up_at(part))
            refused++;
        else
            CHECK(show_order(part) == show_order(whole) &&
                  show_problems(part) == show_problems(whole));
    }
    CHECK(refused >= least_refused && refused < 200);
}

static void check_limit()
{
    // each of A1, A2 and A3 looks at one area and one column
    std::vector<Given> chain = {{"C1", "1"},  {"A1", "A2"}, {"A2", "A3"},
                                {"A3", "A4"}, {"A4", "1"},  {"B1", "1"}};
    check_sheets({sheet_of("Un", chain)}, {"C1", "A3", "A1 A2 A4 B1", "Un!A3 too many"}, {}, 5);
    check_every_limit({{"A1", "A2"}, {"A2", "A3"}, {"A3", "A4+A5"}, {"A4", "1"}, {"A5", "A4"}}, 10);
    check_every_limit(
        {{"A1", "A2"}, {"A2", "A3+A1"}, {"A3", "A4"}, {"A4", "A2+A5"}, {"A5", "A6"}, {"A6", "1"}},
        10);

    // A1 looks at one area and one column three times: before B1, after it, and to finish
    Sheet two = sheet_of("Un", {{"A1", "B1"}, {"B1", "1"}});
    check_sheets({two}, {"B1", "A1", "", "Un!A1 too many"}, {}, 5);
    check_sheets({two}, {"B1 A1"}, {}, 6);

    // each kind of read counts: areas over nothing, columns of one area, spills far from the area
    std::string sum = "SUM(Deux!A1";
    for (int i = 0; i < 99; i++)
        sum += ",Deux!A1";
    sum += ")";
    check_sheets({sheet_of("Un", {{"A1", sum.c_str()}}), sheet_of("Deux", {})},
                 {"", "A1", "", "Un!A1 too many"}, {}, 50);
    check_sheets({sheet_of("Un", {{"A1", sum.c_str()}}), sheet_of("Deux", {})}, {"A1"});

    std::vector<std::string> refs;
    std::vector<Given> wide;
    for (int column = 1; column <= 100; column++)
        refs.push_back(write_cell_ref(1, column));
    for (const std::string &ref : refs)
        wide.push_back({ref.c_str(), "1"});
    std::string all;
    for (const std::string &ref : refs)
        all += (all.empty() ? "" : " ") + ref;
    Sheet reader = sheet_of("Deux", {{"A1", "SUM(Un!A1:CV1)"}});
    check_sheets({sheet_of("Un", wide), reader}, {all.c_str(), "Deux!A1", "", "Deux!A1 too many"},
                 {}, 50);
    all += " Deux!A1";
    check_sheets({sheet_of("Un", wide), reader}, {all.c_str()});
    // read first, it takes up its area where it was after each cell: far from 100 times 100 columns
    Book book;
    book.workbook.sheets = {sheet_of("Deux", {{"A1", "SUM(Un!A1:CV1)"}}), sheet_of("Un", wide)};
    read_trees(book);
    order_book(book, 1000);
    CHECK(book.order.size() == 101);

    std::vector<Range> spills(100, Range{9, 9, 9, 9});
    check_sheets({sheet_of("Un", {{"A1", "B1"}}, spills)}, {"", "A1", "", "Un!A1 too many"}, {},
                 50);
    check_sheets({sheet_of("Un", {{"A1", "B1"}}, spills)}, {"A1"});
}

// B{r} reads C{r-1} and C{r} reads B{r}: the columns read each other, the cells do not
static void check_crossing_columns()
{
    Sheet sheet = {"Un", {}};
    std::string expected;
    for (int row = 1; row <= 50; row++) {
        std::string b = write_cell_ref(row, 2), c = write_cell_ref(row, 3);
        std::string above = row == 1 ? "A1" : write_cell_ref(row - 1, 3);
        sheet.cells.push_back({row, 3, CellKind::Formula, {}, b, -1});
        sheet.cells.push_back({row, 2, CellKind::Formula, {}, above, -1});
        expected += (row == 1 ? "" : " ") + b + " " + c;
    }
    check_sheets({sheet}, {expected.c_str()});
}

// a formula that refuse_unresolved should have marked must not be called ready
static void check_unresolved()
{
    Book book;
    book.workbook.sheets = {sheet_of("Un", {{"A1", "nope"}, {"A2", "A1"}, {"A3", "1"}})};
    std::vector<Diagnostic> refusals;
    read_formulas(book.workbook, book.formulas, refusals);
    book.directory = read_directory(book.workbook);
    read_order(book.workbook, book.directory, book.formulas, book.order, book.refusals);

    CHECK(show_order(book) == "A3");
    CHECK(show_marked(book, refused_formula) == "A1" && show_marked(book, blocked_formula) == "A2");
    CHECK(show_problems(book) ==
          "Un!A1 code " + std::to_string(int(DiagnosticCode::NameUnknown)) + " nope");
}

static Book open_book(const std::string &path, size_t ready)
{
    Book book;
    Diagnostic problem;
    CHECK(read_xlsx(path, book.workbook, problem));
    read_trees(book);
    order_book(book);
    if (book.order.size() != ready) {
        printf("%s: %zu ready, expected %zu\n", path.c_str(), book.order.size(), ready);
        failures++;
    }
    return book;
}

static void check_workbooks(const std::string &folder)
{
    const std::pair<const char *, size_t> complete[] = {
        {"/solar_plant.xlsx", 253}, {"/filled_down.xlsx", 572}, {"/grammar.xlsx", 34}};
    for (const auto &[file, ready] : complete) {
        Book book = open_book(folder + file, ready);
        CHECK(book.refusals.empty() && show_marked(book, blocked_formula) == "");
    }

    Book book = open_book(folder + "/unsupported.xlsx", 0);
    CHECK(show_problems(book) == "Refus!C3 cycle Refus!C3, Refus!C4");
    CHECK(show_marked(book, refused_formula) == "C1 C2 C3 C4 C5 C6");
    CHECK(show_marked(book, blocked_formula) == "");

    book = open_book(folder + "/unusual.xlsx", 0);
    CHECK(book.refusals.empty() && show_marked(book, blocked_formula) == "");
}

// one column of size rows that hold this formula, read in A2 and moved
static Book filled_column(int size, const char *formula, bool backwards)
{
    Book book;
    Sheet sheet = {"Grand", std::vector<Cell>(size)};
    for (int i = 0; i < size; i++) {
        sheet.cells[i].row = backwards ? size - i : i + 1;
        sheet.cells[i].column = 1;
        sheet.cells[i].kind = CellKind::Formula;
    }
    // the first row has nothing above it
    book.formulas = {{{tree_at(formula, 2, 1), tree_at("1", 1, 1)}, std::vector<int>(size, 0)}};
    book.formulas[0].tree_of[backwards ? size - 1 : 0] = 1;
    book.workbook.sheets = {sheet};
    book.directory = read_directory(book.workbook);
    return book;
}

static void check_size(const char *what, Book book, size_t ready, size_t refusals = 0)
{
    double seconds = order_book(book);
    printf("%s, %zu cells: %.3f s\n", what, book.workbook.sheets[0].cells.size(), seconds);
    CHECK(book.order.size() == ready && book.refusals.size() == refusals);
}

static void check_sizes()
{
// the memory error detectors of dev are slow: the real sizes are those of release
#ifdef NDEBUG
    const int chain = 1000000, totals = 100000;
#else
    const int chain = 50000, totals = 10000;
#endif
    check_size("each reads the one above", filled_column(chain, "A1", false), chain);
    check_size("the same, backwards in the file", filled_column(chain, "A1", true), chain);
    check_size("running totals of themselves", filled_column(totals, "SUM(A$1:A1)", false), totals);
    check_size("the same, backwards in the file", filled_column(totals, "SUM(A$1:A1)", true),
               totals);

    // running totals of another column of formulas
    Book book = filled_column(totals, "1", false);
    Sheet &sheet = book.workbook.sheets[0];
    book.formulas[0].trees.push_back(tree_at("SUM(A$1:A2)", 2, 2));
    for (int row = totals; row >= 1; row--) {
        sheet.cells.push_back({row, 2, CellKind::Formula, {}, "", -1});
        book.formulas[0].tree_of.push_back(2);
    }
    check_size("running totals of formulas", book, 2 * size_t(totals));

    // made to be slow: each cell closes a cycle with all those above it
    check_size("each reads the whole column",
               filled_column(totals, ("SUM(A$1:A$" + std::to_string(totals) + ")").c_str(), false),
               1, 101);
    check_size("each reads the next and the second",
               filled_column(totals, ("A3+A$2+A$" + std::to_string(totals)).c_str(), false), 1,
               101);

    // one long formula, taken up where it was after each cell that it reads: from its start, it
    // would pass the limit
    book = filled_column(chain, "1", false);
    std::string sum = repeat("x+", 4000) + "SUM(A1:A" + std::to_string(chain) + ")";
    book.workbook.names = {{"x", "Grand!$C$1", -1}};
    book.directory = read_directory(book.workbook);
    book.formulas[0].trees.push_back(tree_at(sum, 1, 2));
    book.workbook.sheets[0].cells.insert(book.workbook.sheets[0].cells.begin(),
                                         {1, 2, CellKind::Formula, {}, "", -1});
    book.formulas[0].tree_of.insert(book.formulas[0].tree_of.begin(), 2);
    check_size("a sum of formulas and 4000 names", book, size_t(chain) + 1);
}

int main(int argc, char **argv)
{
    check_places();
    check_cycles();
    check_several_cycles();
    check_blocked();
    check_spills();
    check_cycle_count(100, "");
    check_cycle_count(101, "1");
    check_cycle_count(250, "150");
    check_limit();
    check_crossing_columns();
    check_unresolved();
    check_workbooks(argc > 1 ? argv[1] : "tests/workbooks");
    check_sizes();
    return report();
}
