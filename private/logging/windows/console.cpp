#include "logging/console.hpp"

#include <array>
#include <optional>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif // WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif // NOMINMAX
#include <windows.h>

namespace Tge::Logging
{
namespace
{
constexpr std::array<DWORD, 2> ConsoleOutputs{ STD_OUTPUT_HANDLE, STD_ERROR_HANDLE };

// The console is shared with whoever started the program, so what Initialize changes Terminate gives back.
UINT gSavedCodePage{ 0 };
std::array<std::optional<DWORD>, 2> gSavedModes{};

//////////////////////////////////////////////////////////////////////////
// A file or a pipe has no console mode, and a console that refused the colour mode would print the sequences.
bool IsTerminal(DWORD output)
{
	DWORD mode{ 0 };

	return GetConsoleMode(GetStdHandle(output), &mode) != FALSE && (mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
}
} // namespace

//////////////////////////////////////////////////////////////////////////
// Saved before anything is set, and only once: both handles are usually one console, and Initialize may run again.
void PrepareConsole()
{
	if (gSavedCodePage == 0)
	{
		gSavedCodePage = GetConsoleOutputCP();
	}

	for (size_t index{ 0 }; index < ConsoleOutputs.size(); ++index)
	{
		DWORD mode{ 0 };

		if (!gSavedModes[index].has_value() && GetConsoleMode(GetStdHandle(ConsoleOutputs[index]), &mode) != FALSE)
		{
			gSavedModes[index] = mode;
		}
	}

	if (gSavedCodePage != 0)
	{
		SetConsoleOutputCP(CP_UTF8);
	}

	for (size_t index{ 0 }; index < ConsoleOutputs.size(); ++index)
	{
		if (gSavedModes[index].has_value())
		{
			SetConsoleMode(GetStdHandle(ConsoleOutputs[index]), *gSavedModes[index] | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
		}
	}
}

//////////////////////////////////////////////////////////////////////////
void RestoreConsole()
{
	if (gSavedCodePage != 0)
	{
		SetConsoleOutputCP(gSavedCodePage);
		gSavedCodePage = 0;
	}

	for (size_t index{ 0 }; index < ConsoleOutputs.size(); ++index)
	{
		if (gSavedModes[index].has_value())
		{
			SetConsoleMode(GetStdHandle(ConsoleOutputs[index]), *gSavedModes[index]);
			gSavedModes[index].reset();
		}
	}
}

//////////////////////////////////////////////////////////////////////////
bool IsStdoutTerminal()
{
	return IsTerminal(STD_OUTPUT_HANDLE);
}

//////////////////////////////////////////////////////////////////////////
bool IsStderrTerminal()
{
	return IsTerminal(STD_ERROR_HANDLE);
}
} // namespace Tge::Logging
