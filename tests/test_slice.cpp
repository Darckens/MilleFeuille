#include <algorithm>
#include <chrono>
#include <cstdio>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "check.h"
#include "formula/workbook_formulas.h"
#include "graph/areas.h"
#include "graph/directory.h"
#include "graph/reach.h"
#include "graph/slice.h"
#include "model/cell_ref.h"
#include "reader/xlsx_reader.h"
#include "trees.h"

struct Book {
    Workbook workbook;
    Directory directory;
    std::vector<SheetFormulas> formulas;
    std::vector<Diagnostic> refusals; // of the reader, the formulas and the names
};

static void read_trees(Book &book)
{
    std::vector<Diagnostic> refusals;
    read_formulas(book.workbook, book.formulas, refusals);
    book.directory = read_directory(book.workbook);
    refuse_unresolved(book.workbook, book.directory, book.formulas, refusals);
    book.refusals = book.workbook.diagnostics;
    book.refusals.insert(book.refusals.end(), refusals.begin(), refusals.end());
}

struct Given {
    const char *ref;
    const char *formula; // "" for a constant
};

static Sheet sheet_of(const char *name, const std::vector<Given> &given)
{
    Sheet sheet = {name, {}};
    for (const Given &g : given) {
        Cell cell;
        CHECK(read_cell_ref(g.ref, cell.row, cell.column) != nullptr);
        cell.formula = g.formula;
        cell.kind = cell.formula.empty() ? CellKind::Constant : CellKind::Formula;
        sheet.cells.push_back(cell);
    }
    return sheet;
}

static Book book_of(const std::vector<Sheet> &sheets, const std::vector<DefinedName> &names = {})
{
    Book book;
    book.workbook.sheets = sheets;
    book.workbook.names = names;
    read_trees(book);
    return book;
}

// an array formula as the reader leaves it, in the first sheet: only its first cell is in the sheet
static Book array_book(const std::vector<Given> &given, const char *first, const char *range)
{
    Workbook workbook;
    workbook.sheets = {sheet_of("Un", given)};
    Cell cell;
    Range spill;
    CHECK(read_cell_ref(first, cell.row, cell.column) != nullptr && read_range(range, spill));
    cell.kind = CellKind::Refused;
    workbook.sheets[0].cells.push_back(cell);
    workbook.sheets[0].spills = {{cell.row, cell.column, spill}};
    workbook.diagnostics = {{DiagnosticCode::ArrayFormula, "Un", cell.row, cell.column, ""}};
    Book book;
    book.workbook = workbook;
    read_trees(book);
    return book;
}

static std::vector<CellPlace> places(const Book &book, const std::vector<std::string> &texts)
{
    std::vector<CellPlace> found;
    for (const std::string &text : texts) {
        CellPlace place;
        Diagnostic problem;
        if (!find_place(book.directory, text, place, problem)) {
            printf("no place [%s]\n", text.c_str());
            failures++;
        }
        found.push_back(place);
    }
    return found;
}

// "B3" in the first sheet, "Deux!B3" in another
static std::string show_cells(const Book &book, const std::vector<CellIndex> &cells)
{
    std::string shown;
    for (const CellIndex &i : cells) {
        const Sheet &sheet = book.workbook.sheets[i.sheet];
        shown += (shown.empty() ? "" : " ") + (i.sheet == 0 ? "" : sheet.name + "!") +
                 write_cell_ref(sheet.cells[i.cell].row, sheet.cells[i.cell].column);
    }
    return shown;
}

static const char *code_name(DiagnosticCode code)
{
    switch (code) {
    case DiagnosticCode::OutputBlocked: return "blocked";
    case DiagnosticCode::CircularReference: return "cycle";
    case DiagnosticCode::FunctionUnsupported: return "function";
    case DiagnosticCode::ArrayFormula: return "array";
    case DiagnosticCode::InputInArray: return "input in array";
    case DiagnosticCode::InputTwice: return "input twice";
    case DiagnosticCode::OutputInArray: return "output in array";
    case DiagnosticCode::OutputTwice: return "output twice";
    case DiagnosticCode::OutputNoFormula: return "no formula";
    case DiagnosticCode::OutputIsInput: return "is input";
    case DiagnosticCode::TooManyReads: return "too many";
    case DiagnosticCode::MoreCycles: return "more cycles";
    default: return "other";
    }
}

static std::string show_problems(const std::vector<Diagnostic> &refusals)
{
    std::string shown;
    for (const Diagnostic &d : refusals)
        shown += (shown.empty() ? "" : "; ") + d.sheet + "!" + write_cell_ref(d.row, d.column) +
                 " " + code_name(d.code);
    return shown;
}

