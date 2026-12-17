# When the attachment chart changes a certificate

The first verified d10 `joined-626` packing needs **both** the new
attachment bounds and the cycle bonuses to reach 626 at its fixed site
usage. Six weighted projections gained 1.0129988082 units in aggregate.
The 37 cycle terms contributed 1.2084405384. This is a result about one
packing. A refit with different terms could change the comparison.

## Same capacity allocation, four checks

[The ablation](cursors_cover_ablate.py) pins the unmodified proof by
SHA-256. It removes each cycle bonus by replacing the corresponding row
with its two original projections at the exact same rational weight.
A shared site still pays twice. Duplicate projections coalesce. The
shape terms stay unchanged. Separately it replaces six projection
debits by their strongest previous replayable amounts. There is no
change in the use of any site's capacity. All four versions were
actually verified.

| Attachment | Cycles | Exact charge | Lower | Native work |
|---|---|---:|---:|---:|
| Off | Off | 623.0620419403 | 624 | 1,689,723,945 |
| On | Off | 624.0750407485 | 625 | 1,700,455,382 |
| Off | On | 624.2704824787 | 625 | 1,690,867,500 |
| On | On | 625.2834812869 | **626** | 1,701,598,939 |

The first two use the pre-attachment and pre-cycle binaries respectively.
The third uses the cycle verifier with reduced debit requests. The last
uses the unmodified 142-term receipt. For each of these six rows the old
binary rejected a one-unit increase in isolation with code 6 while
checking the weighted projection. This measures a replay limit. It does
not prove the former prices were mathematically tight.

| Weighted row ID | Previous debit | New debit | Gain × exact weight |
|---:|---:|---:|---:|
| 791 | 52 | 53 | 0.0012117915 |
| 795 | 42 | 45 | 0.3397026300 |
| 796 | 43 | 45 | 0.0827435758 |
| 797 | 44 | 47 | 0.4984702530 |
| 798 | 42 | 45 | 0.0907702182 |
| 799 | 49 | 50 | 0.0001003397 |

These six happen to receive all their weight directly. No cycle term
depends on them. The gains add exactly before rounding. This experiment
uses the earlier `joined-626` solution even if a later packing gives a
higher fractional result. It leaves the historical tree at 629.

## Native bound and scope

[The chart](../../src/topology_certify_attachment.cpp) reads sorted
unique packed words, including the fixed reference. It recomputes
components by flooding the unit Hamming graph, uses scratch storage
charged to the caller's memory budget, then computes lower bounds on the
number of hidden words for each subset of components.
[The original experiment](alternatives_cover.md) explains the two cases.
Here are the key proof obligations.

* Subdivide changes into unit edges, identify equal genotypes and remove
  cycles. A connected network on $n$ observed and $h$ hidden words costs
  at least $n-1+h$. A spanning tree can include spanning forests of all
  observed components. Contract those forests.
* If an observed component has degree at least two in the contracted
  tree, split there. The two subsets overlap only on that component.
  Their hidden words are disjoint, and the two attachments to the shared
  component may use different words. Minimize over every such split.
* Otherwise all components in the piece are leaves. Choose one concrete
  attachment per component. For $r$ leaves the number of edges is
  $r+h-1$. Every site pays its singleton floor. At most one class of
  informative two-against-two splits on a quartet can be convex. Charge
  only the largest quartet penalty. Any candidate improving the current
  hidden bound $B$ has pairwise distances at most $B$, since the paths
  between attachments have only hidden internal vertices. This justifies
  pruning even when the incumbent itself is a lower estimate for a case.
* At most 512 words and eight components enter the chart. The hidden
  count saturates at eleven. After 30,000 word trials, an unfinished
  leaf case can claim only the trivial one hidden word for distinct
  components. The caller still receives a valid lower bound, which
  might be too weak. A global work, cancellation, deadline or memory
  stop publishes no chart result. No input price or component label
  serves as evidence.

[Weighted replay](../../src/topology_certify_weighted_plan.cpp) invokes
this fallback only if the existing decision and enumeration are
incomplete with no known attaining case. A hard P7 target can also
invoke it on a capped decision during [checkpoint reconstruction](../../src/topology_certify_hybrid_rows.cpp).
Speculative probes with no target keep their previous resource behavior.
Previously replayable receipts therefore need no new work. No proof
fields or command line switches were added.

## The formerly unresolved row has exact score 103

Wide row 449519 in the [earlier study](alternatives_cover.md) concerns
28 sites and has singleton baseline 39. The independent Python calculation
examines all 11,169 concrete attachments across subsets, without packed
states, quartet costs or diameter pruning. Both top-level cases need
at least ten hidden words. [A constructive check](cursors_cover_witness.py)
adds one median to the 94 observed words, then expands a Hamming MST
into unit paths. All 104 resulting words are distinct and connected.
Thus 103 is the exact minimum on this projection. No inference about
the score on other sites is needed.

[The byte-identical old receipt](cursors_cover.py) now verifies in
1,704,271,415 work units. Requesting debit 65 instead of 64 fails.
This alone eliminates 18 of 61 challenge vectors. All eight initial
attachment upgrades together eliminate 40 and replay successfully
as additional unused claims in 1,781,830,668 units. Both receipts still
prove 625. The final fixed packing above derives its gains from other
supports. The old baseline and the combined 170-row receipt also
verified with the exact previous work totals, 1,702,281,220 and
2,830,054,987. A test of [hard P7 imports](cursors_cover_import.py)
reproduced the single and eight-row checkpoints byte for byte and
rejected the same overstatement. It used one solver pivot solely to
exercise import and serialization.

