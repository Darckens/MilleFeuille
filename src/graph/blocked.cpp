#include "graph/reach.h"

#include <map>
#include <set>
#include <tuple>

std::vector<Diagnostic> explain(const Links &links, const std::vector<CellPlace> &blocked,
                                const std::vector<Diagnostic> &refusals)
{
    std::map<std::tuple<std::string, int, int>, std::vector<size_t>> at;
    const Diagnostic *given_up = nullptr;
    std::vector<Diagnostic> why;

    for (size_t i = 0; i < refusals.size(); i++) {
        const Diagnostic &d = refusals[i];
        at[{d.sheet, d.row, d.column}].push_back(i);
        if (d.code == DiagnosticCode::TooManyReads)
            given_up = &d;
    }
    for (const CellPlace &output : blocked)
        why.push_back(at_place(links.workbook, output, DiagnosticCode::OutputBlocked));
    // a walk would cost what read_order has just given up on
    if (given_up) {
        why.push_back(*given_up);
        return why;
    }

    // one walk for all the outputs: one for each would be too slow
    std::vector<CellPlace> places;
    for (const CellIndex &i : reach(links, blocked, places)) {
        const Cell &cell = links.workbook.sheets[i.sheet].cells[i.cell];
        places.push_back({i.sheet, cell.row, cell.column});
    }
    // sorted, so in the order they came, and each once
    std::set<size_t> causes;
    for (const CellPlace &place : places) {
        auto found = at.find({links.workbook.sheets[place.sheet].name, place.row, place.column});
        if (found != at.end())
            causes.insert(found->second.begin(), found->second.end());
    }
    for (size_t i : causes)
        why.push_back(refusals[i]);
    // only a cycle past those reported one by one has no diagnostic
    for (const Diagnostic &d : refusals)
        if (causes.empty() && d.code == DiagnosticCode::MoreCycles)
            why.push_back(d);
    return why;
}
