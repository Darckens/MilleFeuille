#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>

#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include "cli/commands.h"
#include "cli/messages_fr.h"
#include "cli/request.h"
#include "codegen/program.h"

enum class Occupied { Free, Generated, Other };

static Occupied look_at_source(const std::string &source)
{
    std::error_code failed;
    // not followed: a link could lead to any file of the user
    auto status = std::filesystem::symlink_status(source, failed);
    if (status.type() == std::filesystem::file_type::not_found)
        return Occupied::Free;
    FILE *file = std::filesystem::is_regular_file(status) ? fopen(source.c_str(), "rb") : nullptr;
    if (!file)
        return Occupied::Other;
    std::string expected = std::string(generated_marker) + "\n";
    std::string first(expected.size(), '\0');
    first.resize(fread(first.data(), 1, first.size(), file));
    fclose(file);
    return first == expected ? Occupied::Generated : Occupied::Other;
}

// false, with the reason printed, when the build would destroy a file that mf has not written
static bool may_write(const char *workbook, const std::string &output, const std::string &source)
{
    std::error_code failed;
    for (const std::string &path : {output, source}) {
        // also true through a link, or for another way to write the same path
        if (std::filesystem::equivalent(workbook, path, failed)) {
            fprintf(stderr, "%s\n", output_is_workbook(path).c_str());
            return false;
        }
    }
    Occupied there = look_at_source(source);
    auto program = std::filesystem::symlink_status(output, failed);
    bool program_ours = program.type() == std::filesystem::file_type::not_found ||
                        (std::filesystem::is_regular_file(program) && there == Occupied::Generated);
    if (there != Occupied::Other && program_ours)
        return true;
    const std::string &kept = there == Occupied::Other ? source : output;
    fprintf(stderr, "%s\n", output_protected(kept).c_str());
    return false;
}

static bool write_file(const std::string &path, const std::string &text)
{
    FILE *file = fopen(path.c_str(), "wb");
    if (!file)
        return false;
    bool written = fwrite(text.data(), 1, text.size(), file) == text.size();
    return fclose(file) == 0 && written;
}

// a relative path could start with - or @, which compilers read as something else than a file
static std::string plain_path(const std::string &path)
{
    return path[0] == '/' ? path : "./" + path;
}

// false, with the reason printed, when there is no program at the end
static bool compile(const std::string &source, const std::string &output)
{
    const char *chosen = getenv("CXX");
    std::string compiler = chosen && *chosen ? chosen : "c++";
    std::string from = plain_path(source), to = plain_path(output);
    // -ffp-contract=off: gcc would turn a*b+c into one operation, rounded once instead of twice
    const char *arguments[] = {compiler.c_str(), "-std=c++20", "-O2",  "-ffp-contract=off", "-o",
                               to.c_str(),       from.c_str(), nullptr};
    // the parent of mf may ignore the end of its children, and mf would too: waitpid would fail
    signal(SIGCHLD, SIG_DFL);
    pid_t child = 0;
    // posix_spawnp promises not to change the arguments, but its type does not say it
    if (posix_spawnp(&child, compiler.c_str(), nullptr, nullptr,
                     const_cast<char *const *>(arguments), environ) != 0) {
        fprintf(stderr, "%s\n", compiler_missing(compiler).c_str());
        return false;
    }
    int status = 0;
    while (waitpid(child, &status, 0) == -1)
        if (errno != EINTR) {
            fprintf(stderr, "%s\n", compiler_lost(compiler, source).c_str());
            return false;
        }
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0)
        return true;
    fprintf(stderr, "%s\n", compiler_failed(compiler, source).c_str());
    return false;
}

int run_build(const char *path, const std::vector<std::string> &in,
              const std::vector<std::string> &out, const std::string &output)
{
    Request request;
    if (!read_request(path, in, out, request))
        return 1;
    auto &[workbook, formulas, directory, refusals] = request.loaded;

    ProgramTexts texts = {request.output_names, arguments_expected(request.input_names),
                          not_a_number(),       unknown_result(),
                          boolean_text(true),   boolean_text(false)};
    std::string program, source = output + ".cpp";
    if (!write_program(workbook, directory, formulas, request.inputs, request.outputs,
                       request.slice, texts, program, refusals)) {
        print_refusals(refusals);
        return 1;
    }
    if (!may_write(path, output, source))
        return 1;

    // a program that no longer matches its source must not stay, even when the compilation fails
    std::error_code failed;
    std::filesystem::remove(output, failed);
    if (failed || !write_file(source, program)) {
        fprintf(stderr, "%s\n", write_failed(failed ? output : source).c_str());
        return 1;
    }
    for (size_t i : request.slice.idle)
        printf("%s\n", idle_warning(in[i]).c_str());
    fflush(stdout);
    if (!compile(source, output))
        return 1;
    printf("%s\n", program_written(output, source).c_str());
    return 0;
}