[Native tests](../../tests/topology_certify/attachment.cpp) solve all
65,535 nonempty terminal subsets of the binary width-four cube and of
the four-state width-two product by adding missing words until connected.
Among sets with three to eight components the chart matched 8,966 of
8,982 binary minima and all 912 four-state minima. None exceeded the
answer, even at a one-visit cap. Tests also cover malformed input,
budget boundaries, expiry, memory exhaustion and saturation.

## Independent check on overlaps

Two unconditional projections may overlap provided **each occurrence
of a site is charged**. In each projection contract connected regions
of constant genotype. Identifying repeated observed genotypes and
choosing a spanning tree deletes at least one positive edge per
identification. The reduced graph still supports all named observations
and the reference, which can be attached by zero edges. Thus the
number of merges is additional to the corresponding unconditional floor.

Before merging, the two families of regions have an acyclic bipartite
intersection graph. Equivalently, root the tree and order distinct
occupied intersections by the depth of their highest vertex. Every
later intersection begins at an edge where some region changes, and
its new region has not occurred earlier. Restrict to occupied tuples
and collapse duplicate labels. Each identification can add at most
one cycle. The nullity of the simple observed incidence graph is
therefore bounded by the total hidden repetitions charged above.

[An independent exact test](cursors_cover_overlap.py) minimized the
weighted unit-graph spanning tree over every superset of every observed
set across ten small product spaces, including overlaps, disjoint
supports, nested supports and multistate data. Of 336,390 tests,
140,775 had positive rank. The combined bound was tight in 122,619
positive cases and never too high. Counting shared sites once would
be invalid in 89,215 positive cases. For instance, take words 000, 001,
010, 100, 101 and supports on the first two and last two coordinates.
The combined lower bound is five. The unweighted union costs four
and the doubly charged middle coordinate gives the correct five.

## Exploratory higher-order diagnostic

The same ordered-intersection argument suggests using three or more
supports. Before identifications, each distinct occupied intersection
adds a new pivot column to the matrix of one-hot region indicators.
After keeping one representative per observed tuple, each identification
can reduce its rank by at most one. A candidate bonus is the nullity
of the rows of this matrix over the field of two elements. Keep every
shared site's multiplicity. [The diagnostic](cursors_cover_triples.py)
compares each triple bonus with the strongest fractional combination
of its three pair bonuses under unit usage of each support. Either
use the largest one or half of each. It tests strict improvements at
the later LP point in the archived growth snapshot. These are exploratory
calculations with no authority in native replay.

Of 467,180 triples from 142 projection anchors, 40,720 had positive
nullity and 294 improved on the best pair combination. Of those,
106 excluded the fractional point of cost 625.5063392587853. Rows
703, 789 and 793 had pair bonuses 0, 1, 1, a triple bonus of two
and slack −0.3962689474. This makes triple pricing a concrete target
for further testing. No new bound follows without a checked refit.

## Retest on the 627 packing

The [later diagnostic](../../../ogi-phylo-results/atg-cursors.dIplKHsI/release/triads-refit.log)
uses the 151 distinct positive unit projections referenced directly or as
pair operands in the Deeper proof. All 11,325 pair combinations pass at
the numerical optimum of the 993,396-row relaxation. Of 562,475 triples,
128,092 have positive rank deficiency and 4,299 beat every fractional
combination of their three pair bonuses. **236 violate the LP point.**
For projections 730, 759 and 785 each pair earns one. The triple earns
two and violates the solution by about 0.216765.

We added the projection premises, every positive pair and all 4,299
stronger triples, retaining site multiplicity. Omitted triples are implied
by their pair and singleton inequalities. The refit separated against
the whole bank before either of the subsequent quartet cuts. It raised
the numerical LP from 626.214579 to 626.239462 with 16 positively weighted
triples. No native triple receipt was issued.

None of these pairs or triples cuts the original integer point at 627.
After the [two new quartet cuts](cursors_growth.md), the same diagnostic
on the [17 replacements](cursors_branch.md) found eight additional pairs.
All eight hit the same 11 vectors. We appended all eight at zero weight
to the quartet proof and [verified the result](../../../ogi-phylo-results/atg-cursors.dIplKHsI/cover/transfer-pairs/replay.json)
with the final executable and the Python arithmetic audit. This separate
diagnostic postdates the record register. Triple violations covered the
same 11 vectors, leaving **six** that satisfy every tested combination
of these 151 projections. This is a distinction between tightening a
fractional optimum and finding new integer obstructions.

## Reproduction

The archived controls and receipts are in
`atg-cursors.dIplKHsI/cover`. The fixed packing checks live under
`factorial/{neither,attachment,cycles,both}` and `factorial/next-*`.
The historical tests live under `replay` and `checkpoint`.
[The exact witness](../../../ogi-phylo-results/atg-cursors.dIplKHsI/cover/hidden.json)
uses the canonical allele encoding from the earlier projection study.

Run from the repository root with the archived results tree.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
R=$(realpath ../ogi-phylo-results)
W=$R/atg-cursors.dIplKHsI
B=$W/release/attachment/bin/larch3
D=docs/atg
Q=$(mktemp -d)
python -B "$D/cursors_cover.py" "$Q/replay" "$R" "$W/growth" "$B"
python -B "$D/cursors_cover_import.py" "$Q/checkpoint" "$R" "$W/growth" "$B"
python -B "$D/cursors_cover_witness.py" "$R" "$Q/hidden.json"
python -B "$D/cursors_cover_overlap.py"
python -B "$D/cursors_cover_ablate.py" "$Q/factorial" "$W"
python -B "$D/cursors_cover_triples.py" "$W"
python -B "$D/cursors_cover_triples.py" "$W" --deeper
python -B "$D/cursors_cover_triples.py" "$W" --check-pairs "$(mktemp -d)/pairs"
```
