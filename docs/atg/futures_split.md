# d10 branch prices and cumulative proof

**The verified global interval is still 628–629.** We improved the exact rational payment in every one of the 467 inherited regions. The weakest rose from 627.00015706622 to 627.06283098184. The global integer lower bound stays at 628 because excluding score 628 requires a strict payment above 628 in *every* region with a larger score budget. Only one region cleared that threshold.

The best result for discovery was to combine two sets of useful inequalities on the same region. Reoptimizing with both sets and the latest proposals beat the better of the two previous payments by more than 0.000001 on 466 of the 467 regions. The mean gain over that stronger comparator was 0.01273595. The other region tied. This comparison includes additional proposals and further LP work, so it does not isolate a causal effect of combining the sets.

## Frozen split and controls

We kept the exact partition in `atg-stitches.OhN7cZKH/branch/reprice.tree`, including all left and right branches. The prior study had refitted only 77 leaves with the earlier responder menu. The remaining inherited payments are valid lower bounds, regardless of how close they were to an LP optimum. The first comparison below therefore includes refreshing old payments and enlarging their working sets.

| Fit | Parent compared | LP pivots | Improved leaves | Mean gain | Weakest payment | Strongest payment |
|---|---|---:|---:|---:|---:|---:|
| panel | archived v6 | 219,295 | 467 | 0.13782640 | 627.04286228 | 628.94139742 |
| lift | panel | 244,044 | 466 | 0.02458580 | 627.05880260 | 629.09302706 |
| local | panel | 140,270 | 466 | 0.00863661 | 627.04565759 | 628.97729823 |
| joined | lift | 162,469 | 467 | 0.01355142 | 627.06283098 | 629.19489674 |

A gain counts when it exceeds 0.000001. Gains are equally weighted over leaves. The payment columns use cap 252, the cost remaining after the 375 distinct-state floor when attempting to exclude 627. The trials used different numbers of rows, solves and pivots. These are pricing results, with no equal-compute speed claim. Host frequency varied substantially, and the lift process was suspended during part of another replay.

1. **Panel.** Project the previous proof and the previous root LP's positive support into the 667 site columns. Include the two valid occurrence rectangle sums. Keep a warm LP across leaves, separate the 1,272 last-round rows on the 1,211,872-row `end` bank and save all 467 resulting price vectors. The price vectors satisfy the working LP. The subsequent scan shows how far they fall short of full-bank feasibility.
2. **Dormant activation.** Scan the projected bank once against all 467 prices. We found 5,287,958 violations above 0.000001 on 454,220 distinct rows. All leaves had at least one. Keep the 16 largest raw deficits per leaf with row order breaking ties, giving 3,811 distinct candidates. Reprice the leaves with the warm solver and this pooled shortlist in addition to the earlier proposals. Dropping positive occurrence rows and relaxing negative occurrence terms is the existing site projection. The two rectangle sums start active and need no scan.
3. **Local discovery.** On each leaf independently, keep its nonzero panel rows and add up to 96 largest positive deficits from the 2,039 new proposals in `branch/flex`. Solve a cold LP on the original 1,441 columns. Exactly 466 price vectors had violations, and all 466 improved after repricing. The standalone receipt uses 1,032 distinct new inequalities, including 1,009 hidden-projection rows, 20 pair rows and three individual weighted rows. This run measures the combined menu. See the [isolated hidden-projection controls](futures_growth.md) for a direct treatment comparison.
4. **Joined discovery.** Match leaves by their complete route and split tests. Keep the union of each leaf's lift and local paid supports. Use the lift price to add up to 96 violated offers from the 2,068 new rows through `branch/four`. Solve in the original columns. Compare both exact parent payments and the new payment with the original and expanded caps. The final tree retains 4,465 distinct paid inequalities, including 985 new hidden-projection rows, 26 new pairs and two new individual weighted rows. Its mean improvement over the initial archived tree was 0.17596363.

At every step, a numerical solver supplies nonnegative multipliers. Convert them to integer multiples of \(10^{-11}\), expand the occurrence sums and compute payments again over the original signed columns using Python integers. For branch box \([l,u]\), site indicator \(c\), rows \(Ax\ge b\) and multipliers \(y\), the payment is

\[
375+b^T y + \sum_j \min\{l_j(c-A^Ty)_j,\; u_j(c-A^Ty)_j\}.
\]

Keep the old payment if a proposed replacement would worsen either the cap-252 or cap-253 test. Use the expanded v6 receipt and independent arithmetic audit for the reported global bound. The score-628 challenge uses cap 253 even though the receipt excludes 627. The second-highest joined payment at cap 253 was only 627.72921686494.

## One five-site condition

The exceptional leaf takes six left branches. On its exact globally valid combination of ordinary inequalities we can free the bound at site 442 and still exceed 629, even with cap 254. Thus for **any tree of score at most 629** at least one of the following must hold. The variables are excess site costs above the distinct-state floor and site numbers are one-based.

