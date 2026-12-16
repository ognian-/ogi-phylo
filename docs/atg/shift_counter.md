# Pricing complementary projections at a target score

The new native import reproduces the standing d1 lower bound **11,007** from the earlier **11,006** receipt. Only five added projection rows are needed. Four suffice to eliminate all 16 original counterexamples. The fifth can be tight on every one of them. The [native trials](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/release/details.tsv) also show how easily a policy can miss that fifth row.

We studied the same 73 historical proposals in a separate packing experiment. On this fixed system we can certify exactly how many new rows an unrounded rational packing needs at each target. This identifies a range of margins where two linear programs pick the smallest possible bundle. The range is specific to the bank, the pricing convention and the chosen path of first-pass solutions.

## Native interface

~~~sh
larch3 joint --widen-counter SOURCE RECEIPT OUTPUT WIDTH GROUPS ROUNDS WORK BYTES MILLIS \
  [WITNESS] [--panels TIPS COUNT] \
  [--bank-out NEW [--bank-in OLD] [--projections FILE LIMIT MODE]] \
  [--converge] --points FILE
~~~

Use the [checkpoint protocol](construct_counter.md) and keep the original premise for continuations. Set ROUNDS to zero to isolate import and repacking. Positive rounds allow further discovery on the enlarged bank. Use `--converge` to spend more of the caller's budget on repricing. A bundle needs `--bank-out`. Both output paths must be fresh. Compare the returned lower bound to the strongest independently verified receipt retained for the case. The command can only compare against its own input receipt.

Supply a regular file of up to 64 MiB with whitespace-separated tokens.

~~~text
PROJECTIONS1 SITES COUNT
Q TIPS WIDTH DEBIT RANK0 ... RANKlast SITE1 FACTOR1 ... SITElast FACTORlast
~~~

* COUNT and LIMIT each range from 1 through 65,536. Give COUNT recipes. SITES must match the source.
* TIPS ranges from 4 through 7. Give strictly increasing zero-based leaf ranks. The universal ancestor follows the leaves.
* WIDTH ranges from 2 through 64. Give strictly increasing one-based sites with factors from 1 through 65,535.
* Give the exact positive debit or zero for automatic reconstruction. Every recipe goes through the native shared-shape evaluator before selection, including aliases and proposals beyond the limit. A wrong positive claim fails the whole import.

The [importer](../../src/topology_certify_projections.cpp) removes aliases by exact ordered coefficients and debit against prior shape rows and earlier entries. It prices the remaining rows against the same snapshot of live assignments. For full `POINTS2` vectors this excludes any failing a prior inequality. Site-only `POINTS1` vectors provide suggestions without a feasibility check. A violation is a dot product below the debit. A tight-only row has at least one equality and zero violations.

| Mode | Admission and ranking |
|---|---|
| `all` | First LIMIT distinct rows in file order, including slack rows |
| `violating` | Rows with a violation, prioritizing newly covered points |
| `combined` | Violating and tight-only rows, prioritizing newly covered points and reserving the first available slot after coverage for a tight-only row |

When eligible rows exceed the limit in the last two modes, break priority ties by diminishing votes. A violation of point k contributes floor(2²¹ / (1 + prior violations of k)). In combined mode an equality contributes floor(2²⁰ / (1 + prior equalities of k)). Further ties follow file order. Reinsert the selected bundle in file order, reconstruct its inequalities and repack together. This gives rare support and complementarity a chance before retiring covered points. A greedy vote can still choose the wrong member of an indistinguishable class.

The `proj_` fields give bytes, recipes read, limit, unique rows, violating rows, tight-only rows, kept rows, kept tight-only rows and covered points. `proj_mask` gives the selected file positions with bit zero for the first row when COUNT ≤ 64, otherwise zero. `proj_covered` counts the union of violations against the initial viable panel. Use `point_live` and `point_eliminated` to track the full rebuilt bank.

File parsing, checked reconstruction, indexing, ranking, insertion, repricing and replay share the existing work and deadline controls. Proposal buffers use the memory budget. A checkpoint alone proves no bound. Publication of a stronger receipt requires independent ordinary verification on the original input. The [CLI tests](../../tests/topology_certify/counter_cli.py) cover exact aliases, stale points, a forged unselected row, invalid ranks and factors, work exhaustion, automatic debit, restart and real proof publication.

