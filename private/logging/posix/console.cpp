#include "logging/console.hpp"

#include <unistd.h>

namespace Tge::Logging
{
// A POSIX terminal already takes UTF-8 and colour sequences, so there is nothing to change or give back.

//////////////////////////////////////////////////////////////////////////
void PrepareConsole()
{
}

//////////////////////////////////////////////////////////////////////////
void RestoreConsole()
{
}

//////////////////////////////////////////////////////////////////////////
// Emscripten says yes for both outputs whatever they are, so a web build colours all it writes.
bool IsStdoutTerminal()
{
	return isatty(STDOUT_FILENO) == 1;
}

//////////////////////////////////////////////////////////////////////////
bool IsStderrTerminal()
{
	return isatty(STDERR_FILENO) == 1;
}
} // namespace Tge::Logging
