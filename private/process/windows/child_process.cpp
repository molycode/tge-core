#include <tge/process/child_process.hpp>
#include "process/command_line.hpp"
#include "process/native_output_file.hpp"
#include "process/startable_extension.hpp"
#include <tge/assert.hpp>
#include <tge/process/output_file.hpp>
#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif // WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif // NOMINMAX
#include <windows.h>

namespace Tge::Process
{
struct SNativeChildProcess final
{
	HANDLE process{ nullptr };
	HANDLE job{ nullptr };  // of a child started stoppable: it and what it starts are in it
	DWORD id{ 0 };
	bool hasEnded{ false };
};

namespace
{
constexpr std::wstring_view DefaultCompletions{ L".COM;.EXE" };

//////////////////////////////////////////////////////////////////////////
std::error_code GetLastSystemError()
{
	return std::error_code{ static_cast<int>(GetLastError()), std::system_category() };
}

//////////////////////////////////////////////////////////////////////////
std::wstring ToWide(std::string_view text)
{
	std::wstring wide{};

	if (!text.empty())
	{
		int const size{ MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0) };

		wide.resize(static_cast<size_t>(size));
		MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), size);
	}

	return wide;
}

//////////////////////////////////////////////////////////////////////////
std::string ToUtf8(std::filesystem::path const& path)
{
	std::u8string const text{ path.u8string() };

	return std::string{ reinterpret_cast<char const*>(text.data()), text.size() };
}

//////////////////////////////////////////////////////////////////////////
std::wstring ReadVariable(wchar_t const* pName)
{
	std::wstring value{};
	DWORD const size{ GetEnvironmentVariableW(pName, nullptr, 0) };

	if (size > 0)
	{
		value.resize(size);
		value.resize(GetEnvironmentVariableW(pName, value.data(), size));
	}

	return value;
}

//////////////////////////////////////////////////////////////////////////
std::vector<std::wstring_view> SplitList(std::wstring_view list)
{
	std::vector<std::wstring_view> entries{};
	size_t start{ 0 };

	while (start <= list.size())
	{
		size_t const end{ std::min(list.find(L';', start), list.size()) };

		entries.emplace_back(list.substr(start, end - start));
		start = end + 1;
	}

	return entries;
}

//////////////////////////////////////////////////////////////////////////
// PATHEXT's order, kept to the extensions Windows starts without cmd.exe.
std::vector<std::wstring> GetCompletions()
{
	std::wstring const pathExt{ ReadVariable(L"PATHEXT") };
	std::vector<std::wstring> completions{};

	for (std::wstring_view const extension : SplitList(pathExt.empty() ? DefaultCompletions : std::wstring_view{ pathExt }))
	{
		if (IsStartableExtension(extension))
		{
			completions.emplace_back(extension);
		}
	}

	return completions;
}

//////////////////////////////////////////////////////////////////////////
// As cmd.exe finds a bare name, but never in the current folder. Found only with another extension, a batch file
// say, it is refused rather than reported missing.
std::expected<std::filesystem::path, std::error_code> FindInPath(std::filesystem::path const& name)
{
	std::wstring const searchPath{ ReadVariable(L"PATH") };
	bool const isComplete{ IsStartableExtension(name.extension().native()) };
	std::vector<std::wstring> const completions{ isComplete ? std::vector<std::wstring>{ std::wstring{} } : GetCompletions() };
	std::expected<std::filesystem::path, std::error_code> result{ std::unexpected{ std::make_error_code(std::errc::no_such_file_or_directory) } };
	bool isFound{ false };
	bool isUnstartable{ false };
	std::error_code error{};

	for (std::wstring_view entry : SplitList(searchPath))
	{
		bool const isQuoted{ entry.size() >= 2 && entry.front() == L'"' && entry.back() == L'"' };
		std::filesystem::path const folder{ isQuoted ? entry.substr(1, entry.size() - 2) : entry };

		if (!isFound && folder.is_absolute())
		{
			for (std::wstring const& completion : completions)
			{
				std::filesystem::path const candidate{ folder / (name.native() + completion) };

				if (!isFound && std::filesystem::is_regular_file(candidate, error))
				{
					result = candidate;
					isFound = true;
				}
			}

			isUnstartable = isUnstartable || (!isComplete && std::filesystem::is_regular_file(folder / name, error));
		}
	}

	if (!isFound && isUnstartable)
	{
		result = std::unexpected{ std::make_error_code(std::errc::executable_format_error) };
	}

	return result;
}

