# Which dual point should nominate a shared shape?

A site price is a property of a solution of a relaxation. Many price assignments
give the same objective. A zero price on one solution can be cheap to change,
even if hundreds of valid new inequalities contradict that price. We tested
whether distributing the price across informative sites can expose a smaller,
more useful set of shared shapes.

## Evidence and comparisons

All comparisons below freeze the older bank used in the response study.
The q-only additions use the existing shared-shape proof rule. Parallel
experiments adding integer cuts can give stronger bounds. The table therefore
measures the effect of this intervention on its own.

| Case | Old packing | Distinct q rows after pooling | Extra pricing passes | Replayed packing | Integer LB before → after |
|---|---:|---:|---:|---:|---:|
| d1 | 10999 | 8062 | 2 | 11000 | 10999 → 11000 |
| d3 | 6846785237/863361 | 4081 | 2 | 12169674319/1534560 | 7931 → 7931 |
| d4 | 1556401/141 | 7140 | 4 | 1556401/141 | 11039 → 11039 |

The d1 proof uses three shapes at unit mass. Together they earn one
additional point after repacking the original bank.

| Named ranks (zero-based) | Original sites (one-based), all unit factors | Excess | One source (zero-based) |
|---|---|---:|---|
| 38,40,78,213,228 | 2809,3437,8570 | 2 | trial spread 59 |
| 119,135,196,228 | 6170,6858,8747 | 1 | second extra pass 18 |
| 21,28,29,58,228 | 560,3486 | 1 | second extra pass 120 |

**Each proper subset is insufficient.** Adding any two to the original
bank leaves a rational feasible dual at 10999. The original packing already
attains that value. This follows by checking all three
[omit-one witnesses](../../../ogi-phylo-results/atg-adapt.WyorJsxv/separate/ablate/).
Other shapes in the enlarged pool are excluded in this test. The sites are
disjoint and the ranks all include 228. The shared rank is a lead for generating
bundles. A causal explanation would require rank-matched controls. The proof
only uses the ordinary shared site budgets and the verified debit of each row.

The d3 packing rose by about 0.01467. Its integer bound stayed fixed.
The d4 initial batch and four additional passes gave no integer gain.
See the [native replay folders](../../../ogi-phylo-results/atg-adapt.WyorJsxv/separate/replay/)
and independent Python proof reconstructions for
[d1](../../../ogi-phylo-results/atg-adapt.WyorJsxv/separate/replay.d1.tsv),
[d3](../../../ogi-phylo-results/atg-adapt.WyorJsxv/separate/replay.d3.tsv) and
[d4](../../../ogi-phylo-results/atg-adapt.WyorJsxv/separate/replay.d4.tsv).
The [finite LP diagnostics](../../../ogi-phylo-results/atg-adapt.WyorJsxv/separate/union/summary.tsv)
give upper bounds derived by rounding and repairing numerical dual prices.
A tiny positive repair can raise the displayed ceiling by one. Only the exact
packing and its replay establish the reported global lower bounds.
A separate [rational reconstruction](../../../ogi-phylo-results/atg-adapt.WyorJsxv/face/sibling/)
recovers matching finite-bank upper certificates for each final packing.
Consequently these are the exact optima for the tested finite relaxations.
The enlarged LP first improves at the second additional pass on d1 and d3.
The last d4 dual still attains the old value, which also settles every
earlier subset of these rows.

## Pricing experiment

Start with the archived optimum (old), the solution after the historical
shape batch (post), and a third solution (spread). For spread, maximize
$\sum_{i\in I}\min(1,x_i)$ subject to the old dual constraints and the old
objective cap. Here $x_i$ is site price, and $I$ denotes sites having two
states each represented at least twice, counting the reference ancestor.
The LP adds one variable $0\le t_i\le1$ with $t_i\le x_i$ per such site.
This rewards covering another site until its price reaches one. It need
not maximize the number of positive sites.

Generate four more probes by permuting the original bank rows and columns
and solving again with dual simplex (seeds 90001–90004). Hold these four
out of nomination. All 21 vectors check in rational arithmetic against every
original row. The d1 and d4 objectives agree exactly with their old optima.
On d3 the largest objective excess after dual repair is below $7\cdot10^{-12}$.
The [point files](../../../ogi-phylo-results/atg-adapt.WyorJsxv/separate/points/)
include the exact gap for each vector.

| Case | Positive informative prices old / post / spread | Informative sites |
|---|---:|---:|
| d1 | 249 / 429 / 2674 | 3292 |
| d3 | 237 / 396 / 2112 | 2298 |
| d4 | 155 / 290 / 1327 | 1465 |

Nominate at each of the three points, the mean and coordinatewise maximum
of the first two, and the same combinations of all three. Maxima (envelopes)
are steering inputs only and can exceed the old objective. All seven calls
use pass 11, 256/192/96/48 panels of 4/5/6/7 tips and unit residual capacity.
The native sampler adapts to prices so the actual ranks and work can differ.
Every proposal is rebuilt natively and independently scored with Sankoff on
all rooted trees over its named tips, using reference state zero in the
canonicalized patterns. The projected singleton is subtracted before comparing
with the claimed excess. This checked 15,277 nominations before deduplication.

Define normalized violation $g_r(x)=(b_r-a_r^T x)/\max_i a_{ri}$ for shape
inequality $a_r^T x\ge b_r$. The table counts rows strictly violated at **all
seven** vectors, divided by rows emitted. By linearity the same rows separate
their convex hull. This tests transfer between solutions of a single bank.
It leaves the rest of the feasible region untested.

