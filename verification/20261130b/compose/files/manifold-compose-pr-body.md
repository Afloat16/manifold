## Problem

`CsgLeafNode::Compose` allocates a full, zero-filled tangent array even when every input has no tangents. Tangent-array presence selects the Bezier path in `Refine`, so joining disjoint faceted meshes changes subsequent refinement from linear interpolation to zero-weight Bezier interpolation. Vertex properties still use linear barycentric interpolation.

A public-API reproduction assigns position coordinates as three properties on a unit cube, joins two copies translated along x, and calls `Refine(3)`. The maximum y/z position-versus-property discrepancy is 0.22222222222222224 on the base and 0 after this change. Refining one unjoined cube has zero discrepancy on both versions.

## Change

Allocate combined tangents only when at least one input supplies them, and skip copying absent input arrays. This preserves the absence that selects linear refinement and avoids creating/exporting unused tangent storage.

Provided tangent arrays, including explicitly supplied all-zero arrays, retain their existing behavior. Mixed smooth/faceted inputs still use the existing full-array path; this change does not redefine how missing tangents are interpreted within that mixed path.

## Validation

Against master `a945474eafae5e64c47d3a809d52be556985c607`:

- The new linear-refinement regression fails on the base and passes after the fix. It covers cubes, rotated/mirrored cubes, a tetrahedron, 2/4 components plus an empty input, pending/evaluated translations, both mesh export types, `Refine`, `RefineToLength`, `RefineToTolerance`, properties, volume, area, and input immutability.
- The explicit-zero-tangent control passes on both versions.
- **360 native tests pass** with `--gtest_filter='Manifold.*:Smooth.*:Boolean.*:BooleanComplex.*:Context.*:Properties.*'`.
- **146 Python binding tests pass, 1 skips**.
- Nine additional public-API controls compare complete exported mesh fields, including tangent values and metadata, for mixed, all-smooth, and explicit-zero inputs before and after refinement. All match the base exactly.
- Formatting and `git diff --check` pass.

### Memory and timing

GCC 14.2, Release, `MANIFOLD_PAR=OFF`, CPU affinity 8. Eleven public workloads, five fresh alternating base/candidate process pairs, two warmups and eleven measured repetitions per timing process. Timed work is a fresh `BatchBoolean(Add)` evaluation plus full `GetMeshGL64` export from already resolved input meshes. Complete exported geometry/properties/topology/run metadata match, apart from the intentionally absent tangent array; input arrays remain unchanged.

For eight disjoint faceted spheres with 65,536 total triangles, exported tangent doubles fall from 786,432 to zero. Separate fresh-process memory runs (one union/export, no warmup, five pairs) measure median Linux peak RSS through input construction and union/export at **43,956 -> 32,432 KiB**, a reduction of 11,524 KiB (26.2%). The all-smooth control is essentially unchanged: 15,348 -> 15,344 KiB.

Median timing, in microseconds:

| Workload | Base | Candidate |
| --- | ---: | ---: |
| Eight faceted spheres, 65,536 triangles | 21,138.170 | 17,603.044 |
| 32 faceted spheres, 65,536 triangles | 22,092.517 | 17,474.331 |
| 128 disjoint cubes | 343.924 | 288.586 |
| Two small faceted spheres | 172.720 | 180.313 |
| Eight smooth spheres | 4,870.201 | 4,792.307 |
| Eight mixed smooth/faceted spheres | 4,553.918 | 4,877.711 |
| Four overlapping cubes | 776.648 | 830.373 |

The smaller faceted, mixed, and overlapping controls are slower by 4.4%, 7.1%, and 6.9%, respectively. These measurements support the absent-tangent memory saving in this workload, not a general Boolean speedup. Parallel builds and other platforms were not benchmarked.
