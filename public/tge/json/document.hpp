#pragma once

#include <tge/json/node.hpp>
#include <tge/json/parse_error.hpp>
#include <tge/non_copyable.hpp>

#include <cstddef>
#include <expected>
#include <memory>
#include <string_view>
#include <vector>

namespace Tge::Json
{
// The nodes of one JSON text, read or made, and the characters they view. All of them live as long as it does.
class CDocument final : private SNoCopyNoMove
{
public:

	CDocument() = default;
	~CDocument() = default;

	// The text's root. Strict: what RFC 8259 does not allow is refused, malformed UTF-8 and a value nested deeper than MaxDepth among it.
	// An object that states a key twice has both, in their order. The text is copied.
	std::expected<SNode*, SParseError> Parse(std::string_view text);

	SNode& MakeNode(EKind kind);
	SNode& MakeBool(bool value);
	SNode& MakeText(std::string_view text);

	// By the fewest digits that read back as the same number. One that is not finite is none JSON has, and becomes null.
	SNode& MakeNumber(float value);
	SNode& MakeNumber(double value);
	SNode& MakeNumber(int64_t value);
	SNode& MakeNumber(uint64_t value);

	// Appended to the object under a key that outlives the document, as a literal and another node's key do.
	SNode& AddChild(SNode& object, std::string_view key, SNode& child) const;

	// Characters of the document's own, for a view that would not outlive it.
	std::string_view Keep(std::string_view text);

	// Of lists and objects in one another. Each is a call to whoever goes down it, and a web program's stack is 64 KiB; no format of ours has ten.
	static constexpr uint32_t MaxDepth{ 64u };

private:

	char* TakeCharacters(size_t numCharacters);

	std::vector<std::unique_ptr<SNode[]>> m_nodeBlocks{};
	std::vector<std::unique_ptr<char[]>>  m_characterBlocks{};
	size_t                                m_numNodesTaken{ 0u };       // of the last block
	size_t                                m_numNodesInBlock{ 0u };
	size_t                                m_numCharactersTaken{ 0u };  // likewise
	size_t                                m_numCharactersInBlock{ 0u };
};
} // namespace Tge::Json
