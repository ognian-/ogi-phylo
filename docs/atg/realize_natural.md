# Updating the witness without rerunning the lower-bound search

A certified lower bound applies to all trees on its pinned observations and reference. After the optimizer finds a better tree, the next receipt can certify that literal's score and reuse the previous receipt for the lower endpoint. This separation is useful when the checked tree improves frequently. It also removes a source of guidance for the next search.

The initial experiment ran 50 uninterrupted 16-round shared trajectories. Fresh processes replayed every run with the producing release and an earlier public release. They agreed on the checked literal, commit chain and all 185 verified proofs. Of 91 attempted refreshes, 86 verified. We kept unresolved runs and failed attempts in the comparisons.

## Ordinary, reserved and witness-only passes

We used the [earlier eight cold-tree founders](frontier_natural.md), seed 799403361, one job per shared slice, no donors or imported proofs, no extra proof candidates, and the same search settings throughout. Each run allowed 20M production units per attempt, 65M total including guidance, and 120M total verification. All numbers in a row use the same observations. A dash means no certified interval.

Ordinary issues full proofs on improvements. Reserve holds work for a final proof. Refresh uses a witness-only pass when there is a verified lower and the best literal strictly improves the certified upper. Both uses the two options together. L is common to all resolved arms. The four U columns give the minimum verified upper. The checked column gives the actual best profiled literal. Its value matched in all four arms except on d10.

| Founder | L | Ordinary U | Reserve U | Refresh U | Both U | Checked |
|---|---:|---:|---:|---:|---:|---:|
| d2 | 480 | 497 | 497 | 497 | 497 | 497 |
| d4 | 3449 | 14498 | 14475 | 14477 | 14475 | 14475 |
| d5 | 392 | 393 | 393 | 393 | 393 | 393 |
| d6 | 825 | 863 | 854 | 854 | 854 | 854 |
| d7 | 3189 | 4279 | 4269 | 4269 | 4269 | 4269 |
| d8 | — | — | — | — | — | 2241 |
| d9 | 1756 | 1799 | 1799 | 1799 | 1799 | 1799 |
| d10 | 583 | 634 | 632 | 632 | 632 | 631 ordinary, 632 others |

Across the seven resolved founders, refresh narrowed four certified gaps and tied three. Each gain came from updating the upper. The first receipt already supplied each final lower. D8 exhausted verification before proving a lower, so it could never qualify for witness refresh in this comparison.

| Policy | Verified / attempts | Refreshes verified / attempted | Production incl. guide | Verification | Guided slices / 112 | Sum of U minus checked |
|---|---:|---:|---:|---:|---:|---:|
| Ordinary | 22 / 28 | — | 425,360,311 | 335,853,121 | 78 | 45 |
| Reserve | 19 / 19 | — | 378,193,219 | 223,772,526 | 43 | 0 |
| Refresh | 34 / 35 | 27 / 28 | 194,412,726 | 149,026,053 | 19 | 2 |
| Both | 28 / 32 | 21 / 25 | 174,546,268 | 127,888,465 | 19 | 0 |

Fourteen ordinary and refresh attempts both verified on the same grammar bytes and literal pin. They gave identical upper scores. The earlier lower always covered the full attempt's lower. Combined production, advisory and verification work was 388,344,265 versus 32,442,685 units for these matched attempts. This comparison excludes failures and unmatched actions. The table above includes them. These work counts exclude optimization, profiling and grammar requests, and do not estimate elapsed-time speedup.

Two exceptions matter for scheduling.

* **Guidance on d10.** Refresh removed guidance as early as slice 2. First graph and score divergence from ordinary came at slice 8. The certified gap improved by two points even though the checked score worsened by one. We saw identical post-search graph hashes on the remaining six comparable founders.
* **Repeated charges on d4.** A refresh needed about 4.7M production plus 5.3M verification units each time. The tenth refresh failed when only 2.07M production units remained. Aggregate work rose from 87.34M for ordinary to 119.67M for refresh. Combining refresh and reserve spent 88.60M and certified the final literal, but made four unsuccessful small draws before a deferral triggered the last pass.

## Compact proof and guide controls

D8 at the original 120M verifier cap and d7 with a 60M production cap per attempt and 190M total each supplied an independently sufficient mixed conflict cover. We also raised d8's verification pool alone to 1B. Compact denotes sending the small sufficient proof. Keep denotes deriving advisory weights from the pre-compaction evidence. These arms omit structural repricing, so a refresh here emits no guide. D5 served as an ineligible compact control.