//////////////////////////////////////////////////////////////////////////
// Missing before unstartable, so a mistyped name says so whatever its extension.
std::expected<std::filesystem::path, std::error_code> CheckProgram(std::filesystem::path const& program)
{
	std::error_code error{};
	std::filesystem::file_status const status{ std::filesystem::status(program, error) };
	std::expected<std::filesystem::path, std::error_code> result{ program };

	if (!std::filesystem::exists(status))
	{
		result = std::unexpected{ std::make_error_code(std::errc::no_such_file_or_directory) };
	}
	else if (std::filesystem::is_directory(status))
	{
		result = std::unexpected{ std::make_error_code(std::errc::is_a_directory) };
	}
	else if (!IsStartableExtension(program.extension().native()))
	{
		result = std::unexpected{ std::make_error_code(std::errc::executable_format_error) };
	}

	return result;
}

//////////////////////////////////////////////////////////////////////////
std::expected<std::filesystem::path, std::error_code> ResolveProgram(std::filesystem::path const& program, std::filesystem::path const& workingDir)
{
	bool const isBare{ !program.has_root_name() && !program.has_root_directory() && !program.has_parent_path() };
	std::error_code error{};
	std::filesystem::path const base{ workingDir.empty() ? std::filesystem::current_path(error) : workingDir };

	return isBare ? FindInPath(program) : CheckProgram(program.is_absolute() ? program : (base / program).lexically_normal());
}

//////////////////////////////////////////////////////////////////////////
// Only the child's own standard handles are inherited, so nothing else the caller holds open, a socket say, reaches
// it. Those must be inheritable, and the list refuses a handle named twice. A stoppable child is started inside a job
// of its own, which whatever it starts is in too.
std::error_code CreateChild(SNativeChildProcess& child, std::filesystem::path const& program, std::span<std::string const> arguments,
	std::filesystem::path const& workingDir, HANDLE output, bool isStoppable)
{
	SECURITY_ATTRIBUTES inheritable{ static_cast<DWORD>(sizeof(SECURITY_ATTRIBUTES)), nullptr, TRUE };
	HANDLE const nul{ CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inheritable, OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL, nullptr) };
	HANDLE childOutput{ INVALID_HANDLE_VALUE };
	std::error_code error{ (nul != INVALID_HANDLE_VALUE) ? std::error_code{} : GetLastSystemError() };
	std::vector<std::byte> listBuffer{};
	LPPROC_THREAD_ATTRIBUTE_LIST pList{ nullptr };
	std::vector<HANDLE> inherited{};
	HANDLE job{ nullptr };
	DWORD const numAttributes{ isStoppable ? 2u : 1u };

	if (error == std::error_code{} && isStoppable)
	{
		job = CreateJobObjectW(nullptr, nullptr);
		error = (job != nullptr) ? std::error_code{} : GetLastSystemError();
	}

	if (error == std::error_code{} && output != INVALID_HANDLE_VALUE
		&& DuplicateHandle(GetCurrentProcess(), output, GetCurrentProcess(), &childOutput, 0, TRUE, DUPLICATE_SAME_ACCESS) == FALSE)
	{
		error = GetLastSystemError();
	}

	if (error == std::error_code{})
	{
		SIZE_T listSize{ 0 };

		InitializeProcThreadAttributeList(nullptr, numAttributes, 0, &listSize);
		listBuffer.resize(listSize);

		if (InitializeProcThreadAttributeList(reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(listBuffer.data()), numAttributes, 0, &listSize) != FALSE)
		{
			pList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(listBuffer.data());
		}
		else
		{
			error = GetLastSystemError();
		}
	}

	if (error == std::error_code{})
	{
		inherited.emplace_back(nul);

		if (childOutput != INVALID_HANDLE_VALUE)
		{
			inherited.emplace_back(childOutput);
		}

		if (UpdateProcThreadAttribute(pList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited.data(), inherited.size() * sizeof(HANDLE), nullptr, nullptr) == FALSE)
		{
			error = GetLastSystemError();
		}
	}

	if (error == std::error_code{} && isStoppable
		&& UpdateProcThreadAttribute(pList, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST, &job, sizeof(HANDLE), nullptr, nullptr) == FALSE)
	{
		error = GetLastSystemError();
	}

	if (error == std::error_code{})
	{
		std::wstring commandLine{ ToWide(BuildCommandLine(ToUtf8(program), arguments)) };
		STARTUPINFOEXW startup{};
		PROCESS_INFORMATION info{};

		startup.StartupInfo.cb = static_cast<DWORD>(sizeof(startup));
		startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
		startup.StartupInfo.hStdInput = nul;
		startup.StartupInfo.hStdOutput = (childOutput != INVALID_HANDLE_VALUE) ? childOutput : nul;
		startup.StartupInfo.hStdError = startup.StartupInfo.hStdOutput;
		startup.lpAttributeList = pList;

		// A hidden console of its own keeps the caller's Ctrl+C away from a console program; a new process group
		// would instead turn Ctrl+C off in the child and everything it starts.
		if (CreateProcessW(program.c_str(), commandLine.data(), nullptr, nullptr, TRUE, EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW, nullptr,
			workingDir.empty() ? nullptr : workingDir.c_str(), &startup.StartupInfo, &info) != FALSE)
		{
			CloseHandle(info.hThread);
			child.process = info.hProcess;
			child.job = std::exchange(job, nullptr);
			child.id = info.dwProcessId;
		}
		else
		{
			error = GetLastSystemError();
		}
	}

	if (pList != nullptr)
	{
		DeleteProcThreadAttributeList(pList);
	}

	if (childOutput != INVALID_HANDLE_VALUE)
	{
		CloseHandle(childOutput);
	}

	if (nul != INVALID_HANDLE_VALUE)
	{
		CloseHandle(nul);
	}

	if (job != nullptr)
	{
		CloseHandle(job);
	}

	return error;
}

