# Native price history, complementary shapes and site conflicts

The opt-in `larch3 joint --widen-conflicts` mode extends the structural
receipt widener. It searches the same unrestricted topology problem as
`--widen` and `--widen-shapes`. It accepts a previously verified structural
receipt on the source graph and, when needed, the witness graph used in
that receipt. It leaves the optimizer's DAG and the proof language unchanged.

## Usage and publication

```sh
larch3 joint --widen-conflicts SOURCE RECEIPT OUTPUT WIDTH GROUPS ROUNDS WORK BYTES MILLIS \
    [WITNESS] [--panels TIPS COUNT]
```

Use a new output path. The source and receipt are read-only. Width is 2–16
and the round limit is 1–64. In each round the default panel counts are
256, 192, 96 and 48 for 4, 5, 6 and 7 named tips respectively. Supplying
`--panels` selects one of those sizes and a positive count up to 1,000,000.
The count covers **both** passes of the shape sampler combined. The pair
separator always has its own cap and uses four-tip witnesses. A useful small
experiment is `--panels 4 1`. Every operation shares the work, memory and
deadline limits of the invocation.

* `status=verified published=1` means the new integer lower bound strictly
  improved, the independent ordinary verifier accepted the candidate and the
  file was published without replacing an existing file.
* `status=verified published=0` means keep the input receipt. This includes
  a better rational objective rounding to the same integer. The `lower`
  and `best_lower` fields both equal `prior`. There is no output write.
* `status=unresolved` gives no new endpoint. No partial candidate is
  published. The original verified receipt remains available. A malformed
  premise or command is an error.

The comparison starts at the input receipt's own lower endpoint. For a
record claim also compare the independently replayed result to the best
verified historical owner on the identical source and scoring basis. The
[d1–d10 comparison driver](next_records.py) separates these two tests.

## How a pass works

1. Reconstruct the verified rows and ordinary premise banks, preserving
   zero-weight ingredients of paid cuts. Repack and try modular DP just
   as in the original widener. Numerical simplex still has its 4,096
   pivot cap. Its reported prices can be approximate or unconverged.
2. Run the existing rounded-cut and structural proposal mechanisms.
   Record the current simplex site prices and produce a second vector
   with the [local spread procedure](../../src/topology_certify_spread.cpp).
3. Give the first half of each shape budget, including the odd panel, to
   the spread vector. Score the returned debits against up to six stored
   vectors. Seek a complementary mixture and use its weakest point to
   steer the second half.
4. Use the spread point on odd rounds and the response point on even
   rounds for [pairs and triangles](../../src/topology_certify_conflicts.cpp).
   Merge the shape rows and rounded cuts into the common proposal bank.
   Keep every candidate left after deduplication, including proposals
   outside the mixture. A new primitive moves the ordinals of old cuts.
   Both warm and best selections are shifted to keep pointing at their
   original rows.
5. [Repack the enlarged bank](../../src/topology_certify_wide.cpp) jointly.
   Validate all site and occurrence capacities with exact arithmetic.
   Stop on a matched upper endpoint, no added rows or the pass limit.
   If a strict improvement survives, write a tentative version 5 frame
   and replay it in the ordinary verifier before publication.

A pass retains its new proposal rows for later repacking even when the
integer score stays fixed. The circular price history holds the latest three
rounds within this invocation only. A restart recovers the paid recipe and
its ingredients. Earlier prices, unused rows and floating-point margins
never enter a proof.

### Local spread

The [earlier experiment](adapt_separate.md) optimized a secondary clipped
price objective with a separate LP solve. Here we approximate it by moving
mass between two site coordinates at a time. Let $y$ denote prices,
$a_j^T y\ge b_j$ the reconstructed inequalities, and
$s_j=a_j^T y-b_j$ their numerical slack. A donor $d$ with $y_d>1$ offers
mass to an informative site $r$ with $y_r<1$. A site is informative when
two distinct states repeat, including the reference ancestor. The transfer
size is bounded by

$$
\min\left(y_d-1, 1-y_r,
\min_{j:a_{jd}>a_{jr}}\frac{s_j}{a_{jd}-a_{jr}}\right).
$$

