#pragma once

#include <tge/index.hpp>
#include <cstdint>
#include <memory>

namespace Tge::Terrain
{
struct SNode;

// A node and its place in CHeightField::GetNodes.
struct SNodeAt final
{
	uint32_t               index{ InvalidIndex };
	std::shared_ptr<SNode> pNode;
};
} // namespace Tge::Terrain
