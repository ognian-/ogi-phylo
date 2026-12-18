# R17 · Founder rules, independent reuse and restart effects

**Keep the direct path protected.** At three repairs, persistence missed the only strict difference on the three previously held Startmat pairs. It picked the successful d4 donor in the original resolution and lost that signal when zero-change refinements were removed. Both d4 restart modes reached 14,227 through the same two strict K32 steps, with no common rule recovered from the other parent. This study changes neither the best known upper bounds nor any global lower bound.

## Recovering the historical schedules

* **d4.** [The early TBR result](../docs/atg/turns_results.md) started from a 14,229 tree. Two exhaustive sweeps found 1 strict pair among 66,208,376 attachment pairs, then 15 among 66,420,228. The later [autonomous reconstruction](RECONSTRUCTION.md) started from [14,513](../../ogi-phylo-results/universal-spr-grammar.Y6PJCZcr/runs/d4/initial-cold/witness.pb) and reached 14,227 with a much narrower search. Its [four-thread record](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/founder4/fresh-d4/run/optimization/RESULT.json) used seed 799403361, 424 optimizer seconds with 290 for SPR, 49 leader passes, 30 drift steps, 14 escapes and four saved alternatives. K32 spent 211,052,520 work. Its early K32 pass was flat. Two later passes on the settled grammar each gained one. Our pairs use the [separate R5 pilot](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/lead/adaptive/search), with 51 leader passes and 32 drift steps. All five starts tie at 14,229.
* **Startmat.** The [original](../../ogi-phylo-results/startmat-matoptimize-plateau.vovZicRi/baseline/verify/tree.native.pb) scores 59,946 including UA 2. The [serial native run](../../ogi-phylo-results/native-plateau-port.V9eldLOr/startmat-serial-native.log) granted 900 SPR seconds inside 2,400 seconds on CPUs 8,10,12,14, seed 799403361, 16 GiB. The [ledger](../../ogi-phylo-results/native-plateau-port.V9eldLOr/startmat-serial-native/LEDGER.jsonl) gives the significant costs. The first worker used seed 2718, width four, effective radius 128 and 720.42 seconds for 37 passes, exhausting 13 drift steps to reach 59,431. A width-one scout with seed 3124270844713469558 took another 131.90 seconds for three passes to 59,427. Enrichment went through 59,424 and 59,423 to 59,422 including UA 1. The full run took 1,322.89 seconds. A short cold solve has little opportunity to test that schedule.
* **Prepared Startmat frontier.** The [two-donor accounting](R13-donors.md) and [lineage](../../ogi-phylo-results/larch3-origins.nETEeRzn/startmat/README.md) separate generation of two 59,408 trees from their subsequent 59,407 combination and 59,406 indexed repair. We treat that pair as a historical positive control. A warm replay cannot establish the cold cost of reaching 59,406.

## What was measured

The [design note](../../ogi-phylo-results/larch3-r17.beSc2vA4/founder/forecast-plan.md) records the prediction before running the new d4 repair controls. All Startmat pairs are retrospective here. Donor 3 was a known positive K32 example. The four d4 pairs reuse one leader. Treat the results as mechanism checks, with no estimate of out-of-sample accuracy.

A rule identifies the **exact named descendant set and its complete partition into children**. Two equal parent covers with different partitions are separate choices. The raw view retains every refinement. The contracted view suppresses zero-change internal edges below the root for measurement only. A marks the first [Startmat input](benchmark-r16-startmat-inputs.tsv) or d4 leader, B its alternative. L starts from original bytes, N from a checked assignment of the same topology. Both pay for assignment. A restart can also change serialization and enumeration order.

For each rule private to one input, record its presence on four paths, own L and N and opposite L and N. The predictor counts rules always present on both own paths and absent from both opposite paths from initialization through indexed and pairs. Predict the larger count. At the third call, compare each input's better L or N total. Report a strict win only if that minimum beats both modes of the other input. This oracle minimum is a diagnostic control. No endpoint enters the predictor. An opposite hit means **independent rediscovery** because the trajectories never exchange rules.

