#pragma once

#include <tge/assets/asset_guid.hpp>
#include <tge/assets/image.hpp>
#include <tge/model/model_data.hpp>
#include <tge/non_copyable.hpp>
#include <expected>
#include <memory>
#include <string>
#include <string_view>

namespace Tge
{
namespace Terrain
{
class CTerrainStream;
} // namespace Terrain

namespace Assets
{
// Callable from any thread: a scene loads models from its spawn jobs.
class IAssetProvider : public SNoCopyNoMove
{
public:

	// Shared while any copy lives, then evicted. Non-const because a renderer moves the pixels out during upload.
	virtual std::shared_ptr<Model::SModelData> LoadModel(std::string_view filePath) = 0;

	// The model as its files are now: what LoadModel hands out where none of them was written since it was read, else one
	// read anew, which LoadModel hands out from then on. Why not, with nothing changed, where a file it was read from
	// cannot be read now.
	virtual std::expected<std::shared_ptr<Model::SModelData>, std::string> ReloadModel(std::string_view filePath) = 0;

	// Writes the asset's sidecar .meta the first time it is asked.
	virtual SAssetGuid GetAssetGuid(std::string_view filePath) = 0;

	// Empty when the GUID names no known asset.
	virtual std::string ResolveAssetPath(SAssetGuid const& guid) const = 0;

	// Decoded on the calling thread and not cached: an image is read once by whoever uploads it.
	virtual std::expected<SImage, EImageError> LoadImage(std::string_view filePath) = 0;

	// Its coarsest level read on the calling thread, the rest as its users want it, and not cached: a scene has one. Whoever asks is its owner. Why not, where the file holds no ground.
	virtual std::expected<std::shared_ptr<Terrain::CTerrainStream>, std::string> OpenTerrain(std::string_view filePath)
	{
		return std::unexpected{ "this provider reads no terrain" };
	}

protected:

	~IAssetProvider() = default;
};

// Null outside the provider's lifetime: a module that calls it declares gModuleId Required.
extern IAssetProvider* gAssetProvider;
} // namespace Assets
} // namespace Tge
