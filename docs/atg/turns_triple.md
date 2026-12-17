# Triple incidence receipts and the price of changing the search order

A three-way row can improve a fractional certificate and exclude a surviving
integer point. These are different tests. On d10 a scan directed at the current
LP missed every integer hit found by the follow-up search. Of the 884 rows
found by following a replacement, just one also separated the LP. The first
of those 884 rows sufficed to remove all 14 closely related replacements.
The direct packings here verify **627** against **629**. The subsequent
[split proof](turns_branch.md) uses 29 rows from this late batch and raises
the verified floor to **628**.

## What the verifier can charge

Use three previously checked unconditional unit projection premises with
ordered distinct weight ordinals `a < b < c`. Let their supports be
$S_i$, and their excess floors above the per-site baseline be $L_i$.
Group the named observations including the fixed reference by their genotypes
on each support. Form one binary incidence row for each **distinct** observed
triple of genotypes. Each row has a single 1 in each of three disjoint blocks.
Writing this matrix as $M$, the additional debit can be as large as

$$
r=\#\operatorname{rows}(M)-\operatorname{rank}_{\mathbb F_2}(M).
$$

For site excess vector $x$ the checked inequality is

$$
\sum_{i=1}^3\sum_{s\in S_i} x_s\ \ge\ L_1+L_2+L_3+r .
$$

Charge repeated sites two or three times, even for nested supports.
A v5 or v6 hybrid row uses `kind=t index=r n=N d=D terms=a:b,a:c`.
The corresponding BANK1 opcode is P9. The verifier obtains the actual
terminal rows from each projection, checks matching observation counts and
premise eligibility, constructs the packed binary matrix, deduplicates
and eliminates with the metered nullity checker, and rejects an overclaim.
The discovery code never supplies a computed rank as trusted evidence.
Row counts, packed dimensions, work and memory are checked before use.

To see why this works, fix one underlying tree with arbitrary internal labels.
On each support, split it into connected regions of constant projected
genotype. First use one incidence column per **region**, before merging
regions of equal genotype. Pick one occupied intersection per distinct
observed genotype triple. Each intersection is connected because the tree
has unique paths. Order them by increasing depth of their highest vertices.
At the highest vertex of every nonroot intersection, at least one of its
three regions starts. That region could not have appeared earlier, including
at a different highest vertex of equal depth. Thus each row contributes a
new column and the rows are independent. Identifying equal observed genotype
columns can lose at most one unit of rank per merge.

Each merge also costs at least one above the projected minimum. Contract
constant regions, identify the repeated observed labels, and drop edges to
a spanning tree. Each identification reduces the edge count needed by one,
and every original edge between regions has integral positive cost. Keep all
observations and reattach named leaves and the reference at zero cost.
The result is a feasible projected realization subject to that support's
independently verified floor. Summing these three arguments gives the stated
bound, with the full multiplicity on the left. The spanning trees may differ
across supports. The region argument uses the one original topology throughout.

### Checks

`tests/topology_certify/triple_cli.py` exercises the 64-word disjoint
product, two 16-word overlaps requiring charges of two and three, duplicate
observations, malformed ordering, mutations of claimed bonuses, inadequate
capacity, a v6 leaf, and an exact budget cut one below successful work.
`turns_triple_check.py` independently enumerates every nonempty observed
subset of six small binary or multistate product spaces. It minimizes over
all possible hidden words by MST and superset minimization for each projection
and for their jointly charged union. Of 139,770 comparisons, 88,016 had
positive bonuses, 44,430 had tight positive bonuses, and none overstated
the joint optimum. Charging each site just once would overstate 134,262.

## Exact v5 results

The table gives the rational receipt values as terminating decimals after
clipping and integer checks. Each directory under `atg-turns.jvVVmx1v/triples`
contains the source, proof, native verification result and Python arithmetic
audit. Counts refer to paid hybrid terms, including any independently rounded
terms. The ablation uses the preceding release binary.

| Receipt | Exact fractional value | Ceiling | Paid | Pairs | Triples | Verification work |
|---|---:|---:|---:|---:|---:|---:|
| deeper | 626.2394611015 | 627 | 135 | 53 | 16 | 1,995,132,004 |
| triad | 626.2577640406 | 627 | 137 | 58 | 14 | 2,094,500,221 |
| triad-pairs | 625.9906735423 | 626 | 149 | 79 | 0 | 2,094,363,484 |
| pass2 | 626.3635222477 | 627 | 144 | 59 | 12 | 1,891,843,607 |
| pass3 plus wedges3 | 626.4473446023 | 627 | 136 | 44 | 21 | 1,943,651,886 |
| pass6 | 626.4567714848 | 627 | 141 | 49 | 20 | 1,907,148,594 |

The original deeper LP was about 626.214579. On the 151 unit projections
used in its earlier v5 proof we measured all 562,475 triples. Of 128,092
positive bonuses, 4,299 beat the best fractional combination of the three
pairs at the same capacities, and 2,042 beat even its integer ceiling.
Of 236 LP separators, 162 beat the rounded comparison. Refit included the
151 premises and all 1,353 positive pair controls.

