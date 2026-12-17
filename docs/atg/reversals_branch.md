# d10 at 628 through four units of increased site cost

If a 628 tree exists, it must spend **at least four more mutations** than the archived 629 tree on sites whose scores increase, offset by at least five saved mutations elsewhere. With exactly four increases, only **14 cost vectors** remain after the checked screens below. The global interval remains **628–629**. A surviving vector is an assignment to inequality variables. Its realizability by a tree is open.

The new [native receipt](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/branch/issued) binds 4,960 rows to one reference and observation set. The 467 leaves of the [earlier split certificate](futures_split.md) still make the 628 lower bound. Extra rows at zero payment supply independently verifiable inequalities for the distance calculation. Verification consumed 9,812,993,508 work units and 35,075,232 peak bytes. SHA-256 of the receipt is `d4165805a281197dd45fed68a2ffa4cd2f41523dffcab30af730a7d92a4f6223`. The finite assignment enumeration and the subsequent path checks run separately from the native lower-bound calculation.

## Why only 220 site columns suffice

Let t be the archived excess-cost vector and x the excesses of any 628 tree over the same singleton floors. The floors sum to 375 and the two excesses sum to 254 and 253 respectively. For E equal to the sum of positive increases of x over t, there must be E+1 decreases. Both multisets may contain repeated coordinates. Their supports are disjoint after cancellation. E measures cost redistribution, independently of topology-edit count.

The checker reconstructs each inequality and confirms that every site coefficient is nonnegative and every occurrence coefficient nonpositive. Setting all occurrence variables to zero preserves feasibility of the ordinary rows. Each site column unused by *all positive leaf payments* must be zero in any 628 solution. Otherwise remove one unit from this column and set the occurrence variables to zero. This gives a 627 vector satisfying every paid inequality. It may now route to a different split leaf. Every leaf contradicts 627 using only its own paid rows and path bounds, so that change of route cannot help. This argument uses the hybrid proof itself, including its exact arithmetic, and would fail on a lower bound inherited solely from a prior receipt.

All 122 positive sites of the anchor are among the 220 paid columns. The reduction is exact. The previous E4 screen [restricted increases to 37 sites](futures_branch.md) chosen empirically. We now enumerate all 100,290,905 four-increase multisets over the provably sufficient domain, along with every compatible five-decrease multiset.

For each sorted triple of increases, a bit mask represents the potential fourth sites. For any proposed decrement i, each row demands its coefficient at i less the anchor slack and contributions of the triple. Intersect the masks of fourth sites supplying the missing amounts, excluding cancellations. Testing only some rows here enlarges the candidate set safely. A five-level capacity calculation across the masks rejects fourth sites with fewer than five possible decrement units even before accounting for shared demands. The recursion intersects the surviving masks with partial joint tests. Further decreases can only increase the demand. Full tuples must pass all rows. A failed row joins a reusable list for subsequent prefix pruning. A work or result overflow is an error.

| Stage | E3 | E4 |
|---|---:|---:|
| Previous main native proof alone | 9 | 213 |
| Full discovery bank plus both previous fiber supplements | 3 | 124 |
| New single native receipt, independently enumerated | 3 | 58 |
| Site-543 path witnesses from the three E3 and 37 E4 cases | 0 | 21 |
| Two additional site witnesses | 0 | 19 |
| Five more adaptive path witnesses | 0 | 14 |

The full-domain sweep found 48 new E4 assignments over the former 165 on the previous main receipt. Three of these 48 survive the larger discovery bank. The new receipt uses thirteen separating rows selected from the full scan, carries all eleven fiber rows and includes the fifteen latest projection offers. Overlapping rows are included once. The last fifteen excluded 66 of 124 E4 assignments without appreciably changing the numerical root relaxation, 626.50209049. The fresh native reconstruction left zero assignments at E ≤ 2 and exactly the same three E3 and 58 E4 assignments as the full discovery bank. Its E4 search visited 587,842,464 decrement prefixes and promoted 337 separators.

