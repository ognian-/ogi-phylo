# Which end of a cut should get the larger search budget?

**The recursive lower bound preserved every exhaustive winner.** On ten previous best trees it reduced native work from 643,755,435 to 188,167,618. Restricting both attachment lists to 32 further reduced work to 108,544,201 and recovered both historical d4 improvements. A cap of 16 missed the first. All ten previous best scores survived exact one-step tree bisection and reconnection (TBR) and an independent search over exchanges of two subtrees.

[Historical owners](turns_intervals.tsv) · [Native prices](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/signal/quotes.tsv) · [Admissions](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/signal/admissions.tsv) · [Aggregate checks](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/signal/grade.log)

## Safe screening and a risk of truncation

Keep the reference as an observed extra leaf. Cut an edge and suppress the two exposed degree-two endpoints. Each component has a constant minimum parsimony score under rerooting. Each legal insertion edge supplies a four-state conditional Fitch set at each site. Attaching there and joining the components costs the two component minima plus one per site with disjoint insertion sets. A component consisting of a single leaf keeps that leaf as its only endpoint.

Write `h` for the old number of disjoint sites. We can skip an endpoint when its set is disjoint from the union of possible opposite states on at least `h` sites. This union is exactly the observed states on that component. A pendant insertion includes its observed leaf state, and joining subtrees cannot create a state. For a branch with incoming Fitch message `O`, every deeper insertion set is contained in the union of `O` and that branch's observed states. Apply the same disjointness test once to this envelope before visiting the branch. This proves safety for a search requiring strict improvement. A tie or uphill search needs an adjusted threshold.

The [offline driver](repairs_signal.cpp) retains all strict improvements relative to the starting tree. The native implementation can tighten its threshold after an improvement. The resulting pair counts can differ on positive controls. In both, a physical cut and attachment pair counts as one move even if another move produces the same topology.

| Previous bests d1–d10 | Pair prices | Skipped by cap | Native work | Child CPU seconds |
|---|---:|---:|---:|---:|
| Full | 8,400,081 | 0 | 643,755,435 | 35.48 |
| Full with branch envelopes | 8,400,081 | 0 | 188,167,618 | 7.13 |
| K32 | 112,040 | 8,288,041 | 564,138,427 | 30.33 |
| K32 with branch envelopes | 112,040 | 8,288,041 | 108,544,201 | 6.45 |

There were 105,953,272 possible moves. The bound removed 97,553,191 before shortlisting. These are standalone native charges, with timing from a shared, variably throttled host. Inputs are binary trees using the same consecutive pairing resolution and canonical leaf order as the offline study. The raw d4 fan has a separate [control](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/signal/raw.tsv).

| Earlier input | All strict pairs | First successful native K among 1, 2, 4, 8, 16, 32, 64 | Full native result |
|---|---:|---:|---:|
| d4 old | 1 | 32 | 14,229 → 14,228 |
| d4 second | 15 | 4 | 14,228 → 14,227 |
| d10 direct | 33 | 1 | 631 → 630 |
| d10 prefix | 403 | 1 | 635 → 634 |
| d10 size | 415 | 1 | 632 → 631 |

All 15 uncapped native minima agreed with the independent scanner. With the envelope toggled, all 30 comparisons at K0 and K32 preserved winner bytes, evaluation and skip counts. Across 90 calls we checked observation maps, stored literal scores and coverage. On the raw 14,229 tree the fan build applied 88 refinements and reached 14,228 at both K32 and K0, using 40,541,178 and 115,576,867 work respectively.

Each distinct K0/K32 output per input was offered to its historical grammar with zero search rounds. The external replay checked all 16 runs. Thirteen offers were admitted, including all six lower-price offers. All resulting scores equaled the offered prices. The second d4 K0 and K32 trees added 21 and 23 edges respectively at the same score. The three declined ties were d4, d7 and d8. These runs consumed 492,534,114 work and returned zero lower-bound receipts under the small preflight budget.

