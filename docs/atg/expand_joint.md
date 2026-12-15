# Do expansion gains survive the next shared search?

[Native method](NATIVE-EXPAND.md) · [Generated grammars](expand_generated.md) · [Runner](expand_joint.py) · [Paired analysis](expand_outcomes.py) · [Calls](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/follow/calls.tsv) · [Paired results](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/follow/summary.tsv)

**The immediate ranking can reverse.** With three additions on the 72 asymmetric examples, residual won 34 immediate comparisons against the first pass, saving 863 changes. After one joint round it won three and lost eight. Its final trees cost 44 more changes in aggregate. The five-seed examples went the other way. Contraction and spectral each saved 94 changes after search. Keep access to the first-pass derivation while testing an expanded one.

## Protocol

We used every input in the [generated experiment](expand_generated.md). Each case has an ordinary shared run, a base run enabling root repair, five runs admitting up to three new contacts and a full one-hop run with the same pivot restriction. The writer may already have admitted donors before root repair. The root pass includes the current grammar. All arms allow one joint round, a single search job, 60 seconds overall, 16 search seconds and five million work units per proof attempt with zero extra proof candidates. Root arms allow 100 million work units per call. The time and work caps are common across those arms. Actual work, accepted generations and proof counts vary. Full is a coverage reference. The three-addition arms hold menu size fixed.

For each run a fresh process replayed the saved evidence, comparing status, gap and both bounds. The grader checks every receipt against the recorded tree hash, price, UA, bounds and proof count. When the best lower and upper proofs come from different stages, both remain valid for the fixed observations. Root diagnostics have no authority over either bound.

The [first plan](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/follow/PLAN.json) used seed 799403361 for all 2,304 runs. There were 7,847 replayed proof entries. One ordinary run closed its gap. The other 2,303 runs hit the round limit. No run had pending work. In all runs the final checked TOTAL equaled the replayed upper bound. The standalone experiment used per-case seeds for its random order.

## First seed

Entries are sums over paired cases in the same family. A smaller TOTAL and a larger lower bound are better. Root wins and savings count strict improvements over the same call's first pass. Better, tied and worse compare final checked scores against base. Root work is in millions and includes the initial pass. The ordinary arm never calls this producer. Sums over independent examples are a description of the sample, with no interpretation as a single optimization interval.

| Family | Arm | Root wins | Root savings | Root work | Final TOTAL | Lower | Better / tied / worse |
|---|---|---:|---:|---:|---:|---:|---:|
| Prior 96 | Ordinary | — | — | 0 | 3,340 | 2,181 | 5 / 22 / 69 |
| | Base | — | — | 4.29 | 3,185 | 2,181 | 0 / 96 / 0 |
| | All six expansion arms, each | 1 | 1 | 5.06–5.28 | 3,185 | 2,181 | 0 / 96 / 0 |
| Five seeds, 120 | Ordinary | — | — | 0 | 12,948 | 9,386 | 14 / 49 / 57 |
| | Base | — | — | 26.53 | 12,771 | 9,393 | 0 / 120 / 0 |
| | Direct | 22 | 93 | 35.33 | 12,686 | 9,393 | 4 / 113 / 3 |
| | Random | 16 | 75 | 35.08 | 12,733 | 9,393 | 2 / 114 / 4 |
| | Contraction | 33 | 111 | 35.57 | 12,677 | 9,391 | 7 / 109 / 4 |
| | Spectral | 33 | 111 | 36.17 | 12,677 | 9,391 | 7 / 109 / 4 |
| | Residual | 22 | 93 | 35.58 | 12,686 | 9,393 | 4 / 113 / 3 |
| | Full | 120 | 561 | 41.55 | 12,503 | 9,389 | 21 / 81 / 18 |
| Seven seeds, 72 | Ordinary | — | — | 0 | 34,050 | 23,360 | 11 / 15 / 46 |
| | Base | — | — | 88.75 | 33,651 | 23,362 | 0 / 72 / 0 |
| | Direct | 29 | 728 | 130.10 | 33,726 | 23,362 | 2 / 63 / 7 |
| | Random | 24 | 629 | 128.30 | 33,694 | 23,361 | 2 / 64 / 6 |
| | Contraction | 29 | 705 | 129.33 | 33,732 | 23,362 | 3 / 60 / 9 |
| | Spectral | 30 | 733 | 130.49 | 33,749 | 23,362 | 2 / 61 / 9 |
| | Residual | 34 | 863 | 130.32 | 33,695 | 23,362 | 3 / 61 / 8 |
| | Full | 72 | 1,805 | 150.38 | 33,778 | 23,361 | 7 / 47 / 18 |

