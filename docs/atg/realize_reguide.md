# Repricing a structural guide after the witness improves

**Repricing recovered one point on d10 and cost one on d6.** The other seven primary comparisons tied. The opportunity on d10 was already visible in the [full-proof runs](../../../ogi-phylo-results/atg-realize.tKbsBRi2/natural/), so this is a targeted mechanism test.

With `--proof-refresh-guide`, a full proof can retain its observation-dependent site blocks, incidence ranks and conflict clauses. On a new literal TREE, the [ranker](../../src/larch3_joint_guidance.cpp) checks both observation and reference hashes, recomputes per-site excess and re-evaluates the group pressures. Repricing only affects advisory priorities. The [witness receipt](realize_receipts.md) still carries its own distinct-state floor and checked upper. A stronger lower remains tied to its earlier verified proof.

## Matched outcomes

All runs started cold with 16 one-job slices. Each pair differs only in the refresh-guide option and output directory. Both arms used `--proof-refresh`. The table gives the common verified lower and each final checked TOTAL, which also equaled the independently verified upper in every arm. Work is the change in production including guidance plus native verification. The [full table](../../../ogi-phylo-results/atg-realize.tKbsBRi2/reguide/summary.tsv) reports child jobs and request work separately.

| Input | Lower | Refresh | With repricing | Guides repriced | Slices receiving one | Positive use | Extra proof work |
|---|---:|---:|---:|---:|---:|---:|---:|
| d2 | 480 | 497 | 497 | 3 | 16 | 7 | 82,872 |
| d5 | 392 | 393 | 393 | 2 | 10 | 1 | 234,667 |
| d6 | 825 | 854 | 855 | 4 | 15 | 6 | 186,890 |
| d7 | 3,189 | 4,269 | 4,269 | 4 | 14 | 4 | 1,196,181 |
| d7 wider, compact, keep | 3,836 | 4,269 | 4,269 | 4 | 14 | 4 | 1,837,931 |
| d8 compact, keep | 2,115 | 2,227 | 2,227 | 6 | 16 | 6 | 1,180,669 |
| d8 compact, pairs | 2,115 | 2,227 | 2,227 | 0 | 0 | 0 | 0 |
| d9 | 1,756 | 1,799 | 1,799 | 1 | 8 | 4 | 128,377 |
| d10 | 583 | 632 | 631 | 4 | 15 | 6 | 74,691 |

The nine comparisons cover seven founders. Each arm used up to 20M per proof and 65M for production including guides, with 120M verification. Wider d7 used 60M and 190M, respectively, for the first two limits. Compact keep includes `--proof-compact --proof-keep-guide`. The pair-only d8 control omitted the latter and had no structural bank to reprice. The pilot omitted d4 given its earlier pair guide and longer run time.

Of 34 successful refreshes in the treatment arm, 28 produced guides. The [child job ledgers](../../../ogi-phylo-results/atg-realize.tKbsBRi2/reguide/slices.tsv) recorded 108 slices receiving a repriced vector. Only 38 recorded a positive path, seed or regional target priority. This measures actual positive input to ranking. It does not show how many decisions would have changed. The 108 slices included 1,598 positively ranked paths, 2,383 seeds and one regional target. No regional target moved. Combined proof work rose 4,922,278 across the nine comparisons, about 1.35%. The largest cache occupied 9,252,968 bytes.

## Where the paths diverged

* On d10 both arms reached 635 before slice 8. The direct replacement with repricing reached 634, behind the control's 633. In slice 14 the repriced search found 631 via the replacement portfolio while the control reached 632. The repriced arm reproduced all 16 source and witness snapshots from the [earlier ordinary run](../../../ogi-phylo-results/atg-realize.tKbsBRi2/reguide/full.tsv), which checked 631 but only certified 634. It certified 631 for 24,417,346 combined proof units against the earlier 79,153,411. Child job work also rose 1,029,470 relative to the paired refresh control.
* On d6 both arms entered slice 15 at 858. The portfolio found 854 in the control. Repricing selected a direct replacement at 855, with only a pure refinement slice left. The result supports testing both orders when there is time to score both candidates. A single greedy comparison at slice 8 would have lost the later d10 gain.

All nine fresh controls matched the [earlier refresh trajectories](../../../ogi-phylo-results/atg-realize.tKbsBRi2/reguide/historical.tsv). Eight [additional d10 seed pairs](../../../ogi-phylo-results/atg-realize.tKbsBRi2/reguide/seeds.tsv) reproduced the same 16 snapshots per arm, yielding one distinct pair of trajectories. The 34 new runs supplied 166 verified proofs. Both the producing release and the earlier verifier replayed all of them.

## Reproduction

The [capture plan](../../../ogi-phylo-results/atg-realize.tKbsBRi2/reguide/PLAN.json) pins inputs, binaries and commands. With the sibling archive and Python 3.11 or newer, run

```sh
q=../ogi-phylo-results/atg-realize.tKbsBRi2
out=$(mktemp -d)
python3 -B docs/atg/realize_reguide.py run "$out" --prior "$q/natural" --install "$q/guide/install" --cpus 0,1,4,5,6
python3 -B docs/atg/realize_reguide.py grade "$out"
```