using Place = std::tuple<int, int, int>; // sheet, row, column

// every cell that the formula of this cell reads, one by one
static std::vector<Place> reads_of(const Book &book, const std::vector<std::vector<int>> &tree_of,
                                   int sheet, const Cell &cell, int index)
{
    std::vector<Place> reads;
    std::vector<Area> areas;
    Diagnostic problem;
    int tree = tree_of[sheet][index];
    if (tree < 0)
        return reads;
    CHECK(read_areas(book.directory, book.formulas[sheet].trees[tree], sheet, cell.row, cell.column,
                     areas, problem));
    for (const Area &area : areas)
        for (int row = area.range.top; row <= area.range.bottom; row++)
            for (int column = area.range.left; column <= area.range.right; column++)
                reads.push_back({area.sheet, row, column});
    return reads;
}

static Place place_of_cell(const Book &book, const CellIndex &i)
{
    const Cell &cell = book.workbook.sheets[i.sheet].cells[i.cell];
    return {i.sheet, cell.row, cell.column};
}

// needed, live and idle again, with nothing shared with read_slice but what a formula reads
static void check_naively(const Book &book, const std::vector<std::vector<int>> &tree_of,
                          const std::vector<CellPlace> &inputs,
                          const std::vector<CellPlace> &outputs, const Slice &slice)
{
    std::set<Place> given, reached, needed, live;
    for (const CellPlace &place : inputs)
        given.insert({place.sheet, place.row, place.column});

    std::vector<Place> waiting;
    for (const CellPlace &place : outputs)
        waiting.push_back({place.sheet, place.row, place.column});
    while (!waiting.empty()) {
        Place place = waiting.back();
        waiting.pop_back();
        if (!reached.insert(place).second || given.count(place))
            continue;
        const auto [sheet, row, column] = place;
        const std::vector<Cell> &cells = book.workbook.sheets[sheet].cells;
        for (size_t c = 0; c < cells.size(); c++) {
            if (cells[c].row != row || cells[c].column != column || tree_of[sheet][c] < 0)
                continue;
            needed.insert(place);
            for (const Place &read : reads_of(book, tree_of, sheet, cells[c], int(c)))
                waiting.push_back(read);
        }
    }

    for (size_t before = 0, again = 1; again;) {
        for (size_t s = 0; s < book.workbook.sheets.size(); s++) {
            const std::vector<Cell> &cells = book.workbook.sheets[s].cells;
            for (size_t c = 0; c < cells.size(); c++) {
                Place place = {int(s), cells[c].row, cells[c].column};
                if (!needed.count(place))
                    continue;
                for (const Place &read : reads_of(book, tree_of, int(s), cells[c], int(c)))
                    if (given.count(read) || live.count(read))
                        live.insert(place);
            }
        }
        again = live.size() != before;
        before = live.size();
    }

    std::set<Place> once, changing, done;
    for (const CellIndex &i : slice.once)
        once.insert(place_of_cell(book, i));
    for (const CellIndex &i : slice.live)
        changing.insert(place_of_cell(book, i));
    CHECK(once.size() == slice.once.size() && changing.size() == slice.live.size());
    CHECK(changing == live && once.size() + changing.size() == needed.size());
    CHECK(std::all_of(once.begin(), once.end(),
                      [&](const Place &p) { return needed.count(p) && !live.count(p); }));

    // once, then live: each after those it reads
    std::vector<CellIndex> all = slice.once;
    all.insert(all.end(), slice.live.begin(), slice.live.end());
    for (const CellIndex &i : all) {
        const Cell &cell = book.workbook.sheets[i.sheet].cells[i.cell];
        for (const Place &read : reads_of(book, tree_of, i.sheet, cell, i.cell))
            CHECK(!needed.count(read) || done.count(read));
        done.insert(place_of_cell(book, i));
    }

    std::vector<size_t> idle;
    for (size_t i = 0; i < inputs.size(); i++)
        if (!reached.count({inputs[i].sheet, inputs[i].row, inputs[i].column}))
            idle.push_back(i);
    CHECK(idle == slice.idle);

    std::vector<size_t> empty;
    for (size_t i = 0; i < inputs.size(); i++) {
        const std::vector<Cell> &cells = book.workbook.sheets[inputs[i].sheet].cells;
        if (std::none_of(cells.begin(), cells.end(), [&](const Cell &cell) {
                return cell.row == inputs[i].row && cell.column == inputs[i].column;
            }))
            empty.push_back(i);
    }
    CHECK(empty == slice.empty);
}

