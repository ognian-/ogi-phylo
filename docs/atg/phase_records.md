# Counterexample prices and global proof records

**No d1–d10 endpoint improved.** Every directed record run admitted a single inequality that rejected all 16 supplied prices. The divergence between that perfect coverage and zero new records persisted after restoring thousands of ordinary constraints on d1, d3 and d4. Coverage saturates too early to rank proof searches in this experiment.

The [verified intervals](phase_records_intervals.tsv) preserve both owners from [the previous study](next_records_intervals.tsv) on every tie. A lower endpoint counts as progress only if a fresh native replay beats the strongest earlier global proof on the same observations and scoring convention. All 18 distinct historical input files passed again. The two closed cases d5 and d9 received replay only. The [paired ledger](phase_records.tsv) covers the eight open cases and three deliberately weaker v2 starts.

## What was compared

Each pair used identical source and premise bytes. Both commands had 120 billion work units, 4 GiB and 480 seconds per call, with all intake, search, replay and publication charged. Record starts had width 16, 24,000 groups per pass and five passes. The older v2 starts had width 10, 12,000 groups and four passes. Actual work differed. The reported work excludes external point generation and additional independent replay.

* The control was `joint --widen-conflicts` from the preceding public build. The ten starts with identical input hashes in that study reproduced the endpoint, status, work and output hash. d4 now starts from 11,043.
* `joint --widen-counter` on the new public build used 16 advisory integer site excess vectors at the strongest known lower endpoint. It also kept C3 expansion, joint repacking and modular search. This comparison changes the prices and proposal policy together.
* Each older start used points derived from the stronger proof. This tests transfer from a richer bank. The archive calls the input `cold` for continuity. A separate negative control applied one permutation to the occupied site columns across all 16 vectors. It preserves support union, pairwise Euclidean distances, totals and value histograms, but can break the stored inequalities. Its only role is discovery.

| Starts | Mode | Calls | Converged solves | Work, billions |
|---|---|---:|---:|---:|
| Records | Conflicts | 8 | 31/48 | 72.045 |
| Records | Counter | 8 | 33/48 | 66.034 |
| Older v2 | Conflicts | 3 | 3/15 | 30.007 |
| Older v2 | Counter | 3 | 3/15 | 29.394 |
| Older v2 | Shuffled | 3 | 3/15 | 29.475 |

| Dataset | v2 start | Conflicts | Counter | Shuffled | Counter minus conflicts | Prior strongest |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 10,962 | 10,965 | 10,977 | 10,987 | +12 | 11,006 |
| d3 | 7,771 | 7,811 | 7,803 | 7,797 | −8 | 7,934 |
| d4 | 10,920 | 10,951 | 10,959 | 10,934 | +8 | 11,043 |

The two positive deltas measure rebuilding weaker proofs. On d1 the shuffled control did even better. On d3 the previous conflict mode beat both directed variants. On d4 the aligned vectors won this comparison. With only three converged solves out of fifteen in each arm, proposal quality, changing bank size and the resulting pivot sequence remain confounded. These results support retaining a portfolio of producers.

## A stricter point test

A candidate integer point assigns excess to sites and may also carry occurrence coordinates. Only the sites go to the producer. Feasibility is relative to an explicit finite family of inequalities. Such a point need not represent a realizable topology. [Point generation](phase_points.py) and [input staging](phase_records_points.py) check every original integer assignment and its budget by exact substitution before projection.

The primary d1, d3 and d4 families obey every saved hybrid row, including unpaid ingredients. On d2, d6, d7, d8 and d10 the original constraints are ordinary weighted, structural block and clause rows. A saved hybrid recipe can omit ordinary constraints that native search reconstructs. Checking the omitted rows found a violation in every one of the first 48 hybrid points.

| Dataset | Saved hybrid | Ordinary restored | Missing rows violated per original point | Repriced lower | Work, billions |
|---|---:|---:|---:|---:|---:|
| d1 | 463 | 11,628 | 3,738–5,279 | 11,006 | 12.021 |
| d3 | 557 | 4,794 | 189–352 | 7,934 | 21.236 |
| d4 | 407 | 3,464 | 35–598 | 11,043 | 22.164 |

The [supplemental run](phase_records_restored.py) began with a newly checked integer point satisfying both families on each case. Redistributing mass only between sites with identical coefficient columns produced 16 distinct vectors per case, including the original solution. We rechecked all 48 on the enlarged systems. Repeating the same record budget with these prices again yielded a single admitted proposal covering the entire sample on each case. These variants share many coordinates and all starting row evaluations. Their count overstates the diversity of the sampled relaxation.