\[
x_{411}\ge4\quad\lor\quad x_{661}\ge1\quad\lor\quad x_{459}\ge2
\quad\lor\quad x_{588}\ge1\quad\lor\quad x_{475}\ge2.
\]

The stronger weighted test takes the dot product of

\[
(22793678439,64671607504,58319931659,119146299057,326871282495)
\]

with \((x_{411}-3,x_{661},x_{459}-1,x_{588},x_{475}-1)\). It must reach 19,489,673,065 for a score at most 629 or 119,489,673,222 for a score at most 628. To obtain these thresholds, take the negative residuals on the five sites and minimize all other terms over their entire allowed range. Releasing site 442 costs just 253 numerator units at cap 254. With the five upper limits in force the payment is 629.19489673065 at that cap. The condition follows from the checked payment, and the global floor remains 628. The extracted test passes all 864 sampled E2, E3 and restricted E4 assignments and the archived 629 vector. Its potential use is screening newly proposed site budgets before running topology search. It does not separate this existing panel.

## What was replayed

All paths below are under `../ogi-phylo-results/atg-futures.nXwQj86H/split`. Every receipt independently returned 628–629 on the public stitches release. The native checker verifies the premises. A second arithmetic audit reconstructs and evaluates the split from the receipt, with no LP solver. The binding script checks the emitted projection kinds, supports, minimum debits, indexes, finite panel hits and correspondence between audited leaf charges and the archived fit.

| Receipt | Frozen bank | Work | Peak bytes | E2 left of 55 | E3 left of 500 | Restricted E4 left of 309 |
|---|---|---:|---:|---:|---:|---:|
| issued | flex | 8,071,990,076 | 32,940,366 | 0 | 30 | ungraded |
| combined | four | 9,683,083,540 | 34,912,093 | 0 | 17 | 205 |
| final | nine | 9,697,197,875 | 34,940,623 | 0 | 9 | 165 |

All three also exclude the 861 prior assignments. The latter two exclude the separate distant assignment. The last two receipts use the same charged leaves. The later one carries additional premises for finite exclusions. Across the final 48-row cover, 23 inequalities receive positive split payments somewhere. The rest can matter for rejecting assignments without improving the LP objective. We preserved all charged rows of the local run and additional domain-search requests, including bank ID 791871. The branch study separately establishes which *complete* restricted domains follow from the replayed rows. Finite panel coverage alone cannot establish domain completeness.

The final proof has SHA-256 `dd88a35436f706f89bf9ca87e7c83f2fc83af8b67dd422a809465443c00254ff`. Its 4,915 ordinary rows and 10 rounded rows precede the 467-leaf split. Inspect `final/replay.json`, `audit.json`, `ordinal.json`, `binding.json` and `clause.json` for the verifier result, independent arithmetic, full bank-to-receipt mapping, selected assignment hits and extracted five-site condition. The corresponding runs in `panel.info`, `local.info`, `lift.info` and `joined.info` contain exact numerators on every route.

## Reusing child payments above a split

We visited the joined proof from leaves to root. Whenever both children were leaves, we solved the larger parent box using only the union of their paid rows, with all 1,441 original columns. Of 306 attempts, 292 strictly excluded 627. We accepted only the 216 that also maintained the minimum exact payment of 627.06283098184, then reconsidered their parents. This required 109,908 additional pivots. A merge can sacrifice the larger margin in one child. We kept both versions so the original regions remain available for pricing.

The resulting `folded` receipt verified 628–629 with **251 leaves**, down from 467. We retained the full 4,925 ordinary and rounded premises, including the additional support for domain checks. The leaf count fell 46.25%, the proof size fell 3.81% from 12,291,107 to 11,822,334 bytes, and replay work fell just 0.0402% to 9,693,298,636. Peak memory fell from 34,940,623 to 34,471,850 bytes. Future work on verifier efficiency should focus on the cost of checking and sharing projection premises. The independent arithmetic audit passed for the 251 leaves. The inheritance check in `folded/inheritance.json` confirms byte-identical premises outside the changed header and split tree. The smaller proof has SHA-256 `5ea36146090faecabbea36c8e164d23f6ae85e3cd44c5bb6452bbb5df5b4544c`.

## Reproduction

Run from the checkout root with the archived numerical environment. The output must be a new sibling of `split` under the futures archive because the proof builder resolves prior inputs relative to the results directory.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH
results=$(realpath ../ogi-phylo-results)
taskset -c 4 bash docs/atg/futures_split.sh "$results" \
    "$results/atg-futures.nXwQj86H/split-reproduction"
```

The test suite compares the scanner against direct matrix products, including mixed occurrence signs, tie order and empty slots. It validates extraction of an upper-box condition by exhaustive enumeration. It checks exact box arithmetic against exhaustive integer enumeration, split prices on a triangle, and rejection of altered projection references. The script reuses the archived LP menus and exact assignment panels. Alternative LP bases may change the payment choices. For a solver-independent check, replay the archived source and proof with the public verifier.
