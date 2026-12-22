#pragma once

#include <string>
#include <vector>

// each command returns the exit code of mf
int run_read(const char *path, bool all);
int run_slice(const char *path, const std::vector<std::string> &in,
              const std::vector<std::string> &out);
// writes output.cpp, then compiles it to output
int run_build(const char *path, const std::vector<std::string> &in,
              const std::vector<std::string> &out, const std::string &output);