## What the importer sees on d1

The [reconstruction](shift_points.py) pins the first checkpoint at 15,799 inequalities, 10,649 sites, 21,409 total columns and base 4,934. Pool IDs below are **zero-based** positions in the [73 recipes](../../../ogi-phylo-results/atg-shift.vh99z6DD/points/d1/pool.txt). The native catalog admits 71 distinct new inequalities.

| Original 16 assignments | Added rows | Tight-only included | Eliminated | Packing before rounding | Replayed endpoint |
|---|---:|---:|---:|---:|---:|
| Five offered, violating | 4 | 0 | 16 | 55,029/5 | 11,006 |
| Five offered, combined | 5 | 1 | 16 | 66,037/6 | 11,007 |
| Full pool, violating | 29 | 0 | 16 | 55,029/5 | 11,006 |
| Full pool, combined | 64 | 35 | 16 | 110,063/10 | 11,007 |
| Full pool, all | 71 | 35 | 16 | 110,063/10 | 11,007 |

The five were preselected for this regression. The broader panel with a five-slot greedy budget misses the result. Even the [regenerated assignments](shift_points_learn.py) leave recipes 20, 21, 58 and 68 tied on the sampled coordinates. Exact repricing separates them. Independent native trials with 21 or 68 recover 11,007. The other two retain 11,006. This motivates pricing **at a target** after nomination.

## Exact support frontier

Write the original bank with all 73 appended recipes as \(Ax\ge b\). Let \(c\) be one on sites and zero on occurrence coordinates. The unrounded packing has masses \(y\ge0\), column loads \(A^Ty\le c\) and charge \(4934+b^Ty\). We count positive masses on added recipes only. Existing cuts are fixed throughout. This experiment permits no additional cuts or modular bonus.

| Required charge 11,006 + δ | Minimum new positive rows | One attaining set |
|---|---:|---|
| 0 < δ ≤ 1/6 | 5 | 21, 39, 43, 45, 47 |
| 1/6 < δ ≤ 3/14 | 6 | 2, 21, 39, 43, 45, 47 |
| 3/14 < δ ≤ 3/10 | 7 | 2, 21, 39, 43, 45, 47, 58 |
| δ > 3/10 | Infeasible | |

The [checker](shift_counter_prices.py) verifies the attaining packings and rational covers on every original coordinate. Four feasible integer assignments at 11,006 violate just one new recipe each, forcing 39, 43, 45 and 47. A fifth forces one of 20, 21, 58 or 68. The following upper bounds use explicit nonnegative covers satisfying each included inequality, so weak duality suffices. They limit this finite packing problem only.

1. Removing 20, 21 and 68 together caps δ at −1/8. At least one of these three is necessary. With just the four mandatory rows and one of 20, 21, 58 or 68, the caps are −1/5, 1/6, −1/8 and 1/6 respectively.
2. Removing both 2 and 58 caps δ at 1/6. Removing 2 alone caps δ at 9/50. Consequently a six-row solution above 3/14 would require 2, the four mandatory rows and one of 20, 21 or 68. Their caps are −1/5, 3/14 and 3/14.
3. The full system has a cover at δ = 3/10. Each of the first three intervals has a matching packing at its right endpoint. A packing that meets the endpoint also meets every smaller target.

## A target window for sparse pricing

Minimize \(\lambda^Ty\) at required gain \(h=11006-4934+\delta\). Give existing rows zero penalty throughout. Pass one gives each new row penalty one. Pass two prices each new row by \(1/(y_i^{(1)}+\epsilon)\), with \(\epsilon=1/200\). Only these two solves make the nomination. Integer witness panels and upper limits are used separately to test optimality.

Every solve archives both a feasible packing and a nonnegative vector \(x\) and scalar \(t\ge0\) satisfying \(Ax+\lambda\ge tb\). Therefore \(\lambda^Ty\ge th-c^Tx\) at **any** target. We reconstruct rational values and check equality of the two objectives at the solved target. The floating solver and its aggregation of identical columns supply candidate values.

