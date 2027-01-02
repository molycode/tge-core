# tge-core - Standalone Foundation Library

## Overview
**tge-core** is a standalone C++23 foundation library extracted from Tge (The Game Engine). It provides logging, assertions, memory management (with rpmalloc global new/delete override), threading (job system), math (GLM-based), and I/O utilities. Designed to be shared across multiple projects (Tge, msgr, etc.) as a git submodule.

## Architecture

Design documents in `docs/`: `modular-architecture.md` (the pool's charter), `run-contexts.md`, `web-platform.md`
(the web as a platform: what lives in Core and what in each module), `water.md` (a sea's waves: the formulas as
implemented and where their sources misprint them), `terrain.md` (a terrain's tiles, levels and what a file must keep to), `wind.md` (how the wind blows at a place, and where its numbers come from), `reflection.md` (how a type is described once for files and panels, and the rules every file is read by) and `known-limitations.md` (what is open).

### Namespace Structure
All types live under `Tge::` with feature-based sub-namespaces:
- `Tge::` - Base utilities (SNoCopyNoMove, SColor, FatalError, gLog) and the hash of a name, the same in every build and so fit to save (`HashName`, FNV-1a of 32 or 64 bits)
- `Tge::` - GUIDs: 128 bits that name one thing for good, a kind of thing an alias with a tag of its own so that one kind's is not taken for another's (`SGuid<TTag>`, `ToString`, `FromString`, `IsValid`), drawn at random (`GenerateGuid`, version 4) or derived of a name, the same wherever it is asked (`DeriveGuid`, version 5)
- `Tge::Logging::` - Log system (CLog, CLogSystem, ELogLevel)
- `Tge::Memory::` - Allocators, tracking (CLinearAllocator, CPoolAllocator, etc.)
- `Tge::Math::` - GLM wrappers, transforms, intersections (Vec3, Mat4, STransform, SAABB, SFrustum), and a sine and cosine that are the same on every machine (GetSinCos)
- `Tge::Threading::` - Job system (CJobGroup, CThreadPool, IJob) and an event loop for waiting (CEventLoop)
- `Tge::IO::` - File, path, directory, binary streams (CFile, CPath, CDirectory); user folders, whole-file reads and atomic writes, a file's stamp, folder watches (GetUserFolder, ReadWholeFile, WriteFileAtomically, GetFileStamp, IsBusy, CDirectoryWatch)
- `Tge::Process::` - Child processes for Linux and Windows, started and seen to end, and stopped only where started stoppable (CChildProcess, COutputFile, SProcessSpec, SExitStatus, IsRunnable, GetProgramPath)
- `Tge::Command::` - Console command registration and dispatch, each with its description and usages (IRegistry, IGroup, SCommand, gRegistry)
- `Tge::Events::` - Typed publish/subscribe dispatch (ISystem, gEvents)
- `Tge::Geometry::` - Mesh vocabulary (SVertex, SSkinVertex, SMorphDelta, EPrimitiveTopology)
- `Tge::Material::` - Material vocabulary (SMaterialProperties, STextureTransform, ETextureSlot)
- `Tge::Entity::` - Entity-handle vocabulary (SEntity)
- `Tge::Light::` - Punctual-light vocabulary, and a flame's unsteadiness as a function of time (SLight, SFlicker, GetFlickerMoment)
- `Tge::Probe::` - Probe-adjustment vocabulary (SAdjustmentVolume)
- `Tge::Particles::` - Particle-emitter vocabulary (SEmitter)
- `Tge::Wind::` - The world's wind, one for everything that moves in it: what it is, and how it blows at a place and a time (SWind, CWindClock, SWindMoment, GetVelocity)
- `Tge::Water::` - A sea's waves: what they are made of, their spectrum as a renderer transforms it, and their height at a place without one, at one time or from step to step (SWaves, BuildBand, CWaveField, CWaveMotion)
- `Tge::Terrain::` - A terrain's ground: its tiles as a file has them, the coarser levels made of them, its height at a place and where a ray meets it (STerrainData, CHeightField)
- `Tge::Exposure::` - Exposure-curve vocabulary (CExposureCurve)
- `Tge::Surface::` - Native-window vocabulary (SNativeWindow, EWindowSystem)
- `Tge::UiDraw::` - UI draw-list vocabulary (SUiVertex, SUiDrawCommand, SUiDrawList, SUiDrawData, UiTextureHandle)
- `Tge::Model::` - Model vocabulary: meshes, materials, textures, nodes, skins and animation clips (SModelData, SMeshData, STextureData, SAnimation)
- `Tge::Assets::` - The asset-provider contract, its content roots and the provider's identity (IAssetProvider, gAssetProvider, gSettings, gModuleId, SAssetGuid, SImage)
- `Tge::Reflection::` - What a type says of itself, once and beside it: checked by the compiler, and data at run time (SDescription, SField, GetTypeInfo, AreEqual, FindFault)
- `Tge::Json::` - A JSON text as nodes, read strictly and set in lines (CDocument, SNode, Print)
- `Tge::Serialization::` - Described types from and to files, by one set of rules (SFormat, ReadText, WriteText, LogIssues)
- `Tge::Profiling::` - Profiling markers and the backend hook wiring (CScopedPlotMs, RegisterHooks)

### Include Paths
All public headers use `<tge/...>` prefix:
```cpp
#include <tge/math/types.hpp>
#include <tge/logging/log.hpp>
#include <tge/memory/allocator.hpp>
#include <tge/init.hpp>
```

### CMake Targets
| Target | Type | Dependencies | Description |
|--------|------|-------------|-------------|
| TgeBase | INTERFACE | none | Header-only base utilities |
| TgeLogging | STATIC | TgeBase | Logging system |
| TgeMemory | STATIC | TgeBase, TgeLogging, rpmalloc (with the global allocator) | Memory allocators and tracking |
| TgeMath | STATIC | TgeBase, GLM | Math library |
| TgeThreading | STATIC | TgeBase, TgeMemory | Job system, thread pool and event loop |
| TgeIO | STATIC | TgeBase (shell32 and ole32 on Windows, TgeLogging and IDBFS on the web) | Files, paths, user folders and folder watches; Linux and Windows, and of it the web has `ReadWholeFile`, `WriteFileAtomically`, `GetFileStamp` and `GetUserFolder` |
| TgeProcess | STATIC | TgeBase | Child processes: start them, see them end, and stop one that was started stoppable; Linux and Windows only, outside TgeCore, linked by name |
| TgeCommand | STATIC | TgeBase, TgeMemory, TgeLogging | Command registry: registration + dispatch, no frontend |
| TgeInit | STATIC | TgeBase, TgeMemory, TgeThreading, TgeLogging, TgeCommand, TgeIO | Initialization/termination and the frame tick (`Tge::Update`) |
| TgeProfiling | INTERFACE | TgeBase, TgeMemory, TgeThreading, Tracy (optional) | `TGE_PROFILE_*` markers; no-ops without a Tracy client target |
| TgeModule | STATIC | TgeBase | Module contract: IModule, IModuleId, SDependency, EFramePhase, SRunContext |
| TgeLifecycle | STATIC | TgeModule, TgeLogging, TgeInit, TgeProfiling (TgeIO on the web) | Dependency ordering + phase dispatch (IRuntime) and the frame loop (`RunFrameLoop`, `IApp`); linked by a composition root |
| TgeEventsPublic | STATIC | TgeModule | The event interface, `gEvents` and the module's identity |
| TgeEvents | STATIC | TgeEventsPublic | The dispatcher and the module that drains its queue |
| TgeAssetsPublic | STATIC | TgeModule, TgeModel | The asset-provider contract, `gAssetProvider`, `gSettings` and the identity its provider reports |
| TgeGeometry | INTERFACE | TgeMath | Mesh vocabulary shared by producers (loaders) and consumers (renderers) |
| TgeReflection | STATIC | TgeMath | What a type says of itself: its description, the compiler's checks and the run-time view (`docs/reflection.md`) |
| TgeJson | STATIC | TgeBase | JSON as a tree of nodes; outside TgeCore, linked by name |
| TgeSerialization | STATIC | TgeJson, TgeReflection, TgeLogging | Described types from and to JSON files; outside TgeCore, linked by name |
| TgeMaterial | INTERFACE | TgeMath, TgeReflection | Material vocabulary shared by producers and consumers |
| TgeEntity | INTERFACE | TgeBase | Entity-handle vocabulary shared by a scene and whatever animates it |
| TgeLight | STATIC | TgeMath, TgeReflection | Punctual-light vocabulary shared by producers (loaders) and consumers (renderers), and how a light flickers at a time |
| TgeProbe | INTERFACE | TgeMath, TgeReflection | Probe-adjustment vocabulary shared by producers (loaders, scenes) and consumers (renderers) |
| TgeParticles | INTERFACE | TgeBase, TgeReflection | Particle-emitter vocabulary shared by producers (loaders, scenes) and consumers (renderers) |
| TgeWind | STATIC | TgeMath, TgeReflection | The world's wind and its gusts at a place and a time (`docs/wind.md`), shared by scenes, renderers and whatever else moves in it |
| TgeWater | STATIC | TgeMath, TgeWind, TgeReflection | A sea's waves and their height at a place (`docs/water.md`); outside TgeCore, linked by name |
| TgeTerrain | STATIC | TgeMath, TgeThreading | A terrain's ground, its coarser levels and its height at a place (`docs/terrain.md`); outside TgeCore, linked by name |
| TgeExposure | INTERFACE | TgeMath, TgeReflection | Exposure-curve vocabulary shared by a renderer and whatever serializes it |
| TgeSurface | INTERFACE | TgeBase | Native-window vocabulary shared by a window library and whatever presents to its windows |
| TgeUiDraw | INTERFACE | TgeMath | UI draw-list vocabulary a UI produces and a renderer draws |
| TgeModel | INTERFACE | TgeMath, TgeGeometry, TgeLight, TgeProbe, TgeParticles, TgeMaterial, TgeReflection | Model vocabulary an asset loader produces and a renderer, scene and animation system consume |
| TgeTesting | INTERFACE | TgeBase, TgeLogging, GTest::gtest | Test harness (`CExpectedLogErrors`, `CExpectedLog`); behind `TGE_CORE_TESTING`, own export set |
| TgeCore | INTERFACE | the vocabulary and infrastructure above | Convenience all-in-one; not Lifecycle, the Events or Assets halves, Process, Water, Terrain, Json, Serialization or Testing |

`TgeGeometry`, `TgeMaterial`, `TgeEntity`, `TgeLight`, `TgeProbe`, `TgeParticles`, `TgeExposure`, `TgeSurface`, `TgeUiDraw` and `TgeModel` are engine-domain vocabulary rather than general
infrastructure. They live here because their producers and consumers embed these types **by value**, so they
can never version independently of each other — the property that defines core. Consumers who want only infrastructure should
link the specific libs (`TgeBase`, `TgeLogging`, …) rather than the `TgeCore` umbrella.

`TgeWater` is no vocabulary but lives here for the same reason: a renderer transforms its table on the GPU and a server
asks it for heights, and the two must be one sea. It stays out of the umbrella, since only a world with a sea has a use for it.
`TgeTerrain` likewise: a renderer draws the very samples that an editor's pick, a plant's foot and a game's physics ask for.

`TgeTesting` is off by default and outside `TgeCore` for the same reason `TgeLifecycle` is: only a test binary
links a test harness. It names no module — a suite declares its own log-channel constants beside its tests.
It installs through `TgeCoreTestingTargets`, so `find_package(TgeCore COMPONENTS Testing)` is what asks for it.

`TgeModule` and `TgeLifecycle` are split for the same reason they were two targets in the engine: a module
needs only the contract, while driving modules is the composition root's job. `TgeCore` therefore carries
`TgeModule` and not `TgeLifecycle`. The cost of hosting the contract here is that it versions with core — any
change to `IModule` or `EFramePhase` is a core release every module rebuilds against.

`TgeEventsPublic` and `TgeEvents` split on the same line and are both outside `TgeCore`. Events lives here
rather than in a repository of its own because it depends on nothing but the module contract while nearly
every module depends on it — a subsystem with that shape is core, not a peer. It stays out of the umbrella
because `QueueEmit`'s backlog is drained by a frame phase: a consumer that runs no frame loop must ask for
an event system rather than inherit one whose queue nothing empties.

`TgeAssetsPublic` is the same split without an implementation here: the module that loads assets (tge-asset-loader)
implements `IAssetProvider`, publishes `gAssetProvider` and reports `Assets::gModuleId` as its own identity, so a
consumer declares that id Required and orders after the provider without naming it. It stays out of the umbrella
because linking it states that the app composes a provider, and the edge table is measured from link lines.

**A model says which files it was read from and when each was written** (`SModelData::files`, `stamp`, and an image's
`STextureData::stamp`; 2026-12-11), the missing ones too, and `IAssetProvider::ReloadModel` reads it again where one of
them was written since. A renderer keys what it keeps of a model by path and stamp, so the model before and the one
after are two, drawn side by side until a host puts one in the other's place.

The package also ships `cmake/external.cmake`: `tge_suppress_external_warnings(target)` and
`tge_suppress_external_warnings_in_directory(dir)` give a consumer's vendored dependencies `-w`, whether it vendors
core or finds it as a package.

### Initialization
```cpp
#include <tge/init.hpp>

int main()
{
    Tge::Initialize();  // Memory -> Threading
    // ... application code ...
    Tge::Update();      // Per-frame (dispatches log listeners)
    Tge::Terminate();   // Threading -> Memory
}
```

### Build Defines
- `TGE_DEBUG_ENABLED` - Debug assertions and logging (auto-enabled in Debug builds)
- `TGE_LOGGING_ENABLED` - Logging system (CMake option, default ON)
- `TGE_MEMORY_TRACKING_ENABLED` - Memory tracking (CMake option, default ON)
- `TGE_GLOBAL_ALLOCATOR_ENABLED` - rpmalloc is the heap (CMake option `TGE_ENABLE_GLOBAL_ALLOCATOR`, default ON; OFF leaves rpmalloc out of the build, `TgeCoreHeapBackend` checks which)

### Dependencies
- **GLM** (git submodule) - Math library
- **rpmalloc** (git submodule) - Fast memory allocator (global new/delete override)

## Build
Requires CMake 3.28+ (`cmake --version` to verify).

```bash
cmake --preset linux-gcc_16-debug
cmake --build --preset linux-gcc_16-debug
```

### The web
`docs/web-platform.md` is the design. `web-{debug,release}` build the threadless variant (the default) and
`web-threads-{debug,release}` the threaded one (`TGE_WEB_THREADS`), through `cmake/toolchains/web/emscripten.cmake`,
which chain-loads emsdk's toolchain from `TGE_EMSDK_PATH` (or `EMSDK`); a user preset sets the path.
- **Platform code is a file per platform**, picked in CMake (`posix/`, `windows/`, `linux/`, `web/` beside the shared
  file), never `#ifdef`s in shared code; likewise the thread variants (`thread_support/threads.cpp`, `none.cpp`).
- **Not built for the web yet**: TgeProcess, the event loop and all of TgeIO but `ReadWholeFile`, `CFileReader`, `WriteFileAtomically`,
  `CFileAppender`, `GetFileStamp` and `GetUserFolder` (nothing there uses the rest); rpmalloc never (`TGE_ENABLE_GLOBAL_ALLOCATOR` defaults off there
  and refuses on).
- **JavaScript glue is a library of its target** (`private/io/web/user_folders.js`), named by the target's link options and
  installed beside the package's CMake files. It overrides `IDBFS.queuePersist`, Emscripten's own: an emsdk that
  renames it fails `TgeCoreUserFolders*`.
- **The suites run under Node** (`node <suite>.js`, or ctest through Emscripten's emulator), against a googletest
  built with the same toolchain and thread setting. Threadless: Unit 109 (the six tests that start threads and the four of
  the native frame loop have files of their own), ZeroWorker 3 and IO 21; threaded: Unit 115, Threading 19 (no event loop
  tests), ZeroWorker 3 and IO 21.
- **`tests/frame_loop` and `tests/user_folders` are programs, not suites**: a browser's frames come once `main` has returned,
  so the exit status is the result. The second runs again and again over one store, each run a page load, against an
  IndexedDB of the test's own (Node has none); Firefox was driven by hand on 2026-11-25.

### Tests and benchmarks
Core vendors neither googletest nor Google Benchmark, so both are off by default and whoever supplies a
harness turns them on: `TGE_CORE_BUILD_TESTS` (`tests/` — `TgeCoreUnitTests`, `TgeCoreThreadingTests`, `TgeCoreIOTests`, `TgeCoreProcessTests`) and
`TGE_CORE_BUILD_BENCHMARKS` (`benchmarks/` — `TgeCoreThreadingBenchmarks`, `TgeCoreEventsBenchmarks`). Each
resolves its harness through `if(NOT TARGET …) find_package(…)`, so a consuming tree that already entered one
wins and no second checkout is configured.

A benchmark is an instrument, never a gate — the suites answer whether core is correct, the benchmarks only
tell you what a tuning constant should be. Both benchmark binaries land in `<build-dir>/benchmarks/`.

### The packaging gate

`tests/packaging/verify_package_interface.sh` is this module's own gate, and it configures a COPY of the
module placed OUTSIDE the engine tree — a module still sitting inside its parent resolves an upward `../../`
reach against that parent, so an in-place arm passes while the module is not self-sufficient at all. Needs
`TGE_GCC_PATH` and `TGE_CMAKE` (3.28+), and refuses to run rather than measure a toolchain nobody asked for;
`TGE_CORE_DEPENDENCY_ROOT` says where googletest is checked out, and is only needed while this module has no
superproject to take one from.

- **googletest gets a prefix of its own**, which no sibling gate does. Every consuming step then runs against
  Core's prefix alone, so "no googletest on the path" is a fact about where the consumer looks rather than
  about a prefix something deleted from. Measured, not assumed: a shared prefix with `lib/cmake/GTest`
  removed still satisfies `find_dependency(GTest)` through CMake's `FindGTest` module, so the
  mutilated-prefix control the siblings use would have passed here for free.
- **Steps 5 and 6 are the standing regression for the `COMPONENTS Testing` bug**: a Core installed *with* the
  harness, consumed by someone who never asked for it, on a path with no googletest at all. A Testing block
  that loaded because it is installed rather than because it was requested fails there.
- **Adding a test binary means adding it to step 3's list by name.** A module added `EXCLUDE_FROM_ALL` has
  its test binaries excluded too, and a suite that configures, builds nothing and reports nothing is
  indistinguishable from a passing gate — so the loop names what it expects rather than running what it finds.

## Remote Setup

**GitHub is the primary dev repo. Gitea is a read-only mirror that follows it — never push to Gitea directly.**

The submodule is cloned from Gitea (`.gitmodules` URL), so `origin` lands on Gitea. Ignore `origin` for pushes — always use the `github` remote.

On each new clone or session, add the `github` remote and configure it to dual-push to both destinations:

```bash
git remote add github git@github-molycode:molycode/tge-core.git
git remote set-url --add --push github git@github-molycode:molycode/tge-core.git
git remote set-url --add --push github gitea@git.satoki.org:moly/tge-core.git
```

After this, `git push github main` sends to GitHub first and mirrors to Gitea automatically.

## Coding Standards
Follow global C++ guidelines from `~/.claude/CLAUDE.md` (Tge project conventions).
