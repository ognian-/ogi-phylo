# B26.2 · The first replacement after several splits disappear

23 December 2026 · [B25 packets](B25-packets.md) · [Strassen exchange](../../ogi-phylo-results/larch3-strassen-xlii-xliii.QQbBzDMh/BRIDGE.md) · [Run archive](../../ogi-phylo-results/larch3-A26-B26.aSa3Lwr5/packets/)

**One incoming donor turned a two-way choice on five tips into a three-way choice.**
On this alternative d10 receiver every one of 64 minimal triple bans had
the same 65,536 replacement trees, one point above the optimum. No pair
inside any such triple changed the optimum. None of the 1,224 opening
triples had a finite replacement. A scheduler following only its original
list would miss this entire new family of questions.

These are restricted-grammar experiments on distinct named rooted binary
trees. A ban removes a named production everywhere, including copies
supplied by later donors. A paid seat released after a free grant leaves
the production available. None of the results changes an unrestricted
score, lower bound or count.

## From optimal trees to inclusion-minimal bans

At the current minimum, consider all active splits used by some winners
and omitted by others. A blocker is a set of these optional splits meeting
every winner. It is minimal by inclusion if removing any member restores a
winner avoiding the remaining members. Mandatory splits are outside this
experiment. We make no assumption on blocker width.

The [factorizer](../tests/topology_family/b26_block.py) obtains the exact
Cartesian cuts of the current winning grammar by matching inside and outside
cardinalities. A minimal blocker lives inside one factor. If every factor
can avoid its share of a ban, the Cartesian product realizes all those
avoidances together. Inside each factor, group splits by equal winning
incidence. Process one projected winner at a time, extending each missed
cover by one incident class and removing supersets. Expand each class back
to its original named alternatives.

The [C++ verifier](../tests/topology_family/b26_block.cpp) checks the factor
certificate independently. It builds the full Fitch transition graph,
retaining suboptimal completions, and uses outside counts to identify
every optional named split. It then projects the **entire** winning DAG
onto each supplied label set. Their disjoint union must cover all optional
splits. The tuple of projections identifies a tree since mandatory splits
are common to every winner. If the product of projection cardinalities
equals the number of winners, every tuple must occur. The verifier
enumerates the covers again directly on named labels and checks that taking
minimal covers twice recovers the local language.

On all 30 historical T25 menus the [census](A26-B26/b26-block-census.tsv)
matches the earlier 4,713 pairs and 300 triples. Of the pairs, 224 had
finite replacements. All triples destroyed feasibility. Allowing the cut
set to change with the menu gave 462 nontrivial factors compared with 442
using only common cuts across each history. Maximum local support fell
from 24 to three trees, reducing the 126,024 optional-pair candidates to
8,608 within factors. Common cuts had left 9,568.

## The exact count at a price boundary

The collaboration gave a price formula. We extended it to return all ties.
For a minimal blocker $B$ at optimum $s$, let $g$ be the excess price of the
cheapest tree avoiding $B$, and $m$ its multiplicity. For infeasibility use
$g=\infty$ and $m=0$. Let $A_i$ count winners surviving the ban of
$B\setminus\{i\}$. Each uses precisely $i$ inside $B$ and $A_i>0$.

For strictly positive additive charges $a_i$, put
$x=\min(g,\min_{i\in B}a_i)$. The new optimum is $s+x$ and its exact
number of distinct named trees is

$$
 \mathbf 1_{g=x}\,m+\sum_{i\in B:\ a_i=x} A_i .
$$

An original winner using two charged splits pays more than $x$.
A more expensive tree using any charged split also costs more than $s+x$.
This leaves the private winners in the sum and, at the boundary, the
cheapest avoiders. The sets are disjoint. With any zero charges, the
price stays at $s$ and one counts original winners avoiding the
positive-charge subset. At least one survives by minimality.

We tested four schedules on **65,986 blocker occurrences**. These charge
two uniformly, charge the exact gap uniformly (one if infeasible), charge
successive positive integers, or charge two on the first split only.
Every price and count agreed with native transition reevaluation.
These single-blocker formulas give no independent-additivity guarantee
for overlapping blockers.

Across all 342 menus, the 6,312 occurrence classes based on winning
incidence split into 6,427 classes after retaining the replacement price
and count. In 90 classes some bans destroyed feasibility while others had
a finite cost. In 25 other classes, concentrated in T26 group 9, identical
gaps hid different replacement counts. For example, the selected opening
in that group has 16,384 winners at 652. One class contains 16 pairs
with identical private counts of 8,192 per side and gap one. Four pairs
admit 8,192 replacements and twelve admit 16,384. Unit charges give
**24,576 or 32,768** tied trees at 653. The [boundary ledger](../../ogi-phylo-results/larch3-A26-B26.aSa3Lwr5/packets/ties.tsv)
preserves every named distinction.

## What created the first finite triples?

The following [follow-up](../tests/topology_family/b26_block_witness.py)
was exploratory. It concerns group 4, alternate packet index 2, using
the actual donor sequence of the selected path. At the second wave the
donor supplied 20 fresh splits to this receiver. Sixteen became mandatory
at the lower price. The other four formed a new choice on the five-tip
clade with hexadecimal mask 19120000000000000000000000000000.
There were already two local choices, the original one and the one
admitted by the alternate four-right packet.

