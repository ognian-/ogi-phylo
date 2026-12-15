# Reserving the last proof on evolving grammars

Reserving a final attempt tightened the certified gap on four of seven comparable founders. The other three tied. Every improvement came from certifying a more recent witness. All lower endpoints matched. On d10 the reserve actually found a slightly worse tree. Keep the two objectives separate when evaluating the scheduler.

## Matched 16-round runs

Each row starts from a historical initial-cold literal with no donor or prior receipt. Both arms use the same seed, one job per shared search slice, no extra proof candidates, 20M production and 1B verification units per attempt, and lifetime pools of 65M production including guidance and 120M verification. Each trajectory is one unbroken native invocation. Each application of the reserve leaves the first proof unrestricted, then defers intermediate proofs if there is less than two passes' worth of production or predicted verification work. The last pass may use the remaining pools. The replay forecast rounds 125% of the largest prior measured verifier debit up and caps it at the per-attempt limit.

The table gives straight then reserve values. L is the common certified all-topology lower endpoint, U the smallest certified upper endpoint, gap is U−L and checked is the best profiled literal cost. A dash means neither arm established a bracket. Guided counts are out of 16 searches per arm. Edges count the initial and final writer DAG arcs. All final checked literals had actual UA cost zero.

| Founder | Initial | L | U | Gap | Checked | Guided | Edges |
|---|---:|---:|---:|---:|---:|---:|---:|
| d2 | 503 | 480 | 497 / 497 | 17 / 17 | 497 / 497 | 16 / 6 | 315 → 391 |
| d4 | 14513 | 3449 | 14498 / 14475 | 11049 / 11026 | 14475 / 14475 | 3 / 2 | 1757 → 2358 |
| d5 | 400 | 392 | 393 / 393 | 1 / 1 | 393 / 393 | 16 / 12 | 274 → 310 |
| d6 | 865 | 825 | 863 / 854 | 38 / 29 | 854 / 854 | 9 / 3 | 242 → 281 |
| d7 | 4291 | 3189 | 4279 / 4269 | 1090 / 1080 | 4269 / 4269 | 4 / 2 | 207 → 247 |
| d8 | 2311 | — | — | — | 2241 / 2241 | 0 / 0 | 100 → 139 |
| d9 | 1809 | 1756 | 1799 / 1799 | 43 / 43 | 1799 / 1799 | 16 / 16 | 38 → 47 |
| d10 | 644 | 583 | 634 / 632 | 51 / 49 | 631 / 632 | 14 / 2 | 447 → 645 / 603 |

The straight controller produced 22 verified receipts in 32 attempts, using 490,360,311 production and 455,853,087 verification units across eight founders. Reserve deferred 25 times and produced 19 verified receipts in 21 attempts, using 418,377,075 and 343,772,484 respectively. Equal caps allowed different actual consumption. Reserve lost 35 of the 78 guided searches and gained none. In d10 guidance first differed at search 3 and both grammar bytes and score first diverged at search 8. The other seven pairs had identical post-search graph hashes throughout. All 16 runs changed their initial writer at least once, with up to ten graph changes in d4.

## Failure analysis

Four main attempts ended before receipt production completed. Eight more failed verification within the remaining budget. A separate 2B-unit diagnostic verified all eight copied receipts in fresh processes. Those diagnostics cannot change the measured controller results. Work differences of a few units between replays can arise from the execution context.

* For d8 each first verifier consumed 119,999,995 units of 120M and the standalone check required 172,159,675. Neither arm had headroom to certify a later tree. After raising only the lifetime verification cap to 1B, d8 achieved L = 2115 and U = 2274 / 2227, gaps 159 / 112 and the same checked score 2227. Each arm now issued seven requests, used two guided searches and made six graph changes. In the same sensitivity d7 again tightened its gap from 1090 to 1080.
* A late d6 straight attempt cost 4,804,099 production units in the weighted phase. Its verifier stopped after 103,105,615 units. The standalone replay cost 292,150,435 against a prior-history forecast of 7,056,305. Limiting production can change the receipt family and sharply raise replay cost.
* For d5 reserve the final verifier needed 17,224,602 against a forecast of 15,934,072. The remaining pool covered it. The forecast has no guarantee even for a repeated phase.

These data support a separate policy for affordable first verification and a receipt-aware forecast that accounts for unfinished attempts. A cheap, independently replayable upper witness would help distinguish the cost of certifying the best tree from that of pursuing another lower-bound increment. Test the guide opportunity cost explicitly before adopting a default. One seed on eight pilot-selected founders cannot establish broad optimizer effects. Raising the d8 cap changed its later searches, so the two cap settings do not isolate replay cost on a fixed trajectory.

## Evidence and reproduction

