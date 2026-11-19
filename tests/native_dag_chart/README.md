# Native ordinary-DAG free-label chart source tests

`core.cpp` defines `test_native_dag_chart_core`, linked only to `ogi_phylo`.
It uses the repository's C++26/libogi/libc test style. Root owns its CMake
registration, all compilation, execution, sanitizer runs and real-data access.
These fixtures and their author have no dependency on Native executables,
actual datasets, an Original checker, or a private prototype.

`tiny_oracle.hpp` enumerates all distinct selected original-edge sets in each
small grammar. For each complete selected topology it independently enumerates
every A/C/G/T labeling of its internal nodes at every original site, holding UA
to the exact reference and leaves to their whole observations. It sums sites
ONLY after selecting one coherent topology. It uses no chart state, mask
reduction, dynamic programming, dominance rule or implementation counters.
At most eight selected internal nodes and 256 physical topologies are admitted.

The literal fixtures include:

- Two competing quartet topologies whose coherent optimum is 3 while the
  impossible independent-per-site mosaic scores 2.
- A free optimum of 1 whose source-record score is 6, excluded by the fixed
  record minimum of 2 on the other topology.
- A native four-way join scoring 2 and its explicit binary refinement scoring 1.
- A unary chain scoring 1, with exactly one UA mutation after fresh Fitch.
- Identical active C,C,A leaf columns with reference states A/C and weights 4
  and 2, total 10. Every column stays active, so reference-aware grouping matters.
- Four displayed topologies containing nested choices and a shared internal DAG
  node, exact score 3.
- A recombination grammar scoring 2, beating both included input trees (score 3
  each): the included trees use opposite good/bad choices in two disjoint
  four-leaf child groups. The grammar retains both local alternatives.
- Zero active sites, score 0.

The selected original-edge witness must match an independently enumerated
optimum, preserve edge weights, node payload, reference ID and every mapped
source-node genome, retain the exact whole leaf
observations, and survive chart/provider retirement after owned fresh Fitch
materialization. The suite also exercises distinct original-observation trees,
last-coordinate observation mismatch, exact reference/name mismatch, duplicate
or condensed/unnamed physical leaves, positive captured WORK/combo/state/pattern exhaustion (with a complete public
resource baseline confirming each cap is exceeded), separate zero/sentinel-limit invalid
argument refusals,
source/output node/edge caps, allocation failures, requested cancellation in all
three public phases, repeated cleanup, and immutable source/provider payload.

Root should run the target in Release, ASan and UBSan because the new owner,
borrowed providers, cancellation cleanup and index/arithmetic paths trigger both
sanitizer scopes under `../ckit/VERIFICATION-POLICY.md`. Failures and independent
literal expectations should be retained; no successful execution is claimed by
this source-author note.
