# Screened single-contact repairs on evolving grammars

**Incremental reuse saved 31.96% of access work versus a fresh singleton chart on the 18 ample-budget trajectories.** Final checked trees, committed source hashes and proof endpoints matched exactly. Capturing the first chart costs work, and all nine useful repairs appeared on that first call. The case for caching depends on expecting repeated measurements.

| Policy | Access work | Route work | Native CPU seconds | Complete calls | Immediate gain |
|---|---:|---:|---:|---:|---:|
| Pairs | 95,378,507 | 554,564,783 | 34.53 | 75 | 40 |
| Single | 85,827,569 | 545,013,845 | 34.36 | 75 | 40 |
| Reuse | 58,398,618 | 517,584,894 | 34.43 | 75 | 40 |

These [totals](../../../ogi-phylo-results/atg-realize.tKbsBRi2/screen-final/totals.tsv) cover the ample-budget stratum. Each arm saw 74 distinct committed source hashes in 75 calls. The entire degree-one projection matched at all 75 barriers, including 1,576 non-null root and envelope prices. In all three arms the public fixture improved from 67 to 65 and the archived loss case from 699 to 685 on the first request. The [audit](../../../ogi-phylo-results/atg-realize.tKbsBRi2/screen-final/audit.json) covers both cap settings, 75 trajectories, 450 searches, 321 attempts and 459 proof receipts. The two missed cases supply 2,641 enumerated derivations over seven snapshots per arm.

Removing the pair diagnostics saved 10.01% of access work. Reuse then saved another 27,428,951 units, or 5.03% of the cold singleton route spend. The [call records](../../../ogi-phylo-results/atg-realize.tKbsBRi2/screen-final/calls.tsv) show 169,706 extra units on first calls and 27,598,657 fewer units on the 57 later calls. Those later calls all reused rows, totaling 5,535 rows. The reported cache reached 193,600 bytes. Measured whole-process CPU times give no evidence of a speedup.

Each ample-budget trajectory saved access work versus Single. Two generated cases, `nest-002` and `test-004`, account for 57.2% of those savings. Natural cases d6 and d10 had no surviving contacts and together saved only 20,945 units. The [tighter comparison](../../../ogi-phylo-results/atg-realize.tKbsBRi2/screen-final/paired.tsv) completed 14, 17 and 19 of 32 calls for Pairs, Single and Reuse respectively. There were no admissions in this stratum and all seven final endpoints matched across arms.

## What happens at a first-call budget boundary

A separate [post hoc check](../../../ogi-phylo-results/atg-realize.tKbsBRi2/screen-final/boundary/calls.tsv) set per-call limits to the first debits measured under ample allowances. The final experiment adds 12 runs and 82 proof replays outside the primary totals.

| First request | Measured Pairs | Measured Single | Measured Reuse | Policies publishing at the Reuse limit |
|---|---:|---:|---:|---|
| Zero site loss, 67 → 65 | 80,719 | 77,400 | 78,628 | Single and Reuse |
| `loss7-022`, 699 → 685 | 660,432 | 646,715 | 655,012 | Single and Reuse |

At the lower Single limit all three attempts stopped under their caps on both fixtures. A measured debit need not suffice as an allowance. Tree [publication](../../src/larch3_plateau_pairs.cpp) limits Fitch assignment and verification separately to a third of the remaining budget. The stopped calls had no usable price. On the loss case at the Reuse limit, the two policies publishing the repair ultimately scored 631 versus 627 for Pairs, which skipped it. These six-round trajectories differ from the earlier four-job, one-quote gate study.

In the [earlier build](../../../ogi-phylo-results/atg-realize.tKbsBRi2/screen/boundary/calls.tsv) only Single published at the Reuse limit. The final [implementation](../../src/larch3_root_access.cpp) prices the candidate before deciding whether to save the chart. It estimates headroom for the remaining quote and any winning tree. Both boundary calls dropped cache capture and completed, spending 77,468 and 646,996 units with zero retained cache bytes. The estimate does not guarantee completion under arbitrary limits.

The [release comparison](../../../ogi-phylo-results/atg-realize.tKbsBRi2/screen-final/comparison.txt) uses the identical 75 primary runs and 12 extra trajectories per build. The primary comparison reproduced every admission, projected trace, endpoint and ample-budget work total. The new policy reduced tight Reuse work by 8,102 units to 28,309,740. Its two recovered repairs were confined to the post hoc tests. These results establish a change in affordability, with no demonstrated improvement in terminal scores.

## What the controls isolate

