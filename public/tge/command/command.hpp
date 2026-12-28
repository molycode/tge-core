#pragma once

#include <functional>
#include <string>
#include <vector>

namespace Tge::Command
{
using Callback = std::function<void(std::vector<std::string> const& arguments)>;

struct SCommand final
{
	Callback callback;

	// What it does, in a line. Empty where nobody said.
	std::string description;

	// What may follow its name, one entry for each way to call it: "<on|off>", "focus <metres>", with a note in
	// parentheses where one needs it. Empty for one that takes nothing, or where nobody said.
	std::vector<std::string> usages;
};
} // namespace Tge::Command
