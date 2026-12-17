# D10 complementary activations and sharing across split proofs

The [branch search](preserve_branch.py) obtains the new global 625 lower bound on U6. This experiment takes its 79 boxes as given. Repricing their exact certificates shrank the bank from **735 to 327 rows including dependencies**, with the **same 625** on the unmodified verifier. The upper bound remains 629. The proof uses all topologies with free internal states and fixed reference UA.

There is also a small, reproducible example of complementarity. On a fixed 134-row Q1 start **none of 378,439 dormant rows can increase the LP alone**. Two suffice together. Both lie outside the 95 rows nominated by the three strongest LP menus in this experiment.

## Root pricing

Each start keeps the positive dual support of the previous snapshot, with ordinals shifted through primitive insertions and cut recipes checked. It prices all remaining rows of the newer bank. Each cell below gives newly paid rows and the LP after a hard refit. The figures are fractional scores. The four transitions all use d10 and some share a destination.

| Parent to bank | Active and start | Old-face minimax | Threshold with backoff | Hard LP |
| --- | ---: | ---: | ---: | ---: |
| W4 to Q1 | 147 / 622.833077 | 1 / 622.846377 | 46 / 623.249401 | 82 / 623.500000 |
| Z to Q1 | 142 / 623.048169 | 1 / 623.050680 | 56 / 623.467478 | 82 / 623.500000 |
| Q1 to cap-r0 | 134 / 623.500000 | 7 / 623.501734 | 40 / 623.520881 | 64 / 623.522513 |
| cap-r0 to U6 | 141 / 623.522513 | 1 / 623.524124 | 67 / 623.593597 | 87 / 623.596666 |

The [threshold experiment](bundles_cap.py) keeps active constraints hard, caps the site sum, and minimizes the maximum normalized remaining deficit by separation over the entire dormant bank. It checks every omitted row and the dual against all original columns. For a binding budget with positive multiplier, the margin divided by that multiplier estimates the additional price beyond the cap. The target starts at the next integer and halves toward the initial LP until positive separation, with a numerical allowance of 0.0000001. Halving counts were 0, 2, 5 and 3. Only W4 crossed the original target. The predicted prices were 623.229382, 623.461664, 623.520815 and 623.593234.

The singleton comparison has an advantage. Its menu is the union of the three nominated supports and it knows the full LP stopping price. At each step it adds all rows with individual gain above 0.0000001. A dead end permits one interaction bundle from the current optimum. On Q1 to cap-r0 the first step required that rescue. The seven rows released 44 profitable singletons for the next step. Every run reached the full price to tolerance.

| Transition | Initial profitable / union | First profitable batch LP | Added by closure / rounds | CPU seconds old / threshold / hard | CPU seconds classify / closure |
| --- | ---: | ---: | ---: | ---: | ---: |
| W4 to Q1 | 72 / 122 | 623.183347 | 118 / 3 | 0.49 / 1.37 / 2.49 | 6.11 / 9.48 |
| Z to Q1 | 87 / 125 | 623.267510 | 124 / 3 | 0.69 / 10.21 / 2.51 | 8.11 / 15.38 |
| Q1 to cap-r0 | 0 / 95 | 623.500000 | 94 / 9 | 1.10 / 16.27 / 2.51 | 1.45 / 13.95 |
| cap-r0 to U6 | 47 / 124 | 623.546628 | 121 / 6 | 1.07 / 25.68 / 5.14 | 8.03 / 26.10 |

CPU includes all failed caps and hard refits. Data setup took an additional 2.55, 2.92, 2.75 and 21.97 seconds respectively. The two singleton timings are separate diagnostics. A hard LP is a useful first choice when the target lies beyond this snapshot. Threshold pricing can be useful under a row quota. Joint repricing helps when singleton closure stalls.

### An exact minimum pair

The archived start LP is exactly 1247/2 by a rational packing and matching assignments. In the 378,573-row cap-r0 bank the first 378,213 rows are Q1. An assignment of denominator 44 satisfies this entire prefix at 1247/2. Another of denominator 18 satisfies all 134 active rows and all 360 added cuts together at that same price. Thus every one-row extension has an attaining assignment. These assignments express fractional costs and occurrence variables.

A cross-generation search retained the second assignment's violated old rows, tried the most violated in batches of 64 down to one with the 360 new rows and removed old rows covered by each new exact assignment. At step seven one old row alone forced a gain against the new batch. The dual named one new cut, and a separate two-row fit confirmed it.

* Projection 230237 and rounded row 378567 yield a checked rational dual of **1699018754/2724969**, or 623.500213764. No smaller activation can lift this LP. Neither row occurs in the 95-row union. Projection 230237 is absent from every new cut's recipe.
* Greedy deletion from the seven old-face offers gave 309115, 370053 and 378507 with dual **195764916833/313976669**, or 623.501476898. Exact assignments witness failure after removing any one of these three. A locally irreducible bundle can exceed the minimum cardinality.
* Counts refer to added LP inequalities with the start held fixed. The rounded row has a recipe whose ingredients must be justified separately for publication. Neither increase crosses an integer. The witnesses and dual checks took 1.85 seconds to construct for the first stage and 3.45 seconds for pair search, excluding loading and independent checking.

The [summary check](preserve_dual_summary.py) rebuilds the integer bank from source recipes and compares the entire cached matrix and RHS before checking the rational witnesses. It also checks six distinct score-624 assignments from the branch search against cap-r0. All six pass every original constraint. U6 excludes each by between 1,395 and 2,133 rows. The old-face offer and the 77 individually unprofitable rows in U6's union hit none. Each point violates two of the 47 direct offers, two of the threshold offers and one of the hard offers. The residual rows together gave no gain on this start, yet adding them to the direct set unlocked a further 0.050038. The six points share structure and some informed bank growth. Their exclusion is a diagnostic, with the exhaustive split proof supplying the bound.

