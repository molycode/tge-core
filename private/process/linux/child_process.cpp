#include <tge/process/child_process.hpp>
#include "process/native_output_file.hpp"
#include <tge/assert.hpp>
#include <tge/process/output_file.hpp>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <format>
#include <spawn.h>
#include <string>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace Tge::Process
{
struct SNativeChildProcess final
{
	pid_t pid{ 0 };
	bool isStoppable{ false };
	bool hasEnded{ false };
};

namespace
{
constexpr char const* DevNull{ "/dev/null" };
constexpr int FirstUnusedDescriptor{ STDERR_FILENO + 1 };

//////////////////////////////////////////////////////////////////////////
std::error_code GetLastSystemError()
{
	return std::error_code{ errno, std::system_category() };
}

//////////////////////////////////////////////////////////////////////////
std::string GetSignalName(int signal)
{
	char const* const pName{ ::sigabbrev_np(signal) };

	return (pName != nullptr) ? std::format("SIG{}", pName) : std::format("signal {}", signal);
}

//////////////////////////////////////////////////////////////////////////
std::error_code Spawn(SNativeChildProcess& child, SProcessSpec const& spec, int output)
{
	std::string const program{ spec.program.string() };
	std::vector<char*> argv{};
	posix_spawn_file_actions_t actions{};
	posix_spawnattr_t attributes{};
	sigset_t noSignals{};
	sigset_t allSignals{};

	argv.emplace_back(const_cast<char*>(program.c_str()));

	for (std::string const& argument : spec.arguments)
	{
		argv.emplace_back(const_cast<char*>(argument.c_str()));
	}

	argv.emplace_back(nullptr);
	sigemptyset(&noSignals);
	sigfillset(&allSignals);

	int error{ posix_spawn_file_actions_init(&actions) };
	bool const hasActions{ error == 0 };

	if (hasActions)
	{
		error = posix_spawnattr_init(&attributes);
	}

	bool const hasAttributes{ hasActions && error == 0 };

	if (hasAttributes)
	{
		auto const apply{ [&error](int code)
		{
			error = (error == 0) ? code : error;
		} };

		// Output first: with the caller's stdin closed the output can be descriptor 0, which opening stdin replaces.
		if (output >= 0)
		{
			apply(posix_spawn_file_actions_adddup2(&actions, output, STDOUT_FILENO));
		}
		else
		{
			apply(posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, DevNull, O_WRONLY, 0));
		}

		apply(posix_spawn_file_actions_adddup2(&actions, STDOUT_FILENO, STDERR_FILENO));
		apply(posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, DevNull, O_RDONLY, 0));

		if (!spec.workingDir.empty())
		{
			apply(posix_spawn_file_actions_addchdir_np(&actions, spec.workingDir.c_str()));
		}

		apply(posix_spawn_file_actions_addclosefrom_np(&actions, FirstUnusedDescriptor));
		apply(posix_spawnattr_setflags(&attributes, static_cast<short>(POSIX_SPAWN_SETSID | POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF)));
		apply(posix_spawnattr_setsigmask(&attributes, &noSignals));
		// Ignored signals are inherited, and callers do ignore SIGPIPE; an ignored SIGCHLD would break a child's waits.
		apply(posix_spawnattr_setsigdefault(&attributes, &allSignals));

		if (error == 0)
		{
			error = program.contains('/')
				? posix_spawn(&child.pid, program.c_str(), &actions, &attributes, argv.data(), environ)
				: posix_spawnp(&child.pid, program.c_str(), &actions, &attributes, argv.data(), environ);
		}
	}

	if (hasAttributes)
	{
		posix_spawnattr_destroy(&attributes);
	}

	if (hasActions)
	{
		posix_spawn_file_actions_destroy(&actions);
	}

	return std::error_code{ error, std::system_category() };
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
	std::error_code const error{ Spawn(*pProcess, spec, (spec.pOutput != nullptr) ? spec.pOutput->m_pFile->descriptor : -1) };

	if (error == std::error_code{})
	{
		pProcess->isStoppable = spec.isStoppable;
		m_pProcess = std::move(pProcess);
	}

	return (error == std::error_code{}) ? std::expected<void, std::error_code>{} : std::unexpected{ error };
}

//////////////////////////////////////////////////////////////////////////
// A child still running keeps running, and stays a zombie once it ends, until the caller does.
void CChildProcess::Terminate()
{
	m_pProcess.reset();
}

//////////////////////////////////////////////////////////////////////////
// The child leads a session of its own, so its id is its process group's as well: what it started and left in that
// group is asked with it. Asked and not waited for: the child may take its time, or see to its own first.
std::expected<void, std::error_code> CChildProcess::Stop()
{
	TGE_ASSERT(m_pProcess != nullptr && !m_pProcess->hasEnded, "No running child to stop");
	TGE_ASSERT(m_pProcess->isStoppable, "Child was not started stoppable");

	return (::kill(-m_pProcess->pid, SIGTERM) == 0) ? std::expected<void, std::error_code>{} : std::unexpected{ GetLastSystemError() };
}

//////////////////////////////////////////////////////////////////////////
std::optional<std::expected<SExitStatus, std::error_code>> CChildProcess::TryGetExit()
{
	TGE_ASSERT(m_pProcess != nullptr && !m_pProcess->hasEnded, "No running child to ask");

	std::optional<std::expected<SExitStatus, std::error_code>> result{};

	// This pid alone: waitpid(-1) would reap children that other code in the process is waiting for.
	int status{ 0 };
	pid_t waited{ ::waitpid(m_pProcess->pid, &status, WNOHANG) };

	while (waited < 0 && errno == EINTR)
	{
		waited = ::waitpid(m_pProcess->pid, &status, WNOHANG);
	}

	if (waited == m_pProcess->pid)
	{
		SExitStatus exit{};

		if (WIFEXITED(status))
		{
			exit.code = static_cast<uint32_t>(WEXITSTATUS(status));
		}
		else if (WIFSIGNALED(status))
		{
			exit.signal = GetSignalName(WTERMSIG(status));
		}

		result = std::expected<SExitStatus, std::error_code>{ std::move(exit) };
	}
	else if (waited < 0)
	{
		result = std::expected<SExitStatus, std::error_code>{ std::unexpected{ GetLastSystemError() } };
	}

	m_pProcess->hasEnded = result.has_value();

	return result;
}

//////////////////////////////////////////////////////////////////////////
uint32_t CChildProcess::GetId() const
{
	return (m_pProcess != nullptr) ? static_cast<uint32_t>(m_pProcess->pid) : 0u;
}
} // namespace Tge::Process