A positive transfer preserves the sum of site prices and raises the
clipped sum on informative sites. Occurrence prices remain fixed. Receivers
with a negative coefficient are skipped, so a merge of sparse incidence
lists suffices to check the affected constraints. Candidates come from the
donor row with the smallest slack per positive donor coefficient. A rotating
start varies the traversal. The search stops proposing new transfers after
roughly 16 million work units beyond setup. The outer meter is always
binding. A numerical input may already violate some constraints. This
procedure supplies advisory prices only and makes no optimal-face claim.

### Complementary responses

For a sampled shape with factors $a$ and proposed excess $b$, the score
on retained point $y^h$ is $(b-a^T y^h)/\max_i a_i$. Over 16 greedy steps,
append the row maximizing the minimum cumulative score over all points.
A row may repeat. Keep the prefix with the best worst average. The next
pricing vector is 75% of that prefix's weakest point plus 25% of the mean
of the stored points. If the first sweep finds no rows, use the current
simplex vector as the weak point. This heuristic can find complementary
violations even when no individual row is robust. It does not solve the
full maximin LP or establish exclusion of unobserved prices.

The CLI reports `price_vectors` as cumulative insertions, counting identical
vectors, and `spread_moves` as accepted transfers. `bundle_rows` counts
distinct first-sweep proposals voted for in the 16 steps, summed over
rounds. `complementary` counts rounds where the best mixture improved the
worst single-row margin by more than $10^{-7}$. Neither count is a proof gain.

### Pair and triangle costs

A two-by-two crossing in the observed states of two original sites yields
a quartet witness with excess at least one. Three pairwise conflicts on
sites $i,j,k$ give $x_i+x_j+x_k\ge2$ by adding their pair inequalities
and rounding after division by two. Each pair can have a different witness.
The verifier reconstructs each original-site projection and the integer
combination. See [the combinatorial derivation](adapt_pack.md).

Each round allows 512 standalone pairs and 512 triangles. A triangle can
add up to three pair ingredients. The two pair sweeps and four triangle
sweeps use a 180-site lookahead and at most 24 retained neighbors. The CLI
reports `conflict_probes` as crossing attempts, `conflict_pairs` as newly
inserted pair primitives including triangle ingredients and
`conflict_triangles` as new triangle cuts. Those pairs also count in
`shape_added`, and the triangles also count in `cuts`. Reusing an existing
pair does not charge it as a new primitive. These limits and the sampled
rank panels deliberately leave the search incomplete.

## A reproducible test of the separate pair budget

Take four disjoint copies of the three patterns CCA, CAC and ACC. Each
name has A in all columns outside its own triplet, and the reference is all A.
The three sites in each triplet are pairwise incompatible. Their singleton
sum of three and the rounded triangle debit give five. Joining four trees
that each cluster the first two names before the third gives a literal
score of 20. Both sides therefore agree on the global optimum.

[The CLI test](../../tests/topology_certify/shape_cli.py) starts at a
26,000-work premise of 16. With one sampled four-tip panel per round,
ordinary widening and shape widening both stay at 16. Conflict widening
proves 20. Its checked packing contains one paid shape and three paid
triangle cuts over nine zero-mass pair ingredients. The restart test checks
that a tie leaves an existing output file untouched. A second example tests
bounded work, memory, malformed premises and a separate witness.

The [permutation study](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/conflicts/stress/results.tsv)
repeats this fixture in original order and with 15 deterministic changes
of rank and site order. All 16 are the **same mathematical problem**.
Four starting receipts already prove 20. The columns below include all 16
runs and use actual command work, including replay and publication when a
file is emitted. Each invocation has the same outer caps, width six,
20,000 groups and three rounds.

| Mode | Exact at finish | Median work | Maximum bytes |
|---|---:|---:|---:|
| Ordinary widening | 4/16 | 122,403 | 280,988 |
| Shape widening, one quartet panel | 4/16 | 128,905.5 | 282,132 |
| Conflict widening, one quartet panel | 16/16 | 149,681 | 288,244 |
| Shape widening, default panels | 16/16 | 12,625,592 | 476,800 |
| Conflict widening, default panels | 16/16 | 59,814,480.5 | 526,210 |

