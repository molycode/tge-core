#include <tge/json/print.hpp>

#include <tge/json/utf8.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <string_view>
#include <vector>

namespace Tge::Json
{
namespace
{
//////////////////////////////////////////////////////////////////////////
bool HasChildren(SNode const& node)
{
	return (node.kind == EKind::List) || (node.kind == EKind::Object);
}

//////////////////////////////////////////////////////////////////////////
bool Holds(SNode const& node, bool (*isMeant)(SNode const&))
{
	bool holds{ false };

	for (SNode const* pChild{ node.pFirst }; (pChild != nullptr) && !holds; pChild = pChild->pNext)
	{
		holds = isMeant(*pChild);
	}

	return holds;
}

//////////////////////////////////////////////////////////////////////////
// The children in the order they are written in, into room that is used again.
void Order(SNode const& node, bool const isSorted, std::vector<SNode const*>& out)
{
	out.clear();

	for (SNode const* pChild{ node.pFirst }; pChild != nullptr; pChild = pChild->pNext)
	{
		out.emplace_back(pChild);
	}

	if (isSorted && (node.kind == EKind::Object))
	{
		std::ranges::stable_sort(out, {}, &SNode::key);
	}
}

//////////////////////////////////////////////////////////////////////////
void Quote(std::string_view text, std::string& out)
{
	constexpr std::string_view Replacement{ "\xEF\xBF\xBD" };

	out += '"';

	while (!text.empty())
	{
		size_t numPlain{ 0u };

		while ((numPlain < text.size()) && (static_cast<uint8_t>(text[numPlain]) >= 0x20u) && (static_cast<uint8_t>(text[numPlain]) < 0x80u)
		       && (text[numPlain] != '"') && (text[numPlain] != '\\'))
		{
			++numPlain;
		}

		out += text.substr(0u, numPlain);
		text.remove_prefix(numPlain);

		if (!text.empty())
		{
			char const   character{ text.front() };
			size_t const length{ GetCharacterLength(text) };

			if ((character == '"') || (character == '\\'))
			{
				out += '\\';
				out += character;
			}
			else if (character == '\n')
			{
				out += "\\n";
			}
			else if (character == '\t')
			{
				out += "\\t";
			}
			else if (static_cast<uint8_t>(character) < 0x20u)
			{
				std::format_to(std::back_inserter(out), "\\u{:04x}", static_cast<uint32_t>(static_cast<uint8_t>(character)));
			}
			else
			{
				out += (length > 0u) ? text.substr(0u, length) : Replacement;
			}

			text.remove_prefix(std::max(length, size_t{ 1u }));
		}
	}

	out += '"';
}

//////////////////////////////////////////////////////////////////////////
void PrintKey(SNode const& parent, SNode const& child, std::string& out)
{
	if (parent.kind == EKind::Object)
	{
		Quote(child.key, out);
		out += ": ";
	}
}

//////////////////////////////////////////////////////////////////////////
void PrintOnOneLine(SNode const& node, SLayout const& layout, std::string& out)
{
	if (HasChildren(node))
	{
		bool const isObject{ node.kind == EKind::Object };
		bool const isPadded{ (node.pFirst != nullptr) && (isObject || Holds(node, [](SNode const& child) { return child.kind == EKind::Object; })) };

		std::vector<SNode const*> children{};
		Order(node, layout.isSorted, children);

		out += isObject ? '{' : '[';
		out += isPadded ? " " : "";

		for (SNode const* const pChild : children)
		{
			out += (pChild != children.front()) ? ", " : "";
			PrintKey(node, *pChild, out);
			PrintOnOneLine(*pChild, layout, out);
		}

		out += isPadded ? " " : "";
		out += isObject ? '}' : ']';
	}
	else if (node.kind == EKind::Text)
	{
		Quote(node.text, out);
	}
	else if (node.kind == EKind::Number)
	{
		out += node.text;
	}
	else
	{
		out += (node.kind == EKind::Null) ? "null" : (node.isTrue ? "true" : "false");
	}
}

//////////////////////////////////////////////////////////////////////////
// The least columns the node takes on one line: once that is past the most there are, nothing has to be written to know it.
size_t GetLeastColumns(SNode const& node, size_t const most)
{
	size_t columns{ HasChildren(node) ? size_t{ 2u } : node.text.size() };

	for (SNode const* pChild{ node.pFirst }; (pChild != nullptr) && (columns <= most); pChild = pChild->pNext)
	{
		columns += pChild->key.size() + GetLeastColumns(*pChild, most);
	}

	return columns;
}

//////////////////////////////////////////////////////////////////////////
void PrintInLines(SNode const& node, SLayout const& layout, size_t const depth, std::string_view const suffix, std::string& out)
{
	size_t const lineAt{ out.rfind('\n') + 1u };
	size_t const valueAt{ out.size() };
	bool         isSplit{ (node.pFirst != nullptr) && (depth == 0u) };

	if (!isSplit && (node.pFirst != nullptr))
	{
		if (layout.maxColumns == 0u)
		{
			isSplit = (node.kind == EKind::Object) || Holds(node, HasChildren);
		}
		else
		{
			// Every tab of the line stands for several columns.
			size_t const columnsBefore{ (depth * layout.indentColumns) + (valueAt - lineAt) - (depth * layout.indent.size()) + suffix.size() };

			isSplit = (columnsBefore + GetLeastColumns(node, layout.maxColumns)) > layout.maxColumns;

			if (!isSplit)
			{
				PrintOnOneLine(node, layout, out);
				isSplit = (columnsBefore + (out.size() - valueAt)) > layout.maxColumns;
				out.resize(isSplit ? valueAt : out.size());
			}
		}
	}

	if (isSplit)
	{
		bool const isObject{ node.kind == EKind::Object };

		std::vector<SNode const*> children{};
		Order(node, layout.isSorted, children);

		out += isObject ? "{\n" : "[\n";

		for (SNode const* const pChild : children)
		{
			for (size_t level{ 0u }; level <= depth; ++level)
			{
				out += layout.indent;
			}

			PrintKey(node, *pChild, out);
			PrintInLines(*pChild, layout, depth + 1u, (pChild != children.back()) ? "," : "", out);
		}

		for (size_t level{ 0u }; level < depth; ++level)
		{
			out += layout.indent;
		}

		out += isObject ? '}' : ']';
	}
	else if ((node.pFirst == nullptr) || (layout.maxColumns == 0u))
	{
		PrintOnOneLine(node, layout, out);
	}

	out += suffix;
	out += '\n';
}
} // namespace

//////////////////////////////////////////////////////////////////////////
std::string Print(SNode const& root, SLayout const& layout)
{
	std::string text{};

	PrintInLines(root, layout, 0u, "", text);

	return text;
}

//////////////////////////////////////////////////////////////////////////
std::string PrintLine(SNode const& root)
{
	std::string text{};

	PrintOnOneLine(root, SplitLayout, text);

	return text;
}
} // namespace Tge::Json
