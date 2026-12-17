# Exhaustive local replacement and d10 split replays

**The verified interval stays 628–629.** A compact set of 15 projection claims rules out all 861 distinct integer site assignments assembled during discovery. The native checker verified those claims in the same version-six receipt as the 467-leaf lower bound. This establishes finite exclusions. A proof of 629 requires ruling out every feasible assignment at 628, including those outside the explored coordinate ranges.

## What changed when we searched for replacements

We kept the 1,210,600 inherited rows from the [previous study](repairs_branch.md) intact. A point has 667 integer site excesses and 774 auxiliary occurrence entries. Its objective is 375 plus the site sum. Even a point that satisfies every relaxation row may fail to correspond to a tree.

* Starting from 60 archived assignments at 628, one-unit moves grew the panel to 167. We fixed coordinates that never changed and took the coordinate-wise minimum and maximum on the other 24 sites. There are exactly **823** distinct site assignments at the target inside this box. The search visited 369,647 partial assignments. A separate unrestricted branch search found one point eight transfers from its closest member of the 167. We stopped two longer 32-coordinate box attempts before completion, so the 24-site count does not generalize to their larger domain.
* We minimized the sum of positive increases over each observed tree vector with the 628 budget fixed. LP separation followed by integer optimization found a point one increase from the **original 629 tree** after the first additions. It increases site 11 and decreases sites 39 and 57, with sites numbered from one. The earlier recurring increases at 372 and 411 are absent. A second point is one increase from the 631 tree. A third retains at least the 631 costs at 162, 498 and 528 and takes two increases. We checked each point against the entire matrix. These distances describe site costs, not edit counts in the grammar.
* We then enumerated every point at most one increase from the original 629 vector. Exactly **19** passed the open bank, each requiring one increase. Their coordinate envelope involved only 15 sites. Exhausting it against the lift bank gave **35** points, including all 19. The two boxes, the distant point, and the two 631-based points form disjoint sets of 823 + 35 + 1 + 2 = 861. The historical 60 and the 167 transfer panel are subsets of the 823.

The table grades all groups retrospectively on cumulative banks. Later panels and new rows were discovered adaptively. The counts measure separation, and cannot be interpreted as held-out predictive accuracy.

| Bank | Rows | Root LP | Old 60 | 167 transfers | 24-site box | 19 nearby | 15-site box | All 861 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| open | 1,211,572 | 626.491737 | 0 | 9 | 223 | 19 | 35 | 260 |
| locked | 1,211,825 | 626.493779 | 0 | 9 | 152 | 19 | 35 | 189 |
| lift | 1,211,834 | 626.493779 | 0 | 9 | 140 | 19 | 35 | 177 |
| screen | 1,211,848 | 626.493779 | 0 | 0 | 0 | 16 | 30 | 31 |
| each | 1,211,857 | 626.498086 | 0 | 0 | 0 | 2 | 5 | 6 |
| end | 1,211,872 | 626.498086 | 0 | 0 | 0 | 0 | 0 | 0 |

The original LP was 626.490590. The screen stage alone eliminates 146 witnesses with no measurable LP improvement. Its value would be missed by root-only LP ranking. The two most useful next diagnostics are hit rates after adversarial replacement and price changes inside the affected split leaves.

## Exactness and verification

For the one-increase search, a point at 628 within that distance has the form `tree − e_i − e_j + e_k`, including cancellations. Enumerating all positive first decrements and then all nonnegative single transfers in nondecreasing decrement order covers repeated decrements too. We first intersect exact bit masks for a 4,052-row subset. All 55 candidates pass through every potentially binding remaining projected row. A row with slack at least twice its maximum site coefficient cannot be violated by two decrements. There were 754,942 rows below that threshold. The 19 projected survivors received explicit occurrence lifts and passed every original row.

Both box searches use the two valid occurrence rectangle sums and the relaxed nonnegative site rows. After subtracting fixed lower payments, identical coefficient and debit tuples collapse. For each row, each prefix length and each remaining integer budget, a bounded knapsack recurrence gives the maximum possible payment from the suffix. A partial assignment is discarded only if this maximum is too small for some row. A shortlist of previously failed rows accelerates the search. Every complete assignment is checked against all remaining rows. All projected survivors admitted the fixed occurrence extension. We checked the mixed rows explicitly whenever the coordinate minimum was insufficient. A cap, failed extension or missing seed is an error. This gives exact counts of distinct site vectors inside each box, irrespective of how many occurrence extensions a vector admits.

