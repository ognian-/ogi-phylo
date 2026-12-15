# When the same contact enters a different physical grammar

[The physical intervention study](../../../ogi-phylo-results/atg-realize.tKbsBRi2/actions) pairs native submissions on fresh synthetic founders. Its primary outcome is the checked TREE score after a common donor and two search slices. Smaller scores are better. The verified global gap and charged work are separate outcomes. Every candidate has its own solve and external evidence replay.

## Design

[The generator](realize_trials.py) starts each case with four literal trees on two competing root partitions. It fixes one anchor available both at the previous stage and now. Three partners on the same root are selected without the continuation donor.

| ID prefix | Partner rule |
|---|---|
| 0 | Cheapest optional pair now |
| 1 | Cheapest optional pair at the previous stage after removing the first choice |
| 2 | Seeded random draw from the remaining current alternatives |

For each partner the exact same two named parent-to-child contacts enter the writer in three ways.

| Submission | Physical interpretation |
|---|---|
| `packed` | One jointly optimized donor TREE with both changes |
| `graft` | Same topology, one donor with the earliest retained root genome for that partition and descendant assignments optimized conditional on it |
| `split` | Two donors, one for the anchor then one for its partner |

The clean comparison of stored labels is graft against packed. Both submit one TREE and the terminal observations and topology are identical. The assignment change at submission can alter which child alternatives meet on a physical node. The chart remains free to reassign every internal state when pricing a derivation. Split additionally changes the number, content and order of literals.

Each case also has a hold, an anchor-only submission and a cross-root pair in two donors. All twelve candidates receive the same subsequent donor and two unguided search slices of one job each. A job budget equalizes attempts and may result in different work or wall time. Every proof attempt receives 250,000 production work units. Proof candidates outside the incumbent sequence are disabled.

The native controller stages all files before admission. Only the successive **committed** physical charts determine the prefix, action and arrival scores. The exogenous file can enter the writer only after the action donors. The frozen generator's continuation costs and all terminal outcomes stay out of choice preparation. The held solve and independent replay may run before fitting finishes. The held choice file was frozen with SHA-256 `eeb65b9390f5ca2fcca645e04c2ce8d0e7268243acdcf63676446769a0402e93`. The held report checks the decision-file digest before reading any of those results.

## Why the physical label changes the price

For these founders, two literal donors on one root partition can supply independent triplet choices **if their stored root labels also match**. With a new label the packed donor may contribute only its own topology. Reusing an old label can let the writer combine both choices with previously seen alternatives. The extra cost of assigning that label on the submitted TREE is observable and does not have to recur on any selected derivation.

There is a useful sufficient condition. Suppose the ordinary assignment would create a new root label. Moving its bit vector into an existing root class preserves that vector as a choice and keeps every old derivation. It may add further combinations. This argument concerns that immediate insertion in this family. If the ordinary label already matched another class, a later donor would have matched it, or search chooses a different trajectory, the same inclusion argument need not apply.

## Held results

**A worse donor label can unlock a better topology.** Reusing a stored root genome increased the number of available topologies in all 180 fixed-contact comparisons. The submitted TREE cost more in 174. Of 73 immediate chart wins, 70 came from a more expensive donor. There were no immediate chart losses.

The [60 held founders](../../../ogi-phylo-results/atg-realize.tKbsBRi2/actions/held.tsv) each supply three matched partner choices. The table sums these 180 comparisons per submission method. All verified upper bounds equaled the corresponding checked terminal scores. Paired lower bounds were unchanged.

| Method | After action | After next donor | Terminal | Verified gap | Work |
|---|---:|---:|---:|---:|---:|
| Packed | 76,601 | 76,509 | 62,563 | 40,051 | 1,372,784,545 |
| Graft | 76,438 | 76,364 | 62,490 | 39,978 | 1,593,879,979 |
| Split | 76,574 | 76,492 | 62,501 | 39,989 | 1,212,796,013 |

Graft retained 67 wins and zero losses at arrival. In 30 of those wins the terminal comparison reversed. At termination graft won 37 comparisons and lost 30, saving 73 points overall. After summing all three partner effects within each founder it won 22 founders and lost 16. The additional 221,095,434 work units came mostly from verification. Split saved 62 terminal points in 23 wins and 17 losses, with 159,988,532 fewer work units than packed. The within-founder sums favored split on 13 founders and packed on 13.

