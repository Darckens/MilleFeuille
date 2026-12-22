#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <string>
#include <vector>

#include "check.h"
#include "codegen/program.h"
#include "codegen/runtime_text.h"
#include "formula/workbook_formulas.h"
#include "graph/areas.h"
#include "graph/directory.h"
#include "graph/slice.h"
#include "model/cell_ref.h"

static const Value five = {ValueType::Number, 5, ""};
static const Value word = {ValueType::Text, 0, "word"};

struct Given {
    std::string ref;
    std::string formula; // "" for a constant
    Value value = {};
};

static Sheet sheet_of(const std::string &name, const std::vector<Given> &given)
{
    Sheet sheet = {name, {}};
    for (const Given &g : given) {
        Cell cell;
        CHECK(read_cell_ref(g.ref.c_str(), cell.row, cell.column) != nullptr);
        cell.formula = g.formula;
        cell.kind = g.formula.empty() ? CellKind::Constant : CellKind::Formula;
        cell.cached = g.value;
        sheet.cells.push_back(cell);
    }
    return sheet;
}

static CellPlace place_at(const std::string &ref)
{
    CellPlace place;
    CHECK(read_cell_ref(ref.c_str(), place.row, place.column) != nullptr);
    return place;
}

// a formula that must be calculated after another one is taken out of the slice: write_program must
// not trust the saved value
static bool forgets(const Workbook &workbook, const std::string &output)
{
    std::vector<SheetFormulas> formulas;
    std::vector<Diagnostic> refusals;
    read_formulas(workbook, formulas, refusals);
    Directory directory = read_directory(workbook);
    std::vector<CellPlace> inputs = {place_at("Z9")}, outputs = {place_at(output)};
    Slice slice;
    CHECK(read_slice(workbook, directory, formulas, inputs, outputs, slice, refusals));
    CHECK(slice.once.size() == 2);
    slice.once.erase(slice.once.begin());
    ProgramTexts texts = {{"out"}, "", "", "", "", ""};
    std::string program;
    bool done = write_program(workbook, directory, formulas, inputs, outputs, slice, texts, program,
                              refusals);
    return !done && program.empty() && refusals.size() == 1 &&
           refusals[0].code == DiagnosticCode::NotGenerated &&
           write_cell_ref(refusals[0].row, refusals[0].column) == output;
}

struct Written {
    bool done = false;
    std::string text;
    std::string refusals; // "B1 not generated SUM; ..."
};

// the inputs and the outputs are in the first sheet
static Written write(const Workbook &workbook, const std::vector<std::string> &in,
                     const std::vector<std::string> &out, size_t limit = most_arguments)
{
    std::vector<SheetFormulas> formulas;
    std::vector<Diagnostic> refusals;
    read_formulas(workbook, formulas, refusals);
    Directory directory = read_directory(workbook);
    refuse_unresolved(workbook, directory, formulas, refusals);

    std::vector<CellPlace> inputs, outputs;
    ProgramTexts texts = {{}, "arguments", "not a number", "unknown", "yes", "no"};
    for (const std::string &ref : in)
        inputs.push_back(place_at(ref));
    for (const std::string &ref : out) {
        outputs.push_back(place_at(ref));
        texts.outputs.push_back(workbook.sheets[0].name + "!" + ref);
    }
    Slice slice;
    CHECK(read_slice(workbook, directory, formulas, inputs, outputs, slice, refusals));

    Written written;
    written.text = "old";
    written.done = write_program(workbook, directory, formulas, inputs, outputs, slice, texts,
                                 written.text, refusals, limit);
    CHECK(written.text.empty() != written.done);
    if (!written.done)
        for (const Diagnostic &d : refusals)
            written.refusals +=
                (written.refusals.empty() ? "" : "; ") + write_cell_ref(d.row, d.column) +
                (d.code == DiagnosticCode::NotGenerated ? " not generated" : " other") +
                (d.detail.empty() ? "" : " " + d.detail);
    return written;
}

static Workbook book_of(const std::vector<Given> &given, const std::vector<DefinedName> &names = {})
{
    Workbook workbook;
    workbook.sheets = {sheet_of("Un", given)};
    workbook.names = names;
    return workbook;
}