The archive is `../ogi-phylo-results/atg-frontier.hFN694A2/natural`. Eight earlier 8-round feasibility runs with a different production cap are retained under `pilot` and excluded from all tables. The paired study used the sibling `long/install` executable with SHA-256 `0e25934d3dde3dddaa0cc8531a5907bbfdbb2024de5eda1328405d30740c4f9f`. The two `PLAN.json` files pin the input trees, executable, replay tool and commands. The saved `launcher.py` records the capture code at launch. The complete driver includes diagnosis and grading.

Run the following from the repository with Python 3.11 or newer and CPUs 0 through 3 available. Supply a new destination for fresh processes. The driver accepts `--cpus` with four comma-separated CPU IDs for a different host.

```sh
archive=../ogi-phylo-results/atg-frontier.hFN694A2
driver=docs/atg/frontier_natural.py
dest=$(mktemp -d)
python3 -B "$driver" run "$dest" --install "$archive/long/install"
python3 -B "$driver" diagnose "$dest"
python3 -B "$driver" grade "$dest"
python3 -B "$driver" run "$dest/high" --install "$archive/long/install" --high-verify
python3 -B "$driver" diagnose "$dest/high"
python3 -B "$driver" grade "$dest/high" --high-verify
```

Every capture starts the installed joint replayer as a separate process. It checks all included proofs, final checked literal and commit chain. Grading compares the stored replay output, verifies pins, ties ledger entries to snapshots, checks both lifetime budgets and the defer decisions, and recomputes endpoints. On the original host, grading the archived directories checks their existing tables without running the native code again. Absolute paths in the plans tie this check to that host.

The primary directory and `high/` each contain `summary.tsv`, `paired.tsv` (reserve minus straight), `commits.tsv`, `searches.tsv`, `skips.tsv`, `attempts.tsv` and `verification.tsv`. An attempt's U is the profiled candidate, K is the proof header target when available, and `cutoff_targets` lists actual receipt-channel targets. Advisory header leaves and sites can be zero at intake failure. Verification distributions group by terminal phase, lower-bound phase and completion status. Values for unresolved attempts are censored debits. Guidance identity compares the proof source and witness byte hashes and method, without inferring equality of every weight. Distinct file hashes alone do not prove a semantic grammar change.

## Follow-up with a compact cover receipt

A second executable (`39c99a06…`) ran the original 120M verifier design on d8 and d5 with a matched control for each scheduling policy. Only `--proof-compact` differed within each comparison. All eight 16-round runs replayed with identical results using both this release's installed replayer and binary and the earlier reserved build (`aefa04e9…`). The earlier build predates compact emission. These remain ordinary v2 proofs.

| Founder and policy | Compact | L | U | Gap | Checked | Guided | Verifier work |
|---|---:|---:|---:|---:|---:|---:|---:|
| d8 straight | off | — | — | — | 2241 | 0 | 120,000,000 |
| d8 straight | on | 2115 | 2274 | 159 | 2227 | 2 | 6,714,029 |
| d8 reserve | off | — | — | — | 2241 | 0 | 120,000,000 |
| d8 reserve | on | 2115 | 2227 | 112 | 2227 | 2 | 5,293,298 |
| d5 straight | either | 392 | 393 | 1 | 393 | 16 | 35,906,450 |
| d5 reserve | either | 392 | 393 | 1 | 393 | 12 | 35,906,448 |

For d8 the whole-domain conflict cover accounts for the complete certified lower endpoint, 1823 distinct plus 292 cover. Both fresh controls exhausted the 120M budget on their first receipt. Independent diagnostic replay took 172,159,673 units. The first compact receipts took 1,722,412 and 1,722,414 units, shrinking from 19,756,506 bytes to 46,238 and 46,239. Earlier builds left five verifier units unused on this first failed attempt, allowing more unsuccessful attempts. Compare like builds when counting failures.

Six compacted receipts matched the earlier high-budget receipts on source and witness bytes and both endpoints. Each omitted exactly 31,927 clauses and 36,168 weighted rows. Five also omitted one reprice row. Total verifier work over these six matched attempts fell from 1,033,366,509 to 10,745,525. The five guide-producing receipts changed from structural to pair guidance. Both low-budget compact arms reproduced the corresponding high-budget endpoints. This one eligible founder demonstrates a replay saving. The 14-point checked improvement over the low-budget control includes the effects of obtaining guidance and seven requests where earlier verification failed. On d5 the initial receipt had a refinement and subsequent receipts had split rows. No compact receipt was emitted, and all search graph hashes, checked scores and certified endpoints matched for each policy.

The `compact` archive contains per-arm evidence and `reference.tsv` for the six matched comparisons. See its README for reproduction.
