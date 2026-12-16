# Native discovery and certificate replay on d1–d10

**d4 gained one point, from 11,042 to 11,043.** The identical proof was available in all three modes. The other seven open endpoints held. The new conflict search beat both controls when rebuilding two of three much weaker proofs. Neither of those comparisons establishes a new record.

## Comparison contract

The [previous intervals](adapt_intervals.tsv) supply the reference lower endpoints and verified trees. We reopened all 18 distinct inputs, including both owners when a lower proof and a best tree belong to different runs. Eight records remain open. The certified equalities on d5 and d9 require replay only. The three older v2 starts on d1, d3 and d4 test how well each command reconstructs a bound from less information. Any claim of progress must exceed the **strongest** prior endpoint even in this second comparison.

For each start, the three commands read identical source and proof bytes. Their common limits were 120 billion work units, 4 GiB and 480 seconds per invocation, including intake, discovery, replay and publication. Starting from a record allowed width 16, 24,000 groups per pass and five passes. Starting from an older v2 proof allowed width 10, 12,000 groups and four passes. Actual work varies with the search. Additional independent replay costs are reported separately.

* `joint --widen` expands the C3 bank and checks modular improvements.
* `joint --widen-shapes` adds shape proposals at the current prices. The four panel limits for four to seven named tips are 512, 256, 48 and 6 per pass.
* `joint --widen-conflicts` uses limits of 256, 192, 96 and 48, splitting each between price spreading and a response to a proposed bundle. It also seeks incompatible pairs and rounded triangles. These changes are tested together. A contrast cannot isolate their individual effects.

Only a separately replayed proof can replace a lower endpoint. Verified ties preserve the historical owner, and equal upgrades prefer the simpler control in the listed order. An interrupted or unpublished attempt retains the independently verified input. The conflict mode itself suppresses ties, so a zero count of emitted rows can coexist with substantial discovery. Historical C3 receipts can already contain shape rows. We count new shapes by named ranks and weighted sites, and new simple triangle supports by site triple. Both counts describe ingredients of **published** recipes only.

## Matched outcomes

All 33 calls completed within their limits. Independent replay checked all 16 published receipts, including ties. On record starts the three modes reached the same integer endpoint on every case. The d4 gain also appears with the older control binary. This gives no evidence that new conflict proposals were needed to increase any record in this panel.

| Starts | Mode | Calls | Receipts | Solves converged | Work, billions |
|---|---|---:|---:|---:|---:|
| Records | C3 | 8 | 3 | 15/25 | 49.108 |
| Records | Shapes | 8 | 3 | 29/48 | 71.313 |
| Records | Conflicts | 8 | 1 | 31/48 | 72.885 |
| Older v2 | C3 | 3 | 3 | 3/15 | 24.658 |
| Older v2 | Shapes | 3 | 3 | 3/15 | 29.571 |
| Older v2 | Conflicts | 3 | 3 | 3/15 | 30.007 |

Across eight record starts the conflict mode examined 80 price vectors and made 11,849 price transfers. It added 19,149 pair rows and 5,941 triangle cuts. Pair counts include ingredients of triangles. The sole published recipe contained no previously unseen shape or triangle support.

| Case | Older v2 | C3 | Shapes | Conflicts | Conflicts minus better control | Prior record |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 10,962 | 10,982 | 10,971 | 10,965 | −17 | 11,006 |
| d3 | 7,771 | 7,806 | 7,805 | 7,811 | +5 | 7,934 |
| d4 | 10,920 | 10,946 | 10,942 | 10,951 | +5 | 11,042 |

Only three of fifteen solves converged in **each** older-start arm. A change to proposal order or bank size can alter subsequent pivot sequences and the best recipe reached under the limit. The wide range of outcomes warrants separating the quality of the proposed inequalities from the ability of the numerical optimizer to use them.

## Why d4 crossed an integer

The [residue analysis](next_conflict_residue.md) independently shows how far these three stored packings can go. The d4 starting proof had 407 hybrid entries and the exact packing $3{,}113{,}695/282$, or about 11,041.472. The ordinary C3 control reused all 407 entries, including their masses, byte for byte. Its residue DP modulo three proved an additional $2/3$. Rounding the sum up gives **11,043**, one above the previous 11,042. The best verified tree remains 14,229, leaving a gap of 3,186.

A [diagnostic run](next_records_repair.py) on the earlier binary used width two, a single candidate group and one pass. This still permits cut discovery and repacking. It admitted no new incidence row on d4 and emitted exactly the same proof bytes as the full ordinary and shape controls. All three diagnostics had an independent native replay and Python arithmetic check. This additional budget is excluded from the three-way comparison.

| Input | Prior | Diagnostic | Hybrid selections unchanged | Work, billions |
|---|---:|---:|---|---:|
| d1 | 11,006 | 11,006 | yes | 1.275 |
| d3 | 7,934 | 7,934 | no | 2.566 |
| d4 | 11,042 | 11,043 | yes | 1.829 |