static int count(const std::string &text, const std::string &part)
{
    int found = 0;
    for (size_t i = text.find(part); i != std::string::npos; i = text.find(part, i + 1))
        found++;
    return found;
}

static bool holds(const std::string &text, const std::string &part)
{
    return text.find(part) != std::string::npos;
}

// what follows the runtime
static std::string own_text(const std::string &text)
{
    size_t start = text.find(runtime_text);
    CHECK(start != std::string::npos);
    return start == std::string::npos ? "" : text.substr(start + std::string(runtime_text).size());
}

static void check_filled_column()
{
    std::vector<Given> given = {{"A1", "", five}, {"D1", "", five}, {"E1", "C1*2"}};
    std::string sum = "E1";
    for (int row = 2; row <= 2501; row++) {
        std::string above = std::to_string(row - 1), here = std::to_string(row);
        given.push_back({"A" + here, "A" + above + "*$D$1+B" + here});
        given.push_back({"C" + here, "E" + above + "+1"});
        given.push_back({"E" + here, "C" + here + "*2"});
    }
    Workbook workbook = book_of(given);
    Written written = write(workbook, {"D1"}, {"A2501", "E2501"});
    std::string text = own_text(written.text);

    CHECK(written.text.rfind(std::string(generated_marker) + "\n", 0) == 0);
    // three columns filled down, and three different formulas
    CHECK(count(text, "static Value f") == 3);
    CHECK(count(text, " = f") == 1 + 3 * 2500);
    // 5,001 formulas that no input changes, then the 2,500 others
    CHECK(count(text, "static void once") == 6 && count(text, "static void live") == 3);
    CHECK(text.find("    once5(v);\n    live0(v);\n") != std::string::npos);
    for (size_t i = text.find("static void "); i != std::string::npos;) {
        size_t end = text.find("\n}\n", i) + 3;
        CHECK(std::count(text.begin() + long(i), text.begin() + long(end), '\n') <= 1000);
        i = text.find("static void ", end);
    }

    CHECK(write(workbook, {"D1"}, {"A2501", "E2501"}).text == written.text);
}

static void check_values()
{
    const std::string text =
        own_text(write(book_of({{"A1", "", five},
                                {"B1", "", {ValueType::Number, -1e300, ""}},
                                {"C1", "", {ValueType::Boolean, 1, ""}},
                                {"D1", "", {ValueType::Error, 0, "#N/A"}},
                                {"E1", "A1+B1+C1+D1+Z9+0.1+1E3+FALSE+#REF!+taux+taux+here"},
                                {"F1", "taux"}},
                               {{"taux", "-(2%)"}, {"here", "Un!$A$1"}}),
                       {"H1"}, {"E1", "F1"})
                     .text);
    for (const char *part : {"number(5.0)", "number(-1e+300)", "boolean(true)", "boolean(false)",
                             "error(ErrorCode::NotAvailable)", "number(0.1)", "number(1000.0)",
                             "error(ErrorCode::Ref)", "number(2.0)"})
        CHECK(count(text, part) == 1);
    // the two formulas, and the name that holds a constant
    CHECK(count(text, "static Value f") == 3);
}

static void check_inputs()
{
    Workbook workbook = book_of({{"A1", "SUM(B1)", five},
                                 {"B1", "", word},
                                 {"C1", "", {ValueType::Number, 7, ""}},
                                 {"D1", "A1+C1+E1+B2"},
                                 {"B2", "", {ValueType::Number, 9, ""}}});
    // the formula of an input is not calculated, and its saved value is the first one
    Written written = write(workbook, {"C1", "A1", "E1"}, {"D1"});
    std::string text = own_text(written.text);
    CHECK(holds(text, "v[0] = number(7.0);") && holds(text, "v[1] = number(5.0);"));
    CHECK(!holds(text, "v[2] = number") && holds(text, "v[3] = number(9.0);"));
    CHECK(holds(text, "v[4] = f0(v[1], v[0], v[2], v[3]);"));
}

