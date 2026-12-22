#include <cstdio>

#include "cli/commands.h"
#include "cli/messages_fr.h"
#include "cli/request.h"

int run_slice(const char *path, const std::vector<std::string> &in,
              const std::vector<std::string> &out)
{
    Request request;
    if (!read_request(path, in, out, request))
        return 1;
    const Slice &slice = request.slice;

    std::vector<bool> replaces(in.size()), empty(in.size());
    for (size_t i : slice.replaced)
        replaces[i] = true;
    for (size_t i : slice.empty)
        empty[i] = true;
    for (size_t i = 0; i < in.size(); i++)
        printf("%s\n",
               input_line(request.input_names[i], request.inputs[i].named, replaces[i], empty[i])
                   .c_str());
    for (const std::string &name : request.output_names)
        printf("%s\n", output_line(name).c_str());
    for (size_t i : slice.idle)
        printf("%s\n", idle_warning(in[i]).c_str());

    // the formulas of the inputs are gone from tree_of: what is left and not kept is useless
    size_t useless = 0;
    for (const SheetFormulas &sheet : request.loaded.formulas)
        for (int tree : sheet.tree_of)
            useless += tree != no_formula;
    useless -= slice.once.size() + slice.live.size();
    printf("%s\n", slice_summary(slice.live.size(), slice.once.size(), useless).c_str());
    return 0;
}
