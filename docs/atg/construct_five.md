# Five-arm continuations and the two missing binary moves

A four-job tree can retain a ternary vertex. Resolving it before an exchange
restricts the topology of the next move. This study separates that restriction
from the effects of a debit cap and local nomination. It also gives an
inexpensive way to extend the search on a fully binary tree. Every price
below is a topology score. Only independent literal and proof replay supplies
checked upper and lower bounds.

## Native one-ternary search

[The native kernel](../../src/larch3_joint_five.cpp) accepts a rooted tree with
exactly one ternary and a fixed reference above the root. A tip or reference
may supply any nonempty DNA mask. On each site a directed arm sends the
minimum cost and the set of minimizing states at its endpoint. Joining
\(k\) arms at a star costs their minima plus
\(k-\max_s \#\{i:s\in M_i\}\). The new mask keeps every maximizing
state. Unit edge costs justify this compression. If the parent's state lies
outside an arm's mask, the arm can realize its own minimum and pay one on
the connecting edge. All alternatives cost at least that much.

The kernel packs masks into four bit planes per 64 sites. It computes the
actual unresolved source price first. A **debit** is the extra cost of
contracting the chosen edge before regrouping. Debit is measured against
the unresolved tree for an incident edge and against the chosen binary
refinement for a distant edge.

| Mode | Menu and returned continuation |
|---|---|
| `ordinary` | Resolve children in stored order as `(a,(b,c))`. Keep the first paid step of the ordered temporal policy. |
| `resolve` | Try all three resolutions and take the best first paid price, including the initial resolution if stalled. |
| `direct` | Search all binary trees preserving every source clade except at most one. Allow any debit within the work and memory budgets. |

The controls reuse a temporal bank across resolutions of one input. They
run the existing two-round quote and charge that work, returning its first
step. They count resolutions and eligible paid offers. Direct counts
distinct binary topologies. A native proposal is available on strict gain
only. A downstream grammar check decides whether it becomes a witness.

For \(n\) tips and \(m\) internal edges incident to the ternary, the direct
menu has
\[
  3+12m+6(n-3-m)
\]
distinct trees. There are three pure resolutions. Releasing an incident
edge leaves four downward arms plus the exterior. Of 15 regroupings,
three retain the released clade and are already counted. Releasing any
other edge gives two new NNIs for each of the three pure resolutions.
Here NNI means a nearest-neighbor interchange on a binary tree. The
identity of the dropped clade separates the menus. The search recomputes
upward and exterior messages for each pure resolution and scores an
incident edge only once. The outside arms of that exchange do not depend
on the resolution. Storage and work after packing are both
\(O(n\lceil s/64\rceil)\) for \(s\) sites. Only the winning tree needs
a full reconstruction.

[Native tests](../../tests/topology_certify/five.cpp) independently enumerate
rooted binary trees up to seven tips, keep trees missing at most one original
clade and run a four-state Sankoff recurrence. They check exact counts, tie
multiplicities, emitted scores, malformed trees and resource boundaries.

## Separating two sources of gain

The [retrospective benchmark](construct_five.py) includes an additional
unrestricted control. It tries every NNI after every resolution, accepting
any debit regardless of local nominations. It also checks every native
emission by Sankoff and enumerates all incident-edge regroupings in Python.

| Input | Unresolved | Ordinary | Resolve | Unrestricted NNI | Direct |
|---|---:|---:|---:|---:|---:|
| Historical 016, code 36 | 231 | 229 | 227 | 227 | **223** |
| Historical 039, code 313 | 285 | 283 | 283 | 277 | **277** |
| Fresh 026, cross | 183 | 178 | 178 | 178 | **178** |

On the [historical words](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/five/natural.tsv),
016 needs the larger move at debit two. On 039 removing the debit and
nomination restrictions suffices, with a direct winner at debit ten.
The [fresh proposals](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/panel/donors.tsv)
contain one ternary representative. Both bounding menus agree there, so
the intervening unrestricted NNI price follows immediately.

We also took code zero from each of 64 historical founders at seed 7719312
and contracted each of the 26 internal edges in turn. These 1,664
[artificial stars](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/five/induced.tsv)
give a coverage test. They share source trees and include many edges the
actual producer would have retained.

| Policy | Sum of prices | Strictly beaten by direct | Metered work | Largest kernel allocation peak in bytes |
|---|---:|---:|---:|---:|
| Ordinary | 545,135 | 1,336 | 13,504,560 | 31,519 |
| Resolve | 540,969 | 861 | 21,768,089 | 102,687 |
| Unrestricted NNI | 538,892 | 140 | Python oracle | — |
| Direct | 538,578 | 0 | 11,909,070 | 8,040 |

[These counters](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/five/summary.json)
cover fresh kernel calls with caller-owned input and output buffers.
They exclude grammar intake and checking. Work units differ between
implementations. The controlled comparison concerns price, with no speed
claim. Among 140 wins over unrestricted NNI, 136 came from stars with
three or four incident internal edges. On this fixed shape that accounts
for 1,024 of 1,664 opportunities. Degree is a potential scheduling feature
that still needs testing on other shapes.

## A binary extension with two moves per adjacent edge pair

Contracting each possible first edge of a binary tree in turn and taking
the union of the unrestricted NNI menus gives exactly its radius-two
NNI ball. Resolving the contracted edge realizes any first NNI or the
original tree. The second NNI is unrestricted, including paths through
a worse intermediate price.

The direct menus also allow two adjacent edges to disappear together.
Treat the reference as part of one of five arms. Each local binary shape
consists of two outer pairs \(AB,DE\) and a middle arm \(C\). The 15
shapes have NNI distance shells of size 1, 4, 8 and 2. A first NNI swaps
the middle arm with an outer member. A second NNI at the other end
leaves \(C\) in a pair. This accounts for eight distinct shapes. The
remaining two keep \(C\) in the middle and cross the outer pairs,
\(AD,BE\) or \(AE,BD\). Three swaps suffice. For example, swapping
\(C\) with \(B\), then \(B\) with \(D\), then \(D\) with \(C\)
produces \(AD,BE\). Disjoint edge pairs need only two NNIs.

[The distance audit](construct_five_radii.py) exhausts all 15 local
starting shapes. It independently enumerates the complete two-step ball
of every binary origin and checks that every crossing is distinct, outside
that ball and one NNI from it. Each observed origin had 1,485 topologies
within radius two. Its 33 adjacent pairs added 66 crossings. The price
of the union matched the native direct minimum over all contractions
on [every historical origin](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/five/distances.tsv).

| Origins | Strict wide | With crossings | Full radius two | With crossings |
|---|---:|---:|---:|---:|
| Historical code zero, 64 founders | 20,448 | 20,439 | 20,445 | 20,438 |
| Fresh binary four-job trees, 176 representatives | 56,594 | 56,571 | 56,589 | 56,568 |
| Fresh best binary action per founder, 64 founders | 20,577 | 20,571 | 20,577 | 20,571 |

The [fresh diagnostic](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/five/crossings.tsv)
uses seed 7719313 and each distinct ordered binary witness at job four.
Strict wide explores all strictly improving first and second NNIs.
The independently computed strict prices match all 176 native proposals.
Adding the 66 crossings improved 12 strict prices and 11 unrestricted
prices. It beat the best binary proposal for three founders.

## Native binary extension

The optional `cross` policy uses the full native wide continuation as a
baseline. It adds one upward and exterior pass over a binary tree and
prices the two crossed shapes at every adjacent pair. If a crossing's
price is strictly lower, its traceback replaces wide. Ties keep wide.
For a crossing the debit measures contracting both edges. Iterative
preorder breaks ties between crossings independently of node IDs.
The incremental cost after packing is linear in internal edges times
the number of site words. Wide's own cost is separate.

[Release CLI checks](construct_five_release.py) on all 176 fresh binary
representatives matched the two independently generated menus, including
the winning topology and a separate Sankoff check of every emitted donor.
The [standalone proposals](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/five/release.tsv)
used 17,493,289 work units in total against 16,567,487 in the archived wide
calls, up 5.59%. The highest measured peak was 522,552 bytes for both.
These counts cover proposal construction. They omit chart admission,
proof production and replay.

## Admission and limitations

After the spectral forecast was frozen, the
[admission driver](construct_five_admit.py) selected all twelve strict
price wins. For each, it materialized the first best crossing with
freshly assigned ancestral states, verified its cost and basis and
restarted the exact job-four grammar with one donor and no further
search rounds. Each trial allowed 12 million proof and 120 million
verification units. All twelve [replayed witnesses](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/five/admissions.tsv)
matched the proposed score and each had an independently replayed proof.

Against the [paired checked wide admissions](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/five/compared.tsv)
these twelve donors retained all 23 points of price gain. All twelve
proof floors were unchanged. Adding the twelve checked alternatives
to the [531 initial admissions](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/panel/admissions.tsv)
lowered the sum of best scores per founder from 20,575 to 20,569.
The changes were 348 to 347 on 003, 290 to 286 on 019 and 310 to 309
on 032. The binary-only proposal table above excludes the one ternary
representative, explaining its different baseline.

### Eight additional jobs

The [continuation test](construct_five_survival.py) restored the actual
post-admission grammar on both sides of each pair. The search used four
unguided slices of two jobs at seed 788039. These twelve pairs come from
ten founders. Each row aggregates checked witnesses within that fixed
subset. Wins count pairs in which the crossing side had a lower score.

| Additional jobs | Wide | Crossed pairs | Gain | Wins | Ties | Losses |
|---:|---:|---:|---:|---:|---:|---:|
| 0 | 3,860 | 3,837 | 23 | 12 | 0 | 0 |
| 2 | 3,821 | 3,805 | 16 | 9 | 1 | 2 |
| 4 | 3,798 | 3,772 | 26 | 10 | 1 | 1 |
| 6 | 3,785 | 3,743 | 42 | 11 | 0 | 1 |
| 8 | 3,767 | 3,734 | 33 | 9 | 1 | 2 |

[The matched traces](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/five/survival/results.tsv)
include two final reversals, 003/0-packed and 029/1-graft. The strongest
immediate win among the three improved founder minima, 019/0-graft, ended
in a tie. Total metered work for the additional runs was 407,828,956
on wide and 366,003,974 on crossings. They used equal job counts and a
fresh three-million-unit proof cap. The crossing side's new floor tied
wide seven times and trailed five times. The twelve-million-unit admission
proofs were stronger than every new floor on both sides. Retain the
strongest independently verified proof for the matching observations
alongside the best checked witness. A proof may reference an earlier
witness than the best tree reached at job eight.

### Limits of the comparison

These are exploratory additions to the frozen panel. They do not measure
equal-cost policy performance. The Python crossing search and fixture
generation are outside the native admission meter. The synthetic founders
share a shape family and biallelic observations. Natural ternaries were
rare. Improvements over one checkpoint may disappear after further
search or when compared to the best retained tree from another origin.
No global lower bound follows from a change of topology.

A next test could compare strict wide, wide plus crossings and full
radius two on a newly locked menu. Charge donor construction, admission,
proof and replay, and measure retention after additional rounds.

## Reproduction

Use the public build with exported compile commands and a Python environment
with NumPy. The archive contains the previous panel and frozen forecasts.

```sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-construct.Ds7nvgQZ
B=/tmp/larch-ab/public
ctest --test-dir "$B" -R '^TopologyCertify_five$' --output-on-failure
python3 -B docs/atg/construct_five.py "$Q/five" --build "$B" --check
python3 -B docs/atg/construct_five_radii.py "$Q" --check
python3 -B docs/atg/construct_five_admit.py "$Q" --check
python3 -B docs/atg/construct_five_release.py "$Q" --check
python3 -B docs/atg/construct_five_survival.py "$Q" --cpus 3,4,5 --check
```
