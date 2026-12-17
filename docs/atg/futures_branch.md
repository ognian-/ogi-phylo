# Exact distance layers for d10

**Every possible 628 tree needs at least three units of increase over the verified 629 site vector. At exactly three units only the following three cost vectors remain possible.** This statement follows from complete enumeration against native-verified inequalities. No full discovery bank, floating-point optimization result or assumption of topology realizability is needed for the exclusion.

| Original E3 panel ID | Increase one at each site | Decrease one at each site |
|---:|---|---|
| 52 | 69, 411, 588 | 39, 57, 543, 624 |
| 223 | 372, 411, 459 | 39, 328, 543, 612 |
| 229 | 372, 411, 498 | 39, 543, 612, 624 |

Site numbers are one-based. The first column uses zero-based assignment IDs in the original 500-vector panel. All three require increasing site 411 and decreasing sites 39 and 543. A surviving vector is an assignment to inequality variables. We do not know whether any tree attains it. The global interval remains **628–629**, and larger distances are still possible.

## Domain and exact check

Let t be the archived verified 629 excess vector and x any candidate 628 excess vector. Both use the same per-site singleton floors totaling 375. They sum to 254 and 253 respectively. Write E for the sum of positive increases of x over t. Then the sum of decreases is E+1. Repeated sites must be allowed on either side. The two multisets can be disjoint after cancellations. This distance is measured in parsimony units, independent of how many topology edits or grammar expansions realize the change.

The primary v6 receipt in `split/final` has 4,925 ordinary hybrid rows and 467 exact split leaves. The native checker first validates its premises. An independent program reconstructs every ordinary row from the receipt, then evaluates the split arithmetic. We retain only rows with no positive occurrence coefficient and drop any negative terms, a valid relaxation for nonnegative variables. The final d10 projection retained all 4,925 rows. This works here because every retained inequality is an unconditional premise. No branch decision or local score enters this enumeration.

* For E up to one we enumerate a first decrement followed by a transfer, permitting the increase to cancel a decrement.
* For E equal to two, we enumerate all 222,778 unordered pairs of increased units including repeats, then test every feasible multiset of three decreases.
* For E equal to three we fix the first two increased units and use a bit mask over every possible third site. The three increases range over 49,679,494 unordered multisets. All four decreases remain unrestricted.

If a nonnegative row already fails when only one chosen decrement is made, further decrements cannot help. This makes the per-site masks safe. The same test applies to partial tuples. Sparse tight rows are tried first. A failed complete check promotes the first separating inequality to a shared queue. Passing the queue always triggers a scan of all remaining rows. For E2 the final certificate needed only 77 learned rows to finish after 153,567 promising decrement tuples. For E3 it needed 186 after 62,018,735 tuples. A search cap or invalid input aborts the calculation. Small exhaustive tests compare with direct multiset enumeration including repeated sites, partial masks and word boundaries.

The native-derived E0, E1 and E2 sets are empty. The E3 projection has exactly nine survivors. Two supplementary v5 receipts carry independently verified fiber claims, all at zero packing weight. We check their observation and reference identities against the v6 record, reconstruct their charges from source and apply them to the nine survivors. Four claims eliminate two vectors and seven more claims eliminate four additional vectors. The three survivors in the table have compact IDs 2, 3 and 4 in that nine-vector order. The v5 receipts retain their own bound of 627. We use only their unconditional inequalities alongside the stronger v6 receipt.

## How discovery and rechecking interacted

The [previous bank](stitches_branch.md) had 1,211,872 rows. Its complete E2 and E3 projected searches produced 55 and 500 assignments respectively, all lifted to 1,441 columns and checked against every original inequality. Two E2 assignments contain a repeated site. The 55 cover 27 different increased pairs. A supplemental E4 search on flex used the 37 sites ever increased in these two panels for the four increases, while permitting all five decreases. All 91,390 such increase multisets yielded 309 checked assignments in total. This last result is restricted to that choice of increased sites.

