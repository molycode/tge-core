#pragma once

namespace Tge::Logging
{
// Readies the terminal the log writes to for UTF-8 and colour sequences; RestoreConsole gives back what it changed.
void PrepareConsole();
void RestoreConsole();

// Whether stdout, and stderr, end in a terminal that reads colour sequences as colours: a file or a pipe keeps them as
// text. Asked after PrepareConsole.
bool IsStdoutTerminal();
bool IsStderrTerminal();
} // namespace Tge::Logging
