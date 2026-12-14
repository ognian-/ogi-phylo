# Required cuts before connector enumeration

The native near-floor checker now has an optional [graphic rank filter](../../src/topology_certify_near_floor_basis.cpp). On the pinned d10 six-column pivot it excludes **315 of 315 occurrence-family and scope combinations** before enumerating a single spanning tree. This verifies a conditional subproblem of the historical test at cutoff 603. It assumes the supplied scope cover and projected floor. It leaves cutoff 604 and full-source derivation of the premises open.

## Reproduce the comparison

Use a build with tests enabled, from the repository root with the sibling results archive. Set `build` to that build directory.

```sh
cmake --build "$build" --target test_topology_certify_near_floor
python3 -B docs/atg/cut_basis_native.py "$build/test_topology_certify_near_floor"
```

The [driver](cut_basis_native.py) checks the archived fixture hash, runs both paths in the [same test executable](../../tests/topology_certify/near_floor.cpp) and rechecks three wider archived witnesses separately. The [original calculation](cut-basis.md) explains the proof and its connection to ATG. The [input log](../../../ogi-phylo-results/topology-native-port.XbBPZMJT/d10-symbolic-native.log) supplies a reproducible baseline.

| Native measurement | Existing checker | With cut basis |
|---|---:|---:|
| Occurrence families, including 13 repeats | 45 | 45 |
| Families rejected before factoring | 0 | 45 |
| Candidate edge sets examined by factorization | 2,171,770 | 0 |
| Spanning shapes examined | 146,409 | 0 |
| Metered work including the common projection | 332,975,429 | 729,726 |
| Peak owned bytes including the fixture | 12,647,892 | 68,704 |

Up to two vertices needed side choices. The filter tried 2,674 exceptional-vertex and side assignments and computed 983 graphic ranks, including the initial full graphs. Of the 315 combinations, 301 have a single required-cut obstruction and 14 need two in this search. The work counters use the native abstract meter. They do not measure elapsed time. The fixture begins with projected observations and checked candidate scopes and omits the upstream global search.

## Why the filter preserves survivors

Set `topology_near_floor_limits::cut_basis` to true for [symbolic checks](../../src/topology_certify_near_floor_symbolic.cpp). The default remains off. The complete shape visitor is unchanged for clients that require actual trees.

For a required split, the minimal subtrees joining names on each side cannot share an edge. Otherwise that positive edge would cross the split. Their intersection is empty or a single vertex. Allow any one vertex both labels, including an endpoint of a separating edge when the subtrees are disjoint. Give each other occurrence one label. A named occurrence pins its own side. Both copies of a repeated word can choose sides provided every color of its names is available on some copy. Unnamed occurrences have free choices. These choices may differ between cuts, which weakens the test safely.

Keep every allowed edge between vertices with a common color. A viable spanning tree must fit inside some connected mask for each required cut. For two cuts **the intersection of the chosen masks must also be connected**. The kernel checks all choices for a proposed obstruction. It caches connectivity within each occurrence graph and first tests cuts shared across scopes. It skips an entire family only after covering every open scope. If any scope survives, ordinary symbolic search handles the graph, including forbidden cuts. An interrupted assignment or rank search cannot exclude the unfinished scope. The native controls include a pair of nested cuts with incompatible spanning choices, repeated labels and an exact work stop.

The one-word implementation screens graphs of at most 64 vertices, 64 edges and four freely colored vertices. It tests cut lists of at most 128 entries. Larger graphs or lists pass through to the existing checker. A 65-vertex induced path tests this fallback in native code.

## The wide positive controls

The [wide archive](../../../ogi-phylo-results/topology-d10-remaining-proof.h07YktQK/wide/REPORT.md) distinguishes a hard 47-edge factor on support 1,511, later excluded by a separate forest search, from three genuine projected survivors on support 2,520. The latter have 74 occurrences and bypass the one-word filter. The independent Python check verifies all 73 tree edges as unit changes, connectedness, unique named placement with the reference, required compatibility and forbidden-cut avoidance. It uses the archived genomes and masks. It does not enumerate the wide catalogue again.

| Archived scope | Required | Forbidden | Projected score |
|---|---:|---:|---:|
| 12 A−B− | 39 | 123 | 73 |
| 12 A+B+ | 41 | 121 | 73 |
| 13 A+B− | 40 | 122 | 73 |

These survivors establish feasibility in the projected positive-edge relaxation. A whole-source tree at the cutoff would have additional obligations.