// runs read_slice on a copy and, when it accepts, compares with the naive calculation
static bool slice_of(Book book, const std::vector<CellPlace> &inputs,
                     const std::vector<CellPlace> &outputs, Slice &slice,
                     std::vector<Diagnostic> &refusals, size_t limit = most_reads)
{
    std::vector<std::vector<int>> tree_of;
    for (const SheetFormulas &sheet : book.formulas)
        tree_of.push_back(sheet.tree_of);
    refusals = book.refusals;
    // must be emptied
    slice = {{{7, 7}}, {{7, 7}}, {7}, {7}, {7}};
    if (!read_slice(book.workbook, book.directory, book.formulas, inputs, outputs, slice, refusals,
                    limit))
        return false;

    // the formulas of the inputs are gone
    for (const CellPlace &input : inputs) {
        const std::vector<Cell> &cells = book.workbook.sheets[input.sheet].cells;
        for (size_t c = 0; c < cells.size(); c++)
            if (cells[c].row == input.row && cells[c].column == input.column)
                tree_of[input.sheet][c] = no_formula;
    }
    check_naively(book, tree_of, inputs, outputs, slice);
    return true;
}

struct Expected {
    const char *once;
    const char *live;
    const char *idle = "";     // indexes in the inputs
    const char *replaced = ""; // the same
    const char *problems = ""; // when there are some, read_slice must return false
};

static std::string show_indexes(const std::vector<size_t> &indexes)
{
    std::string shown;
    for (size_t i : indexes)
        shown += (shown.empty() ? "" : " ") + std::to_string(i);
    return shown;
}

static void check_slice(int line, const Book &book, const std::vector<std::string> &inputs,
                        const std::vector<std::string> &outputs, const Expected &expected,
                        size_t limit = most_reads)
{
    Slice slice;
    std::vector<Diagnostic> refusals;
    int failed = failures;
    bool accepted =
        slice_of(book, places(book, inputs), places(book, outputs), slice, refusals, limit);
    CHECK(accepted == (*expected.problems == '\0'));

    std::vector<std::pair<std::string, const char *>> compared = {
        {accepted ? "" : show_problems(refusals), expected.problems}};
    if (accepted) {
        compared.push_back({show_cells(book, slice.once), expected.once});
        compared.push_back({show_cells(book, slice.live), expected.live});
        compared.push_back({show_indexes(slice.idle), expected.idle});
        compared.push_back({show_indexes(slice.replaced), expected.replaced});
    }
    for (const auto &[got, wanted] : compared)
        if (got != wanted) {
            printf("got [%s], expected [%s]\n", got.c_str(), wanted);
            failures++;
        }
    if (failures != failed)
        printf("  in the case of line %d\n", line);
}

#define CHECK_SLICE(...) check_slice(__LINE__, __VA_ARGS__)

