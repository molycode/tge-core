# A terrain's ground

`TgeTerrain` holds the ground for whoever draws it and whoever asks how high it is. All read the same samples, so a picture, a ray and a
height never disagree by more than a coarser level's error.

| | |
|---|---|
| `STerrainData`, `STile` | what a file has: a scale, and tiles of 129x129 heights of 16 bits, of any size |
| `CHeightField` | the ground made of it: coarser levels over the tiles, normals, boxes, holes; `FindHeight`, `Raycast` and `Edit` |
| `CTerrainStream` | a ground of which main memory has what its users ask for; `ITerrainSource` says where the rest lies |
| `STerrainIndex`, `SNodeSamples` | what is known of a ground without its samples, and all that one node's samples say |
| `SNode` | a tile, or one made of every second sample of the four beneath it |
| `SPatch` | 32x32 quads of a node: what a renderer culls and draws at once, with the kinds of all the ground under it |
| `SLevelGaps` | how far the finer levels' ground lies over and under a node's, quad by quad |
| `CNodeList` | a field's nodes, in chunks that fields share |
| `SKinds`, `LimitKinds` | which kinds of ground a sample has |
| `SRule`, `STile::painted`, `IsPainted` | for a tool: where a kind lies by itself, and what a hand has laid all the same |
| `IsHole`, `HasGroundAt` | whether a quad is missing, and whether a sample says anything |

## What a file must keep to

`Initialize` refuses the rest and says why.

- **Places are whole tiles from the origin**, so a sample's place is a whole number of steps, and times the spacing the same float in every
  tile and level that has it. No step lies further out than 2^24, up to where a float holds each whole number.
- **One range of heights for all of it.** With one a tile, two would round the samples they share each its own way, and a crack would open.
- **No tile lies over another, and beside each only ones of its own size, half or twice it.** A border of two sizes then takes no more than
  a finer edge that is drawn as its parent's (`SNode::coarserSides`).
- **Samples that two tiles share are the same**, their kinds of ground too, wherever both have a quad at them. A sample that no quad of its tile touches says nothing: it may be
  anything, in each of the tiles that share it.
- At most 131,072 tiles with the coarser levels (`MaxNodes`): 9.7 km a side at half a metre take 30,880, 19 km some 122,000. What is known of each without its samples stays in memory, half a KiB. `CountNodes` says
  beforehand what a rectangle of tiles comes to, its coarser levels and those of them with holes among it.

## Made of it at load

On all cores, and the same bit for bit whatever their number; in a job that is cancelled meanwhile it is refused, as an edit is. 2,000 nodes in 42 ms and 30,880 in 480 (gcc -O3, 32 threads).

- **Coarser levels** up to one of four tiles at most, all of one size. They take every second sample and no mean: a level that melts into the
  next moves each odd vertex to the even one before it, and stands exactly on it at the end.
- **Edges beside a coarser tile are straightened**: a finer tile's odd samples there are put between the ones they share, or the ground had a step.
  Where the finer has a hole at one of those, the coarser's height counts.
- **Normals** by the samples on either side, neighbours' included, before the edges are straightened, or by one side where the other has no ground; under a hole they go on as at its rim, as heights and kinds do. In 8 bits, x and z:
  a step is 2 % of the light under a sun 20 degrees up, and beside 16 bits it did not show on the island's sand under one 10 degrees up, with its normal map or without.
- **A coarser quad is a hole where half of it is, or where one of its corners has no ground.** Where a level has no tile, its quads are holes. So
  every corner that is drawn is a height of the file, and under a hole the ground goes on as high as its rim, for the corners there that melt to a place under it.
- **How far a coarser node lies from the finest ground in it, at most** (`SNode::error`): what its child lies off, and how far the child lies from it, added up. A
  bound and never a mean: a shadow drawn from a coarser level by a mean had dark marks wherever single vertices strayed further. Where one of the two has a hole it says nothing.
- **How far the finer levels' ground lies over and under each quad of a coarser node** (`SNode::pGaps`), by the same sum and never more than from the quad's furthest corner to the furthest sample of the
  finest ground there: a surface drawn coarse is lifted by it out of the shadow of ground it lacks, and a ray's ground lowered under the drawn one. In half steps of 16 bits: what is more is said to be as far as any may be (`GetHalfSteps`).
- **Which kinds of ground each patch has under it** (`SPatch::kinds`), those of the finest samples among them.
- A quad's triangles meet from its most x to its most z, as the renderer's grid has them.

## An edit

A field never changes once it is made. `Edit` makes another of it with some of its tiles replaced, and the two **share every node that stays as it is** (`SharesNode`).