All three native policies can admit at most one missing contact after a proof-directed request. They share the same exchange producer, screen, 40-contact reporting panel, seed and one-job search slices. The screen uses sitewise lower costs to rule out contacts that cannot strictly improve the checked incumbent. The chart prices a coherent tree.

* **Pairs** is the existing screened `--post-request single` policy. It also computes degree-two diagnostics.
* **Single** adds `--access-singleton`. It builds a fresh degree-one chart on every call and omits pair prices.
* **Reuse** adds `--access-incremental` to the original policy. It uses the same singleton semantics and retains exact screen and chart information across calls within one trajectory.

Compare Single with Pairs to measure the cost of the additional diagnostics. Compare Reuse with Single to isolate reuse. The native [screen](../../src/larch3_root_screen.cpp) checks reference and terminal states, production membership and dependencies, remaps old contacts, and invalidates rows when applicable permissions change. The new incumbent can change the screen even on the same grammar. Access work already includes screening, chart construction, bookkeeping, quotation and any publication. Route work includes access. Neither is the total cost of the proof and search process.

## Inputs and comparison

The [design](../../../ogi-phylo-results/atg-realize.tKbsBRi2/screen-final/DESIGN.json) fixes 18 diagnostic founders and six rounds per trajectory, with 300M lifetime route units and 30M per access attempt. Requests determine when a quote is available. The measurements within a trajectory are dependent.

* Two earlier missed repairs come from the [public zero-loss fixture](../../tests/topology_certify/frontier.py) and the [supplemental loss study](../../../ogi-phylo-results/atg-frontier.hFN694A2/loss-study/targets.tsv). Two further stress founders come from that same archive.
* Six founders use the five original physical literals of [eight-triplet cases](frontier_trials.md) `test-000` through `test-005` together. This is a new initialization, independent of their earlier arrival order.
* Six additional generated cases group eight triplets into pairs, groups of four or a flat root, with two cases per layout. Each has four physical inputs.
* Natural d6 and d10 use their [archived initial trees](frontier_natural.md) without extra donors. They test overhead on changing grammars with little scope for missing contacts.

Pilot measurements on the earlier release informed these choices and seven tighter cap tests. The tight tests change only the per-attempt limit. They use 75,000 on the public fixture, 640,000 on `loss7-022`, 1M on `test-000`, `test-001` and `nest-005`, and 3M on `test-002` and `nest-002`. They test behavior near work limits. Cases and caps were selected for diagnosis, so completion frequencies should not be extrapolated to other workloads.

## Verification

The [driver](realize_screen.py) invokes the installed independent proof replayer on every result and reconciles verified evidence, endpoint hashes, per-call charges and route balances. At ample caps it compares the full degree-one projection at every matched owner, including per-root bounds, masks, reachability, prices, margins, ties, supports and selected witness bytes. It omits pair-only diagnostics and implementation counters. At tight caps a failed attempt gives no label. Later decisions can diverge, so only complete calls at the same round, committed source, witness and incumbent are compared for price and selected bytes.

An independent [enumerator](directed_oracle.py) prices every topology on both missed fixtures using four-state Sankoff with the fixed reference edge. It checks the unmarked and enabled optima and reconstructs the winning literal, parent contacts, UA and total. The cold screen is checked against all supports. The counted derivations repeat over snapshots.

## Reproduction

From the repository, with Python and NumPy installed, use a fresh destination and the pinned install.

```sh
prior=../ogi-phylo-results/atg-frontier.hFN694A2
archive=../ogi-phylo-results/atg-realize.tKbsBRi2
dest=$(mktemp -d)
driver=docs/atg/realize_screen.py
python3 -B "$driver" prepare "$dest" --prior "$prior"
python3 -B "$driver" run "$dest" --install "$archive/final/install" --workers 3
python3 -B "$driver" grade "$dest"
python3 -B "$driver" boundary "$dest" --workers 3
```

The final runs used CPUs 10–14 and executable `590c223ab0bb5891342c2658f471570307243fa9a881df8c1bc38e246ff37a48`. The archive's [plan](../../../ogi-phylo-results/atg-realize.tKbsBRi2/screen-final/PLAN.json) pins inputs, flags, executable and helper. Only the `runs` directory contributes results. The [earlier comparison](../../../ogi-phylo-results/atg-realize.tKbsBRi2/screen/PLAN.json) ran on CPUs 12–14 with the `reuse/install` executable `c6b8bd88…`. Its development checks in `pilot`, `dev` and `dev2` are excluded. The initial singleton pilot rejected valid improving tracebacks. The measured executable includes the fix.