| Pair | Persistent A / B raw | Contracted A / B | Step 3 A, L / N | Step 3 B, L / N |
|---|---:|---:|---:|---:|
| Late | 66 / 126 | 7 / 6 | 59,434 / 59,433 | 59,434 / 59,433 |
| Portfolio | 24 / 9 | 4 / 5 | 59,409 / 59,409 | 59,409 / 59,409 |
| Frontier | 531 / 1,089 | 68 / 76 | 59,429 / 59,430 | 59,431 / 59,431 |
| Prepared donors | 6,337 / 3,494 | 533 / 500 | 59,407 / 59,407 | 59,408 / 59,408 |
| d4-0 K32 | 154 / 157 | 154 / 157 | 14,229 / 14,229 | 14,229 / 14,229 |
| d4-1 K32 | 155 / 154 | 155 / 154 | 14,229 / 14,229 | 14,229 / 14,229 |
| d4-2 K32 | 154 / 189 | 134 / 126 | 14,229 / 14,229 | 14,229 / 14,229 |
| d4-3 K32 | 186 / 341 | 135 / 130 | 14,229 / 14,229 | 14,227 / 14,227 |

Startmat call three is current. The d4 indexed repair hit a work cap on at least one path in each pair. The [forecast table](benchmark-r17-startmat-forecast.tsv) marks these repair labels censored. Their flat early prefixes make the predictor essentially an input count. For d4 we separately intervened with up to three [K32 calls](benchmark-r17-startmat-k32.tsv) on the literal and assigned starts, with 500M work per trajectory. A flat call stops that menu. We carry the checked endpoint forward without adding work. These are separate search operators.

## What changed at the horizon

The [retention counts](benchmark-r17-startmat-reuse.tsv), [crossovers](benchmark-r17-startmat-cross.tsv) and [identity traces](benchmark-r17-startmat-switches.tsv) distinguish loss, convergent repair and persistence. Rule IDs are local to one panel and resolution. A and B have owner IDs 1 and 2. Each bit string starts before search and follows calls in order through wide or K32 pass three. Repeated inputs share a column. The [full traces](../../ogi-phylo-results/larch3-r17.beSc2vA4/founder/checked-report/rules.tsv) also include unchanged rules.

* **Portfolio shows directed replacement.** Both A paths recover five contracted B rules at indexed. At current both B paths recover all four persistent contracted A rules, IDs 9299, 10248, 11028 and 11448. Two replace choices on existing parent sets and two introduce missing sets. All five B rules private through pairs then disappear from both B paths. Counting only stability would favor B, just as its surviving alternatives are about to be replaced.
* **Frontier defeats a count forecast.** A reaches the lower total in both restart modes. Both A paths independently recover exactly one contracted B rule, 11759, during pairs. This rule splits five leaves into four parts on a previously absent parent set. No other crossover occurs at current. A higher number of surviving private rules need not imply better subsequent moves.
* **Late separates restart from takeover.** Neither side recovers any rule private to the other. The one-point apparent advantage of B normalized over A literal vanishes when A also gets normalization. The old positive donor pair still favors A, already ahead after indexed, with zero crossover.
* **d4-3 exposes resolution sensitivity.** Both B paths retain the same 284 of 341 original raw private rules at step three. Their acquisitions from A are disjoint, four and two rules respectively. After contraction B retains 119 and 125 of 130, with 118 common. B literal recovers six A rules at the first move and B normalized recovers none. The paths tie twice on score yet differ at the endpoint by 169 raw rules on each side and 12 versus 10 contracted rules. Exact L and N TBR work was 102,761,439 and 100,955,667.

## Journal admission at 12B

We reran the [R16 late comparison](R16-startmat.md) on the [R17 pilot](../../ogi-phylo-results/larch3-r17.beSc2vA4/pilot/larch3) with the original 12B family allowance. The journal path emits transitions during assignment and then independently verifies them. Budgeting three dense passes used to reject both current repairs. The [preflight calculation](benchmark-r16-startmat-cap.tsv) gives 678,283,578 and 678,313,736 cells. Two passes allow 899,615,001 and 899,579,942 cells after layout, enough for both repairs.

The [12B result](benchmark-r17-startmat-journal.tsv) now completes. Its [event table](../../ogi-phylo-results/larch3-r17.beSc2vA4/founder/journal/late-horizon-replay/matched.tsv) and [15 independent checks](../../ogi-phylo-results/larch3-r17.beSc2vA4/founder/journal/late-horizon-replay/checked.tsv) match the R16 13B diagnostic byte for byte. Search spent 7,174,950,946 direct and 10,226,758,507 family work including screening and one assignment. Intake and audit separately cost 229,946,074 and 202,802,380. Wall time was 217.54 seconds. Both family paths reached current. The protected direct fourth call still won with 59,431 including UA 1.