- **It is the field that `Initialize` would make of all the tiles, bit for bit**, so nothing depends on how a ground came about. The new nodes are the tiles, all those over them, a neighbour whose normals at the shared edge go by a changed sample, and a finer tile beside a coarser one that changed.
- **What has changed is a comparison of numbers** (`SNode::edition`, `FindUnshared`), chunk by chunk of 256 nodes, so that it costs little however large the ground is: an edit gives its nodes one that no other ground has, and it goes with the node into whichever field has it; how it is cut into tiles, all fields made of one share (`HasSameTiles`). For whoever draws it, and for an undo step, which is the nodes from before (`GetNodeAt`) and no more. Another thread may go on reading the old one.
- Samples that tiles share have to agree, as at load: whoever changes one at an edge hands in every tile that has it. The tiles stay the ones they are, of the same places and sizes.
- `GetTile` gives a tile as it was before its edge beside a coarser one was straightened, and `GetData` all of them, for a file.
- A change within one tile takes 0.9 ms on 2,000 nodes and 1.1 on 30,880, gcc -O3.

## Ground that is not all there

A field may have nodes without samples (`HasSamples`): it knows their places, bounds and errors, and the finest nodes that do have samples answer for them. **The finer nodes under one are there all four or not at all, and never without the one over them**,
so nothing has to ask for a hole. `FindHeight` and `Raycast` say how far off the finest ground may be (`error`, 0 where it is that): whoever needs it exactly has to ask for it first.

`CTerrainStream` keeps such a field for its users. Each says which families it wants (`Want`), or where it needs the finest ground (`WantFinest`: a body that lies on it, a brush); they are read by jobs, 64 at a time and by turns, and `Update` puts what has come into the next field,
once a frame. What is wanted by nobody stays until its room is needed, 256 MiB unless another is given, and goes the longest unwanted first. What is wanted is there even where that is more.

- **A node made of its samples again is the one it was, bit for bit** (`GetSamples`, `MakeNode`): the normals are worked out, of the heights and one more row round them; the gaps and the kinds of all finer ground have to be kept with it, as they go by ground that is not there.
- **Edited ground stays** (`Take`) for as long as the stream does, saved or taken back too: a history of edits puts single nodes in and out of it, and the ones beside them have to be there for that. An edit needs the ground there round what it changes, up to the coarsest level, and all of the gaps (`isEdited`).
- **What was saved is the source's from then on** (`SetSource`): its nodes keep the editions they have, so nothing is written anew for it, and what was edited since is an edit still.
- **Whatever goes over all of a ground reads the rest of it first** (`ReadMissingGround`), and takes as much memory as the ground is large.
- **A stream that several hold is made by `MakeTerrainStream`**, which ends it with the last of them.
- What cannot be read is told of once, and stays coarser with all that lies under it (`WantsUnreadable`): whoever waits for it goes on without it.
- **Two streams of one file have the same ground**: the file says of each node what it holds (`STerrainIndex::contents`), and the nodes have that for their editions, samples or not.

## Kinds of ground

A sample has two kinds of 32 and the second's share in 63 steps, 16 bits in all; a number for whoever draws it to give a material. A tile that names none is all of kind 0.
A coarser level takes those of its samples, and under a hole they go on as at its rim, like the heights.

**A quad's four corners have three kinds at most**, as many as a pixel is blended of. `LimitKinds` sees to it for a tool that made or painted them, over all tiles at once, or two would
part where they meet: the kind a quad has least of gives way to what its sample has beside it, or else to the one of the quad's that most of the ground is. What a hand has painted gives way last, where no other kind of one or two of its neighbours makes room: a few samples in ten thousand along its edges. A hole's quad
may have more.
`Initialize` does not check it: a quad of more is drawn with three of them. **A coarser level is not held to it either**: its quads span more ground and may have a fourth
between them, which is left out where it is drawn. It happens only where four kinds meet within one such quad.

**A file may say how its kinds came about**, for a tool that edits them: rules, each a kind between two slopes and two heights, the later over the ones before, and a bit a sample that a hand has painted, where no rule changes
anything. The field makes nothing of either: the ground is of the kinds that its tiles have. It keeps the bits, as they are the tiles' own (`GetTile`), and not the rules.

## Rays

`Raycast` goes through the quads one by one and looks for where the ray changes sides of the ground, not for a hit of each triangle: at a seam
two triangles round the same height each its own way, and a ray may pass both. It meets the ground from below as well.

## Cost

A node is 33 KiB of heights, as much of normals, and as much of kinds where it has other than kind 0; one with finer ones, every fourth, has 128 KiB of gaps besides: 2.9 GiB for 30,880 of one kind,
some 10 % more as the heap rounds them up.