Let \(H=\{21,39,43,45,47\}\), \(J=\{2,58\}\). Denote new masses summed over H, J and the remainder by P, R and V. On \(0\le\delta\le3/10\) the exact first-pass minimum is

\[
\min(P+R+V)=\max(5\delta+14/9,\;7\delta+1).
\]

The two supporting lines come from the dual certificates at 1/12 and 3/10. Interpolating packings at 0, 5/18 and 3/10 gives equality on both segments. On the first segment we can choose mass \(B+\delta\) on each H row, \(B=2/9\) on each J row and zero elsewhere among the proposals. Other first-pass optima may give other second-pass objectives.

On this path multiply pass-two penalties by \(B+\delta+\epsilon\). This preserves the minimizers and gives the objective

\[
P+\left(1+\frac{\delta}{B+\epsilon}\right)R+K(\delta)V,
\qquad K(\delta)=1+\frac{B+\delta}{\epsilon}.
\]

Set \(\tau=(B+\epsilon)/4=409/7200\). The normalized pass-two dual certificate at τ gives, for every target,

\[
P+\tfrac54 R+K(\tau)V\ge 5\delta+5/3.
\]

* For **τ < δ ≤ 1/6**, both coefficients of R and V in the objective strictly exceed those in this inequality. Interpolate the original packing at δ = −1/3 and the five-row packing at 1/6. This gives mass \(1/3+\delta\) on each H row and attains equality. Every minimizer must use H alone among the new rows, and every H row is necessary.
* At **δ = τ** the five- and seven-row constructions tie. For **0 < δ < τ** blend the first supporting line and the last inequality with weight \(\delta/\tau\) on the latter. The R coefficient matches the objective and the V coefficient is strictly smaller. The seven-row path attains equality. An optimum needs V = 0, leaving H as the only possible five-row choice by the disjoint assignments and the restricted caps. The inequality at τ forces H alone to cost more.
* For **δ > 1/6** the support frontier excludes every five-row solution.

We can also see exactly where this reweighting can spend an unnecessary row. Write \(q=1+\delta/(B+\epsilon)\). For \(1/6\le\delta\le5/18\), the minimum normalized second objective is \(5/2+4q(\delta-1/6)\). At the two pricing parameters τ and 5/18 the archived dual lines have slope \(4q\) and intercept \(5/2-2q/3\). Interpolating these dual certificates gives the lower bound for every intermediate price since both q and K vary linearly. Interpolating the five-row packing at 1/6 with the seven-row packing at 5/18 achieves it with each H mass fixed at 1/2 and each J mass equal to \(2(\delta-1/6)\). This path pays seven rows even where the six-row construction is possible.

On the exploratory grid δ = 1/30, 1/12, 1/6, 1/4, 3/10 the second pass returns 7, 5, 5, 7, 7 positive proposals. Shuffling proposal order with seeds 0, 1 and 2 at 1/12 returns 21, 21 and 68 respectively as the fifth member. Both bundles match the native trials. A practical next test would select several targets between the next integer and the full fractional optimum, vary tied bases, and compare the replayed bundles to the full repack. The d1 window was derived after inspecting the data. Its predictive value elsewhere remains open.

## Reproduction

From the repository root with the archived result directories available and the ATG Python dependencies installed, check the [rational certificates](../../../ogi-phylo-results/atg-shift.vh99z6DD/counter/frontier) without running an LP solver.

~~~sh
Q=../ogi-phylo-results/atg-shift.vh99z6DD
python -B docs/atg/shift_counter_prices.py "$Q" "$Q/counter/frontier" --check
cmp "$Q/counter/frontier/target-1.txt" "$Q/points/release/choice21.learned.5.all/import.txt"
cmp "$Q/counter/frontier/permutation-2.txt" "$Q/points/release/choice68.learned.5.all/import.txt"
python -B tests/topology_certify/counter_cli.py "$Q/combined/install/bin/larch3"
~~~

To regenerate, omit `--check` and use a fresh output directory. Degenerate bases can depend on solver version. The archived replay uses exact substitutions. The [native experiment driver](shift_points_run.py) additionally audits the published receipts.