//////////////////////////////////////////////////////////////////////////
// The job has no limit that ends its processes with it, so letting go of it leaves them running.
void ReleaseHandles(SNativeChildProcess& child)
{
	if (child.process != nullptr)
	{
		CloseHandle(child.process);
		child.process = nullptr;
	}

	if (child.job != nullptr)
	{
		CloseHandle(child.job);
		child.job = nullptr;
	}
}
} // namespace

//////////////////////////////////////////////////////////////////////////
CChildProcess::CChildProcess() = default;

//////////////////////////////////////////////////////////////////////////
CChildProcess::~CChildProcess() = default;

//////////////////////////////////////////////////////////////////////////
std::expected<void, std::error_code> CChildProcess::Start(SProcessSpec const& spec)
{
	TGE_ASSERT(m_pProcess == nullptr, "Child process started twice");
	TGE_ASSERT(spec.pOutput == nullptr || spec.pOutput->m_pFile != nullptr, "Output file not open");

	auto pProcess{ std::make_unique<SNativeChildProcess>() };
	std::error_code error{};

	HANDLE const output{ (spec.pOutput != nullptr) ? spec.pOutput->m_pFile->file : INVALID_HANDLE_VALUE };
	std::filesystem::path const workingDir{ spec.workingDir.empty() ? std::filesystem::path{} : std::filesystem::absolute(spec.workingDir, error) };
	std::expected<std::filesystem::path, std::error_code> const program{ (error == std::error_code{}) ? ResolveProgram(spec.program, workingDir)
		: std::expected<std::filesystem::path, std::error_code>{ std::unexpected{ error } } };

	error = program.has_value() ? CreateChild(*pProcess, *program, spec.arguments, workingDir, output, spec.isStoppable) : program.error();

	if (error == std::error_code{})
	{
		m_pProcess = std::move(pProcess);
	}

	return (error == std::error_code{}) ? std::expected<void, std::error_code>{} : std::unexpected{ error };
}

//////////////////////////////////////////////////////////////////////////
// A child still running keeps running.
void CChildProcess::Terminate()
{
	if (m_pProcess != nullptr)
	{
		ReleaseHandles(*m_pProcess);
	}

	m_pProcess.reset();
}

//////////////////////////////////////////////////////////////////////////
// Ended and not asked: the child has a hidden console of its own, which no Ctrl+Break of the caller's reaches. The
// child and what it started end with the code 1.
std::expected<void, std::error_code> CChildProcess::Stop()
{
	TGE_ASSERT(m_pProcess != nullptr && !m_pProcess->hasEnded, "No running child to stop");
	TGE_ASSERT(m_pProcess->job != nullptr, "Child was not started stoppable");

	return (TerminateJobObject(m_pProcess->job, 1) != FALSE) ? std::expected<void, std::error_code>{} : std::unexpected{ GetLastSystemError() };
}

//////////////////////////////////////////////////////////////////////////
std::optional<std::expected<SExitStatus, std::error_code>> CChildProcess::TryGetExit()
{
	TGE_ASSERT(m_pProcess != nullptr && !m_pProcess->hasEnded, "No running child to ask");

	std::optional<std::expected<SExitStatus, std::error_code>> result{};

	DWORD const waited{ WaitForSingleObject(m_pProcess->process, 0) };

	if (waited == WAIT_OBJECT_0)
	{
		DWORD code{ 0 };

		result = (GetExitCodeProcess(m_pProcess->process, &code) != FALSE)
			? std::expected<SExitStatus, std::error_code>{ SExitStatus{ static_cast<uint32_t>(code), {} } }
			: std::expected<SExitStatus, std::error_code>{ std::unexpected{ GetLastSystemError() } };
	}
	else if (waited == WAIT_FAILED)
	{
		result = std::expected<SExitStatus, std::error_code>{ std::unexpected{ GetLastSystemError() } };
	}

	if (result.has_value())
	{
		ReleaseHandles(*m_pProcess);
	}

	m_pProcess->hasEnded = result.has_value();

	return result;
}

//////////////////////////////////////////////////////////////////////////
uint32_t CChildProcess::GetId() const
{
	return (m_pProcess != nullptr) ? static_cast<uint32_t>(m_pProcess->id) : 0u;
}
} // namespace Tge::Process
