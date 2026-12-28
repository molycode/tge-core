#pragma once

#include <tge/config.hpp>

#include <tge/logging/log_message.hpp>
#include <tge/non_copyable.hpp>
#include <atomic>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace Tge
{
namespace Logging
{
class CLog;

enum class EHistory
{
	Skip,
	Flush
};

class CLogSystem final : private SNoCopyNoMove
{
public:

	CLogSystem() = default;
	~CLogSystem() = default;

	void Initialize(std::string_view prefix = "tge", std::string_view logsDir = "logs", std::string_view configDir = "configs", ETimestampMode timestampMode = ETimestampMode::Elapsed);
	void Terminate();
	bool IsInitialized() const;
	ETimestampMode GetTimestampMode() const;

	// The file that is being written; empty while there is none.
	std::filesystem::path GetLogFilePath() const;

	uint64_t Register(std::string_view name);

	bool SetLogLevel(std::string_view channelName, ELogLevel level);
	void SetAllLogLevels(ELogLevel level);
	ELogLevel GetLogLevel(std::string_view channelName) const;

	void SetEnabledTargets(ETarget targets);
	ETarget GetEnabledTargets() const;

	// Decided once, in Initialize: the output is a terminal, or CLICOLOR_FORCE asks for colours.
	bool IsStdoutColored() const;
	bool IsStderrColored() const;

	std::vector<std::string_view> GetChannelNames() const;

	std::string_view GetChannelNameById(uint64_t channelId) const;

	void RegisterListener(void* key, LogMessageCallback callback, EMessageFormat format = EMessageFormat::Formatted, EHistory history = EHistory::Skip);
	void UnregisterListener(void* key);

	void DispatchListeners();

private:

#ifdef TGE_LOGGING_ENABLED
	bool                  m_initialized{ false };
	bool                  m_isStdoutColored{ false };
	bool                  m_isStderrColored{ false };
	ETimestampMode        m_timestampMode{ ETimestampMode::Elapsed };
	std::atomic<ETarget>  m_enabledTargets{ ETarget::All };
	std::filesystem::path m_logFilePath;
#endif // TGE_LOGGING_ENABLED
};

CLogSystem& GetLogSystem();
} // namespace Logging
} // namespace Tge
