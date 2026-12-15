# What would count as a stronger lower proof?

**Update.** The [E3–E4 study](flow_results.md) raised the d1, d3 and d4 records. Use the [new table with proof owners](flow_intervals.tsv) for future comparisons. This page preserves the starting thresholds.

The strongest receipts I could verify in the reviewed archives give the following
benchmarks for **unrestricted** unit-cost parsimony with free internal states and
the fixed reference edge. These are historical targets for discovery. A fresh
run has to earn its own bound. The [manifest and replay driver](../../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/README.md)
pin each input and witness. The [interval table](../../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/intervals.tsv)
has the complete named observation and reference hashes. UA is zero throughout
this panel.

| Case and lower receipt | Verified lower | Attained upper | Gap | Lower replay work | Decisive evidence in the receipt |
|---|---:|---:|---:|---:|---|
| [d1](../../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/d1/lower/proof.txt) | 10,996 | 11,870 | 874 | 527,041,508 | v5 mixed packing, 296 rows over a 10,962 premise |
| [d2](../../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/d2/lower/proof.txt) | 490 | 493 | 3 | 129,475,288 | v3 continuation excluding 489 with 181 score arms |
| [d3](../../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/d3/lower/proof.txt) | 7,858 | 9,364 | 1,506 | 550,998,726 | v5 mixed packing, 361 rows over 7,771 |
| [d4](../../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/d4/lower/proof.txt) | 11,004 | 14,229 | 3,225 | 818,626,770 | v5 mixed packing, 327 rows over 10,920 and a modulo-three residual |
| [d5](../../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/d5/lower/proof.txt) | 392 | 392 | 0 | 612,640 | v2 distinct-state floor 381 plus 11 disjoint pair conflicts |
| [d6](../../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/d6/lower/proof.txt) | 839 | 853 | 14 | 101,034,052 | v2 structural floor 838, then exclusion of 838 |
| [d7](../../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/d7/lower/proof.txt) | 4,208 | [4,247](../../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/d7/tree/proof.txt) | 39 | 1,745,697,811 | v2 founder, structural floor 4,200 and cutoff exclusions through 4,207 |
| [d8](../../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/d8/lower/proof.txt) | 2,213 | [2,217](../../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/d8/tree/proof.txt) | 4 | 385,807,342 | v2 founder, structural floor 2,207 and cutoff exclusions through 2,212 |
| [d9](../../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/d9/lower/proof.txt) | 1,770 | 1,770 | 0 | 85,406,925 | v2 exhaustive refinement at target 1,769, all 2,025 cases checked |
| [d10](../../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/d10/lower/proof.txt) | 604 | 629 | 25 | 1,629,339,690 | v3 continuation excluding 603 with two score arms, eight split arms and 37 cover groups |

From the project checkout, I replayed every receipt with the
[previous public binary](../../../ogi-phylo-results/atg-realize.tKbsBRi2/final/install/bin/larch3).
All 13 passed, including 12 for d1–d10 and one for Startmat.

```sh
archive=../ogi-phylo-results
python3 -B "$archive/atg-ab.AcpRA1PF/proofs/replay.py" \
  "$archive/atg-realize.tKbsBRi2/final/install/bin/larch3" 1
```

I also ran each folder's `verify.l3` through the same executable with
`--script-mode submission --script verify.l3` and recorded `topology_verify`
work. Only d5, d6 and d9 would fit a fresh verification budget of 120 million
units using these particular receipts. d7 and d10 exceed even one billion per
call. The separate upper receipts add 1,429,118,462 units on d7 and 335,827,986
on d8. These are replay costs. A different proof can cost less. The controller's
`--verify-total-work` excludes prior imports, so charge those separately.

**Why keep two proof owners?** On [d7 and d8](../../../ogi-phylo-results/atg-d-series.LJznLdHb/REPORT.md)
the original founders cost 4,291 and 2,311. The stronger trees certified only
4,205 and 2,212 as lower bounds. With equal scope, scoring and **both** digests,
take the maximum verified lower and minimum verified upper. The two datasets
share a reference digest but have different observations. An incomplete
attempt to rule out the next score earns nothing beyond the last proved floor.

**Why keep a long control?** On [d4](NATIVE-C.md#what-d4-teaches-about-proof-budgets)
two equally good witnesses gave 10,516 and 10,863 at 3.6 billion production
units apiece. At 7.2 billion in one attempt their ranking reversed to 10,902
and 10,876. The first long attempt beat the split by 39 and spent 739 million
verification units against 1,172 million. The [later d4 record](../../../ogi-phylo-results/atg-ab.AcpRA1PF/new-extension/README.md)
used another mechanism. Pooling proposals and cuts gave 55,388,771 / 5,034,
just 331 / 5,034 short of 11,003. A proved residual of 1/3 pushed the ceiling
to 11,004. The [exact verifier](NATIVE-AB.md) checks shared capacities.
Its work omits the numerical searches that found those proposals.

## Score the experiment twice

* **Cold discovery.** Match a discovery attempt to an ordinary repeat from the
  same snapshot with identical refresh, reserve, replay opportunities and total
  allowances. Separately compare refresh alone and a single longer ordinary
  proof. Count failed attempts, verification, proposal generation and guide
  costs. Report checked TOTAL, certified upper lag, verified lower and missing
  intervals separately. Measure short-term proof effects on frozen snapshots
  and end-to-end effects on full trajectories.
* **Historical progress.** Report the signed distance from each verified lower
  to the table and flag strict records. Score imported receipts separately
  with paid replay. On d5 and d9 only cheaper closure is possible. Keep any
  founders selected for past lower variation separate from fresh evaluation.

This distinction matters even for previously successful schedules. I matched
the [50 earlier natural runs](../../../ogi-phylo-results/atg-realize.tKbsBRi2/natural/summary.tsv)
to the interval table by both hashes in each `run/RESULT.json`. Five had no
verified interval. Of the 45 with intervals, 39 fell short on the lower side,
six tied (all d5), and all 45 had a higher certified upper. Lower shortfalls
were 10 on d2, 7,555 on d4, 0 on d5, 14 on d6, 1,019 on d7 (372 with wider
compact runs), 98 on d8, 14 on d9 and 21 on d10. These repeated schedules
cover eight datasets. Importing the old proofs would mask every cold endpoint
difference on that panel.
