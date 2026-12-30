# A terrain's ground

`TgeTerrain` holds the ground for whoever draws it and whoever asks how high it is. All read the same samples, so a picture, a ray and a
height never disagree by more than a coarser level's error.

| | |
|---|---|
| `STerrainData`, `STile` | what a file has: a scale, and tiles of 129x129 heights of 16 bits, of any size |
| `CHeightField` | the ground made of it: coarser levels over the tiles, normals, boxes, holes; `GetHeight` and `Raycast` |
| `SNode` | a tile, or one made of every second sample of the four beneath it |
| `SPatch` | 32x32 quads of a node: what a renderer culls and draws at once |

## What a file must keep to

`Initialize` refuses the rest and says why.

- **Places are whole tiles from the origin**, so a sample's place is a whole number of steps, and times the spacing the same float in every
  tile and level that has it. No step lies further out than 2^24, up to where a float holds each whole number.
- **One range of heights for all of it.** With one a tile, two would round the samples they share each its own way, and a crack would open.
- **No tile lies over another, and beside each only ones of its own size, half or twice it.** A border of two sizes then takes no more than
  a finer edge that is drawn as its parent's (`SNode::coarserSides`).
- **Samples that two tiles share are the same**, wherever both have a quad at them. A sample that no quad of its tile touches says nothing: it may be
  anything, in each of the tiles that share it.
- At most 2048 tiles with the coarser levels, the layers of a texture array: 4 km at a metre take 1364.

## Made of it at load

- **Coarser levels** up to one of four tiles at most, all of one size. They take every second sample and no mean: a level that melts into the
  next moves each odd vertex to the even one before it, and stands exactly on it at the end.
- **Edges beside a coarser tile are straightened**: a finer tile's odd samples there are put between the ones they share, or the ground had a step.
  Where the finer has a hole at one of those, the coarser's height counts.
- **Normals** by the samples on either side, neighbours' included, before the edges are straightened, or by one side where the other has no ground. In 8 bits, x and z:
  a step is 2 % of the light under a sun 20 degrees up, and beside 16 bits it did not show on the island's sand under one 10 degrees up, with its normal map or without.
- **A coarser quad is a hole where half of it is, or where one of its corners has no ground.** Where a level has no tile, its quads are holes. So
  every corner that is drawn is a height of the file, and under a hole the ground goes on as high as its rim, for the corners there that melt to a place under it.
- **How far a coarser node lies from the finest ground in it, at most** (`SNode::error`): what its child lies off, and how far the child lies from it, added up. A
  bound and never a mean: a shadow drawn from a coarser level by a mean had dark marks wherever single vertices strayed further. Where one of the two has a hole it says nothing.
- A quad's triangles meet from its most x to its most z, as the renderer's grid has them.

## Rays

`Raycast` goes through the quads one by one and looks for where the ray changes sides of the ground, not for a hit of each triangle: at a seam
two triangles round the same height each its own way, and a ray may pass both. It meets the ground from below as well.

## Cost

A node is 33 KiB of heights and as much of normals.
