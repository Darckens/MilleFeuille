#include <cstdio>
#include <cstring>

#include "cli/commands.h"
#include "cli/messages_fr.h"

static int refuse_command()
{
    fprintf(stderr, "%s\n", usage().c_str());
    return 2;
}

int main(int argc, char **argv)
{
    if (argc < 3)
        return refuse_command();
    const char *path = argv[2];
    if (strcmp(argv[1], "read") == 0) {
        bool all = argc == 4 && strcmp(argv[3], "--all") == 0;
        return argc == 3 || all ? run_read(path, all) : refuse_command();
    }
    bool build = strcmp(argv[1], "build") == 0;
    if (!build && strcmp(argv[1], "slice") != 0)
        return refuse_command();

    std::vector<std::string> in, out, output;
    for (int i = 3; i < argc; i += 2) {
        if (i + 1 == argc)
            return refuse_command();
        if (strcmp(argv[i], "--in") == 0)
            in.push_back(argv[i + 1]);
        else if (strcmp(argv[i], "--out") == 0)
            out.push_back(argv[i + 1]);
        else if (build && strcmp(argv[i], "-o") == 0 && argv[i + 1][0] != '\0')
            output.push_back(argv[i + 1]);
        else
            return refuse_command();
    }
    if (in.empty() || out.empty() || (build && output.size() != 1))
        return refuse_command();
    return build ? run_build(path, in, out, output[0]) : run_slice(path, in, out);
}