| Cumulative bank | Rows | Numerical root LP | E2 left | E3 left | Restricted E4 left |
|---|---:|---:|---:|---:|---:|
| first | 1,211,889 | 626.498086 | 13 | 196 | 309 |
| stage | 1,211,897 | 626.498086 | 8 | 130 | 309 |
| margins | 1,213,868 | 626.498878 | 8 | 130 | 309 |
| flex | 1,213,911 | 626.498878 | 0 | 30 | 309 |
| more | 1,213,917 | 626.498878 | 0 | 17 | 239 |
| four | 1,213,940 | 626.498878 | 0 | 17 | 205 |
| square | 1,213,946 | 626.498878 | 0 | 14 | 192 |
| nine | 1,213,948 | 626.498878 | 0 | 9 | 165 |
| Two fiber supplements | | | 0 | 3 | 121 |

Panel membership and proposals evolved during discovery. These are retrospective coverage measurements. The flex stage eliminated every remaining E2 assignment and 100 E3 assignments without a visible root LP gain. The 121 remaining E4 assignments were filtered on the restricted discovery panel only. We make no general E4 exclusion claim.

For unrestricted splitting we retained the simplex basis and a small separation queue containing previous leaf supports, promoted E2 and E3 separators and new offers. Full scans periodically refresh it and always guard integral acceptance. The margins run took 150 nodes, 239,808 pivots and 1,172 solves, with 379 queue scans, 16 full scans and 881 retained new rows. It produced a verified relaxation assignment at E9, outside all enumerated panels. An additional pair in high rejected it. This demonstrates why closing a short-distance layer cannot by itself prove a global optimum.

For the compact proof we started from old paid support plus a greedy cover. Eight E2 assignments survived, all rejected by the same additional row, 791871. The analogous E3 check left 33, of which five supplemental basis rows removed 16. The remaining coverage was transferred to the final native proof. All final distance claims were then recomputed from the issued receipts. A last wider search with 72-arm menus and a 42-million-comparison limit per point found no further rejection. Editing one operand of 89 known fiber claims yielded 12,823 and 44,517 projected supports in two trials. Neither the single-support screen nor the 4,143 and 11,261 subsequent fiber tests removed another survivor.

## Reproduction

The following check uses the frozen 629 anchor, three native receipts and a fresh output directory. Set the environment as shown and run from the checkout. The domain conclusion is computed independently of the discovery matrices. The anchor SHA-256 is `402ade4d15f1a54f4c9c6cd8e7f2f15fc9f6769597f6517fc062bea855a6ed01`.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
A=$(realpath ../ogi-phylo-results)
F=$A/atg-futures.nXwQj86H
B=$A/atg-stitches.OhN7cZKH/release/final/bin/larch3
T=$A/atg-repairs.F9LZ0XcE/signal/site629.txt
X=$(mktemp -d)
P=docs/atg
python -B "$P/futures_branch_test.py"
g++ -std=c++20 -O3 -march=native -shared -fPIC "$P/futures_branch.cpp" "$P/repairs_branch_moves.cpp" -o "$X/native.so"
python -B "$P/futures_branch_native.py" "$X/native.so" "$F/split/final" "$T" "$X/final" --binary "$B" --triples
python -B "$P/futures_branch_join.py" "$X" "$F/split/final" "$X/compact" "$F/branch/fiberproof" "$F/branch/fiberproof2" --anchor "$T" --binary "$B"
```

The archive holds `branch/final.json`, `final.triples`, `compact.json` and the full panel cross-check in `grade.json`. To reconstruct the discovery sequence from frozen menus and the issued split receipt, use `bash docs/atg/futures_branch.sh "$F" "$(mktemp -d)"`. It includes the larger banks, numerical trajectories and supplementary probes. The LP trajectory and time-limited unrestricted split can vary with hardware and solver versions.