The [independent ceiling calculation](next_conflict_residue.md) rules out any further gain on the same d4 packing by changing the modulus. The [diagnostic receipts](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/repair/summary.tsv) support a simple scheduling decision. Check the existing recipe for residual congruences before launching expensive separation. The d4 result also uses the previous conflict work. Its starting recipe included 31 shape ingredients and 12 cuts using them.

## What did a triangle contribute?

The d3 and d4 older-start conflict recipes paid **zero** shape primitives directly. Their shapes mattered as ingredients of rounded cuts. For a triangle cut with mass $m$, substitute mass $m/2$ on each of its three unit-debit pair edges. Every site load stays fixed, and the debit falls from $2m$ to $3m/2$. We also removed all shape payments and all cuts using shapes. Every such cut in these three files is a pure triangle, so the second change only frees capacity.

| Case | Paid shapes | Triangle cuts | As emitted | Substitute half-edges | Remove all shapes |
|---|---:|---:|---:|---:|---:|
| d1 | 54 | 32 | 10,965 | 10,963 | 10,962 |
| d3 | 0 | 8 | 7,811 | 7,809 | 7,802 |
| d4 | 0 | 1 | 10,951 | 10,950 | 10,949 |

The [exact calculations](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/triangles.tsv) hold every other mass fixed. The original structural proof supplies the floor on d1 when all shapes are removed. We [reconstructed](next_records_ablate.py) all five variants exceeding their starting premises and checked each by [separate native replay](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/ablate-records/replay.tsv). A new search could recover some of the arithmetic loss. On d4, the remaining ordinary packing alone still exceeds the ordinary control by three. Part of the observed gain came through a different packing of ordinary rows. On d3, removing the shape-dependent terms drops below the ordinary control. These are different reasons to keep trying the joint search.

A useful follow-up would freeze the union of discovered inequalities and compare repacking from both solver histories, with and without rounded triangles. Record the first pass at which each verified endpoint appears. This would test whether the large d1 loss arose from failing to discover useful rows or failing to combine them within the pivot limit.

## Verification and reproduction

[Paired comparisons](next_records.tsv) · [Global intervals](next_records_intervals.tsv) · [All trials and meters](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/records/grade/trials.tsv) · [Native replay](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/records/grade/receipts.tsv) · [Independent arithmetic](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/records/grade/arithmetic.tsv)

The [conflict command](next_conflicts.md) makes a local publication decision against its own input. The [producer](next_records.py) stages immutable bytes in a private directory. The [grader](next_records_grade.py) independently verifies each historical input, matches observation and reference hashes, checks budgets and invokes native verification in a fresh process for every emitted file. For each publication it additionally runs [the independent Python reconstruction](response_proof.py), including panel Sankoff costs, cut arithmetic, exact masses and DP bonus. That reconstruction relies on the native replay for the older structural and weighted premises. Neither a producer score nor an LP diagnostic alone counts as evidence.

The ordinary and shape control runs first used the archived shape-enabled binary. The conflict trials and the complete grading pass used the final installed binary. The [repeat driver](next_records_repeat.py) compares controls across builds on input bytes, requested limits, publication, proof bytes and every metered field. All [22 control reruns](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/records-repeat/compare.tsv) matched exactly.

The sixteen historical comparisons whose input proofs still match [the earlier study](response_records.md) reproduced their endpoints, output bytes when present, and metered work. The other six control runs start from stronger d1, d3 and d4 receipts.

From the checkout with the sibling archives and the ATG Python environment available, check the archived results and run the small regression cases with

```sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=../ogi-phylo-results
D=$A/atg-native-adapt.VO62Qkr5
B=$D/final/install/bin/larch3
python -B docs/atg/next_records_grade.py "$A" "$D/records" "$B" --jobs 3 --check
python -B -m unittest discover -s docs/atg -p 'next_records*test.py'
```

For a new run under the same budgets, use a fresh directory inside the results archive so any winning owner stays addressable. Owner prefixes in the new ledger will reflect that location.

```sh
T=$(mktemp -d "$A/records-reproduction.XXXXXXXX")
python -B docs/atg/next_records.py "$A" "$T/panel" "$B" --jobs 3
python -B docs/atg/next_records_grade.py "$A" "$T/panel" "$B" --jobs 3
python -B docs/atg/next_records_repeat.py "$A" "$D/records" "$D/records-repeat" "$T/repeat.tsv"
python -B docs/atg/next_records_triangles.py "$D/records" "$T/triangles.tsv"
python -B docs/atg/next_records_ablate.py "$A" "$D/records" "$T/ablate" "$B"
python -B docs/atg/next_records_repair.py "$A" "$T/repair" "$A/atg-response.ipIBLdJA/build2/larch3"
```
