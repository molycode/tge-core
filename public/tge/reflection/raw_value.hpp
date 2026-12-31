#pragma once

#include <string>

namespace Tge::Reflection
{
// A value that only its owner knows, held as the JSON it is in the file: a component of a game, in the hands of a tool that does not link the game. On one line and with its
// keys sorted, as Json::PrintLine writes it, so that two that say the same are the same. Empty for none.
struct SRawValue final
{
	std::string text{};

	bool operator==(SRawValue const&) const = default;
};
} // namespace Tge::Reflection
