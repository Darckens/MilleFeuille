#include "codegen/program.h"

#include <map>
#include <tuple>

#include "codegen/literals.h"
#include "codegen/runtime_text.h"
#include "codegen/tree_function.h"
#include "graph/areas.h"
#include "graph/reach.h"

// lines cut in functions, as a compiler takes far longer on a long one
struct Steps {
    std::string name;
    std::string text = "";
    int functions = 0;
    int lines = 0; // of the last function, with what they read
    size_t arguments = 0;
};

static const int most_lines = 997; // 1,000 with the signature and the braces
static const size_t most_read = 4000;

static void add_line(Steps &steps, const std::string &line, size_t arguments)
{
    if (steps.functions == 0 || steps.lines == most_lines || steps.arguments > most_read) {
        steps.text += steps.functions == 0 ? "" : "}\n\n";
        steps.text +=
            "static void " + steps.name + std::to_string(steps.functions++) + "(Value *v)\n{\n";
        steps.lines = 0;
        steps.arguments = 0;
    }
    steps.text += "    " + line + "\n";
    steps.lines++;
    steps.arguments += arguments;
}

static std::string end_of(const Steps &steps)
{
    return steps.functions == 0 ? "" : "}\n\n";
}

static std::string calls_of(const Steps &steps)
{
    std::string calls;
    for (int i = 0; i < steps.functions; i++)
        calls += "    " + steps.name + std::to_string(i) + "(v);\n";
    return calls;
}

using Place = std::tuple<int, int, int>; // sheet, row, column

struct Generator {
    const Workbook &workbook;
    const Directory &directory;
    const std::vector<SheetFormulas> &formulas;
    std::vector<Diagnostic> &refusals;
    std::map<Place, const Cell *> cells = {}; // of the workbook
    // the index in the values of each place read or calculated so far; the inputs come first
    std::map<Place, int> slots = {};
    std::vector<bool> unusable = {}; // for each slot: a constant that the runtime does not have
    TreeFunctions functions = {};
    Steps constants = {"constants"};
    size_t arguments = 0;
};

static std::string element(int slot)
{
    return "v[" + std::to_string(slot) + "]";
}

// a new slot for this place, that starts with the value saved in the workbook
static int add_slot(Generator &g, const Place &place)
{
    int slot = int(g.slots.size());
    g.slots[place] = slot;
    auto cell = g.cells.find(place);
    std::string literal;
    bool usable = cell == g.cells.end() || value_literal(cell->second->cached, literal);
    g.unusable.push_back(!usable);
    if (usable && !literal.empty())
        add_line(g.constants, element(slot) + " = " + literal + ";", 1);
    return slot;
}

// -1 for a formula that is not calculated yet: its saved value must not pass for a constant
static int slot_of(Generator &g, const Place &place)
{
    auto found = g.slots.find(place);
    if (found != g.slots.end())
        return found->second;
    auto cell = g.cells.find(place);
    if (cell != g.cells.end() && cell->second->kind != CellKind::Constant)
        return -1;
    return add_slot(g, place);
}

static void refuse(Generator &g, const CellPlace &place, DiagnosticCode code,
                   const std::string &detail = "")
{
    g.refusals.push_back(at_place(g.workbook, place, code));
    g.refusals.back().detail = detail;
}

static void write_inputs(Generator &g, const std::vector<CellPlace> &inputs)
{
    for (const CellPlace &input : inputs) {
        Place place = {input.sheet, input.row, input.column};
        auto cell = g.cells.find(place);
        // a formula that was never calculated has no saved value, which is not the same as empty
        bool lost = cell != g.cells.end() && cell->second->kind != CellKind::Constant &&
                    cell->second->cached.type == ValueType::Empty;
        int slot = add_slot(g, place);
        if (g.unusable[slot] || lost)
            refuse(g, input, DiagnosticCode::NotGenerated);
        // the formulas that read it are not at fault
        g.unusable[slot] = false;
    }
}