The fitted bank uses ordinary, pair, triple, disjoint-center, fiber and hidden-projection constraints. Every shared site is charged with its multiplicity. For a fiber with index 2 the coefficients on center and partners are 1, 1, 1 and the bonus is 2. At larger indices they are 3, 2, 2 and the bonus is twice the index. Hidden-projection rows charge the projection at weight W plus each listed site, including repeated sites, and require W times its debit plus W. Numerical pricing is advisory. Only the dependencies used in the compact receipts receive native proof credit.

We repriced 64 leaves sampled evenly by their old exact margin and all 13 leaves reached by witnesses still alive at lift. Both fits started from the same 3,015 projected constraints in the previous proof. The treatment could add the 1,234 new rows. Of 77 fitted leaves, 43 gained more than 0.000001, with a mean gain of 0.003628 and a maximum gain of 0.038760. The minimum difference was −0.0000006 after numerical fitting and integer mass rounding. The fits took 41,090 and 41,725 pivots respectively. Forty new rows were paid. We evaluated each fitted combination in exact arithmetic using the cap 252 for exclusion of 627 and again with cap 253 for exclusion of 628. None of the latter charges exceeded 628. The full 467-leaf receipt still excludes 627.

| Receipt | Native work | Peak bytes | Verified lower |
|---|---:|---:|---:|
| Repriced leaves | 7,844,062,646 | 31,154,616 | 628 |
| Same leaves with the 15-row cover | 7,952,082,966 | 31,210,103 | 628 |

The cover greedily maximizes newly excluded witnesses. It comprises six fiber, eight pair and one triple claim. We make no minimum-cardinality claim. The covered receipt includes 13 fiber claims and one double-site hidden claim. Its proof SHA-256 is `4bb6656d3138ad275326713a119753d596b6ca2daf6b4436ea564b3b9d7c0dd9`. The original verified 628 owner retains precedence.

## Search beyond the recorded panels

On the last bank, unrestricted splitting reached 230 search nodes, 334,291 pivots, 438 scans and 2,018 LP solves in its 300-second budget. The search ended without a complete exclusion tree or a new witness. An earlier pilot had reached an infeasible restricted LP. The new fallback uses monotonicity of the site-only rows. When a row fails even at the componentwise maximum affordable vector, one unit of deficit priced at 254 suffices to exclude a 253-unit budget on that branch. A native replay would still be required for a completed proof. Machine frequency varied materially during the searches, so raw counts are more informative than wall time here.

A final integer search minimized increases relative to the 629 anchor on the end bank. Its first two restricted optima at distance two missed respectively two and one omitted rows when checked on the full bank. Reintroducing those rows consumed the remaining 115-second search budget without a verified replacement. The highest-value next experiment is to warm-start this restricted model from each prior incumbent, retain every separating row and split the distance-two domain by its pair of increases.

Both version-six receipts also passed the independent Python arithmetic audit. The covered receipt has 3,089 ordinary hybrid rows and 933 tree nodes. It retains the old global integer bound with higher verification cost.

## Reproduction

The archived phase lives at `../ogi-phylo-results/atg-stitches.OhN7cZKH`. In its `branch` directory, `total.json` binds panel hashes to the common order, records every stage and lists all 15 cover row IDs with their exact exclusions. The `covered/ordinals.json` map records the exact native hybrid line for each of the 15 selected bank IDs. The `total*.points` files use numeric shard order with the unnumbered file first. The `.info` files list per-menu input hashes, row ranges and numerical pricing. The `issued` and `covered` directories contain standalone native receipts. Each solver-guided trajectory depends on the LP implementation and wall budget. Use the archived panels for exact comparisons across environments.

From the checkout, run the following against the unchanged sibling results archives. The driver writes to a new directory and uses the frozen discovery menus. The 32-site exploratory attempts are omitted.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
S=$(realpath ../ogi-phylo-results/atg-stitches.OhN7cZKH)
X=$(mktemp -d ../ogi-phylo-results/atg-replicate.XXXXXXXX)
bash docs/atg/stitches_branch.sh "$S" "$X"
```

For a fast independent check of the public ordering and exact exclusions, rebuild the summary from the frozen panels. The unit tests compare 90 random finite boxes and a transfer neighborhood to brute force and exercise invalid coefficients, corner infeasibility and the cover selector.

```bash
python -B docs/atg/stitches_branch_test.py
python -B docs/atg/stitches_branch_summary.py \
  "$(realpath ../ogi-phylo-results/atg-repairs.F9LZ0XcE/branch)" "$S/branch" "$X/recheck" \
  open locked lift screen each end
cmp "$S/branch/total.json" "$X/recheck.json"
```
