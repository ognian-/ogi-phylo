# G2 conditional prices on a frozen grammar

[Interface](../../src/larch3_joint_condition.hpp) · [Native implementation](../../src/larch3_joint_condition.cpp) · [Tiny controls](../../tests/topology_certify/joint_condition.cpp) · [Panel replay](../../tests/topology_certify/joint_condition.py) · [Archived runs and commands](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/condition/README.md)

A query selects one to six distinct original sites on one validated frozen reference-UA Source. It can require physical edges, forbid edges, or forbid visiting specified nodes. Its minimum includes all selected sites on **one legal derivation**. A finite price on that Source is a restricted result. Extending the language can lower it. A site-panel saving can disappear on scoring the remaining originals.

## Query and traceback

Use the original zero-based graph indices for edges and nodes and one-based coordinates for sites. Require a particular exterior by pinning its actual edges, including any needed incoming path. For a required edge, follow all paths capable of reaching its parent. At every ancestor only one sibling slot can reach that nonempty cover. Mask choices in that slot which would lose the parent. Pin the specified choice at the parent itself. Intersect these restrictions for linked requirements. Mark forbidden edges and bypass nodes, then propagate empty slots bottom-up. A contradictory set of valid requirements yields a completed, infeasible query. A meter stop or invalid input clears the result and fails the call.

For a panel of size $k$ use a table on $4^k$ joint state words. At each word take the best legal child in each slot before adding the slot costs. Crossing an edge applies the one-unit cap along each axis in turn. This computes min-plus convolution with Hamming distance in $O(k4^k)$ operations and charges the reference once at the UA. Stored internal labels never constrain the optimization. With traceback, return one attaining edge list with the selected joint word on each side. The trace is an example of a coherent choice on the panel. Keep other physical alternatives in the frozen Source.

The outside pass replaces one slot's optimum in its parent context by the selected child's through-cost. For up to three sites it also records the exact set of minimizing parent words. The native two-switch test has independent cost six and joint cost seven. Each visited choice admits both states at each binary coordinate separately, but only three of the four binary pairs. Projecting the mask into a Cartesian product would invent a false tie.

The price of bypassing a parent is the minimum over events which first lose access to that parent. Compute reachability on the original DAG in chunks of 64 branching parents. For each slot compare the union of reachable targets to each child's reachable set. Apply the child's **constrained** through-cost to the missing targets. This avoids a separate chart per parent. It still costs a reachability sweep per chunk. For $b$ branching parents, the sweeps cost $O((V+E)\lceil b/64\rceil)$ plus work for lost target bits, in addition to the inside and outside costs. Traceback, all scans and allocations are metered. Requesting only the minimum skips the outside and reachability passes. Resource fallback to a smaller panel must be an explicit, differently scoped query.

## Calibration

The [eleven panels](paired.md) use twelve sites each. The native queries and the Python tables independently decoded and priced **121,380 singleton and 667,590 pair through-costs** across branching alternatives. They agreed on 726 pair minima, all 168 archived physical records including absence, and the four archived four-site and four six-site minima. The last two columns in the table are offline controls. They use the existing Python integer cover on the checked prices and compare against a separate exact profile frontier.

| Source | Panels | Archived records | Twelve-site totals in historical, witness, label order | Diagnostic triple units recovered |
|---|---:|---:|---|---:|
| Early d4 | 3 | 56 | 371, 884, 577 | 41 of 43 |
| Late d4 | 3 | 40 | 345, 841, 462 | 91 of 91 |
| Early Startmat | 2 | 0 | 1,514, 3,371 | 0 of 0 |
| Late Startmat | 3 | 72 | 1,477, 3,316, 384 | 55 of 55 |

The twelve-site totals matched the frontier in all eleven panels. Early Startmat had fewer than twelve variable label positions. On 2,420 overlapping triples the conditional pair method recovered 187 of 189 units above the integer cover of unconditional pair gaps. Two separate native three-site queries confirmed excess six where that method returned five. Both examples were selected after the misses were known. These repeated projection results cannot be added to any tree score.

A separate transfer check on the Hamming union used the late Startmat historical coordinates. All 57,912 singleton and 318,516 pair through-costs matched. This check concerns legal actions and supplies no information about which complete tuples were historically observed.

In the late Startmat historical panel the peak tracked query footprint was 1,042,821,569 bytes with the six-site minimum and trace. The late witness and label panels each peaked at 12,062,785 bytes with only singles and pairs. Graph loading had a separate budget. Compare smaller panels and the sparse [profile frontier](implicit-lift.md) before paying for wider dense tables. The archived full calibration preceded two input guards. The follow-up exercises all sites on the guarded minimum-only path. See the [replay notes](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/condition/README.md) for the distinction.