| Case and caps | Checked | Ordinary interval | Compact interval | Compact plus refresh | Corresponding intervals with keep |
|---|---:|---|---|---|---|
| d8, 120M verification | 2241 ordinary, 2227 compact arms | unresolved | 2115–2274 | 2115–2227 | unchanged |
| d8, 1B verification | 2227 | 2115–2274 | 2115–2274 | 2115–2227 | unchanged |
| d7, 60M per proof | 4269 | unresolved | 3836–4279 | 3836–4269 | unchanged |

At 1B on d8, full refresh without compaction also achieved 2115–2227. Production plus verification cost 200.81M. Compact refresh cost 30.33M. At 120M the compact guide and kept guide both supported two guided searches without refresh. With refresh, a successful grammar request displaced the first guide before any search used it. On d7 the kept guide reached six searches without refresh and two with it. For each of the seven compact versus keep comparisons, including d5, the request sequence under the recorded fields and the source and witness hashes following each search matched. The [repricing study](realize_reguide.md) tests how to guide later searches after cheap refreshes.

## A budget boundary found during validation

A separate d9 diagnostic exposed a failure in the archived scheduler. A first pass spent 19,983,615 units. At a 40,000,000 total production cap the next refresh was given 16,385 units above its held 20M. It failed before completing the receipt. Since there was no explicit deferral, the final pass never ran. That left 20,000,100 units unused, U = 1809 and checked = 1799. A slightly smaller cap of 39,980,000 triggered a deferral and certified 1799 on the final pass. This case was chosen after observing repeated small draws on d4. It is a regression fixture, separate from the 50 runs.

The revised scheduler checks whether the surplus covers the last successful refresh's production and replay costs. It also releases the reserve when an unsuccessful refresh leaves a better checked literal outstanding. At 40M, the patched d9 run still failed its first refresh but used the final pass to certify 1799. The 39.98M control continued to certify 1799. Both replayers agreed at both caps before and after the change.

We reran all eight combined-policy cases using this fix (`55549a1c…`). Each matched its original checked tree and interval, including unresolved d8. Across the seven resolved founders all 21 refreshes now verified. Work fell to 173,570,254 production and 127,888,459 verification units. On d4 the scheduler deferred five times and avoided all four earlier failures. Its six successful refreshes still included the final witness at 14475. These eight reruns and four d9 boundary checks are separate from the original 50 runs.

## Evidence and reproduction

The archived [tables](../../../ogi-phylo-results/atg-realize.tKbsBRi2/natural/summary.tsv) use the pinned refresh executable `fabe1059…` and replay release `d7469a11…`. A 42-run plan covers the three primary policies and guide controls. A supplemental plan adds the eight runs with both options. The d7 zero-round pilot is excluded. Its only purpose was to confirm eligibility at 60M. One seed, pilot-selected cases and this specific scheduling implementation limit inference beyond the measured runs. The patched comparison changes the scheduler build. We checked the outcomes and measured work, without treating small work differences across builds as evidence of algorithmic effects. No new lower-bound method was tested.

Use the historical installations and a new destination. The recorded CPU sets can be changed through `--cpus`.

```sh
root=../ogi-phylo-results/atg-realize.tKbsBRi2
old=../ogi-phylo-results/atg-frontier.hFN694A2/loss/install
driver=docs/atg/realize_natural.py
dest=$(mktemp -d)
python3 -B "$driver" run "$dest" --install "$root/refresh/install" --legacy "$old"
python3 -B "$driver" run "$dest/reserved" --install "$root/refresh/install" --legacy "$old" --supplement --cpus 3,0,1
python3 -B "$driver" run "$dest/patched" --install "$root/guide/install" --legacy "$old" --supplement --cpus 2,3,7
python3 -B "$driver" grade "$dest"
python3 -B "$root/natural/edge/edge.py" "$dest/edge/initial" --install "$root/refresh/install" --legacy "$old"
python3 -B "$root/natural/edge/edge.py" "$dest/edge/patched" --install "$root/guide/install" --legacy "$old" --cpu 8
python3 -B "$root/natural/edge/compare.py" "$dest/edge"
```

Each capture invokes both replayers on the native artifacts. Grading compares the stored independent results and verifies the plan, pins, endpoint histories, charged work, previous lower references and strict upper eligibility. On the original host, `grade "$root/natural"` also checks the archived tables. The path pins refer to that installation. `attempts.tsv` distinguishes a receipt's own lower from the accumulated L. `paired.tsv` gives after minus before. `matched.tsv` matches the last attempt per source hash and literal pin within a case and policy. `requests.tsv`, `searches.tsv`, `skips.tsv` and `commits.tsv` retain the corresponding events. Replaying a historical version checks receipt compatibility without furnishing a second independent implementation of the mathematical verifier.