// false past limit: there is no point in going on
static bool write_formulas(Generator &g, const std::vector<CellIndex> &order, size_t limit,
                           Steps &steps)
{
    std::vector<Area> areas;
    std::string detail;
    Diagnostic problem;

    for (const CellIndex &i : order) {
        const Cell &cell = g.workbook.sheets[i.sheet].cells[i.cell];
        const Tree &tree = g.formulas[i.sheet].trees[g.formulas[i.sheet].tree_of[i.cell]];
        CellPlace here = {i.sheet, cell.row, cell.column};
        bool calculated = is_calculated(g.directory, tree, i.sheet, detail);
        std::string arguments;
        if (calculated) {
            // cannot fail: the formula is in the order; each area is one cell
            read_areas(g.directory, tree, i.sheet, cell.row, cell.column, areas, problem);
            g.arguments += areas.size();
            if (g.arguments > limit) {
                refuse(g, here, DiagnosticCode::TooManyReads);
                return false;
            }
            for (const Area &area : areas) {
                int slot = slot_of(g, {area.sheet, area.range.top, area.range.left});
                calculated = calculated && slot != -1 && !g.unusable[slot];
                arguments += (arguments.empty() ? "" : ", ") + element(slot);
            }
        }
        // before slot_of, which would take the saved result for a constant
        int slot = int(g.slots.size());
        g.slots[{i.sheet, cell.row, cell.column}] = slot;
        g.unusable.push_back(false);
        if (!calculated)
            refuse(g, here, DiagnosticCode::NotGenerated, detail);
        else if (g.refusals.empty())
            add_line(steps,
                     element(slot) + " = " + function_of(g.functions, g.directory, tree, i.sheet) +
                         "(" + arguments + ");",
                     areas.size());
    }
    return true;
}

static std::string bytes_line(const std::string &name, const std::string &text)
{
    return "static const unsigned char " + name + "[] = " + bytes_literal(text) + ";\n";
}

static std::string write_texts(const ProgramTexts &texts)
{
    std::string text = bytes_line("arguments_text", texts.arguments) +
                       bytes_line("not_a_number", texts.not_a_number) +
                       bytes_line("unknown_result", texts.unknown_result) +
                       bytes_line("true_value", texts.true_value) +
                       bytes_line("false_value", texts.false_value);
    for (size_t i = 0; i < texts.outputs.size(); i++)
        text += bytes_line("place" + std::to_string(i), texts.outputs[i]);
    return text;
}

bool write_program(const Workbook &workbook, const Directory &directory,
                   const std::vector<SheetFormulas> &formulas, const std::vector<CellPlace> &inputs,
                   const std::vector<CellPlace> &outputs, const Slice &slice,
                   const ProgramTexts &texts, std::string &program,
                   std::vector<Diagnostic> &refusals, size_t limit)
{
    Generator g = {workbook, directory, formulas, refusals};
    Steps once = {"once"}, live = {"live"};

    program.clear();
    refusals.clear();
    for (size_t s = 0; s < workbook.sheets.size(); s++)
        for (const Cell &cell : workbook.sheets[s].cells)
            g.cells[{int(s), cell.row, cell.column}] = &cell;
    write_inputs(g, inputs);
    if (!write_formulas(g, slice.once, limit, once) ||
        !write_formulas(g, slice.live, limit, live) || !refusals.empty())
        return false;

    std::string table;
    for (size_t i = 0; i < outputs.size(); i++) {
        const CellPlace &p = outputs[i];
        table += "    {" + std::to_string(g.slots[{p.sheet, p.row, p.column}]) + ", place" +
                 std::to_string(i) + "},\n";
    }
    program = std::string(generated_marker) + "\n" + runtime_text + "\n" + g.functions.text +
              g.constants.text + end_of(g.constants) + once.text + end_of(once) + live.text +
              end_of(live) + write_texts(texts) + "\nstatic const Output outputs[] = {\n" + table +
              "};\n\nint main(int argc, char **argv)\n{\n    static Value v[" +
              std::to_string(g.slots.size()) + "];\n" + calls_of(g.constants) +
              "    if (!read_arguments(argc, argv, v, " + std::to_string(inputs.size()) +
              ", arguments_text, not_a_number))\n        return 2;\n" + calls_of(once) +
              calls_of(live) + "    return print_outputs(v, outputs, " +
              std::to_string(outputs.size()) + ", unknown_result, true_value, false_value);\n}\n";
    return true;
}
