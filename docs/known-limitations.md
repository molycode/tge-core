# Known limitations

What is open today. A fixed item leaves this file, and its story goes to the git log.

- **A vertex is 80 bytes (open).** `SVertex` holds a float colour, a second UV set and a bitangent for every vertex
  (`geometry/vertex.hpp:9-17`). Packed normals and tangents, a tangent sign in place of the bitangent and a byte colour
  would hold the same data in 40, both UV sets still float. Every module that reads geometry shares the format, so
  changing it is family-wide.