static void check_refusals()
{
    Workbook workbook = book_of({{"A1", "", five},
                                 {"B1", "", word},
                                 {"C1", "SUM(A1,A2)+MIN(A1)"},
                                 {"D1", "C1+1"},
                                 {"E1", "B1+B1"},
                                 {"F1", "A1&A2"},
                                 {"G1", "A1>2"},
                                 {"H1", "A1:A2"},
                                 {"I1", "\"3\"+4"},
                                 {"J1", "label"},
                                 {"K1", "several"},
                                 {"L1", "A1+1", word},
                                 {"M1", "A1+1"},
                                 {"N1", "", {ValueType::Error, 0, "#SPILL!"}},
                                 {"O1", "N1"},
                                 {"P1", "L1+B1", five}},
                                {{"label", "\"a\""}, {"several", "Un!$A$1:$A$2"}});
    // a useless formula is not looked at
    CHECK(write(workbook, {"A1"}, {"M1"}).done);
    CHECK(write(workbook, {"A1"}, {"C1"}).refusals == "C1 not generated SUM");
    // the function is named, although its range comes first in the tree
    Workbook range = book_of({{"A1", "", five}, {"B1", "SUM(A1:A2)"}});
    CHECK(write(range, {"A1"}, {"B1"}).refusals == "B1 not generated SUM");
    // once, although three outputs need it
    CHECK(write(workbook, {"A2"}, {"M1", "D1", "C1"}).refusals == "C1 not generated SUM");
    for (const char *ref : {"E1", "F1", "G1", "H1", "I1", "J1", "K1", "O1"}) {
        std::string expected = std::string(ref) + " not generated";
        CHECK(write(workbook, {"A3"}, {ref}).refusals == expected);
        CHECK(write(workbook, {"A1"}, {ref}).refusals == expected);
    }
    CHECK(write(workbook, {"A3"}, {"E1", "G1", "D1"}).refusals ==
          "C1 not generated SUM; E1 not generated; G1 not generated");

    // an input whose saved value cannot be used, even when it changes nothing
    CHECK(write(workbook, {"B1"}, {"M1"}).refusals == "B1 not generated");
    CHECK(write(workbook, {"B1"}, {"E1"}).refusals == "B1 not generated");
    CHECK(write(workbook, {"L1"}, {"P1"}).refusals == "L1 not generated; P1 not generated");
    CHECK(write(workbook, {"N1"}, {"O1"}).refusals == "N1 not generated");
    // a formula that was never calculated has no value to give
    CHECK(write(workbook, {"M1"}, {"C1"}).refusals == "M1 not generated; C1 not generated SUM");
    CHECK(write(workbook, {"P1"}, {"M1"}).done);
}

// a name of the sheet hides the one of the workbook
static void check_local_names()
{
    Workbook workbook = book_of({{"A1", "", five},
                                 {"B1", "taux+1"},
                                 {"C1", "Deux!A1+B1"},
                                 {"D1", "here+1"},
                                 {"E1", "swapped+1"},
                                 {"F1", "fine+1"},
                                 {"G1", "wide+1"},
                                 {"H1", "label+1"}},
                                {{"taux", "3", -1},
                                 {"taux", "4", 0},
                                 {"here", "7", -1},
                                 {"here", "Un!$A$1", 0},
                                 {"swapped", "Un!$A$1", -1},
                                 {"swapped", "8", 0},
                                 {"fine", "\"a\"", -1},
                                 {"fine", "9", 0},
                                 {"wide", "Un!$A$1", -1},
                                 {"wide", "Un!$A$1:$A$2", 0},
                                 {"label", "2", -1},
                                 {"label", "\"a\"", 0}});
    workbook.sheets.push_back(sheet_of("Deux", {{"A1", "taux*2"}}));

    std::string text = own_text(write(workbook, {"Z9"}, {"B1"}).text);
    CHECK(holds(text, "number(4.0)") && !holds(text, "number(3.0)"));
    // the other sheet has none of its own
    text = own_text(write(workbook, {"Z9"}, {"C1"}).text);
    CHECK(holds(text, "number(4.0)") && holds(text, "number(3.0)"));
    text = own_text(write(workbook, {"Z9"}, {"D1"}).text);
    CHECK(holds(text, "(const Value &c0)") && !holds(text, "number(7.0)"));
    text = own_text(write(workbook, {"Z9"}, {"E1"}).text);
    CHECK(!holds(text, "const Value &") && holds(text, "number(8.0)"));
    CHECK(write(workbook, {"Z9"}, {"F1"}).done);
    CHECK(write(workbook, {"Z9"}, {"G1"}).refusals == "G1 not generated");
    CHECK(write(workbook, {"Z9"}, {"H1"}).refusals == "H1 not generated");
}

