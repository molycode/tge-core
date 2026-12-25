#include <gtest/gtest.h>

#include <tge/color.hpp>
#include <tge/logging/log.hpp>
#include <tge/logging/log_system.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>

#include <fcntl.h>
#include <unistd.h>

namespace
{
using Tge::Logging::CLog;
using Tge::Logging::ETimestampMode;
using Tge::Logging::GetLogSystem;

constexpr char const* ForceVariable{ "CLICOLOR_FORCE" };
constexpr char Escape{ '\033' };
constexpr int NoFile{ -1 };

// Each test puts a file or a terminal of its own under the program's outputs, so none depends on where the suite's
// own output goes.
class CLogColorTest : public testing::Test
{
protected:

	void SetUp() override
	{
		char const* const pForce{ std::getenv(ForceVariable) };

		if (pForce != nullptr)
		{
			m_savedForce = pForce;
		}

		unsetenv(ForceVariable);

		// Its own per process: two trees' suites run side by side.
		std::error_code error;

		m_folder = std::filesystem::path{ testing::TempDir() } / std::format("tge_log_color_{}", getpid());
		std::filesystem::remove_all(m_folder, error);
		std::filesystem::create_directories(m_folder, error);
		EXPECT_FALSE(error) << "Cannot create " << m_folder << ": " << error.message();
	}

	void TearDown() override
	{
		RestoreOutputs();
		Close(m_terminal);

		if (m_savedForce.has_value())
		{
			setenv(ForceVariable, m_savedForce->c_str(), 1);
		}
		else
		{
			unsetenv(ForceVariable);
		}

		// The tests after this one log to the suite's own outputs again.
		Restart();

		std::error_code error;

		std::filesystem::remove_all(m_folder, error);
	}

	// The log system asks what its outputs are when it starts.
	static void Restart()
	{
		GetLogSystem().Terminate();
		GetLogSystem().Initialize("test", "", "", ETimestampMode::Elapsed);
	}

	std::filesystem::path RedirectToFile(int output, std::string_view name)
	{
		std::filesystem::path const path{ m_folder / name };
		int const file{ open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600) };

		EXPECT_NE(file, NoFile) << "Cannot create " << path;
		Replace(output, file);
		Close(file);

		return path;
	}

	// Both outputs, as a program started in a terminal has them.
	void RedirectToTerminal()
	{
		std::array<char, 64> name{};
		int const terminal{ posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK) };
		bool const isOpen{ terminal != NoFile && grantpt(terminal) == 0 && unlockpt(terminal) == 0
		                   && ptsname_r(terminal, name.data(), name.size()) == 0 };
		int const end{ isOpen ? open(name.data(), O_RDWR | O_NOCTTY) : NoFile };

		EXPECT_NE(end, NoFile) << "Cannot open a pseudo-terminal";
		m_terminal = terminal;
		Replace(STDOUT_FILENO, end);
		Replace(STDERR_FILENO, end);
		Close(end);
	}

	void RestoreOutputs()
	{
		Flush();

		// A write that failed into a test's file must not silence the streams for the rest of the suite.
		std::cout.clear();
		std::cerr.clear();
		std::clearerr(stdout);
		std::clearerr(stderr);

		for (int const output : { STDOUT_FILENO, STDERR_FILENO })
		{
			int& saved{ m_saved[static_cast<size_t>(output)] };

			if (saved != NoFile)
			{
				dup2(saved, output);
				close(saved);
				saved = NoFile;
			}
		}
	}

	static std::string ReadFile(std::filesystem::path const& path)
	{
		std::ifstream const file{ path, std::ios::binary };
		std::ostringstream text;

		text << file.rdbuf();

		return text.str();
	}

	// What the terminal was sent. Its other end is closed by then, so the read ends with what is left and never waits.
	std::string ReadTerminal() const
	{
		std::string text;
		std::array<char, 1024> chunk{};
		ssize_t numRead{ read(m_terminal, chunk.data(), chunk.size()) };

		while (numRead > 0)
		{
			text.append(chunk.data(), static_cast<size_t>(numRead));
			numRead = read(m_terminal, chunk.data(), chunk.size());
		}

		return text;
	}

private:

	static void Flush()
	{
		std::cout.flush();
		std::cerr.flush();
		std::fflush(nullptr);
	}

	static void Close(int file)
	{
		if (file != NoFile)
		{
			close(file);
		}
	}

	void Replace(int output, int replacement)
	{
		int& saved{ m_saved[static_cast<size_t>(output)] };

		Flush();

		if (replacement != NoFile && saved == NoFile)
		{
			saved = dup(output);
			EXPECT_NE(saved, NoFile) << "Cannot keep output " << output;
		}

		// Only with the way back in hand.
		if (replacement != NoFile && saved != NoFile)
		{
			dup2(replacement, output);
		}
	}

	std::filesystem::path      m_folder;
	std::optional<std::string> m_savedForce;
	std::array<int, 3>         m_saved{ NoFile, NoFile, NoFile };
	int                        m_terminal{ NoFile };
};