static void check_find_place()
{
    Book book = book_of({sheet_of("Stock", {}), sheet_of("L'an 1", {}), sheet_of("Été", {})},
                        {{"prix", "Stock!$B$3", -1},
                         {"prix", "Stock!$B$4", 1},
                         {"taxe", "0.2", -1},
                         {"zone", "Stock!$A$1:$A$2", -1},
                         {"seul", "Stock!$C$1:$C$1", -1},
                         {"mobile", "Stock!B3", -1},
                         {"dégât", "Stock!$D$1", -1},
                         {"local", "Stock!$E$1", 0},
                         {"paire", "Stock!$A$1:$B$1", -1},
                         {"tva20", "Stock!$I$9", 0}});
    struct Found {
        const char *text;
        int sheet, row, column;
        bool named;
    };
    const Found found[] = {
        {"Stock!B3", 0, 3, 2, false},
        {" Stock!B3 ", 0, 3, 2, false},
        {"stock!$B$3", 0, 3, 2, false},
        {"'Stock'!B3", 0, 3, 2, false},
        {"'L''an 1'!B3", 1, 3, 2, false},
        {"Été!A1", 2, 1, 1, false},
        {"Stock!XFD1048576", 0, 1048576, 16384, false},
        {"prix", 0, 3, 2, true},
        {"PRIX", 0, 3, 2, true},
        {"'L''an 1'!prix", 0, 4, 2, true},
        {"seul", 0, 1, 3, true},
        {"dégât", 0, 1, 4, true},
        {"Stock!local", 0, 1, 5, true},
        {"Stock!prix", -1, 0, 0, true},
        // a formula takes small letters for a name, tried again in capitals
        {"Stock!b3", 0, 3, 2, false},
        {"'l''an 1'!b3", 1, 3, 2, false},
        // a name that looks like a cell in small letters stays the name
        {"Stock!tva20", 0, 9, 9, true},
    };
    for (const Found &f : found) {
        CellPlace place;
        Diagnostic problem;
        bool read = find_place(book.directory, f.text, place, problem);
        // prix is not a name of the sheet Stock
        if (f.sheet == -1) {
            CHECK(!read && problem.code == DiagnosticCode::PlaceUnknown);
            continue;
        }
        if (!read || place.sheet != f.sheet || place.row != f.row || place.column != f.column ||
            place.named != f.named) {
            printf("place [%s] is wrong\n", f.text);
            failures++;
        }
    }

    // without a sheet, small letters stay an unknown name: capitals would not give a place either
    for (const char *text : {"prx", "Stok!B3", "Stok!prix", "local", "b3", "Stock!prx"}) {
        CellPlace place;
        Diagnostic problem;
        CHECK(!find_place(book.directory, text, place, problem));
        CHECK(problem.code == DiagnosticCode::PlaceUnknown && problem.detail == text);
    }
    for (const char *text : {"B3", "Stock!A1:B2", "Stock!A1:A1", "paire", "zone", "taxe", "mobile",
                             "Stock!B3+1", "(Stock!B3)", "-prix", "SUM(Stock!B3)", "3", "TRUE", "",
                             "Stock!", "=Stock!B3", "#REF!"}) {
        CellPlace place;
        Diagnostic problem;
        bool read = find_place(book.directory, text, place, problem);
        if (read || problem.code != DiagnosticCode::PlaceNotOne || problem.detail != text) {
            printf("[%s] should not be one cell\n", text);
            failures++;
        }
    }

    Workbook drawn = {
        {sheet_of("Stock", {}), sheet_of("Dessin", {})}, {{"titre", "Dessin!$A$1"}}, {}};
    drawn.sheets[1].is_worksheet = false;
    Directory directory = read_directory(drawn);
    for (const char *text : {"Dessin!A1", "dessin!a1", "titre", "TITRE"}) {
        CellPlace place;
        Diagnostic problem;
        CHECK(!find_place(directory, text, place, problem));
        CHECK(problem.code == DiagnosticCode::PlaceNotWorksheet && problem.detail == text);
    }
}

static void check_split()
{
    Book book = book_of(
        {sheet_of("Un", {{"A1", ""}, {"B1", "A1*2"}, {"C1", "7"}, {"D1", "B1+C1"}, {"E1", "C1"}})});
    CHECK_SLICE(book, {"Un!A1"}, {"Un!D1"}, {"C1", "B1 D1"});
    // the outputs are formulas among the others
    CHECK_SLICE(book, {"Un!A1"}, {"Un!C1", "Un!D1", "Un!B1"}, {"C1", "B1 D1"});
    CHECK_SLICE(book, {"Un!A1"}, {"Un!E1"}, {"C1 E1", "", "0"});

    // an empty cell as an input, read alone, then through a range, then not at all
    Book empty = book_of({sheet_of("Un", {{"B1", "Z9+1"}, {"C1", "SUM(Y1:Y10)"}, {"D1", "1"}})});
    CHECK_SLICE(empty, {"Un!Z9"}, {"Un!B1"}, {"", "B1"});
    CHECK_SLICE(empty, {"Un!Y5"}, {"Un!C1", "Un!D1"}, {"D1", "C1"});
    CHECK_SLICE(empty, {"Un!Y11", "Un!Y10", "Un!Z9"}, {"Un!C1"}, {"", "C1", "0 2"});

    // an input that only reaches a useless formula, one hidden by another input
    Book hidden = book_of({sheet_of(
        "Un", {{"A1", ""}, {"A2", "A1"}, {"A3", "A2"}, {"B1", ""}, {"B2", "B1"}, {"C1", "1"}})});
    CHECK_SLICE(hidden, {"Un!B1"}, {"Un!C1"}, {"C1", "", "0"});
    CHECK_SLICE(hidden, {"Un!A1", "Un!A2"}, {"Un!A3"}, {"", "A3", "0", "1"});
    // two inputs that reach the same output are not idle, and both are named when they are
    CHECK_SLICE(book, {"Un!A1", "Un!C1"}, {"Un!D1"}, {"", "B1 D1", "", "1"});
    CHECK_SLICE(hidden, {"Un!A1", "Un!B1"}, {"Un!C1"}, {"C1", "", "0 1"});

    // another sheet, its names, a name that holds an accent
    Book sheets = book_of({sheet_of("Un", {{"A1", "'L''an 1'!taux*2"}, {"A2", "dégât"}}),
                           sheet_of("L'an 1", {{"A1", ""}, {"B1", "A1"}})},
                          {{"taux", "'L''an 1'!$B$1", 1}, {"dégât", "'L''an 1'!$A$1", -1}});
    CHECK_SLICE(sheets, {"'L''an 1'!A1"}, {"Un!A1"}, {"", "L'an 1!B1 A1"});
}