## Sharing threshold prices across boxes

Freeze the original split tree and restrict discovery to the union of its 703 paid rows. For each leaf use the inherited integer box and score budget 624. With matrix rows \(a_i\), debit \(b_i\), and positive scales \(s_i\), solve

\[
\min_{x,t\geq0} t,\qquad a_i x+s_i t\geq b_i,\qquad
375+\sum_{j<667}x_j\leq624.
\]

Initially \(s_i=\max(1,\lVert a_i\rVert_\infty)\). After a leaf pays a row, divide its scale by 64 once for subsequent leaves. This makes its deficit cost more and its normalized dual mass cheaper. The only history is the set of checked paid rows. A warm simplex basis carries across all boxes. Divide row multipliers by the budget multiplier, quantize to denominator \(10^{11}\), then charge every signed residual at the appropriate endpoint of the inherited box. The original leaf remains available if this fails. Every tested main replacement passed without fallback. A final coordinate descent choosing whole leaf proofs by union size selected the reverse traversal everywhere.

| Fixed tree strategy | Distinct paid | Total terms | Weakest exact leaf score | Pivots | CPU seconds |
| --- | ---: | ---: | ---: | ---: | ---: |
| Original branch proof | 703 | 10,125 | 624.000566501 | — | — |
| Hard LP on original union | 651 | 10,313 | 624.009031780 | 21,992 | 3.19 |
| Uniform threshold | 645 | 10,319 | 624.009014260 | 27,039 | 4.18 |
| Shared threshold forward | 472 | 10,207 | 624.007737293 | 23,637 | 5.02 |
| Shared threshold reverse | 448 | 10,175 | 624.006419746 | 21,605 | 4.60 |
| Further reverse deletion | 307 | 10,110 | 624.000013430 | 496,764 | 165.38 |

A [sensitivity run](preserve_dual_rates.py) changes the scale divisor and shuffles the links from each paid row to its future discount. Each shuffle uses one fixed permutation of the candidate union. The number of discounted rows follows each arm’s own history.

| Traversal | No discount | Divide by 8 | Divide by 64 | Divide by 512 | Shuffled at 64, seeds 74 and 75 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Forward | 645 | 564 | 472 | 429 | 634 and 650 |
| Reverse | 648 | 561 | 448 | 412 | 653 and 640 |

These are distinct paid counts. All 12 variants passed exact arithmetic on the full tree without fallback, taking 143.21 CPU seconds plus 17.00 seconds of loading. Correctly linking the discount to a reused row matters on this tree. The stronger divisor emerged after the main run. The two native publications below retain the original factor 64.

Reverse deletion tries each paid row once, least frequently used first with wider rows first on ties. Disable it across the whole tree and refit only affected leaves. Commit only when every changed leaf strictly excludes 624 under exact arithmetic. Otherwise restore that row and the existing leaves. The 2,186 hard refits are expensive. This is postprocessing on an existing proof, with no minimum-size guarantee.

| Published proof | Rows with dependencies | Bytes in proof.txt | Verifier work | Peak bytes |
| --- | ---: | ---: | ---: | ---: |
| branch/u6 | 735 | 3,914,867 | 1,919,637,768 | 20,256,132 |
| dual/u6-shared | 468 | 3,262,099 | 1,808,922,340 | 18,161,572 |
| dual/u6-delete | 327 | 2,889,421 | 1,746,247,082 | 17,723,358 |

The scripts restore dependencies, render fresh v6 proofs, run an independent audit and invoke the installed verifier. The combined four-arm run plus preparation cost 31.99 CPU seconds and deletion including reload cost 183.12 seconds, both excluding the external verifier. Smaller bank size has a modest effect on verification work because the fixed prior and the 79 boxes remain. Next test sharing during tree construction, expire rarely paid discounts when changing branches, and price the marginal cost of a new rounded row's ingredients.

An earlier speculative cap-r0 search loaded a growing pool without eviction and timed out at the solver's 180-second limit after 152 completed nodes and 73 conditional exclusions. It supplied no proof. The code now records that timeout explicitly. The retained proof comparison starts from the independent completed U6 tree.

## Reproduction

Run from the repository root with the archived Python environment, one BLAS thread, and the previous release of Larch3. The archive is `../ogi-phylo-results/atg-preserve.NpNf9xFy`. Its sibling `atg-bundles.I7Sm4FPE` supplies the previous banks and binary. The branch and growth archives provide fixed inputs. The commands below write to a fresh folder.

```bash
export PATH=/tmp/larch-atg/env/bin:"$PATH"
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
D=$(mktemp -d)
A=docs/atg
python -B "$A/preserve_dual_test.py"
python -B "$A/preserve_dual.py" "$D" w4/q1 z/q1 q1/cap-r0 cap-r0/u6
python -B "$A/preserve_dual_minimum.py" "$D"
python -B "$A/preserve_dual_pairs.py" "$D"
python -B "$A/preserve_dual_shared.py" --dest "$D"
python -B "$A/preserve_dual_delete.py" --dest "$D"
python -B "$A/preserve_dual_rates.py" "$D/rates"
python -B "$A/preserve_dual_summary.py" "$D"
```

For existing evidence set `D=../ogi-phylo-results/atg-preserve.NpNf9xFy/dual`, then run the two rational scripts with `--check` and the [independent verifier wrapper](bundles_integer_audit.py) on `$D/u6-delete` with `--binary ../ogi-phylo-results/atg-bundles.I7Sm4FPE/release/install/bin/larch3`. Both published alternatives check as 625 with upper 629.