| Receiver | Without either four-right addition | Packet alone | Four donor splits alone | Both |
|---|---:|---:|---:|---:|
| Original background at 651 | 262,144 | 524,288 | 524,288 | 786,432 |
| With the other 16 donor splits at 650 | 65,536 | 131,072 | 131,072 | 196,608 |

We repriced all 256 subsets of the eight additions in both rows. Each
completed group of four adds one local choice. Incomplete groups add
none. With both additions the blocker family is the product of three
sets of four split labels, one set per choice.

The [64 triple bans](A26-B26/b26-block-triple.tsv) all gave 65,536
replacements at 651. To check **identity**, we banned all twelve splits,
separately forbade the entire clade, and then imposed both restrictions
together. All three restrictions and each triple achieved the same
price and count. The joint restriction defines a subset of every one
of those languages, proving equality. Every replacement bypasses
the clade. Unit charges on any one triple retain all 196,608 original
trees and add the 65,536 replacements at the weighted minimum.

The equality persisted at the second donor and the stop. In total the
192 finite triple occurrences across all T26 checkpoints arose from
this one local factor on one counterfactual receiver.

## Prospective transfer

The [protocol](../tests/topology_family/b26_block_protocol.txt) used fresh
seeds 46101–46140. We locked the ten selected and 68 alternative receivers,
all 15,194 minimal pairs and 1,224 triples, and their predictions before
the second wave. At each subsequent checkpoint we added all actual donor
splits to every receiver in that group. The alternatives measure the
response to the same incoming trees. They do not predict the donor
sequence a different search would have generated.

The [stress forecast](A26-B26/b26-block-forecast.tsv) added the first
other packet in the recorded order for a one-wave horizon and the first
two for a two-wave horizon, then repriced the same bans. These were
probes with no seat constraint. The reference forecast repeated the
initial gap and count. We kept infinity distinct from every finite gap.

| Initial pairs | Horizon | Gap changed | Stress predicted the new gap exactly | False alarms |
|---|---:|---:|---:|---:|
| Selected | 1 | 94 | 0 | 75 |
| Selected | 2 | 153 | 0 | 99 |
| Unselected | 1 | 740 | 190 | 92 |
| Unselected | 2 | 1,139 | 190 | 512 |

On the unselected one-wave comparison stress got 12,594 gaps correct
versus 12,496 for persistence. Group 2 supplied 140 of the 190 correct
changes. Requiring both the new gap and count removed the advantage,
with 12,254 exact matches versus 12,318. The one-wave stress forecast
detected 174 of 708 newly feasible pair bans, with 92 false recoveries.
These comparisons share donors, factors and many of the same splits.

A [separate check](A26-B26/b26-block-transitions.tsv) compared the
full normalized incidence histogram by computing surviving counts for
every subset of each original blocker. At one donor 32 T26 pair gaps
changed under identical incidence. At stop this occurred for 65 pairs.
At two donors the selected paths alone had 135 previously impossible
pair bans become feasible. Four now carried a positive gap. The next
experiment should refresh the minimal sets after each donor and retain
the cheapest avoiding profiles and counts as separate state. The
results give little support for choosing probes by packet order alone.

## Work and replay

For each deletion the [native check](A26-B26/b26-block-work.tsv) restores
the original chart and compares a full pass against repairing affected
clades in topological order. Propagation stops when every conditional
price **and count** at a clade agree. The comparison covers 118,542
queries, including proper subsets and historical bans. Transition visits
fell from 70,132,215 to 7,742,582, a 9.06× reduction. Including the
211,299 root-state scans on each side gives 8.84×. These are operation
counts. Both paths use the same initial 201,225 Fitch products.
Projection, enumeration, forecast screens and the four toll controls are
separately counted. There is no wall-time claim.

The independent Python repair recomputes Fitch joins. We also verified
3,293 strict prices with a separate scalar DP, reconstructed 302 named
replacement witnesses and checked every infeasibility by bottom-up
grammar reachability. [Literal controls](A26-B26/b26-block-controls.tsv)
include finite four-way and infeasible five-way bans. The private C++20
checker limits each factor to 64 optional labels, the chart to 50,000
profile products and counts to unsigned 64-bit integers. It rejects
overflow, dependent projections and missing optional labels. The
Python control uses arbitrary-precision integers.

Run from the checkout root with a C++20 compiler and the T26 Python
environment including NumPy. The completed archive is sufficient for
replay. At live acquisition the freeze command runs after the opening
and before any second-wave donations.

~~~sh
export PYTHON=/tmp/st34/venv/bin/python
data=../ogi-phylo-results
run=$data/larch3-A26-B26.aSa3Lwr5
test=tests/topology_family/b26_block.sh
out=$(mktemp -d)
bash "$test" --freeze "$data" "$run/temporal" "$out/packets"
bash "$test" --continue "$data" "$run/temporal" "$out/packets" "$out/tables"
cmp "$out/packets/manifest.sha256" "$run/packets/manifest.sha256"
bash "$test" --check "$data" "$run/temporal" "$run/packets" publication/A26-B26
~~~

The quick check recomputes the summary tables from the receipts, checks
the prospective lock and checksums all inputs and outputs listed in the
manifest. It does not rerun native queries.
