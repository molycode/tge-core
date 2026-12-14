# Known limitations

What is open today. A fixed item leaves this file, and its story goes to the git log.

- **Memory a load frees stays with the process (open).** The global `operator new` is rpmalloc 2.0, initialised with
  its defaults (`memory.cpp:15`), and its caches keep what a load frees. Measured 2026-12-14 at `008f6d7` in
  tge-renderer's dev app: Bistro Exterior's tracked heap peaks at 1219 MiB while it loads and holds 327 after, yet the
  process stays at about 2.0 GiB resident, 1782 MiB of it anonymous. glibc's arenas, which third-party code allocates
  from, hold 356 MiB more that is free. A configuration with smaller caches, or releasing them once a load is done,
  is unmeasured.
- **A vertex is 80 bytes (open).** `SVertex` holds a float colour, a second UV set and a bitangent for every vertex
  (`geometry/vertex.hpp:9-17`). Packed normals and tangents, a tangent sign in place of the bitangent and a byte colour
  would hold the same data in 40, both UV sets still float. Every module that reads geometry shares the format, so
  changing it is family-wide.
