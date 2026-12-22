#include "cli/request.h"

#include <cstdio>

#include "cli/messages_fr.h"
#include "graph/areas.h"
#include "reader/xlsx_reader.h"

bool load(const char *path, Loaded &loaded)
{
    Diagnostic problem;
    if (!read_xlsx(path, loaded.workbook, problem)) {
        fprintf(stderr, "%s : %s\n", path, describe(problem).c_str());
        return false;
    }
    read_formulas(loaded.workbook, loaded.formulas, loaded.refusals);
    loaded.directory = read_directory(loaded.workbook);
    refuse_unresolved(loaded.workbook, loaded.directory, loaded.formulas, loaded.refusals);
    return true;
}

// the places of --in or of --out; false when one of the texts is not a cell, each being reported
static bool find_places(const Loaded &loaded, const std::vector<std::string> &texts, bool input,
                        std::vector<CellPlace> &places, std::vector<std::string> &names)
{
    bool found = true;
    for (const std::string &text : texts) {
        CellPlace place;
        Diagnostic problem;
        if (!find_place(loaded.directory, text, place, problem)) {
            fprintf(stderr, "%s\n", describe_place(input, problem).c_str());
            found = false;
            continue;
        }
        places.push_back(place);
        names.push_back(place_name(place.named ? text : "",
                                   loaded.workbook.sheets[place.sheet].name, place.row,
                                   place.column));
    }
    return found;
}

void print_refusals(const std::vector<Diagnostic> &refusals)
{
    for (const Diagnostic &d : refusals)
        fprintf(stderr, "%s\n", describe(d).c_str());
}

bool read_request(const char *path, const std::vector<std::string> &in,
                  const std::vector<std::string> &out, Request &request)
{
    if (!load(path, request.loaded))
        return false;
    auto &[workbook, formulas, directory, refusals] = request.loaded;

    bool found = find_places(request.loaded, in, true, request.inputs, request.input_names);
    if (!find_places(request.loaded, out, false, request.outputs, request.output_names) || !found)
        return false;

    refusals.insert(refusals.begin(), workbook.diagnostics.begin(), workbook.diagnostics.end());
    if (read_slice(workbook, directory, formulas, request.inputs, request.outputs, request.slice,
                   refusals))
        return true;
    print_refusals(refusals);
    return false;
}