// A file keeps the sequences as text, between whoever reads it or searches it and what was logged.
// Negative control: Initialize taking every output for a terminal, and both files hold sequences.
TEST_F(CLogColorTest, AFileGetsNoColourSequences)
{
	CLog log{ "test_color_file", Tge::SColor{ 100, 200, 100 } };
	std::filesystem::path const out{ RedirectToFile(STDOUT_FILENO, "out.txt") };
	std::filesystem::path const err{ RedirectToFile(STDERR_FILENO, "err.txt") };

	Restart();
	log.Info("an info");
	log.Warning("a warning");
	log.Error("an error");
	RestoreOutputs();

	std::string const written{ ReadFile(out) };
	std::string const failed{ ReadFile(err) };

	EXPECT_TRUE(written.contains("[test_color_file] an info\n")) << written;
	EXPECT_TRUE(written.ends_with("[WARNING] [test_color_file] a warning\n")) << written;
	EXPECT_TRUE(failed.ends_with("[ERROR] [test_color_file] an error\n")) << failed;
	EXPECT_FALSE(written.contains(Escape)) << written;
	EXPECT_FALSE(failed.contains(Escape)) << failed;
}

// Negative control: Initialize taking stderr for no terminal, and the error arrives without its red.
TEST_F(CLogColorTest, ATerminalGetsColours)
{
	CLog log{ "test_color_terminal", Tge::SColor{ 100, 200, 100 } };

	RedirectToTerminal();
	Restart();
	log.Info("an info");
	log.Warning("a warning");
	log.Error("an error");
	RestoreOutputs();

	std::string const written{ ReadTerminal() };

	EXPECT_TRUE(written.starts_with("\033[38;2;100;200;100m[")) << written;
	EXPECT_TRUE(written.contains("[test_color_terminal] an info\033[0m")) << written;
	EXPECT_TRUE(written.contains("\033[33m[")) << written;
	EXPECT_TRUE(written.contains("[WARNING] [test_color_terminal] a warning\033[0m")) << written;
	EXPECT_TRUE(written.contains("\033[31m[")) << written;
	EXPECT_TRUE(written.contains("[ERROR] [test_color_terminal] an error\033[0m")) << written;
}

// `2>errors.txt` on a terminal: the two outputs go to different places as soon as one is redirected.
// Negative control: stderr answered by what stdout is, and the file holds the red sequence.
TEST_F(CLogColorTest, EachOutputIsAskedForItself)
{
	CLog log{ "test_color_each" };

	RedirectToTerminal();
	std::filesystem::path const err{ RedirectToFile(STDERR_FILENO, "err.txt") };

	Restart();
	log.Error("an error");
	RestoreOutputs();

	std::string const failed{ ReadFile(err) };

	EXPECT_TRUE(failed.ends_with("[ERROR] [test_color_each] an error\n")) << failed;
	EXPECT_FALSE(failed.contains(Escape)) << failed;
}

// An IDE's output pane shows colours and is a pipe: the variable is how its user asks for them.
TEST_F(CLogColorTest, ForcedColoursReachAFile)
{
	CLog log{ "test_color_forced" };
	std::filesystem::path const out{ RedirectToFile(STDOUT_FILENO, "out.txt") };

	setenv(ForceVariable, "1", 1);
	Restart();
	log.Warning("a warning");
	RestoreOutputs();

	std::string const written{ ReadFile(out) };

	EXPECT_TRUE(written.starts_with("\033[33m[")) << written;
	EXPECT_TRUE(written.ends_with("[WARNING] [test_color_forced] a warning\033[0m\n")) << written;
}

// 0 is how the tools that read the variable are told not to force.
TEST_F(CLogColorTest, AForceOfZeroForcesNothing)
{
	CLog log{ "test_color_zero" };
	std::filesystem::path const out{ RedirectToFile(STDOUT_FILENO, "out.txt") };

	setenv(ForceVariable, "0", 1);
	Restart();
	log.Warning("a warning");
	RestoreOutputs();

	std::string const written{ ReadFile(out) };

	EXPECT_TRUE(written.ends_with("[WARNING] [test_color_zero] a warning\n")) << written;
	EXPECT_FALSE(written.contains(Escape)) << written;
}
} // namespace
