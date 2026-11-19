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

The retained extension keeps this same independent whole-tree oracle. Quota1
advances are compared with monolithic solve, including final cumulative work,
closed combinations/patterns, states and deduplication. A unique optimum checks
identical selected source-edge witnesses. Materialization work is accounted
separately when a partial incumbent is independently Fitch-verified. Output-cap
and requested-cancellation emission failures preserve the paused enumeration
cursor and are followed by a successful fresh-token emission and continued
search. Advance0
and inspection must leave owner progress and allocation observations unchanged.

For the cross-pattern fixture, the certified relaxation is 2 and a coherent
verified incumbent is 3. After exact completion the certified lower bound is 3
while the separately reported relaxed bound remains 2. Before every relaxed
pattern completes, the whole-tree lower bound must be unavailable. Positive
captured work/combination/state caps selected from a public completed-relaxation
prefix retain the 2..3 certificate without certifying optimality or refilling on
later calls. Cancellation after this prefix preserves the certificate and
releases scratch; reset repeatedly releases the owner. A seed-only owned Fitch
output is also checked after chart and provider retirement.

Frontier inspection uses an additional exhaustive subtree oracle: project each
whole parse onto a reached source node and enumerate all of that subtree's
four-state assignments again. Each exposed mask profile and aggregate baseline
must be realizable together with its selected source child edges. The oracle
separately minimizes each original site over ALL subtree topologies for relaxed
inside bounds. It never interprets aggregate frontier masks as per-pattern cost
vectors. A wrapped cross-pattern fixture places the competing choices below a
real inner source node: its realizable aggregate is 3 with masks (AC,AC), while
its separately computed relaxed inside lower bound is 2. A further two-topology fixture has incomparable root masks A/C with
inside baseline 2 in each; the fixed-A whole scores are 2 and 3. Weighted pattern
cells are checked against the original named-leaf columns, reference state and
first 1-based representative coordinate, including all-reference columns.
Bounded copies exercise pagination, empty end ranges, invalid coordinates and
preserved caller cells/counts on refusal.

All author checks remain source-only. Root owns compilation, execution and
ASan/UBSan; no new pass is claimed by these instructions or literal proofs.
