# Original-site priorities in regional search

The [regional scheduler](../../src/larch3_plateau_regions.cpp) ranks the cuts already selected by the geometry or tension planner. It uses the freshly reassigned, independently verified tree for this round. A stored witness can carry observation records that would incorrectly increase a raw mutation count.

For a selected clade rooted at \(v\), the priority is

\[
B(v)=\sum_{e=(u,w),\,w\in\mathrm{subtree}(v)}\ \sum_{s\in\mathrm{transitions}(e)} g(s).
\]

The [guide](../../include/larch3/site_guidance.hpp) uses one-based original sites. Uncovered sites receive zero. The incoming edge belongs to the cut. Repeated changes at one site contribute repeatedly. A transition inside nested cuts can contribute to both priorities. This quantity cannot certify a saving or be summed into a lower bound.

Visit higher priorities first, separately within coverage and exploration. Preserve the planner's order for ties. This keeps every registered cut and all coverage slots. Each search still uses its checked exterior and the same per-cut caps. Earlier visits can matter under a deadline and when an offer limit breaks ties by visit order. The burden can favor larger clades, and different optimal ancestral assignments can move transitions across a cut.

With \(N\) tree nodes, verified total \(U\) and \(K\le64\) targets, the scheduler precharges \(3N+U+K(K+3)\) work units for initialization, a reverse traversal and stable insertion sort. It uses one temporary 64-bit value per node and a fixed array for target priorities. An inactive guide, empty plan or insufficient work allowance leaves the original order in place. Interruptions keep the registered plan open.

The regional ledger reports `guided_targets` for positive burdens, `moved_targets` for changed ordinals and `top_priority` for the largest burden. These describe the planned order. Use `attempted_targets` and the completion flag to establish actual coverage.

The [integration test](../../tests/native_context_search/plateau_regions.cpp) checks whether the strict offer moves earlier, whether a single protected coverage slot prevents this move, and whether a conflicting-quartet DAG uses the correct witness identities. Run it with `ctest --test-dir build -R '^PlateauRegions_Original$' --output-on-failure`.