**Why K16 failed.** The first d4 winner has 11 × 2,031 possible endpoints. The left move alone relieves four of seven old clashes. The right alone relieves zero and creates six more. Its local cost ranks 36–43, but its optimistic disjointness bound ranks 18–31. Requiring both ends to fix an existing clash loses the only improvement. After safe filtering, the [diagnostic ranks](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/signal/audit/old/wins.tsv) are 2 and 26 by bound, local cost and traversal order. The second win starts at ranks 1 and 7. Native arc numbers break ties differently.

A useful alternative keeps K endpoints on the smaller component by number of physical positions and all safely screened endpoints on the larger one. Original positions survive any cap if eligible. [Retrospective coverage](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/signal/recall.tsv) at K4 retains all 16 d4 winners and 33/33, 230/403 and 262/415 on the d10 controls in offline order. The symmetric K4 cap retains zero of the d4 winners in this order. Capping the smaller side alone at two finds the first d4 winner and 10 of the 15 second winners with 73,233 and 73,812 pair prices. Symmetric K32 keeps all 16 at 85,700 and 89,472. Raising the smaller-only cap to four costs 119,403 and 120,372, so this test favors the symmetric K32 setting when recall matters. The [pair counts](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/signal/slots.tsv) use a fixed threshold and exclude list construction costs. This alternative was chosen after seeing d4 and needs fresh testing.

## Can a repaired d10 site vector steer the tree?

The previous [1,226 distinct relaxations at 628](turns_results.md) are suggested targets. They need not be realized by trees or cover all possible optima. Add observed-state count minus one per site, totaling 375, to the archived excess vectors. For current costs `c` and target `q`, set `E(q) = sum(max(c - q, 0))`. The current 629 tree has minimum E of five over eight nearest targets. Every sampled target needs costs to rise at one-based sites 372 and 411.

An exact operator prices all these targets together. Each action deletes clashes `D` and introduces clashes `A` at the joining edge. All other component costs stay fixed per site. The new excess is

```
E'(q) = E(q) + A · [c >= q] − D · [c > q]
```

The [frontier scan](repairs_signal_front.cpp) groups identical deltas and the [grader](repairs_signal_grade.py) multiplies the two incidence matrices into [all targets](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/signal/responses.tsv). Of 2,786,680 moves, 718,281 needed a pair price to cover all moves through 631.

| New price | Moves | Distinct cost changes | Targets with smaller E | Cost changes increasing both 372 and 411 |
|---|---:|---:|---:|---:|
| 629 | 10,802 | 14 | 1,225 | 0 |
| 630 | 41,172 | 131 | 1,226 | 1 |
| 631 | 77,525 | 609 | 1,183 | 8 |

No single move through 631 got below E of four. Equal cost changes suffice for this immediate operator. Keep separate physical trees when forecasting future moves.

We ran 24 steps each on the eight nearest and eight more sampled without replacement. Preference was a new record first, then price plus eight times E with a short tabu on recent cuts and up to three price units of slack above the best. Most steps restrict cuts to those with a clash at some overpaid site before moving. Every fourth step opens the menu. Two steps per eight also permit ties among cheap uphill candidates. A second targeted run disables these kicks. The price control removes target pressure and uses an ordinary cut filter. The shuffled control relocates excesses and deficits within equal alphabet sizes, preserving starting distance and price. Its E refers to its own placebo target. These exploratory runs share a horizon and have different work.

| Treatment | Pair prices | Sum of smallest E reached | Sum of smallest E at 629 |
|---|---:|---:|---:|
| Initial | 0 | 102 | 102 |
| Target | 147,430,071 | 59 | 73 |
| Target without kicks | 104,732,388 | 58 | 73 |
| Price | 218,145,125 | 95 | 95 |
| Shuffled targets | 157,095,465 | 101 | 101 |

The closest approach reached E of three at prices 630 and 631. The best feasible tree remained 629. The [recombination check](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/signal/combine/results.tsv) admitted all 19 distinct recovered tied trees other than the original, in groups of six from the same historical grammar. They added 1,280 edges across four independently replayed runs, using 74,262,373 work, with no price improvement. This is a strong reason to evaluate signed response against actual admissions and continuation value.

### Follow-up on the 60 later survivors

