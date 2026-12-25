# Known limitations

What is open today. A fixed item leaves this file, and its story goes to the git log.

- **rpmalloc is pinned at a commit of its `develop` branch, not a release (open).** `19c16f0`, 2.1.0 in the making,
  is the first with what `Tge::Memory::Trim` and an idle pool worker use: a thread's heap left idle while it waits, a
  reap of idle heaps and a thread's trim. A release that has them replaces it; 2.0.1, the newest on 2026-12-21, has none.
- **A web build colours all its log writes (open).** The log colours only an output that is a terminal, and Emscripten's
  `isatty` says yes for stdout and stderr whatever they are, so a log redirected under Node keeps its colour sequences.
  A `web/console.cpp` of its own, asking Node's `process.stdout.isTTY` through a library function, would end that; what a
  browser's console counts as is not decided.
- **The Windows answer to "is this output a terminal" was never compiled or run (open).** `IsTerminal` in
  `private/logging/windows/console.cpp` was written on 2026-12-25 with no Windows SDK at hand. Two cases to look at on
  the first Windows build: a Git Bash terminal hands a native program a pipe, so it gets plain lines until
  `CLICOLOR_FORCE` is set; and a program that attaches to its parent's console and reopens its streams there is asked
  through `GetStdHandle`, as `PrepareConsole` asks, and not through the stream it writes to.