## Cold d4 check and independent receipts

The [one-thread R16 run](../../ogi-phylo-results/larch3-r17.beSc2vA4/founder/cold-d4/run/RESULT.json) used the original 14,513 source and no external donors. The 680-second SPR allocation left 420 seconds for the leader. It made 45 full passes with 27 completed drift steps and nine escapes to 14,230. The four saved alternatives and enrichment remained tied. K32 reduced the total twice to **14,228** in 206,865,465 work. The full run took 754.81 seconds. This misses the target by one. The one-thread run and historical four-thread reconstruction differ in both worker width and completed search, so the cause cannot be assigned solely to drift.

The [cold](../../ogi-phylo-results/larch3-r17.beSc2vA4/founder/cold-d4-check/checked.json), [warm L](../../ogi-phylo-results/larch3-r17.beSc2vA4/founder/k32-donor-000003-literal-check/checked.json) and [warm N](../../ogi-phylo-results/larch3-r17.beSc2vA4/founder/k32-donor-000003-normalized-check/checked.json) receipts each use a fresh, small certificate against the original observations and reference. All three verified with UA 0. Only the upper witnesses matter here. A separate R12 checker rescored the cold leader and winner and 27 d4 panel entries spanning both restart modes, both starts and both search operators. For Startmat we reused 54 panel entries tied to the R16 independent checks by SHA-256, score and UA. Counts include appearances in different pairs.

## Endpoint equivalence and next test

A second [pairwise check](benchmark-r17-startmat-endpoints.tsv) compares **all** rules at step three, including novelties absent from both starts. Portfolio converges to the same 11,610 contracted rules across all four paths. Raw A and B retain 20 and 7 differences under L and 24 and 11 under N. In late, equal scores leave 10 and 10 private contracted rules under L and 11 and 9 under N. Thus a score tie, an identical contracted grammar and identical raw structure answer different questions.

Use this distinction to forecast the **kind of next action**. Record which early replacements were independently recovered, whether the displaced parent set still exists, and the score change on each restart. Predict replacement on a shared cover separately from introduction of a missing cover. Include an indicator for resolution-sensitive choices. For K32, test whether the retained refinements support new attachment pairs across both ends of a cut. Withheld founders and producer types should be the evaluation units. Score predicted replacements, gains beyond both direct modes, and cost to first strict winner separately. The current sample supports keeping both resolutions for measurement and protecting the direct trajectory. It cannot justify a production ranking change.

## Reproduction

Run from the research root with the archived inputs and an unused output directory. Set `cpu` to an available logical CPU. The measurement tools use the existing private C++ checkers and Perl. Each optimizer and certificate process runs with `PATH=/nonexistent`. The historical cold schedule is wall limited, so completed passes may vary. The [d4 hashes](benchmark-r17-startmat-d4.sha256) pin the five warm inputs. The independent reopens use the original d4 source and compare named observations, reference, total and UA.

```bash
A=$HOME/github/ogi-phylo-results
W=$(mktemp -d)
P=publication/benchmark-r17-startmat
cpu=10
"$P-d4.sh" "$A" "$W" "$cpu" cold
"$P-d4.sh" "$A" "$W" "$cpu" single
"$P-d4.sh" "$A" "$W" "$cpu" k32
taskset -c "$cpu" "$P-build.sh" "$A" "$W/tools"
taskset -c "$cpu" "$P-traces.pl" "$A" "$W"
taskset -c "$cpu" "$P-summary.pl" "$W" "$W/final-report"
taskset -c "$cpu" "$P-compare.pl" "$A/larch3-r16.ukqoVen2/founder/census/private" "$W" "$W/endpoints"
"$P-pin.sh" "$A" "$W" "$cpu"
"$P-journal.sh" "$A" "$A/larch3-r17.beSc2vA4/pilot/larch3" "$W/journal" "$cpu"
```

The [archive](../../ogi-phylo-results/larch3-r17.beSc2vA4/founder/) preserves all per-panel file hashes, work counters and rule membership masks. The [K32 table](benchmark-r17-startmat-k32.tsv) reports the native literal digest. File SHA-256 values are in each `panels/*/files.tsv`. The distinction matters for different serializations of an equivalent tree.