## What survived publication

All 28 trials completed. Only the nine v2 starts emitted improved receipts. Fresh native verification received only the source and proof, under a separate 120 billion work unit, 4 GiB, 300 second budget per replay. [Independent arithmetic checks](response_proof.py) reconstructed the nine lower endpoints, including exact shape prices, rounded cuts and modular bonuses. No advisory price forms part of a global proof.

The [retained rows](phase_records_effects.tsv) tell a different story from the proposal counts. The winning d4 directed proof retained **zero shape rows**, despite hitting all supplied prices. The d1 shuffled winner also retained none. Any advantage in these two cases must be indirect, for example through a change in later C3 opportunities or the order of pivots. A useful next control would hold the ordinary bank fixed, vary only the proposed rows, and give every arm the same final solve to convergence.

We also evaluated the retained shapes and cuts made entirely from shapes, including unpaid cut ingredients. All three policies were scored against the same original 16 points, 16 disjoint variants from the same column classes, and 16 restored points per dataset. For each row $a x \ge b$ the normalized violation is $(b-a x)/\max_i a_i$. We fitted a probability mixture of rows maximizing the minimum violation over the first pool, then froze it. [The evaluator](phase_records_effects.py) checks the finite game bounds and held margins in rational arithmetic. A positive worst margin excludes that finite pool. It gives no global score guarantee.

| Case and producer | Eligible rows | Original margin | Held margin | Restored margin |
|---|---:|---:|---:|---:|
| d1 conflicts | 179 | 8/7 | 13/28 | 9/14 |
| d1 counter | 2 | 1/3 | −1/3 | 0 |
| d3 conflicts | 31 | 1 | 1 | 1 |
| d4 conflicts | 4 | 0 | 0 | −1 |

The remaining five files had no eligible rows. On d1 the six-row control mixture transfers better than the two directed rows, yet the control produced a weaker integer endpoint. Even a robust finite exclusion margin leaves open the cost of combining the rows with the existing packing.

For future pricing, optimize a fresh witness over the enlarged bank after each batch, preserve distinct surviving solutions, then measure how much the **reoptimized** bound moved. A failed search for another integer witness must remain unresolved until supported by a proof. Store the aligned and shuffled policies side by side, with the final replay and the no-shape ablation, to separate an actual proof ingredient from an indirect change to search.

## Reproduction

The archived [manifest](../../../ogi-phylo-results/atg-directed.LnrCh2No/records/run.json) has SHA-256 `2dc04c93922fdbf2da3d2c55af46a7850e0fb4a16ae6deb857326112b3d5ded5`. It pins every input, command, report, replay and point ledger under the study directory. From the repository root with the archived Python environment, the following commands validate the stored evidence.

```sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
export PATH=/tmp/larch-atg/env/bin:$PATH
A=../ogi-phylo-results
Q=$A/atg-directed.LnrCh2No
B=$A/atg-native-adapt.VO62Qkr5/final/install/bin/larch3
F=$Q/final/install/bin/larch3
python -B tests/topology_certify/counter_cli.py "$F"
python -B docs/atg/phase_records_test.py
python -B docs/atg/phase_records_grade.py "$A" "$Q/records" "$F" --check --jobs 2
```

To reconstruct a separate study, start with the archived checked assignments in `$Q/points`. A new directory receives the generated prices, command logs, trial proofs and replay tables.

```sh
R=$(mktemp -d "$A/replay-directed.XXXXXXXX")
python -B docs/atg/phase_records.py "$A" "$R" "$B" --stage controls --jobs 2
python -B docs/atg/phase_records_points.py "$A" "$Q/points" "$R/points"
python -B docs/atg/phase_records_restored.py "$A" "$Q/points" "$R/restored"
python -B docs/atg/phase_records.py "$A" "$R" "$F" --stage directed --jobs 2
python -B docs/atg/phase_records.py "$A" "$R" "$F" --stage restored --jobs 2
python -B docs/atg/phase_records_grade.py "$A" "$R" "$F" --jobs 2
cmp "$R/grade/pairs.tsv" docs/atg/phase_records.tsv
cmp "$R/grade/effects.tsv" docs/atg/phase_records_effects.tsv
cmp "$R/grade/intervals.tsv" docs/atg/phase_records_intervals.tsv
```