| Case | Old | Post | Mean | Envelope | Spread | Mean of three | Envelope of three |
|---|---:|---:|---:|---:|---:|---:|---:|
| d1 | 1/1179 | 0/1171 | 1/1159 | 0/1174 | 59/321 | 32/1127 | 76/219 |
| d3 | 0/828 | 0/599 | 0/636 | 0/588 | 0/23 | 1/441 | 0/3 |
| d4 | 0/1171 | 0/1147 | 0/1151 | 0/1141 | 3/81 | 1/1089 | 19/29 |

The [full table](../../../ogi-phylo-results/atg-adapt.WyorJsxv/separate/trial/summary.tsv)
includes transfer to only the four held vectors, top 32 by nomination
violation and native work. In d4 even strong transfer to the sampled hull
failed to produce an integer improvement after repacking.

## A complementary pair on d3

For each set of nominations solve the finite game
$\max_{p\in\Delta}\min_j\sum_r p_r g_r(x^j)$.
Normalize the numerical row and point probabilities as rationals, then
recheck worst margins in both directions. The saved lower and upper values
bound the finite game even when rounding gives a slight discrepancy.

No single one of the 23 d3 spread rows cuts the seven-point hull. Yet equal
weight on $x_{3171}+x_{7986}\ge1$ and $x_{435}+x_{2637}\ge1$ separates it
with exact game value $134501/287787$. See
[rows 2 and 14](../../../ogi-phylo-results/atg-adapt.WyorJsxv/separate/trial/d3/spread.json)
and the [primal and dual witnesses](../../../ogi-phylo-results/atg-adapt.WyorJsxv/separate/trial/d3/spread_check.json).
A mixture may therefore be useful even when testing only for robust
individual proposals would discard an entire batch.

For the actual LP experiment, pool every nominated row plus the historical
shape rows, deduplicating by ranks and factors. Re-solve the enlarged LP.
While the old objective is still feasible numerically, solve the spread
objective on the enlarged bank, nominate with consecutive pass IDs starting
at 12 and repeat, stopping after four calls, no additions, or a numerical
objective rise above $10^{-7}$. Rebuild and replay the final packing from
scratch. The independent Sankoff check also covers the 840 additional
nominations (584, 43 and 213 respectively). This is a joint intervention. It does not isolate a marginal gain
from spread versus additional calls at other price vectors. A useful next
control is to equalize total native work over repeated sparse, spread, and
adversarial pricing with multiple seeds, then compare the verified gain
and the number of additional LP solves. Track repeated ranks separately
from site overlap when searching for complementary bundles.

## Reproduction

Run from the repository root with the archived sibling results tree and
the Python research environment (NumPy, SciPy and the existing archive
readers). Set PUBLIC_BUILD to the public CMake build containing
compile_commands.json and the Larch3 static libraries. The driver is a
research adapter to the production separator. No new proof opcode is used.
The LP basis, and hence proposals, can depend on solver version.
This run used Python 3.14.10, NumPy 2.5.5 and SciPy 1.18.1.

```sh
set -eu
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=$(mktemp -d)
python3 -B docs/atg/adapt_separate_test.py
python3 -B docs/atg/adapt_separate_build.py "$PUBLIC_BUILD" "$Q/runner"
python3 -B docs/atg/adapt_separate_points.py "$Q/points"
python3 -B docs/atg/adapt_separate_trial.py "$Q/points" "$Q/runner" "$Q/trial"
python3 -B docs/atg/adapt_separate_union.py "$Q/trial" "$Q/runner" "$Q/union"
for name in d1 d3 d4; do
  steps=$(find "$Q/union/$name" -name 'spread*.json' | wc -l)
  python3 -B docs/atg/adapt_separate_replay.py "$Q" "$name" "$steps" "$Q/replay"
  python3 -B docs/atg/response_proof.py "$Q/replay/$name"
done
python3 -B docs/atg/adapt_separate_ablate.py "$Q" "$Q/ablate"
python3 -B docs/atg/adapt_face_union.py "$Q" "$Q/dual" d1 d3 d4
```

The archive is [atg-adapt.WyorJsxv/separate](../../../ogi-phylo-results/atg-adapt.WyorJsxv/separate/).
The final omit-one check assumes the d1 run recovered the reported
three-row support.

## Combining with integer cuts

The separate [packing experiment](adapt_pack_union.py) combines this pool,
the adaptive adversarial shape batch, and saved supports from integer-cut
runs. One further generic cut pass follows an initial repacking. To repeat
the merge from the archived inputs, use the per-case manifests to fix the
available supports. The live directories also contain results added later.

```sh
A=$(realpath ../ogi-phylo-results/atg-adapt.WyorJsxv)
D=$(mktemp -d)
python3 -B docs/atg/adapt_pack_union.py "$A" "$D/union" --cases d3 d1 --sources "$A/pack/union"
python3 -B docs/atg/adapt_pack_union.py "$A" "$D/union-d4" --cases d4 --steps 4 --sources "$A/pack/union-d4"
```

| Case | Saved supports | First merged packing | After one further cut pass | Global LB | Verified tree minus LB |
|---|---:|---:|---:|---:|---:|
| [d1](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/union/d1/checked.json) | 16 | 77038/7 | 121061/11 | 11006 | 864 |
| [d3](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/union/d3/checked.json) | 10 | 45435729317/5728276 | 4959945544073/625239435 | 7933 | 1431 |
| [d4](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/union-d4/d4/checked.json) | 23 | 3113695/282 | 3113695/282 | 11042 | 3187 |

Each linked file contains both the native receipt and independent proof
reconstruction for the final column of packings. The first merged packing
is an intermediate optimization result. These runs combine multiple
interventions, so attribution to a single separator would require further
ablations.