The [tree's 667 site costs](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/signal/site629.tsv) give literal costs 6 and 4 at sites 372 and 411. Subtracting the observed-state minima gives excesses 3 and 2. Compare the [later sample](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/branch/last.points) with that same tree using [independent direct repricing](repairs_signal_survivors.py). Each of the 60 requires increases at sites 69, 372, 411, 495 and 588, and decreases at 318, 385, 612, 621 and 624. These are one-based positions. At 372 the change is +1 for 43 assignments and +2 for 17. All need +2 at 411, so changing only the joining-edge mismatch in one TBR move cannot suffice.

The [12 prior and 48 fresh site vectors](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/signal/last.tsv) start at E of 9–11 and 8–12 respectively. Across the fixed physical menu, each assignment's best response at either 629 or 630 reduces E by exactly one. Fifty improve at 631. The smallest remaining E is seven. This screen measures distance to a sample of relaxation points and supplies no feasibility certificate.

## Independent search and checks

The [path search](repairs_signal_swap.cpp) exchanges the two exterior subtrees of each unordered pair of nonadjacent edges. Condition on each of four states at the first path vertex. Advance along the path by combining each lateral sibling with the conditional Fitch sets, tracking cost relative to the cheapest start state at that site. Fixing the start affects at most two edges before adding the exchanged exterior branch, so relative costs zero, one and two suffice. At the end, join the last sibling with the incoming subtree, add the other exterior branch's mismatch at the start, and minimize over the four states. This leaves every internal state free.

The [scan](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/signal/cross.tsv) found 19,150 ties and zero strict gains over 3,849,264 comparisons on the ten previous bests. It missed both d4 historical wins. Up to three strict sweeps moved the earlier d10 trees from 631 to 630, 635 to 632 and 632 to 630. A separate [eight-step TBR search](../../../ogi-phylo-results/atg-repairs.F9LZ0XcE/signal/kick.log) allowing uphill moves failed to improve d1, d3, d4 or d10. These finite neighborhoods leave all four open intervals unresolved.

[Tests](repairs_signal_test.py) rebuild physical alternatives by graph surgery and reprice them independently at 1, 67 and 133 sites. They check all strict TBR prices, both-end counts, exchange counts, exchange ties, minima and exported trees. The driver also checks every selected cost-vector transition against a fresh tree traversal.

## Reproduction

From the repository root, use the historical result directories alongside the repository and Python with NumPy and the existing study dependencies. Commands below recheck archived tables and immutable native call receipts. For a new run use a fresh sibling archive with the same release directories, create its signal directory and omit `--check`. The native harness pins work to CPU 15.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
R="$(realpath ../ogi-phylo-results/atg-repairs.F9LZ0XcE)"
S="$R/signal"
cd docs/atg
for driver in lab swap front slots rank; do
    src="repairs_signal_$driver.cpp"
    if [ "$driver" = lab ]; then src=repairs_signal.cpp; fi
    g++ -std=c++20 -O3 -march=native -Wall -Wextra -Werror "$src" -o "/tmp/repairs-$driver"
done
python -B repairs_signal_test.py
python -B repairs_signal.py "$R" audit all 1 --check
for arm in target descent control shuffle; do
    python -B repairs_signal.py "$R" "$arm" d10 24 --check
done
python -B repairs_signal.py "$R" kick d10,d1,d3,d4 8 --check
python -B repairs_signal_native.py "$R" screen --check
python -B repairs_signal_native.py "$R" live --check
python -B repairs_signal_cross.py "$R" raw --check
python -B repairs_signal_cross.py "$R" cross --check
python -B repairs_signal_recombine.py "$R" --check
python -B repairs_signal_slots.py "$R" --check
python -B repairs_signal_grade.py "$R" --check
python -B repairs_signal_survivors.py "$R" --check
/tmp/repairs-rank < "$S/rank.in" | cmp "$S/rank.log" -
```

The Python checks use the archived executables in `$S`. For a fresh run install the rebuilt `/tmp/repairs-{lab,swap,front,slots}` as `$S/{lab,swap,front,slots}` respectively. The rank input is the one-tree serialization of the old d4 owner with horizon 1 and seed 788039, using [serialize](cursors_signal_attach.py).
