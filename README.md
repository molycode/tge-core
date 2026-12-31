# tge-core

A standalone C++23 foundation library providing logging, assertions, memory management, threading, math, and I/O utilities. Designed for use as a git submodule across multiple projects.

## Requirements

- C++23 compiler (GCC 15+ or Clang 22+)
- CMake 3.28+
- Ninja (recommended)

## Dependencies

Both are included as git submodules and require no separate installation:

- **[GLM](https://github.com/g-truc/glm)** — math types and operations
- **[rpmalloc](https://github.com/mjansson/rpmalloc)** — high-performance memory allocator (replaces global `new`/`delete`; `TGE_ENABLE_GLOBAL_ALLOCATOR=OFF` builds without it)

## Adding to Your Project

```bash
git submodule add https://github.com/molycode/tge-core external/tge-core
git submodule update --init --recursive
```

In your `CMakeLists.txt`:

```cmake
add_subdirectory(external/tge-core)
target_link_libraries(MyApp PRIVATE TgeCore)
```

Use individual targets instead of `TgeCore` if you only need specific modules:

| Target | Description |
|--------|-------------|
| `TgeBase` | Header-only base utilities (assertions, color, non-copyable traits) |
| `TgeLogging` | Logging system |
| `TgeMemory` | Memory allocators and tracking |
| `TgeMath` | Math library (GLM-based) |
| `TgeThreading` | Job system, thread pool and event loop |
| `TgeIO` | Files, paths, user folders and folder watches |
| `TgeInit` | Initialization/termination orchestration |
| `TgeCore` | Convenience target linking all of the above |
| `TgeProcess` | Child processes for Linux and Windows: start them, see them end; outside `TgeCore`, linked by name |
| `TgeWater` | A sea's waves under a wind, and how high they stand at a place; outside `TgeCore`, linked by name |
| `TgeTerrain` | A terrain's ground: its tiles, their coarser levels, its height at a place and where a ray meets it; outside `TgeCore`, linked by name |

### Build Options

| Option | Default | Description |
|--------|---------|-------------|
| `TGE_ENABLE_LOGGING` | `ON` | Enable the logging system (`TGE_LOGGING_ENABLED`) |
| `TGE_ENABLE_MEMORY_TRACKING` | `ON` | Enable per-category allocation tracking (`TGE_MEMORY_TRACKING_ENABLED`) |

Debug builds automatically define `TGE_DEBUG_ENABLED`, which enables assertions and debug checks.

## Initialization

All public headers use the `<tge/...>` include prefix.

```cpp
#include <tge/init/init.hpp>

int main()
{
    Tge::Initialize();      // Initializes memory → threading → IO

    // Per-frame update (dispatches log listener callbacks)
    while (running)
    {
        Tge::Update();
        // ...
    }

    Tge::Terminate();       // Shuts down in reverse order
    return 0;
}
```

`Initialize()` accepts an optional thread count. It defaults to `Threading::AutoThreadCount`, which sizes
the pool from hardware concurrency; any other value is taken literally, and `0` asks for no worker threads
at all. An app started through `gRuntime` chooses it with `SRunContext::numWorkerThreads`. A pool with no
workers is a supported state rather than a broken one, and the threadless build of the web uses it:
`ParallelFor` takes its serial branch, a job group's `Wait()` runs the group's own jobs on the calling thread,
and `Tge::Update()` runs the rest of the queue on the main thread, up to a few milliseconds a frame and at least
one job, so a group that is only polled completes too. Terminating runs whatever is still queued.

---

## Modules

### Base Utilities

#### Assertions — `<tge/assert.hpp>`

```cpp
TGE_ASSERT(condition, "message")   // Checked in debug builds only
TGE_VERIFY(condition, "message")   // Checked in debug builds; the condition still runs in release
TGE_FATAL("message")               // Always triggers — logs and aborts
TGE_UNREACHABLE("message")         // Marks unreachable code paths
```

#### Non-copyable Traits — `<tge/non_copyable.hpp>`

Inherit to suppress copy and/or move operations with zero overhead (Empty Base Optimization):

```cpp
struct SNoCopy;        // Deletes copy ctor/assign, keeps move
struct SNoMove;        // Deletes move ctor/assign, keeps copy
struct SNoCopyNoMove;  // Deletes both copy and move
```

#### Color — `<tge/color.hpp>`

```cpp
Tge::SColor    color(255, 128, 0);         // 8-bit RGBA
Tge::SColorHDR hdr(1.0f, 0.5f, 0.0f);    // Float RGBA
```

#### Object Pool — `<tge/object_pool.hpp>`

Fixed-capacity, O(1) allocate and free, thread-safe:

```cpp
Tge::CObjectPool<MyObject, 128> pool;

MyObject* obj = pool.Allocate(arg1, arg2);  // Placement-new into pre-allocated slot
pool.Free(obj);                              // Explicit destructor + slot returned to pool

size_t used = pool.GetNumUsed();
size_t free = pool.GetNumFree();
```

The pool is non-copyable and non-movable. If no slots are available, `Allocate()` asserts.

---

### Logging — `Tge::Logging::`

#### Creating a logger — `<tge/logging/log.hpp>`

```cpp
#include <tge/logging/log.hpp>

// Typically declared as a file-scope or namespace-scope global
Tge::Logging::CLog gLog("MySystem", Tge::SColor(100, 200, 100));

gLog.Info("Server started on port {}", port);
gLog.Warning("Low memory: {} MiB remaining", remaining);
gLog.Error("Failed to open file: {}", path);
```

All methods accept `std::format`-style arguments. An optional `ETarget` parameter controls where output goes:

```cpp
gLog.Info(Tge::Logging::ETarget::Terminal, "Terminal only");
gLog.Error(Tge::Logging::ETarget::File,    "File only");
gLog.Warning(Tge::Logging::ETarget::All,   "Everywhere (default)");
```

`ETarget` is a bitflag: `Terminal`, `File`, `Console` (application listener), `All`, `None`.

The log system writes to `logs/tge_YYYY-MM-DD_HH-MM-SS.log` when initialized, and `GetLogFilePath()` names that file. On
Windows, `Initialize` switches the console's output to UTF-8 with ANSI colours, and `Terminate` gives the console back as
it found it.

A warning's yellow, an error's red and a channel's own colour go only to an output that is a terminal: `Initialize` asks
once for stdout and once for stderr, and a file or a pipe gets plain lines. An output that shows colours without being a
terminal, such as an IDE's output pane, gets them with `CLICOLOR_FORCE` set to a value other than `0` in the program's
environment; an empty one asks for nothing. What is logged before `Initialize` is plain. A web build colours all it writes: Emscripten reports both
outputs as terminals whatever they are.

#### Log levels — `<tge/logging/log_level.hpp>`

`ELogLevel` is a bitflag: `Error`, `Warning`, `Info`, `All`, `None`. Per-channel levels can be controlled at runtime:

```cpp
Tge::Logging::GetLogSystem().SetLogLevel("MySystem", Tge::Logging::ELogLevel::Error);
Tge::Logging::GetLogSystem().SetAllLogLevels(Tge::Logging::ELogLevel::All);
```

A config file at `configs/logging.cfg` is loaded on `Initialize()`:

```ini
# configs/logging.cfg
default   = a          # All channels: all levels (e=error, w=warning, i=info, a=all, n=none)
MySystem  = ew         # MySystem: errors and warnings only
```

#### Listening to log output — `<tge/logging/log.hpp>`

Register a callback on a specific `CLog` instance to receive only that channel's messages:

```cpp
gMyLog.RegisterListener(this, [](Tge::Logging::SLogMessage const& msg)
{
    // msg.channelName  — std::string_view (use .data() not .c_str())
    // msg.message      — std::string
    // msg.level, msg.elapsedMs, msg.formattedTimestamp, etc.
});

// Replay buffered messages to a newly registered listener
gMyLog.FlushTo(this);

// On teardown
gMyLog.UnregisterListener(this);
```

Callbacks are dispatched from `Tge::Update()` — they are **not** called synchronously inside `Write()`. Only messages targeting `ETarget::Console` (or `ETarget::All`) reach listeners; `ETarget::Terminal` and `ETarget::File` messages are written immediately and never buffered.

If you are not using `Tge::Update()`, call `DispatchListeners()` manually each frame:

```cpp
Tge::Logging::GetLogSystem().DispatchListeners();
```

#### Pre-declared loggers — `<tge/logging/loggers.hpp>`

A global `gLog` instance is available for quick use without declaring your own:

```cpp
#include <tge/logging/loggers.hpp>

Tge::gLog.Info("Application version {}", version);
```

---

### Memory — `Tge::Memory::`

tge-core replaces the global `operator new`/`delete` with rpmalloc. `TGE_ENABLE_GLOBAL_ALLOCATOR=OFF` leaves rpmalloc out of the build and keeps the C runtime's heap, which is what sanitizers, valgrind and the web need. When `TGE_MEMORY_TRACKING_ENABLED` is defined, every allocation is tagged with a category for tracking.

#### Giving memory back — `<tge/memory/trim.hpp>`

A heap keeps what it frees for its next allocations, and what another thread frees into it waits until it allocates
again. `Tge::Memory::Trim()`, called after a peak such as a load's end, returns to the system what the calling
thread's heap, the heaps of the workers waiting for work and the C runtime's heap hold free. A pool worker leaves its
heap idle while it waits, so another thread's trim can reap it. A worker busy at the time keeps its own until the next.
After a large load that takes tens of milliseconds, so a frame's thread gives back its own heap with `TrimThread()` and
leaves `Trim()` to a job.

#### Allocator interface — `<tge/memory/allocator.hpp>`

```cpp
class IAllocator
{
    virtual void* Allocate(size_t size, size_t alignment) = 0;
    virtual void  Deallocate(void* ptr) = 0;

    virtual std::string_view GetName() const = 0;
    virtual size_t GetTotalAllocated() const = 0;
    virtual size_t GetCurrentUsage() const = 0;
    virtual size_t GetNumAllocations() const = 0;
};
```

`IAllocator` has a protected destructor — it is not intended to be deleted through the interface.

#### Provided allocators

| Header | Class | Description |
|--------|-------|-------------|
| `<tge/memory/linear_allocator.hpp>` | `CLinearAllocator` | Bump allocator, no individual frees, released together by `Reset()` |
| `<tge/memory/stack_allocator.hpp>` | `CStackAllocator` | LIFO — deallocations must reverse allocation order |
| `<tge/memory/pool_allocator.hpp>` | `CPoolAllocator` | Fixed-size blocks, fast alloc/free |
| `<tge/memory/free_list_allocator.hpp>` | `CFreeListAllocator` | Variable-size, first-fit strategy |

All concrete allocators inherit from `CTrackedAllocator` (`<tge/memory/tracked_allocator.hpp>`), which provides the atomic stat counters.

#### Using allocators with STL containers — `<tge/memory/std_allocator.hpp>`

```cpp
#include <tge/memory/std_allocator.hpp>
#include <tge/memory/linear_allocator.hpp>
#include <vector>

Tge::Memory::CLinearAllocator frameAllocator(1024 * 1024);

using FrameAlloc = Tge::Memory::CStdAllocator<int>;
std::vector<int, FrameAlloc> perFrameData(FrameAlloc(&frameAllocator));
```

#### Memory tracking — `<tge/memory/tracking.hpp>`

Two built-in categories exist (`Category::Global` for global new/delete, `Category::Other` for allocators). Register project-specific categories at startup:

```cpp
#include <tge/memory/tracking.hpp>

// Register once at application startup (name must have static lifetime)
Tge::Memory::CategoryId const catEnemies = Tge::Memory::RegisterCategory("Enemies");
Tge::Memory::CategoryId const catUI      = Tge::Memory::RegisterCategory("UI");

// Query stats at any time
Tge::Memory::SStats stats = Tge::Memory::GetStats(catEnemies);
size_t current = stats.GetCurrentUsage();

// Query category metadata
size_t           numCats = Tge::Memory::GetNumCategories();
std::string_view name    = Tge::Memory::GetCategoryName(catEnemies);

// Global totals across all categories
size_t totalAllocated   = Tge::Memory::GetTotalAllocated();
size_t totalDeallocated = Tge::Memory::GetTotalDeallocated();
size_t currentUsage     = Tge::Memory::GetCurrentUsage();
size_t numAllocations   = Tge::Memory::GetNumAllocations();

// Print all categories to the log
Tge::Memory::PrintStats();

// Reset all counters (e.g. between test runs)
Tge::Memory::Reset();
```

#### Scoped category context — `<tge/memory/category_context.hpp>`

Tag a block of allocations with a category (thread-local, zero-overhead when tracking is disabled):

```cpp
#include <tge/memory/category_context.hpp>

{
    Tge::Memory::CScopedCategory scope(catEnemies);
    // All global new/delete calls in this scope are attributed to catEnemies
    auto* enemy = new CEnemyAI();
}
```

---

### Math — `Tge::Math::`

#### Type aliases — `<tge/math/types.hpp>`

```cpp
Tge::Math::Vec2, Vec3, Vec4     // glm::vec2/3/4
Tge::Math::Mat2, Mat3, Mat4     // glm::mat2/3/4
Tge::Math::Quat                 // glm::quat
Tge::Math::IVec2, IVec3, IVec4  // Integer vectors
Tge::Math::UVec2, UVec3, UVec4  // Unsigned integer vectors
Tge::Math::DVec2, DVec3, DVec4  // Double precision vectors
```

Include `<tge/math/glm_include.hpp>` if you need direct GLM access. It configures GLM with radians, depth [0,1], and experimental extensions enabled.

#### Constants — `<tge/math/constants.hpp>`

```cpp
Tge::Math::Pi, TwoPi, HalfPi
Tge::Math::Epsilon, Infinity
Tge::Math::DegToRad, RadToDeg

Tge::Math::Vec3Zero, Vec3One
Tge::Math::Vec3Up, Vec3Down, Vec3Forward, Vec3Back, Vec3Right, Vec3Left
Tge::Math::Vec3UnitX, Vec3UnitY, Vec3UnitZ

Tge::Math::IdentityMat4, IdentityMat3, IdentityQuat
```

#### Functions — `<tge/math/functions.hpp>`

```cpp
Tge::Math::Clamp(value, min, max)
Tge::Math::Lerp(a, b, t)
Tge::Math::Normalize(v)
Tge::Math::Dot(a, b)
Tge::Math::Cross(a, b)
Tge::Math::Distance(a, b)
Tge::Math::Length(v)
Tge::Math::Reflect(incident, normal)
Tge::Math::Inverse(matrix)
Tge::Math::Transpose(matrix)
Tge::Math::ToRadians(degrees)
Tge::Math::ToDegrees(radians)

// Extract components from a matrix
Tge::Math::GetRightVector(m)
Tge::Math::GetUpVector(m)
Tge::Math::GetForwardVector(m)
Tge::Math::GetTranslation(m)
```

#### Transform — `<tge/math/transform.hpp>`

```cpp
Tge::Math::CTransform t;
t.position = {1.0f, 0.0f, 0.0f};
t.rotation = Tge::Math::QuaternionFromAxisAngle(Tge::Math::Vec3UnitY, Tge::Math::HalfPi);
t.scale    = {2.0f, 2.0f, 2.0f};

Tge::Math::Mat4 matrix = t.ToMatrix();
Tge::Math::CTransform recovered = Tge::Math::CTransform::FromMatrix(matrix);

// Matrix construction helpers
Tge::Math::Mat4 m = Tge::Math::Translate({1, 2, 3})
                  * Tge::Math::Rotate(angle, axis)
                  * Tge::Math::Scale({1, 1, 1});

Tge::Math::Mat4 view = Tge::Math::LookAt(eye, center, up);
Tge::Math::Mat4 proj = Tge::Math::Perspective(fovY, aspect, zNear, zFar);
```

#### Intersection — `<tge/math/intersection.hpp>`

```cpp
Tge::Math::SRay   ray{{0, 0, 0}, {0, 0, 1}};
Tge::Math::CAABB  box{{-1, -1, -1}, {1, 1, 1}};
Tge::Math::SSphere sphere{{0, 0, 0}, 1.0f};
Tge::Math::SPlane  plane{{0, 1, 0}, 0.0f};   // normal, distance

float tMin, tMax, t;

Tge::Math::Intersects(ray, box, tMin, tMax);    // Ray-AABB
Tge::Math::Intersects(ray, sphere, t);           // Ray-Sphere
Tge::Math::Intersects(ray, plane, t);            // Ray-Plane
Tge::Math::Intersects(box, sphere);              // AABB-Sphere
Tge::Math::Intersects(box, box);                 // AABB-AABB
Tge::Math::Intersects(sphere, sphere);           // Sphere-Sphere

Tge::Math::Contains(box, point);                 // Point in AABB
Tge::Math::Contains(sphere, point);              // Point in sphere

// CAABB convenience methods
Tge::Math::Vec3 center  = box.GetCenter();
Tge::Math::Vec3 extents = box.GetExtents();
Tge::Math::Vec3 size    = box.GetSize();
```

---

### Threading — `Tge::Threading::`

#### Job groups — `<tge/threading/job_group.hpp>`

```cpp
#include <tge/threading/job_group.hpp>

Tge::Threading::CJobGroup group;

// Submit lambdas
group.SubmitJob([]() { /* work */ });
group.SubmitJob([]() { /* work */ }, Tge::Threading::EJobPriority::High);

// Submit IJob subclasses
group.SubmitJob(std::make_unique<MyJob>());

group.Wait();                   // Block until all jobs in this group complete
bool done = group.IsComplete();
size_t n  = group.GetActiveCount();
```

A pre-initialized `g_defaultJobGroup` is available for fire-and-forget submissions.

`CJobGroup` is non-copyable and non-movable. Use `std::unique_ptr<CJobGroup>` if dynamic lifetime is needed.

#### Implementing a job — `<tge/threading/job.hpp>`

```cpp
class CMyJob final : public Tge::Threading::IJob
{
public:
    void Execute() override
    {
        // Runs on a worker thread
    }
};
```

#### Thread pool queries — `<tge/threading/job_system.hpp>`

```cpp
size_t threads = Tge::Threading::GetNumThreads();
```

#### MPSC queue — `<tge/threading/mpsc_queue.hpp>`

Lock-free multi-producer single-consumer queue. Multiple threads may call `Enqueue()` concurrently; only one thread may call `Dequeue()`:

```cpp
Tge::Threading::CMpscQueue<MyEvent> queue;

// Producer threads
queue.Enqueue(event);

// Consumer thread only
MyEvent e;
while (queue.Dequeue(e)) { /* process e */ }
```

#### Event loop — `<tge/threading/event_loop.hpp>`

One thread for **waiting**: it blocks in `epoll` on Linux and `WaitForMultipleObjects` on Windows, and runs short
callbacks, one at a time, when a watched socket or handle turns readable, a timer falls due, or another thread posts
work. Jobs must never block, so waiting on a socket or a deadline belongs here, and heavy work back on the job system.
The consumer owns it; `Tge::Initialize` never starts one. Elsewhere `Initialize` logs an Error and returns false.

A watch names an `SWaitable` (`<tge/threading/waitable.hpp>`): the native descriptor, `SOCKET` or `HANDLE`, and its
kind. Linux ignores the kind. On Windows a `Socket` is polled with `WSAPoll`, any number of them, so the consumer starts
Winsock; an `Event` is any handle a wait can name, at most 62 per loop, readable while signalled, and the wait that
reports an auto-reset event resets it.

```cpp
Tge::Threading::CEventLoop loop;

if (loop.Initialize("MyNet"))
{
    // Any thread. Watches and timers belong to the loop thread, so set them up from a post.
    loop.Post([&loop, socket]()
    {
        // Level-triggered, and hang-up or error count as readable: unwatch once the peer is gone.
        loop.Watch({ static_cast<uintptr_t>(socket), Tge::Threading::EWaitableKind::Socket }, []() { /* read until EAGAIN */ });
        loop.ScheduleAt(std::chrono::steady_clock::now() + std::chrono::seconds{ 1 }, []() { /* once */ });
    });
}

loop.Terminate();   // joins after the pass in progress; what has not run is destroyed, never run
```

---

### IO — `Tge::IO::`

#### File operations — `<tge/io/file.hpp>`

```cpp
std::string text;
Tge::IO::CFile::ReadAllText("data/config.txt", text);

std::vector<uint8_t> bytes;
Tge::IO::CFile::ReadAllBytes("data/model.bin", bytes);

Tge::IO::CFile::WriteAllText("output.txt", "hello");

size_t   size  = Tge::IO::CFile::GetFileSize("data/model.bin");
uint64_t mtime = Tge::IO::CFile::GetLastWriteTime("data/config.txt");
bool     exists = Tge::IO::CFile::Exists("data/config.txt");
```

#### Path utilities — `<tge/io/path.hpp>`

```cpp
Tge::IO::CPath::Join("data", "config.txt")             // "data/config.txt"
Tge::IO::CPath::GetDirectory("data/config.txt")        // "data"
Tge::IO::CPath::GetFilename("data/config.txt")         // "config.txt"
Tge::IO::CPath::GetExtension("data/config.txt")        // ".txt"
Tge::IO::CPath::GetFilenameWithoutExtension("a.txt")   // "a"
Tge::IO::CPath::Normalize("data/../data/./config.txt") // "data/config.txt"
Tge::IO::CPath::GetAbsolutePath("data/config.txt")
Tge::IO::CPath::IsAbsolute("/absolute/path")           // true
```

#### Directory operations — `<tge/io/directory.hpp>`

```cpp
Tge::IO::CDirectory::Create("output/logs");

std::vector<std::string> files;
Tge::IO::CDirectory::GetFiles("data", files, /* recursive */ true);

std::string cwd = Tge::IO::CDirectory::GetCurrentWorkingDirectory();
std::string exe = Tge::IO::CDirectory::GetExecutableDirectory();
```

#### Binary streams — `<tge/io/stream.hpp>`

```cpp
// Write
Tge::IO::CBinaryWriter writer;
writer.Write<uint32_t>(42);
writer.Write<float>(3.14f);
Tge::IO::CFile::WriteAllBytes("out.bin", writer.GetData().data(), writer.GetData().size());

// Read
std::vector<uint8_t> data;
Tge::IO::CFile::ReadAllBytes("out.bin", data);
Tge::IO::CBinaryReader reader(data);
uint32_t val = reader.Read<uint32_t>();
```

What follows is newer: errors are `std::error_code`, compared with `std::errc`, paths are
`std::filesystem::path`, nothing throws or logs, and it runs on Linux and Windows. Of all of `Tge::IO` the web
has `GetUserFolder`, `ReadWholeFile`, `CFileReader`, `WriteFileAtomically`, `CFileAppender` and `GetFileStamp`, on the file
system in the browser's memory.

#### User folders — `<tge/io/get_user_folder.hpp>`

```cpp
// Config, Data, State or Cache; the application adds its own folder name.
std::expected<std::filesystem::path, std::error_code> const data{ Tge::IO::GetUserFolder(Tge::IO::EUserFolder::Data) };
```

An absolute `XDG_CONFIG_HOME`, `XDG_DATA_HOME`, `XDG_STATE_HOME` or `XDG_CACHE_HOME` wins on every platform (a
relative one is ignored, as the XDG specification says). Otherwise Linux uses `$HOME/.config`, `.local/share`,
`.local/state` and `.cache` (an error when `HOME` is not absolute), and Windows the Known Folders: Config and Data in
roaming AppData, State and Cache in local AppData.

On the web they are folders the browser keeps in the page's IndexedDB: there before `main` runs, stored by `Tge::Update`
after a change and by `RunFrameLoop` at the end. A page whose browser keeps nothing runs without, and one warning says so.
[docs/web-platform.md](docs/web-platform.md) has the rest.

#### Whole files — `<tge/io/read_whole_file.hpp>`, `<tge/io/write_file_atomically.hpp>`, `<tge/io/is_busy.hpp>`

```cpp
std::expected<std::string, std::error_code> const text{ Tge::IO::ReadWholeFile("settings.json", 1 << 20) };
std::expected<void, std::error_code> const saved{ Tge::IO::WriteFileAtomically("settings.json", json) };
```

`ReadWholeFile` reads regular files only (`is_a_directory`, `invalid_argument` for anything else) and refuses one
larger than its cap before reading it (`file_too_large`); a FIFO cannot hang it. `WriteFileAtomically` writes a file
beside the target, flushes it and renames it over the target, so neither a crash nor a second writer can tear it; a
symlinked target stays linked, and on Linux and the web it keeps its mode. On Windows the rename replaces a target that a virus
scanner or an indexer holds open with delete sharing; one held without it fails, and so does a read-only one. The
replacement takes the folder's permissions there.

For files of any size, `WriteFileAtomically` also takes a function that hands out the content in pieces, `CFileReader`
(`<tge/io/file_reader.hpp>`) reads parts of a file from any number of threads, and `CFileAppender`
(`<tge/io/file_appender.hpp>`) puts a new end behind the bytes of a file that are to stay. That is not atomic: a crash may
leave the new end torn, so the format has to tell where the last whole one is. Two appenders never have the same file
at once, in one program or in two.

`GetFileStamp(path)` (`<tge/io/get_file_stamp.hpp>`) is another number once the file was written again, made of its write
time and its size, and 0 where there is no file. Taken just before a file is read, it says later whether what was read is
still what the file holds.

`IsBusy(error)` says another process holds a file, worth trying again shortly. Windows refuses that way to rename a
folder while any file inside it is open, which a virus scanner does right after the files are written. Linux never
does.

#### Folder watches — `<tge/io/directory_watch.hpp>`

```cpp
Tge::IO::CDirectoryWatch watch;
watch.Initialize(folder, Tge::IO::EWatchScope::Tree);  // or Folder: its own entries only

// On the loop thread:
loop.Watch(watch.GetWaitable(), [&]()
{
    std::expected<Tge::IO::SDirectoryChanges, std::error_code> const changes{ watch.ReadChanges() };
    // changes->paths: relative to the folder; changes->hasOverflowed: some were lost
    // An error: the watch ended (the folder removed or unreadable). Unwatch first, then Terminate.
});
```

`ReadChanges` never waits, and one read may carry only part of a burst of changes. Changes made before the owner
first reads wait in the system, so `Initialize` may run before the loop does, on a thread that outlives the watch
(Windows cancels a thread's pending reads when it exits). Linux watches each folder of a tree with inotify, follows
symlinked folders and stops at a loop; Windows uses `ReadDirectoryChangesW` and takes one of the 62 event slots of the
loop, and does not notice a renamed root. A folder is not reported for its own last write, which Windows sends
whenever something inside it changes and inotify never does; that something is reported itself.

---

### Process — `Tge::Process::`

Child processes for Linux and Windows, which a program starts and lets run. One is stopped only where it was started
as one that may be, as a build's tools are and a game is not. Errors are `std::error_code`, and nothing is logged
inside. `TgeCore` does not carry it; link `Tge::Process` by name. Only Linux
and Windows build it.

#### Children — `<tge/process/child_process.hpp>`, `<tge/process/output_file.hpp>`

```cpp
Tge::Process::COutputFile log;
log.Open(logsDir / "game.log");                  // created or emptied; an error is the caller's to report

Tge::Process::CChildProcess child;               // one child per object
child.Start({ .program = "C:/Games/Kingpin/kingpin.exe", .arguments = { "+connect", "203.0.113.7:27910" },
    .workingDir = "C:/Games/Kingpin", .pOutput = &log });
log.Close();                                     // the child keeps its own handle

// Polled: empty while it runs; an SExitStatus once it ended; an error when it was lost.
std::optional<std::expected<Tge::Process::SExitStatus, std::error_code>> const exit{ child.TryGetExit() };

child.Terminate();                               // releases the handle; a child still running keeps running
```

A child started with `.isStoppable = true` can be asked to end, with what it started:

```cpp
child.Stop();                                    // asks and never waits: TryGetExit says when the child has ended
```

Linux sends `SIGTERM` to the child's process group, which is its own since it leads a session: the child may see to
its own first, and something it started into a group of its own is the child's to stop. Windows starts such a child
in a job of its own and ends the job, with the code 1 and no chance to tidy up. Nothing is escalated: a child that
takes no notice runs on. A child that was not started stoppable is never stopped, and `Terminate()` stops none.

The program is a full path, a path relative to the working directory, or a bare name searched in `PATH`. The child's
stdout and stderr go to the output file, or to the null device without one; its stdin is the null device, and it
inherits nothing else the caller has open and the caller's environment. Linux starts it with `posix_spawn` in a
session of its own, with every signal at its default and none blocked; `SExitStatus::signal` names a signal that
ended it. Windows starts it with `CreateProcessW` and a hidden console of its own: a bare name is completed with
`PATHEXT`'s `.COM` and `.EXE` but never looked up in the current folder, a batch file is refused
(`executable_format_error`, as cmd.exe would parse the arguments again), and an argument is quoted only when it must
be, since some programs (Quake-engine games among them) split their command line on whitespace and keep quotes. A
program that needs elevation fails with its error. `IsRunnable(path)` says whether a file can be started at all: the
user's execute permission on Linux, `.exe` or `.com` on Windows. `GetProgramPath()` is the running program's own file,
however it was started.

---

## Namespace Summary

| Namespace | Contents |
|-----------|----------|
| `Tge::` | Init, assertions, color, non-copyable traits, object pool |
| `Tge::Logging::` | `CLog`, `CLogSystem`, `SLogMessage`, `ELogLevel`, `ETarget` |
| `Tge::Memory::` | Allocators, tracking, `CategoryId`, `CScopedCategory` |
| `Tge::Math::` | Types, constants, functions, `CTransform`, `CAABB`, intersection tests |
| `Tge::Threading::` | `CJobGroup`, `IJob`, `CMpscQueue`, `EJobPriority` |
| `Tge::IO::` | `CFile`, `CPath`, `CDirectory`, `CBinaryReader`, `CBinaryWriter`, `GetUserFolder`, `ReadWholeFile`, `WriteFileAtomically`, `GetFileStamp`, `IsBusy`, `CDirectoryWatch` |
| `Tge::Process::` | `CChildProcess`, `COutputFile`, `SProcessSpec`, `SExitStatus`, `IsRunnable`, `GetProgramPath` |