static void check_subnormal()
{
    for (double tiny : {DBL_MIN / 2, -DBL_MIN / 2}) {
        Workbook workbook = book_of({{"A1", "", {ValueType::Number, tiny, ""}},
                                     {"B1", "A1+1"},
                                     {"C1", "", {ValueType::Number, DBL_MIN, ""}},
                                     {"D1", "C1"}});
        CHECK(write(workbook, {"Z9"}, {"B1"}).refusals == "B1 not generated");
        CHECK(write(workbook, {"A1"}, {"B1"}).refusals == "A1 not generated");
        CHECK(write(workbook, {"Z9"}, {"D1"}).done);
    }
}

static void check_sizes()
{
    std::string chain = "A1";
    for (int i = 0; i < 4000; i++)
        chain += i % 2 ? "+1" : "+B";
    // a name of two letters would pass the limit on the length
    Workbook workbook = book_of({{"A1", "", five}, {"A2", chain}}, {{"B", "Un!$A$1"}});
    std::string text = own_text(write(workbook, {"A1"}, {"A2"}).text);
    CHECK(count(text, " = add(") == 4000 && !holds(text, "))));"));
    CHECK(count(text, "v[0]") >= 2001);

    // a function ends after 4,000 cells read too: here two formulas in each
    Workbook wide = book_of({{"A1", "", five}, {"A2", chain}, {"A3", chain}, {"A4", chain}},
                            {{"B", "Un!$A$1"}});
    text = own_text(write(wide, {"A1"}, {"A2", "A3", "A4"}).text);
    CHECK(count(text, "static void live") == 2 && count(text, "static Value f") == 3);

    CHECK(write(workbook, {"A1"}, {"A2"}, 2001).done);
    CHECK(write(workbook, {"A1"}, {"A2"}, 2000).refusals == "A2 other");
}

static void check_hostile()
{
    const std::vector<std::string> names = {"\");system(\"",
                                            "a'b\"c",
                                            "back\\slash",
                                            "new\nline",
                                            "*/ int x; /*",
                                            "what?"
                                            "?/",
                                            "\xC3\xA9t\xC3\xA9"};
    for (const std::string &name : names) {
        Workbook workbook;
        workbook.sheets = {sheet_of(name, {{"A1", "", five}, {"B1", "A1+C1"}, {"C1", "SUM(1)"}}),
                           sheet_of("Deux", {{"A1", "", word}})};
        workbook.names = {{name, "1"}, {"taux", "2"}};
        workbook.sheets[0].cells[2].cached = five;
        std::string text = own_text(write(workbook, {"C1"}, {"B1"}).text);
        CHECK(!text.empty() && !holds(text, name) && !holds(text, "taux") && !holds(text, "Deux"));
        CHECK(!holds(text, "system") && !holds(text, "\"") && !holds(text, "\\"));
        CHECK(!holds(text, "//") && !holds(text, "/*") && !holds(text, "??"));
        for (char c : text)
            CHECK((c >= ' ' && c <= '~') || c == '\n');
        // the bytes themselves, then the rest of the place
        std::string bytes = "{";
        for (char c : name + "!B1")
            bytes += std::to_string(int(static_cast<unsigned char>(c))) + ", ";
        CHECK(holds(text, bytes + "0}"));
    }
}

int main()
{
    // the licence ends up at the top of a source of the user: it must name what it is about
    std::string licence = runtime_text;
    licence.resize(licence.find("\n\n"));
    CHECK(licence.rfind("// src/runtime/runtime.h of MilleFeuille\n", 0) == 0);
    CHECK(!holds(licence, "his file") && holds(licence, "section 7"));
    CHECK(forgets(book_of({{"A1", "1+1", five}, {"B1", "A1+1"}}), "B1"));
    check_local_names();
    check_subnormal();
    check_filled_column();
    check_values();
    check_inputs();
    check_refusals();
    check_sizes();
    check_hostile();
    return report();
}