static void check_replaced()
{
    // a formula, a refused function, a cell of a cycle: as inputs they block nothing
    Book book = book_of({sheet_of(
        "Un",
        {{"A1", "1+1"}, {"B1", "NOW()"}, {"C1", "D1"}, {"D1", "C1"}, {"E1", "A1+B1+C1+D1"}})});
    CHECK_SLICE(book, {"Un!A1", "Un!B1", "Un!C1"}, {"Un!E1"}, {"", "D1 E1", "", "0 1 2"});
    CHECK_SLICE(book, {"Un!B1", "Un!D1"}, {"Un!E1"}, {"A1", "C1 E1", "", "0 1"});
}

static void check_places_refused()
{
    Book book = book_of({sheet_of("Un", {{"A1", ""}, {"B1", "A1"}, {"C1", "B1"}})});
    CHECK_SLICE(book, {"Un!A1", "Un!A1"}, {"Un!B1"}, {"", "", "", "", "Un!A1 input twice"});
    CHECK_SLICE(book, {"Un!Z1", "Un!Z1"}, {"Un!B1"}, {"", "", "", "", "Un!Z1 input twice"});
    CHECK_SLICE(book, {"Un!A1"}, {"Un!B1", "Un!B1"}, {"", "", "", "", "Un!B1 output twice"});
    CHECK_SLICE(book, {"Un!B1"}, {"Un!B1"}, {"", "", "", "", "Un!B1 is input"});
    CHECK_SLICE(book, {"Un!C1"}, {"Un!A1"}, {"", "", "", "", "Un!A1 no formula"});
    CHECK_SLICE(book, {"Un!C1"}, {"Un!Z9"}, {"", "", "", "", "Un!Z9 no formula"});
    // all of them at once
    CHECK_SLICE(book, {"Un!A1", "Un!A1"}, {"Un!A1", "Un!Z9"},
                {"", "", "", "", "Un!A1 input twice; Un!A1 is input; Un!Z9 no formula"});

    // A2 and A3 are results of the array of A1, which the file leaves out
    Book array = array_book({{"B1", "1"}, {"C1", "A2"}}, "A1", "A1:A3");
    for (const char *cell : {"Un!A1", "Un!A2", "Un!A3"}) {
        std::string input = std::string(cell) + " input in array";
        std::string output = std::string(cell) + " output in array";
        CHECK_SLICE(array, {cell}, {"Un!B1"}, {"", "", "", "", input.c_str()});
        CHECK_SLICE(array, {"Un!Z1"}, {cell}, {"", "", "", "", output.c_str()});
    }
    // beside, above and below the array: it explains nothing
    Book near = array_book({{"E1", "B2+A4+F1"}, {"F1", "NOW()"}}, "A1", "A1:A3");
    CHECK_SLICE(near, {"Un!Z1"}, {"Un!E1"}, {"", "", "", "", "Un!E1 blocked; Un!F1 function"});
    // to the right of the area read, then below it
    Book far = array_book({{"E1", "A5+D4+F1"}, {"F1", "NOW()"}}, "D5", "D5:E6");
    CHECK_SLICE(far, {"Un!Z1"}, {"Un!E1"}, {"", "", "", "", "Un!E1 blocked; Un!F1 function"});
    // the absent cell of an array
    CHECK_SLICE(array, {"Un!Z1"}, {"Un!C1"}, {"", "", "", "", "Un!C1 blocked; Un!A1 array"});
    // the range does not cover the cell that holds the array: an input on it frees no result
    Book aside = array_book({{"C1", "A2"}, {"D1", "A1"}}, "A1", "A2:A3");
    CHECK_SLICE(aside, {"Un!A1"}, {"Un!D1"}, {"", "D1", "", "0"});
    CHECK_SLICE(aside, {"Un!A1"}, {"Un!C1"}, {"", "", "", "", "Un!C1 blocked; Un!A1 array"});
}

