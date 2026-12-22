#pragma once

#include <cstdio>
#include <string>

#include "check.h"
#include "formula/tree.h"
#include "model/cell_ref.h"

inline std::string offset(char letter, int value, bool absolute)
{
    return (absolute ? "$" : "") + std::string(1, letter) + std::to_string(value);
}

inline std::string show_reference(const Reference &r)
{
    return offset('r', r.row, r.absolute_row) + offset('c', r.column, r.absolute_column);
}

// prefix form: "(^ (neg 2) 2)", a cell being shown as "r-1c0" or "$r1$c5"
inline std::string show(const Tree &tree, int i)
{
    static const char *const names[] = {"num",   "text", "bool",  "error", "cell", "range", "name",
                                        "empty", "call", "group", "neg",   "pos",  "pct",   "^",
                                        "*",     "/",    "+",     "-",     "&",    "=",     "<>",
                                        "<",     "<=",   ">",     ">="};
    const Node &n = tree[i];
    std::string sheet = n.sheet.empty() ? "" : n.sheet + "!";
    char number[32];

    switch (n.kind) {
    case NodeKind::Number: snprintf(number, sizeof number, "%.17g", n.number); return number;
    case NodeKind::Text: return "'" + n.text + "'";
    case NodeKind::Boolean: return n.number != 0 ? "true" : "false";
    case NodeKind::Error: return n.text;
    case NodeKind::Cell: return sheet + show_reference(n.from);
    case NodeKind::Range: return sheet + show_reference(n.from) + ":" + show_reference(n.to);
    case NodeKind::Name: return "name:" + sheet + n.text;
    case NodeKind::Empty: return "empty";
    default: break;
    }
    std::string shown = "(" + std::string(names[int(n.kind)]);
    if (n.kind == NodeKind::Call)
        shown += " " + n.text;
    for (int child = n.first; child != -1; child = tree[child].next)
        shown += " " + show(tree, child);
    return shown + ")";
}

// a tree that must be readable, empty otherwise
inline Tree tree_at(const std::string &formula, int row, int column)
{
    Tree tree;
    Diagnostic problem;
    if (!read_tree(formula, row, column, tree, problem)) {
        printf("[%.60s]: refused, code %d, position %d\n", formula.c_str(), int(problem.code),
               problem.position);
        failures++;
    }
    return tree;
}

// a tree that must be writable, empty otherwise
inline std::string written_at(const Tree &tree, int row, int column)
{
    std::string formula;
    Diagnostic problem;
    if (!write_tree(tree, row, column, formula, problem)) {
        printf("not written at %s, code %d\n", write_cell_ref(row, column).c_str(),
               int(problem.code));
        failures++;
    }
    return formula;
}

struct Accepted {
    const char *formula;
    const char *tree;
    const char *written;
};

// read at C3
inline void check_accepted(const Accepted &a)
{
    Tree tree = tree_at(a.formula, 3, 3);
    std::string shown = tree.empty() ? "" : show(tree, int(tree.size()) - 1);
    std::string written = written_at(tree, 3, 3);
    if (shown != a.tree || written != a.written) {
        printf("accepted [%s]: got [%s], written [%s]\n", a.formula, shown.c_str(),
               written.c_str());
        failures++;
    }
    CHECK(tree_at(written, 3, 3) == tree);
}

struct Refused {
    const char *formula;
    DiagnosticCode code;
    int position;
};

inline void check_refused(const std::string &formula, DiagnosticCode code, int position)
{
    Tree tree(3);
    Diagnostic problem = {DiagnosticCode::FileUnreadable, "Stock", 3, 3, "old", 99};
    bool read = read_tree(formula, 3, 3, tree, problem);
    if (read || problem.code != code || problem.position != position) {
        printf("refused [%.60s]: code %d, position %d\n", formula.c_str(), int(problem.code),
               problem.position);
        failures++;
    }
    CHECK(tree.empty());
    CHECK(problem.sheet == "Stock" && problem.row == 3 && problem.column == 3);
    CHECK(problem.detail.empty());
}

// a formula read at C3, which must not be writable at this cell
inline void check_outside(const char *read, int row, int column)
{
    std::string formula = "old";
    Diagnostic problem = {DiagnosticCode::FileUnreadable, "Stock", 3, 3, "old", 99};
    CHECK(!write_tree(tree_at(read, 3, 3), row, column, formula, problem));
    CHECK(problem.code == DiagnosticCode::ReferenceOutside && problem.position == 0);
    CHECK(problem.sheet == "Stock" && problem.row == 3 && problem.column == 3);
    CHECK(problem.detail.empty() && formula.empty());
}

inline std::string repeat(const char *text, int count)
{
    std::string repeated;
    for (int i = 0; i < count; i++)
        repeated += text;
    return repeated;
}