In the matched ablation each paid triple of triad is replaced separately by
the better of its highest-bonus pair plus the remaining premise, or half of
every pair. These exhaust the nontrivial extreme points of fractional
matching on the three vertices. The same marginal capacities lose exactly
0.2670904983. This tests that particular choice of payments. Reoptimizing
over the pair-only union already gives about 626.239025 and rounds to 627.
No new integer record is attributable to this ablation. The later banks
also incorporate additional pairs from the [square search](turns_growth.md).

## Search conditional on a surviving assignment

Join two positive pairs through a common support, called the center.
On pass3 the graph has 41,567 supports and 149,087 distinct edges.
A bounded scan kept up to 88 neighbors per center ranked by LP tightness.
Among 1,093,305 probes surviving the slack filter, 12 hit the LP, ten even
beating the rounded pair comparison. Zero hit `full2.point`. Two new rows
received price on refit. The unrounded numerical LP changed only from
626.44733827 to 626.44734500.

For the next scan discard the degree ranking. Keep every positive-residual
center where both incident pairs are tight on `full2.point` and both other
premises have zero residual. The hypothesis is that both pairs are spending
the same residual at the center. Check all 4,740,737 such wedges against
the triple rank. Exactly 884 hit that assignment and all 884 beat even
the rounded pair bound. Only one hit the LP, by about 0.00558. Appending
just this first unpriced row to pass3 replays at work 1,948,348,696.
Appending all 884 unpriced rows with 299 additional projection ingredients
replays at work 3,321,193,501 and peak 19,200,645 bytes. The 14 neighboring
assignments in `late.points` miss 884 rows each except two missing 869.
This is concentrated evidence from one family of assignments. New integer
search is required after these exclusions. Exhaustiveness applies only
to the stated tight-center subset of this archived graph.

The later 1,053,600-row pass5 LP held at 626.4567719176 after all 884
rows were added to form pass6. Its clipped v5 payment uses 20 earlier
triples. None of the 884 new rows receives price in that solution.
The separate unpriced receipt in `all` establishes their applicability
to this same source. Their value here is in pruning replacement assignments.

## Reproduction

Run in the project root using the existing analysis environment. Use a fresh
sibling of the recorded triples directory for Q so receipt folders can be
created once. The D/branch snapshots come from the corresponding branch
experiments. The research C++ rank helper checks 300 sampled triples against
the Python elimination before pricing. Only native replay earns proof credit.

```bash
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
D=../ogi-phylo-results/atg-turns.jvVVmx1v
W=../ogi-phylo-results/atg-cursors.dIplKHsI
Q="$D/triples-reproduce"
B="$D/release/triple/bin/larch3"
P="$W/growth/deeperbase"
python -B tests/topology_certify/triple_cli.py "$B"
python -B docs/atg/turns_triple_check.py
python -B docs/atg/turns_triple_generate.py "$Q" --scan "$W" --bank "$W/growth/deeper"
python -B docs/atg/turns_triple_receipt.py "$P" "$W/growth/deeper" "$Q/deeper" "$B" --fit "$Q/deeper-fit"
for k in triad pass2 pass6; do
  python -B docs/atg/turns_triple_receipt.py "$P" "$D/branch/$k" "$Q/$k" "$B"
done
python -B docs/atg/turns_triple_receipt.py "$P" "$D/branch/triad" "$Q/triad-pairs" "$W/release/final-install/bin/larch3" --replace
g++ -std=c++20 -Wall -Wextra -Werror -fPIC -shared -march=native -O3 docs/atg/turns_triple_rank.cpp -o "$Q/rank.so"
python -B docs/atg/turns_triple_wedges.py "$D/branch/pass2" "$Q/rank.so" "$Q/wedges.json"
python -B docs/atg/turns_triple_wedges.py "$D/branch/pass3" "$Q/rank.so" "$Q/wedges3.json" --points "$D/branch/full2.point" --degree 88 --budget 3000000
python -B docs/atg/turns_triple_generate.py "$Q" --bank "$D/branch/pass3" --names wedges3 --label pass3-fit
python -B docs/atg/turns_triple_receipt.py "$P" "$D/branch/pass3" "$Q/pass3" "$B" --fit "$Q/pass3-fit"
python -B docs/atg/turns_triple_wedges.py "$D/branch/pass3" "$Q/rank.so" "$Q/tight.json" --points "$D/branch/full2.point" --tight --degree 4096 --budget 6000000
python -B docs/atg/turns_triple_exclude.py "$Q/pass3" "$Q/tight.json" "$Q/first" "$B" "$D/branch/full2.point" "$D/branch/late.points" --limit 1
python -B docs/atg/turns_triple_exclude.py "$Q/pass3" "$Q/tight.json" "$Q/all" "$B" "$D/branch/full2.point" "$D/branch/late.points"
```