static void check_blocked()
{
    Book book = book_of({sheet_of("Un", {{"A1", "B1"},
                                         {"B1", "A1"},
                                         {"C1", "NOW()"},
                                         {"D1", "A1+1"},
                                         {"E1", "D1+C1+C1"},
                                         {"F1", "1"},
                                         {"G1", "B1"}})});
    // a cycle, from a cell that does not hold its diagnostic
    CHECK_SLICE(book, {"Un!Z1"}, {"Un!G1"}, {"", "", "", "", "Un!G1 blocked; Un!A1 cycle"});
    CHECK_SLICE(book, {"Un!Z1"}, {"Un!B1"}, {"", "", "", "", "Un!B1 blocked; Un!A1 cycle"});
    CHECK_SLICE(book, {"Un!Z1"}, {"Un!C1"}, {"", "", "", "", "Un!C1 blocked; Un!C1 function"});
    // through blocked cells, each cause once and in the order they came
    CHECK_SLICE(book, {"Un!Z1"}, {"Un!E1"},
                {"", "", "", "", "Un!E1 blocked; Un!C1 function; Un!A1 cycle"});
    // a refusal elsewhere
    CHECK_SLICE(book, {"Un!Z1"}, {"Un!F1"}, {"F1", "", "0"});
    // two outputs, one of them blocked
    CHECK_SLICE(book, {"Un!Z1"}, {"Un!F1", "Un!C1"},
                {"", "", "", "", "Un!C1 blocked; Un!C1 function"});
    // the blocked outputs first, then each cause once
    CHECK_SLICE(book, {"Un!Z1"}, {"Un!D1", "Un!C1", "Un!E1"},
                {"", "", "", "",
                 "Un!D1 blocked; Un!C1 blocked; Un!E1 blocked; Un!C1 function; Un!A1 cycle"});
    // the walk stops at the inputs: what was refused there explains nothing
    CHECK_SLICE(book, {"Un!C1"}, {"Un!E1"}, {"", "", "", "", "Un!E1 blocked; Un!A1 cycle"});
    CHECK_SLICE(book, {"Un!A1"}, {"Un!E1"}, {"", "", "", "", "Un!E1 blocked; Un!C1 function"});

    // given up: the causes are not looked for
    CHECK_SLICE(book_of({sheet_of("Un", {{"A1", "B1"}, {"B1", "C1"}, {"C1", "NOW()"}})}), {"Un!Z1"},
                {"Un!A1"}, {"", "", "", "", "Un!A1 blocked; Un!A1 too many"}, 0);
    CHECK_SLICE(book_of({sheet_of("Un", {{"A1", "B1"}, {"B1", "C1"}, {"C1", "NOW()"}})}), {"Un!Z1"},
                {"Un!A1", "Un!B1"},
                {"", "", "", "", "Un!A1 blocked; Un!B1 blocked; Un!A1 too many"}, 0);

    // the 101st cycle has no diagnostic
    Sheet many = {"Un", {}};
    for (int row = 1; row <= 101; row++)
        many.cells.push_back({row, 1, CellKind::Formula, {}, write_cell_ref(row, 1), -1});
    CHECK_SLICE(book_of({many}), {"Un!Z1"}, {"Un!A101"},
                {"", "", "", "", "Un!A101 blocked; !0 more cycles"});
    // something explains the list: the cycles left out are not mentioned
    CHECK_SLICE(book_of({many}), {"Un!Z1"}, {"Un!A101", "Un!A1"},
                {"", "", "", "", "Un!A101 blocked; Un!A1 blocked; Un!A1 cycle"});
}

