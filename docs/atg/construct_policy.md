# How long do constructive gains survive?

[Protocol and receipts](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/policy/freeze.json) · [Held roster](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/policy/7719313/roster.tsv) · [Checked trajectories](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/policy/7719313/history.tsv)

**On the held panel, wide saved 258 points over ordered after eight further jobs.** The paired average was 4.03 points per founder, with a 95% bootstrap interval of 2.70 to 5.39. Nearly all of that difference had already appeared at admission. Four of the 52 initially winning branches eventually lost. For proof search, keeping an existing certificate helped on some switches. Dividing a fixed new budget between two owners usually weakened the resulting lower bound.

## Intervention

The [design](construct_policy_freeze.py) was sealed before dispatch of the new 64-founder synthetic panel. At the fourth job the [selector](construct_policy_select.py) reads the ordered binary witnesses for each founder’s twelve actions. It maximizes the spread of two-step terminal prices among tied best eligible first moves. It breaks ties by lower fourth-job score, then action name. This intentionally concentrates opportunities to improve tied choices. Each founder still contributes exactly one comparison. No forecast of outcomes following admission enters selection. The [launch manifest](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/policy/7719313/launch.json) also pins the spectral predictions.

At each chosen snapshot the [runner](construct_policy_run.py) restarts three separate copies of the shared grammar. Ordered uses the historical eligible order. Lookahead breaks immediate ties by the second price. Wide considers positive exchanges at both steps beyond the usual eligibility filter. Strict proposals are materialized and admitted. Each branch then buys four rounds of two unguided search jobs with the same seed. The original source and ordered snapshot stay fixed across arms. After admission, every branch owns its grammar, proofs, accounting and terminal tree. The [audit](construct_policy_audit.py) reconciles native commits and charges with independent replay and checks the named basis, internal-state score and reference edge at every commit. [Standalone comparison](construct_policy_parity.py) reissues the donor from the literal fourth-job tree.

The primary contrast is the ordered terminal score minus the wide terminal score on seed 7719313. The 95% percentile interval uses 5,000 paired whole-founder resamples and seed 2781. Historical panels 7719310 through 7719312 are descriptive. All panels use synthetic founders. Scores and proof sums here measure paired effects across unrelated alignments. They cannot change any d1–d10 endpoint.

## Matched trajectories

All 256 founders had an eligible branch. The selected action had positive spread for 17, 20, 15 and 24 founders in panel order. All 768 histories completed eight more jobs, and all 768 standalone comparisons matched the shared intervention including every emitted donor file. The 760 strict admissions preserved exactly the score of the proposed literal. No admission here shows further immediate savings from recombining that donor in the chart.

| Panel | Ordered final | Lookahead final | Wide final | Wide saving at admission | Wide saving at end | Final wins / ties / losses |
|---|---:|---:|---:|---:|---:|---:|
| 7719310 | 19,956 | 19,930 | 19,725 | 196 | 231 | 39 / 19 / 6 |
| 7719311 | 20,103 | 20,085 | 19,927 | 217 | 176 | 36 / 15 / 13 |
| 7719312 | 19,864 | 19,823 | 19,767 | 174 | 97 | 31 / 14 / 19 |
| **7719313 held** | **20,461** | **20,429** | **20,203** | **253** | **258** | **46 / 13 / 5** |

[Paired stage results](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/policy/history_summary.tsv) show held savings of 253 → 268 → 251 → 216 → 258. The additional savings after admission average 0.08 per founder with interval −1.11 to 1.23. The five-point increase in aggregate masks substantial changes. Of 52 strict initial wins, 45 remained wins, three tied and four reversed. One initial tie became a win. In particular, test-037 went 337 → 337 → 337 → 318 → 315 under ordered and 327 → 325 → 323 → 323 → 323 under wide. The ordered producer skipped the initial intervention even though wider eligibility offered a strict improvement.

The [cost table](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/policy/costs.tsv) counts the intervention, incremental chart and producer, profile intake, proofs and internal checks. It excludes the common four jobs, selection, and the separate certificate study. Held wide used 6.01 million construction units versus 5.66 million ordered, 675.02 versus 322.39 million subsequent producer units and 2.599 versus 2.233 billion total. Peak construction bytes were 522,360 versus 522,696. Solve CPU seconds were 98.63 versus 72.11, with another 112.17 versus 97.40 for replay. Host throttling varied. This compares equal job counts, and cannot establish equal-time performance. Wide used fewer producer units on all three older panels.

## Proof ownership