All seven root arms admitted a repair in 84 earlier cases, all 120 five-seed cases and all 72 seven-seed cases. The other twelve earlier cases had no seeds. Case 16's one-point improvement disappeared after further search. On [prior 63](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/follow/prior-063/ordinary/replay.json) ordinary search proved 14, while [base](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/follow/prior-063/base/replay.json) and every expansion ended at 14–15. This is a cost of the earlier root decision shared by all those arms.

With five seeds the residual fit is saturated. Direct and residual give identical scores. Spectral and contraction produce the same final literal in all 120 cases. With seven seeds spectral and contraction differ in only four final literals. No three-addition arm raised any individual lower bound over base on this seed. Full raised the bound in two five-seed cases and lost ground in three. The composition of the grammar can change what proof a limited search finds.

## Repeat with a second seed

The [second sweep](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/follow2/summary.tsv) used seed 173205081 for another 2,304 joint runs and 7,847 replayed proof entries. Across all 2,016 paired comparisons outside the random arm, root totals, final literal hashes and both bounds were identical between seeds. With a single job the search paths showed little sensitivity to this setting. Both sweeps use the same cases.

Random order changed the immediate total in 54 cases, the final literal in 38, the final total in 20 and the retained lower bound in one. Its second-seed trees saved 57 changes over base on the five-seed family and cost 42 more on the seven-seed family. The prior family still tied base. The ordering control alone can move the totals enough to matter when comparing small differences.

## A reversal in one ledger

In asym-000, both paths enter generation two at 963. The [base ledger](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/follow/asym-000/base/LEDGER.jsonl) admits a repair at 923, then a request at 584 and a search result at 531. The [residual ledger](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/follow/asym-000/residual/LEDGER.jsonl) instead admits 902, 609 and 544. Both retain an earlier lower bound of 371. The more promising tree after the first commit changed the continuation. This example was selected after inspecting the runs.

The `gain_keep_base` column sums positive differences only. A hypothetical chooser allowed to finish both paths on the seven-seed family and retain the cheaper tree would save 24 changes with residual. Taking every expanded improvement instead gave up 68 elsewhere. Full has 68 available and loses 195 elsewhere. This is hindsight requiring two continuations. A practical test must charge a shared budget for exploring both, including failed admissions and proof attempts.

## Reproduction

Run the [generation commands](expand_generated.md#reproduce) for both panels, setting `generated` to the parent containing `inputs` and `extra/inputs`. Use an installed public build and new directories.

~~~sh
bin=build/larch3
helper=tools/larch3_joint_replay.py
out=$(mktemp -d)
for seed in 799403361 173205081
do
  python3 -B docs/atg/expand_joint.py "$bin" "$helper" "$generated" \
    "$out/$seed" --workers 9 --seed "$seed"
  python3 -B docs/atg/expand_outcomes.py "$out/$seed"
done
~~~

Each plan hashes the binary, replay helper, runner and every input. The [first runner](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/follow/expand_joint.py) used the default seed before the explicit argument was added. The grader accepts the archived runner only with the original digest. It writes `summary.tsv` into a fresh result set. Individual replay files, ledgers and proofs remain in the per-arm directories.