// the columns of inputs that hold nothing else are not counted by read_order
static void check_split_limit()
{
    std::vector<std::string> inputs;
    for (int column = 2; column <= 11; column++)
        inputs.push_back("Un!" + write_cell_ref(1, column));
    // the inputs are all read by A2, then looked for among the changing cells by each formula
    // Z9 is refused, but no output reads it: it must not be listed
    std::vector<Sheet> looked = {
        sheet_of("Un", {{"A2", "SUM(B1:K1)"}, {"M1", "SUM(A2:A12)"}, {"Z9", "NOW()"}})};
    // one input read first: the nine others stay unread, and each formula looks for them
    std::vector<Sheet> unread = {sheet_of("Un", {{"M1", "SUM(A2:A11)"}, {"Z9", "NOW()"}})};
    for (int row = 2; row <= 12; row++) {
        std::string ref = write_cell_ref(row, 1);
        if (row > 2)
            looked[0].cells.push_back({row, 1, CellKind::Formula, {}, "SUM(B2:K2)", -1});
        if (row < 12)
            unread[0].cells.push_back({row, 1, CellKind::Formula, {}, "B1+SUM(C2:K2)", -1});
    }
    for (const std::vector<Sheet> &sheets : {looked, unread}) {
        Book book = book_of(sheets);
        Slice slice;
        std::vector<Diagnostic> refusals;
        CHECK(slice_of(book, places(book, inputs), places(book, {"Un!M1"}), slice, refusals));
        CHECK(!slice_of(book, places(book, inputs), places(book, {"Un!M1"}), slice, refusals, 80));
        CHECK(refusals.size() == 2 && refusals[0].code == DiagnosticCode::OutputBlocked &&
              refusals[1].code == DiagnosticCode::TooManyReads && refusals[1].row > 0);
        CHECK(slice.once.empty() && slice.live.empty() && slice.idle.empty() &&
              slice.replaced.empty() && slice.empty.empty());
    }
}

static void check_reach()
{
    // two formulas that read two arrays, one of them twice
    Book book = array_book({{"D1", "B1+B2+F1"}, {"E1", "B1"}, {"F1", "1"}}, "A1", "A1:B2");
    book.workbook.sheets[0].spills.push_back({9, 9, {1, 2, 1, 2}});
    std::vector<std::vector<int>> tree_of = {book.formulas[0].tree_of};
    Links links = {book.workbook, book.directory, book.formulas, tree_of,
                   read_all_columns(book.workbook, book.formulas)};
    std::vector<CellPlace> arrays;
    CHECK(reach(links, places(book, {"Un!D1", "Un!E1"}), arrays).size() == 3);
    // each array once, however often it is read
    CHECK(arrays.size() == 2 && arrays[0].row == 1 && arrays[1].row == 9);

    // a column with nothing left to take is not visited again
    std::vector<CellIndex> taken;
    take_area(links.columns, {0, {1, 4, 9, 4}}, taken);
    CHECK(taken.size() == 1 && links.columns[0].count(4) == 0 && links.columns[0].count(5) == 1);
}

static int draw(unsigned &seed, int below)
{
    seed = seed * 1103515245 + 12345;
    return int((seed >> 16) % unsigned(below));
}

// cells that read only those of the rows above, in two sheets
static void check_drawn_workbooks()
{
    const char *names[2] = {"Un", "Deux"};
    unsigned seed = 1;
    for (int book_number = 0; book_number < 500; book_number++) {
        std::vector<Sheet> sheets = {{"Un", {}}, {"Deux", {}}};
        std::vector<CellPlace> formulas, inputs, outputs;
        for (int row = 1; row <= 6; row++)
            for (int s = 0; s < 2; s++)
                for (int column = 1; column <= 3; column++) {
                    int kind = draw(seed, 4);
                    if (kind == 0)
                        continue;
                    std::string formula;
                    if (kind > 1 && row > 1) {
                        std::string top =
                            write_cell_ref(1 + draw(seed, row - 1), 1 + draw(seed, 3));
                        std::string end =
                            write_cell_ref(1 + draw(seed, row - 1), 1 + draw(seed, 3));
                        formula = std::string(names[draw(seed, 2)]) + "!" + top;
                        formula = draw(seed, 2) ? "SUM(" + formula + ":" + end + ")"
                                                : formula + "+" + names[draw(seed, 2)] + "!" + end;
                    } else if (kind > 1) {
                        formula = "1";
                    }
                    if (!formula.empty())
                        formulas.push_back({s, row, column});
                    CellKind held = formula.empty() ? CellKind::Constant : CellKind::Formula;
                    sheets[s].cells.push_back({row, column, held, {}, formula, -1});
                }

        std::set<Place> taken;
        for (int i = draw(seed, 5); i >= 0; i--) {
            CellPlace place = {draw(seed, 2), 1 + draw(seed, 6), 1 + draw(seed, 3)};
            if (taken.insert({place.sheet, place.row, place.column}).second)
                inputs.push_back(place);
        }
        for (int i = draw(seed, 3); i >= 0 && !formulas.empty(); i--) {
            CellPlace place = formulas[draw(seed, int(formulas.size()))];
            if (taken.insert({place.sheet, place.row, place.column}).second)
                outputs.push_back(place);
        }

        Slice slice;
        std::vector<Diagnostic> refusals;
        int failed = failures;
        CHECK(slice_of(book_of(sheets), inputs, outputs, slice, refusals));
        if (failures != failed) {
            printf("  in the drawn workbook %d\n", book_number);
            return;
        }
    }
}

