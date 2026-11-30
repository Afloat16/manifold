## Problem

`DedupePropVerts()` builds a candidate pair array, union-find labels and a property remapping even when an indexed input already shares its property vertices. In that case every eligible pair joins an index to itself, so these allocations and relabeling passes cannot change the mesh.

## Change

Use the existing `HasSimpleProps()` predicate before allocating the deduplication graph. Its same-mesh endpoint checks establish that all eligible unions are self-unions. Mesh boundaries remain excluded by the existing deduplication rule. Inputs with discontinuous property indices continue through the original comparison/union/remapping path; later compaction and removal of unreferenced vertices are unchanged.

## Validation and allocation measurements

Against master `a945474eafae5e64c47d3a809d52be556985c607`:

- **358 native tests pass** with `--gtest_filter='Manifold.*:Smooth.*:Boolean.*:BooleanComplex.*:Context.*:Properties.*'`.
- **146 Python binding tests pass, 1 skips**.
- Seventeen public `Manifold(MeshGL)` / `Manifold(MeshGL64)` workloads cover shared smooth normals, colors, empty property channels, faceted normals, equal-attribute triangle soups that require actual deduplication, multiple runs, unreferenced attribute vertices, and a property seam on either the first or last triangle. Complete exported arrays and metadata compare byte-for-byte with the base; input arrays remain unchanged.
- Formatting and `git diff --check` pass.

In a separate allocation-counting run, importing a 32,768-triangle indexed sphere with three shared normal or color channels changes cumulative `malloc`/`calloc`/`realloc` requests from **20,017,436 to 18,968,828 bytes** and from **62 to 58 calls**. This removes **1,048,608 requested bytes (5.24%) per import**. The counters include allocations made through C++ `new`; these are cumulative requests during the complete constructor and `Status()`, **not peak RSS or live heap size**. Inputs requiring actual deduplication and inputs without properties retain their allocation counts and requested bytes.

Timing context: GCC 14.2, Linux, Release `-O3 -DNDEBUG`, `MANIFOLD_PAR=OFF`, CPU affinity 8; five fresh alternating base/candidate process pairs, two warmups and eleven repetitions per process. Input preparation and export/comparison are outside the timed complete constructor plus `Status()`.

| Workload | Base, microseconds | Candidate, microseconds |
| --- | ---: | ---: |
| 32,768 triangles, shared normals | 23,081.862 | 22,628.719 |
| 32,768 triangles, shared colors | 22,718.402 | 22,589.075 |
| 8,192 triangles, shared normals | 5,427.087 | 5,671.995 |
| 32,768 triangles, last-triangle color seam | 22,966.740 | 23,694.310 |

The smaller shared-normal and late-seam controls are slower by 4.5% and 3.2%, respectively. Timing gains are modest and variable; the demonstrated benefit is avoiding the unnecessary graph allocations and relabeling. Parallel builds, other allocators and other platforms were not benchmarked.

Reproduction sources, all raw results, full test logs and the historical audit: [verification archive](https://github.com/Afloat16/manifold/tree/verification/core-improvements-20261130b/verification/20261130b/shared-property-import).
