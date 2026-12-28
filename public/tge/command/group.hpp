#pragma once

#include <tge/command/command.hpp>
#include <tge/color.hpp>
#include <tge/non_copyable.hpp>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace Tge::Command
{
// A named, coloured set of commands. A subsystem owns one and registers its verbs into it; the frontend that
// renders the registry reads the name and colour to group them.
class IGroup : public SNoCopyNoMove
{
public:

	virtual void RegisterCommand(std::string_view name, Callback callback) = 0;

	// With what a frontend shows of it, as SCommand has them.
	virtual void RegisterCommand(std::string_view name, std::string_view description, std::vector<std::string> usages, Callback callback) = 0;

	virtual std::string const& GetName() const = 0;
	virtual SColor const& GetColor() const = 0;
	virtual std::map<std::string, SCommand> const& GetCommands() const = 0;

protected:

	~IGroup() = default;
};
} // namespace Tge::Command