The [proof driver](construct_policy_proof.py) separately certifies each admission, retaining the grammar source and its matching witness, at 3, 12, 24 and 48 million production units. Verification has a separate 500 million unit limit per receipt. The live histories used a tighter 120 million limit and 3 million total fresh proof work. Their proof coverage is a separate measurement. Each standalone certificate has an independent native verification, checked reference and observations, and a hash of both input files. Computation is reused only for byte-identical input pairs within a founder at a given cap. The [allocation table](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/policy/allocation.tsv) keeps the proof directories for both endpoints. Each row is conditional on the admissions already being available. It charges every requested allocation, even duplicate calls in the fixed split control. Branch production and search costs are reported separately.

For these comparisons the old owner is ordered. The new owner has the lowest verified admission score, preferring ordered, then lookahead, then wide on ties. The selection rule uses no proof outcome. When a switch strictly improves the tree, two additional 12 million unit runs cross the old and new sources and witnesses. A retained interval uses the largest checked lower and smallest checked upper from the same observation and reference basis. It can name two different owners. The matched allocation compares one 48 million unit call with two 24 million unit calls. An additional descriptive control keeps the full call on founders with no switch.

[Proof comparisons](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/policy/comparisons.tsv) cover 3,072 diagonal and 392 crossed rows from 2,348 distinct evaluations. Every evaluation verified. The chart reported inexact status in 144 rows, which stayed eligible for verified bounds. Under the tighter live budgets, 60 of 64 held admissions per arm had a lower receipt. On held test-037 the live ordered and lookahead proofs used the exact imported literal at score 337. Restoration had also materialized a different equal-score literal. The [live proof](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/policy/7719313/test-037/ordered/check.stdout) and [standalone comparisons](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/policy/7719313/proof.tsv) retain their actual witnesses separately. The audit was extended after encountering this case to check that the imported file matched byte for byte.

| Held cap per call | Selected minus ordered lower | Higher / equal / lower | Extra lower from keeping both paid receipts |
|---|---:|---:|---:|
| 3 million | −2 | 2 / 58 / 4 | 5 |
| 12 million | −2 | 0 / 62 / 2 | 2 |
| 24 million | −7 | 0 / 62 / 2 | 7 |
| 48 million | +4 | 2 / 62 / 0 | 0 |

At 12 million, **all 196 switched founders across four panels** reproduced the selected endpoints with either crossed pairing. On held test-016 the old interval was [242, 356]. Pairing the better tree with the old source or the new source with the old tree both gave [241, 354]. The same pattern appeared on test-025, moving from [244, 357] to [243, 345]. Either route to the improved incumbent sufficed in these examples. The crossed design does not isolate a separate advantage for a particular DAG representation.

The fixed 24 + 24 million split lost 287 lower points against one 48 million call on the selected held owner, with one win, six ties and 57 losses. Actual production work was 3.001 versus 3.008 billion units. Splitting only on strict switches still lost 233. On historical panels the fixed split lost 209, 213 and 227. Previously purchased proofs should remain accessible across work limits too. Keeping all four paid caps for the same selected owner recovered another 2, 9, 6 and 1 lower points respectively over 48 million alone. This diagnostic costs up to 87 million production units per founder.

### Live retention in one native call

The [supplemental native test](construct_policy_live.py) directly used `--construct-retain` at 3, 12 and 48 million units per attempt on two historical reversals and two held examples. These [24 calls](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/policy/live.tsv) compare the actual pre-construction snapshot and the new grammar. The old owner here predates any constructive proposal. Granting two attempts can double the nominal budget.

On historical 7719312/test-049 at 48 million each, lookahead produced [273, 374]. The pre-construction proof gave [275, 385]. Native retention [replayed both](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/policy/live/7719312/test-049/48/retain/check.stdout) and returned [275, 374] at 95.41 million production units versus 47.70 million for a single call. On test-056 at 12 million, the new proof improved [249, 360] to [250, 351]. No retained lower increased the result on the two held examples test-000 and test-037.

## Reproduction

The archived launch uses the pre-release installation for historical panels and the final installation for held founders. Run from the repository root with the archived environment. The history check re-reads recorded independent replays and rechecks trees and work. The proof check reissues native verification. The standalone comparison rematerializes each donor in a fresh temporary directory. CPU numbers may be replaced by available cores.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-construct.Ds7nvgQZ
python -B docs/atg/construct_policy_select.py "$Q" --check
python -B docs/atg/construct_policy_run.py "$Q" --cpus 3,4 --check
python -B docs/atg/construct_policy_parity.py "$Q" --check
python -B docs/atg/construct_policy_proof.py "$Q" --jobs 2 --check
python -B docs/atg/construct_policy_live.py "$Q" --cpus 3,4 --check
python -B docs/atg/construct_policy_grade.py "$Q" --check
python -B -m unittest discover -s docs/atg -p 'construct_policy_test.py'
~~~
