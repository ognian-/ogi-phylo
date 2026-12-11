# Integer surplus and cutoff-specific column proofs

The original named observations and fixed reference determine every bound.
The upper endpoints are independently scored tree witnesses. The exact
minimum of a frozen proof model gives a lower bound for all compatible
trees. A feasible allocation in that model is a vector of change counts.
Tree attainment requires a separate scored witness.

| Dataset | Prior global lower | Exact block-model minimum | Joint rational lower | Best verified interval |
|---|---:|---:|---:|---:|
| d1 | 10,939 | 10,941 | 10,940.5 | **10,941–11,870** |
| d2 | 483 | — | — | **484–493** |
| d3 | 7,746 | 7,743 | 7,747 | **7,748–9,364** |
| d4 | 10,519 | 10,518 | 10,518.5 | **10,519–14,229** |
| d7 | 4,180 | 4,178 | 4,181 | **4,181–4,247** |
| d10 | 602 | — | — | **603–629** |

## Frozen integer model

The structural model retains the full cycle rank of every checked
projected-genotype pair and the complete connector obligations between
original blocks. Threshold variables count successive units of block
surplus. The doubled threshold graph gives a replayable integer
flow and cut certificate for the continuous threshold lower bound.
In these four datasets, a checked integer allocation attains that
bound within the block-only model.

The joint model gives each original coordinate one excess variable.
It admits overlapping group inequalities, block ranks and coherent
threshold obligations on the same coordinates. Exact rational
packings and matching dual solutions close the continuous portfolio.
Checked integer allocations match the best proof floor in all four
joint models. On d3, an integer allocation at 7,747 would force the
excess of each pair of sites 3,831, 4,547 and 5,775 to sum to one.
The three required equalities imply that twice an integer is three.
That parity contradiction raises the lower bound to 7,748,
which also has an independent exhaustive branch proof.

At d1 cutoff 10,941, every feasible block-model allocation fixes
311 of 343 surplus values. Of those, 191 are at the intrinsic floor
and 120 pay a fixed positive surplus. The sum of the mandatory
per-block minima is 138 out of 154 surplus units. The binding
ledger checks each allowed individual value in a complete allocation.
Simultaneously selecting several individually allowed values still
requires a joint check.

## Fresh cutoff repricing

On d2, the cutoff-483 scope excludes all 36 exact-floor connector
families for the original 32-column block with floor 112. Its new
minimum of 113 consumes the one unit available above the weighted
floor of 482. Both arms of the split at original site 1179 force
another change in a disjoint group, excluding 483. The separate
484 run established its own required and forbidden splits. Its
bounded near-floor search leaves that cutoff open. Marker sites 16
and 184 define two distinct binary splits.

On d10, repricing the actual selected 602 hybrid terms established
42 required and 268 forbidden splits at cutoff 602. The same
check allowance on the older weighted slate established nine
required and 170 forbidden. Forty further paired probes under a
fresh palette allowance still gave 602 on both arms. That pass left the
cutoff open at 602.

The original manifests, proposal files, cold receipts and measured
caps are in the [private results workspace](../../../ogi-phylo-results/topology-certify.lD1gEaw1/native-multiblock/full-proof-cutoff-dec10/REPORT.md).

## d10 laminar connector experiment

Cold replay of the exact 602 ledgers and their 42 required and 268 forbidden
splits lets the connector checker price the tight projected groups directly.
One positive-weight term needs a 28-column group to attain 70. All 252
connector graphs at that score are excluded. Forbidden bridges exclude 168
graphs and unavailable required cuts exclude the other 84. An independent
check recovers the same contradiction on the original 28-column block by
deriving its exact budget from the exchanged-column terms. The verified
unrestricted interval is 603–629.

Removing the groups already excluded by individual checks leaves 21 tight
groups with complete catalogs and surviving graphs. All 210 pair comparisons
survive. The joint bridge join and the simultaneous required-cell relaxation
also survive. Enumerating spanning trees in a small exact-floor graph gives
another exclusion. Block 7 has 147 spanning trees at floor 10. A required
cut and one forbidden positive split exclude them jointly while either cut
alone retains a tree. The block has unit weight in an exact 602 ledger.

The saved split facts apply to cutoff 602. A proof at 603 must derive its
scope under that budget. [Comparison and independent evidence](../../../ogi-phylo-results/topology-d10-laminar-602.9dYmN6j9/REPORT.md)

## Shared connector grammars at fresh cutoffs

The native Source-only proof now reaches 603 independently. Its six-column
original block has a sole exact-floor connector graph that survives every
individual cut check. Its 513 shared spanning trees all fail the combined
cuts. The full-column chart also checks affordable required regions while
leaving a wider root open.

The research continuation tests separate exact and near-floor configurations
at the newly checked budget. Local grammars factor spanning choices at
articulation vertices, retain named zero-cost attachments, and intersect
through direct lookup of named child partitions. Bounded results distinguish
complete projected covers from witness searches over a subset of alternatives.
D10 at 603 and d1 at 10,953 remain open. The d9 control excludes 1,769 and
proves attainment at 1,770 without reconstructing a tree. [Native and research results](../../../ogi-phylo-results/topology-tlf-full.FjSKvHiN/REPORT.md)
