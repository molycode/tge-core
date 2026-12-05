#pragma once

#include <tge/guid.hpp>

namespace Tge::Assets
{
struct SAssetGuidTag;

// Stable identity for an asset, decoupled from its file path so it survives moves and renames. Generated once
// (RFC-4122 v4 random) on first import and persisted in a sidecar .meta file.
using SAssetGuid = SGuid<SAssetGuidTag>;

using Tge::FromString;
using Tge::IsValid;
using Tge::ToString;
} // namespace Tge::Assets
