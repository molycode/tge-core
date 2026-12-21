# Known limitations

What is open today. A fixed item leaves this file, and its story goes to the git log.

- **rpmalloc is pinned at a commit of its `develop` branch, not a release (open).** `19c16f0`, 2.1.0 in the making,
  is the first with what `Tge::Memory::Trim` and an idle pool worker use: a thread's heap left idle while it waits, a
  reap of idle heaps and a thread's trim. A release that has them replaces it; 2.0.1, the newest on 2026-12-21, has none.