Two held cases illustrate why an immediate gain is an incomplete scheduling target. Both compare partner 1 on identical submitted topologies.

| Case and method | Submitted donor | After action | After next donor | First slice | Terminal |
|---|---:|---:|---:|---:|---:|
| test-047 packed | 477 | 477 | 477 | 422 | 398 |
| test-047 graft | 487 | 475 | 472 | 414 | 375 |
| test-046 packed | 508 | 502 | 502 | 428 | 394 |
| test-046 graft | 510 | 502 | 501 | 456 | 420 |

[Per-candidate totals](../../../ogi-phylo-results/atg-realize.tKbsBRi2/actions/held/candidates.tsv) show variation by partner. For partner 0, graft saved 89 terminal points versus packed, outweighing a 17-point loss for partner 1 and a one-point saving for partner 2. Thus reusing a root genome is worth an explicit alternative in an action menu. Selecting it universally would ignore both verification cost and the different continuations. The [paired rows](../../../ogi-phylo-results/atg-realize.tKbsBRi2/actions/held/packing.tsv) use positive saved values when the alternative reduced a score or meter.

Across all 1,680 runs, the native writer admitted all 2,100 action donors and all requested missing contacts appeared. The common next donor was submitted in every run. Twelve training and eight held submissions left their session unchanged. All 5,040 proof attempts passed replay, and every independently enumerated physical prefix, action and arrival price matched the committed chart.

## Training evidence

Across 80 training founders, every one of the 240 grafts exposed more topologies than its packed counterpart. Graft cost more on the submitted TREE in 235 comparisons. Still, in 75 of the 76 immediate chart wins the grafted TREE cost more. The important diagnostic for a donor is the score of newly accessible combinations after state optimization.

Training grafts saved 189 points on insertion and 157 after the common donor. They saved 214 points at the terminal literal, with 42 wins and 26 losses. In 25 comparisons an arrival advantage became a terminal loss. The 482,895,172 additional work units included 488,066,787 more verification units, offset in part by reductions in other categories. Total native CPU rounded to 138 seconds for graft and 139 seconds for packed. These timings describe one concurrent run.

## Audit

[The runner](realize_actions.py) validates native inputs against their pins, the exact commit sequence, the three physical chart optima using independent stored-grammar DP, the named contact additions, and the final literal including its reference edge. It compares all replayed brackets and witnesses to the native results. A separate finite enumeration groups donor bit vectors by root partition and stored root genome, then varies exactly those bits available in each group. Its before, after and next-donor prices must match. Folding all such groups by partition yields an optimistic comparison within this generated family. This comparison conveys no universal lower-bound authority.

The work column adds intake including file hashing, lifetime chart, membership, producer, publication and trace counters, proof production including guide, verification, price and recovery work. These are additive meter units. External helper CPU and native wall time are separate columns. The three partner comparisons within each founder are correlated. The tables count repeated paired observations and report sums, not independent samples.

## Reproduction

Use an archived build of Larch3, the data under `physical/`, and Python with NumPy. Set `ROOT` to a new study directory for a fresh run or to the archived study directory for checks. Set `INSTALL` to the Larch3 installation directory and choose a CPU list available on the host.

```bash
PY=python3
RUN=docs/atg/realize_actions.py
CPUS=4,5,6,7,8,9,10
"$PY" -B "$RUN" "$ROOT" train --cpus "$CPUS" --install "$INSTALL" --launch --grade --report
"$PY" -B "$RUN" "$ROOT" held --cpus "$CPUS" --install "$INSTALL" --launch
```

Once the model has written `geometry/choices.tsv` and `geometry/freeze.json` with its `choices_sha256`, grade the held runs.

```bash
"$PY" -B "$RUN" "$ROOT" held --cpus "$CPUS" --grade --report
```

For archived data, run these checks in place of solving again. Input manifests record absolute paths to the original files and executable.

```bash
"$PY" -B "$RUN" "$ROOT" train --cpus "$CPUS" --check --report
"$PY" -B "$RUN" "$ROOT" held --cpus "$CPUS" --check --report
```