For [path exclusions](reversals_dual_verify.py), equality on a checked unit projection forces paths between terminals with identical projected words to be constant on the projected sites. If the word appeared in disconnected components, merging them in the contracted projected tree would allow deletion of a positive-cost cycle edge, improving the projection below its valid floor. The postfilter shares equalities true in every tested vector and adds the conditional equalities separately. It checks every proposed path has endpoints of different states on the charged site. For each pair it verifies connectivity of one path's endpoints off the other using forced constant components with a different letter from the other path. Such paths require separate mutations. More paths than the assigned absolute cost contradict that assignment. The hidden-completion cases in [the structural checker](reversals_growth_check.py) independently remove 18 of 124 candidates, all already removed by the final linear rows.

The [enumeration](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/branch/certified.json) and [postfilter](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/branch/expand.json) use zero-based site indices. Each E4 move starts with four increases and ends with five decreases. Remaining indices in the 58-vector order are 1, 12, 13, 18, 24, 34, 39, 41, 48, 49, 52, 53, 54 and 57.

## Separate searches without an E limit

A 180-second unrestricted split search warm-started separation on 5,528 rows, including earlier paid leaves. It visited 496 nodes with 580,678 simplex pivots and 33 full scans, retained 2,002 additional separators and timed out. No exclusion or assignment follows from this partial tree.

A second search starts from the three E3 and 124 E4 assignments and explores single-unit transfers. A compact mask intersection nominates successors. Every accepted successor is lifted to 1,441 columns and checked against all 1,213,959 signed inequalities. The cap was 8,000 unique candidates **including the seeds**, so the last wave is partial. An independent C++ checker traverses the parent forest, applying and undoing changed columns to maintain exact slacks, and checks all 1,213,974 rows with the fifteen new proposals appended. It reproduced every earlier acceptance and scored all new inequalities in about 35 seconds including loading, with 15,884,243,008 signed coefficient updates.

| Discovery cohort | E5 | E6 | E7 | E8 | Total |
|---|---:|---:|---:|---:|---:|
| Full earlier bank plus fiber rows | 710 | 2,020 | 2,955 | 400 | 6,085 |
| Plus 15 linear rows | 337 | 1,120 | 1,765 | 354 | 3,576 |
| Plus hidden-completion screens | 332 | 1,090 | 1,730 | 354 | 3,506 |

The independent [29-path recombination experiment](reversals_dual_transfer.py) rejects 1,184 of the 3,576, including 13 rejected by the hidden-completion screens. That leaves 2,335 for those particular screens. The intersection uses the ordered `remaining*.points` cohort and its linear-to-input map in `branch/recheck.json` against `dual/remaining.json`. These counts concern sampled higher layers only. Even eliminating the remaining E4 assignments would leave a global proof obligation.

## Reproduction

Run from the checkout with a fresh output directory. The distance proof requires only the binary, new receipt and source, anchor, path lists and checker code. Omit the optional cases argument to skip the separate disjunction check. The default reruns native verification. In the archived run the first issue command already replayed the proof, and the layer pass reused that exact binary and proof digest via `--cached-replay`.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
A=$(realpath ../ogi-phylo-results)
R=$A/atg-reversals.kWiz1OWq
B=$A/atg-futures.nXwQj86H/release/final/bin/larch3
T=$A/atg-repairs.F9LZ0XcE/signal/site629.txt
P=docs/atg
X=$(mktemp -d)
python -B "$P/reversals_branch_test.py"
g++ -O3 -march=native -std=c++20 -shared -fPIC "$P"/{futures_branch,repairs_branch_moves}.cpp -o "$X/old.so"
g++ -O3 -march=native -std=c++20 -shared -fPIC "$P/reversals_branch.cpp" -o "$X/solver.so"
python -Bu "$P/reversals_branch.py" "$B" "$X/solver.so" "$X/old.so" "$R/branch/issued" "$T" "$X/certified"
python -Bu "$P/reversals_branch_after.py" "$R/branch/issued" "$X/certified.json" "$T" "$P/reversals_dual_witness.json" "$X/expand.json" "$R"/growth/{cords,multi,expand}.json --cases "$R/growth/cases.json"
```

The postfilter expects fresh enumeration output. A cached JSON alone cannot prove completeness. Six tests compare the fourth mask search with brute force including repeated units and 64-bit boundaries, exercise projection rejection, compare shared equality classes with direct derivation, and check both transfer enumeration and incremental signed arithmetic. Rebuild the larger experimental study in a new child directory with `bash docs/atg/reversals_branch.sh "$A" "$R/reproduction"`. The time-limited split trajectory is hardware-dependent.
