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
    if (strcmp(argv[1], "slice") != 0)
        return refuse_command();

    std::vector<std::string> in, out;
    for (int i = 3; i < argc; i += 2) {
        bool input = strcmp(argv[i], "--in") == 0;
        if ((!input && strcmp(argv[i], "--out") != 0) || i + 1 == argc)
            return refuse_command();
        (input ? in : out).push_back(argv[i + 1]);
    }
    return in.empty() || out.empty() ? refuse_command() : run_slice(path, in, out);
}