Every new proof was replayed in a fresh native process. The
[independent reconstruction](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/conflicts/check_packed.tsv)
also checks all 12 strict one-panel conflict proofs with Sankoff costs,
cut arithmetic and exact site budgets. All 12 pay three triangle cuts
and one shape. There were no spread transfers or complementary margin
gains in these 16 one-panel conflict runs. They test the pair mechanism.
The default shape search by itself can reach the same endpoint at greater
work on this example.

## What to try on a larger receipt

The [native d1–d10 comparison](next_records.md) tests the new mode
alongside its two controls. On the strongest d4 restart all three reach
11,043 with identical proof bytes. The arithmetic gain is due to the
modulus-three DP on the existing packing. The conflict run made 2,795
transfers and recorded one complementary round. That activity does not
explain the bound increase.

We also reran the three older starts, changing only the conflict sampler
to `--panels 4 1`. Every run used width 10, 12,000 groups per round, four
rounds, 120 billion work units, 4 GiB and 480 seconds. The
[extra trials](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/conflicts/cold/results.tsv)
include native replay. A [separate check](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/conflicts/check_cold.tsv)
matched the source and premise hashes to their archived owners and
reconstructed each new packing in Python.

| Older start | Prior | Ordinary | Shapes | Conflicts | Conflicts with one panel | Work in billions, conflicts default / one panel |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 10,962 | 10,982 | 10,971 | 10,965 | 10,964 | 11.61 / 12.90 |
| d3 | 7,771 | 7,806 | 7,805 | 7,811 | 7,802 | 8.18 / 9.14 |
| d4 | 10,920 | 10,946 | 10,942 | 10,951 | 10,956 | 10.21 / 10.30 |

All are below their respective records. The small panel budget actually
cost more total work on each of these inputs. It changes subsequent
prices, pair discovery, packing and replay. Even with only one sampler
panel per round the separate conflict kernel added 3,479, 4,057 and 3,873
pair primitives respectively. The one-panel d4 bank retained only three
such ingredients in its published receipt.

**The same triangle survives two different d4 outcomes.** Compare
[the default proof](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/records/cold/conflicts/d4/proof.txt)
with [the one-panel proof](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/conflicts/cold/d4/proof.txt).
In each, the only shape ingredients are zero-weight pairs on sites
240, 1430 and 1997 with identical rank witnesses. A single triangle uses
all three with mass one. The five-point difference lies in the remaining
packing, including an additional rounded cut in the one-panel run.

Each method reported one numerically converged solve out of five on each
older start. Within a dataset, all four methods used the same total number
of pivots, 17,884 on d1, 16,903 on d3 and 16,699 on d4. To distinguish
discovery from the effects of a limited repack, a next experiment should
freeze the union of every proposed row across runs, increase only the
repacking budget, and compare the resulting exact packings and dual
residuals. A second control should restart from the best verified
ordinary recipe before adding any shapes. The current standalone runs
protect their input endpoint, so they cannot preserve a better ordinary
solution that was never supplied to them.

## Reproduction

Run from the checkout with the sibling archives and the existing Python
research environment. The conflict command itself has no Python dependency.
The [synthetic generator](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/conflicts/stress.py)
retains each generated fixture, attainable tree, command output and native
replay. The [small-panel driver](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/conflicts/cold.py)
reuses the archived older starts and changes only the panel option.
The extra checkers use the independent Python arithmetic reconstruction
on the native-verified structural premises.

```sh
set -eu
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results/atg-native-adapt.VO62Qkr5)
P=$A/conflicts
B=$A/final/install/bin/larch3
D=$(mktemp -d)
python3 -B tests/topology_certify/shape_cli.py "$B"
PYTHONPATH=tests/topology_certify python3 -B "$P/stress.py" "$B" "$D/stress"
PYTHONPATH=docs/atg python3 -B "$P/check_packed.py" "$D/stress"
PYTHONPATH=tests/topology_certify python3 -B "$P/cold.py" "$A" "$D/cold"
PYTHONPATH=docs/atg python3 -B "$P/check_cold.py" "$A" "$D/cold"
```

The [spread unit test](../../tests/topology_certify/spread.cpp) covers a
binding signed row, exhausted work and memory, a strict complementary
mixture and eviction of old points. The
[pair and triangle tests](../../tests/topology_certify/conflicts.cpp)
cover the separate conflict kernel. The [CLI test](../../tests/topology_certify/shape_cli.py)
also runs in the public build.
