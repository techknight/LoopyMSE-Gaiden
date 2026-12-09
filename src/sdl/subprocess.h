#pragma once
#include <cstdio>
#include <string>
#include <vector>

// Running a helper program (ffmpeg) and reading what it writes to its
// standard output. It gets no console window on Windows, and an empty
// standard input, so it cannot take the control channel's commands.
namespace Subprocess
{

struct Reader;

// Start args[0], found on the PATH, with args[1...]. nullptr on failure, with
// error set.
Reader* start_reader(const std::vector<std::string>& args, std::string& error);
// What the program writes (binary).
FILE* output(Reader* reader);
// Close the pipe and wait for the program to end: a program still writing
// stops when the pipe closes.
void stop(Reader* reader);

}  // namespace Subprocess