static void check_solar_plant(const std::string &folder)
{
    Book book;
    Diagnostic problem;
    CHECK(read_xlsx(folder + "/solar_plant.xlsx", book.workbook, problem));
    read_trees(book);

    struct Row {
        std::vector<std::string> inputs;
        const char *output;
        size_t live, once, useless;
        const char *idle;
    };
    const Row rows[] = {
        {{"prix", "indexation"}, "Synthese!B1", 101, 124, 28, ""},
        {{"prix"}, "Synthese!B1", 76, 149, 28, ""},
        {{"Hypotheses!B9"}, "Synthese!B2", 51, 174, 28, ""},
        {{"prix"}, "Projection!E26", 0, 25, 228, "0"},
    };
    for (const Row &row : rows) {
        Slice slice;
        std::vector<Diagnostic> refusals;
        CHECK(
            slice_of(book, places(book, row.inputs), places(book, {row.output}), slice, refusals));
        size_t calculated = 0;
        for (const SheetFormulas &sheet : book.formulas)
            calculated += sheet.tree_of.size() -
                          std::count(sheet.tree_of.begin(), sheet.tree_of.end(), no_formula);
        size_t useless = calculated - slice.once.size() - slice.live.size();
        if (slice.live.size() != row.live || slice.once.size() != row.once ||
            useless != row.useless || show_indexes(slice.idle) != row.idle) {
            printf("%s: %zu live, %zu once, %zu useless, idle [%s]\n", row.output,
                   slice.live.size(), slice.once.size(), useless, show_indexes(slice.idle).c_str());
            failures++;
        }
    }
}

static void check_size(const char *what, Book book, const std::vector<CellPlace> &inputs,
                       const CellPlace &output, size_t live, size_t once)
{
    Slice slice;
    std::vector<Diagnostic> refusals;
    auto start = std::chrono::steady_clock::now();
    CHECK(read_slice(book.workbook, book.directory, book.formulas, inputs, {output}, slice,
                     refusals));
    std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
    printf("%s: %.3f s\n", what, elapsed.count());
    CHECK(slice.live.size() == live && slice.once.size() == once);
}

// one column of size rows that hold this formula, read in A2 and moved, under a first row of 1
static Book filled_column(int size, const char *formula)
{
    Book book;
    Sheet sheet = {"Grand", std::vector<Cell>(size)};
    for (int i = 0; i < size; i++) {
        sheet.cells[i].row = i + 1;
        sheet.cells[i].column = 1;
        sheet.cells[i].kind = CellKind::Formula;
    }
    book.formulas = {{{tree_at(formula, 2, 1), tree_at("1", 1, 1)}, std::vector<int>(size, 0)}};
    book.formulas[0].tree_of[0] = 1;
    book.workbook.sheets = {sheet};
    book.directory = read_directory(book.workbook);
    return book;
}

static void check_sizes()
{
// the memory error detectors of dev are slow: the real sizes are those of release
#ifdef NDEBUG
    const int chain = 1000000, totals = 100000;
#else
    const int chain = 50000, totals = 10000;
#endif
    check_size("slice of a chain", filled_column(chain, "A1"), {{0, 1, 2}}, {0, chain, 1}, 0,
               chain);
    check_size("the same, from its first cell", filled_column(chain, "A1"), {{0, 1, 1}},
               {0, chain, 1}, size_t(chain) - 1, 0);
    check_size("slice of running totals", filled_column(totals, "SUM(A$1:A1)"), {{0, 1, 1}},
               {0, totals, 1}, size_t(totals) - 1, 0);

    // 1000 inputs, read one by one by formulas that the last one adds up
    const int inputs = 1000;
    Book book = filled_column(totals, "A1+B1");
    std::vector<CellPlace> given;
    for (int i = 0; i < inputs; i++)
        given.push_back({0, i + 1, 2});
    check_size("slice with 1000 inputs", book, given, {0, totals, 1}, size_t(totals) - 1, 1);
}

int main(int argc, char **argv)
{
    check_find_place();
    check_split();
    check_replaced();
    check_places_refused();
    check_blocked();
    check_split_limit();
    check_reach();
    check_drawn_workbooks();
    check_solar_plant(argc > 1 ? argv[1] : "tests/workbooks");
    check_sizes();
    return report();
}
