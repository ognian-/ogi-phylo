# Qualifying persistent grammar runs

[Plan](GRAMMAR-JOINT-PLAN.md) · [Phase C controls](NATIVE-C.md) · [Qualification archive](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/)

## What survives a capped admission?

The [CLI test](../../tests/topology_certify/grammar_joint_cli.py) enumerates 105 rooted binary shapes on five tips and independently scores every named shape derivable from each tested tiny DAG. It reads literal changes, checks the reference and observed names, reconstructs commit digests and calls the [separate replayer](../../tools/larch3_joint_replay.py). Scores include the fixed reference edge at the unary ancestor (UA).

| Five-tip run | Verified interval | Best literal | Last committed chart |
|---|---:|---:|---:|
| Phase C, one copy | 6–6 | 7 | — |
| Shared grammar with connector recovery | 6–6 | 6 | 6 |
| Recovery limited to one unit per method | 6–6 | 7 | 7 |
| Four copies, two unguided one-job slices | 24–28 | 28 | 28 |
| Four copies, named request limited to one unit | 24–28 | 28 | 28 |
| Four copies, full request, one chart combination short | 24–24 | 24 | 28 |
| Four copies, request and settlement complete | 24–24 | 24 | 24 |

With four copies, the [request](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/pilot-tiny/4/shared/request-000000.json) identifies eight original columns supporting the missing `ab` clade. At cutoff 27 the advisory branch floors are 24 with the clade and 28 without. The initial grammar has no parse containing it. The two queried sites cost 3 on X and 4 on each of Y and W. The parent cannot be bypassed. A new partition uses `ab` and the existing `cd` subtree. Reassignment gives 24, UA 0. An independent proof replay closes the interval.

The [capped run](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/pilot-tiny/4/admission-cap/LEDGER.jsonl) used 25 of the 26 combinations needed to settle this addition. A verified 24 remained available while the last durable grammar still cost 28. The test rejects a resume from the pending directory. It also checks a stale witness, altered trace, changed reference identity, truncated manifest and a false score with a recomputed checksum. A separate duplicate donor leaves both generation and source bytes unchanged.

## Historical calibration

The [driver](qualify_grammar.py) reads the original [phase C plan](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/paired/PLAN.json), matches both archived input files in each pair and reuses the recorded allowances. It alternates which arm goes first according to the original schedule. Each pair uses one logical CPU. The 12 d-series pairs include two alternate d4 orders in addition to the ten datasets. A supplied donor counts as an assisted start.

The d-series uses the same 240-second total and 45-second search caps as phase C, 4 GiB, one round, 1.5 billion path units and 3.6 billion production units **per proof**. The joint controller has a separate allowance of 120 billion verification units per attempt. The driver invokes a fresh checker after the timed run, reads the exported trees and independently recomputes literal changes including UA. A change to the committed grammar can trigger another proof, even at unchanged TOTAL. Equal per-attempt caps do not guarantee equal aggregate work. Shared-machine times and one seed are insufficient for a speed claim.

### Why the admission policy changed

The [first d-series pilot](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/paired/runs.tsv) admitted ten checked named proposals in its guided arms. Nine cost more than the incumbent and one tied it. Every guided arm finished with the same verified endpoints and best literal as its unguided partner. Guided production spent 92.26 billion work units across 30 proofs, compared with 63.53 billion across 21 proofs for unguided. Verification spent 10.53 and 7.84 billion respectively. Grammar work is included in production. These sums count both d4 order checks.

On [Startmat](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/startmat/runs.tsv), immediately uniting two 59,408 trees exhausted the million-combination chart cap in both arms. After 50,549 states and 28,556,678,363 chart units the donor admission was pending. Neither arm reached a search. Both exported 59,408 with UA 1 and a lower of 52,243. Phase C had attained 59,406. This failure motivated keeping deep-tree donors available for exchange, checking proposals before admission and allowing a literal repair when an improved tree outruns chart settlement.

The pilot driver flagged a changed replay helper during both campaigns. Both warnings are preserved. Fresh audits using a pinned copy of the checker and build `8d61a55c` verified all [24 pilot d-series runs](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/audit-paired/checked.tsv) and [both pilot Startmat runs](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/audit-startmat/checked.tsv). The subsequent campaigns finished with unchanged tool and input hashes.

### Frozen pairs

The [d-series results](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/frozen/runs.tsv) use build `8d61a55c`. Both arms use a persistent grammar. The guided arm additionally uses proof feedback, conditional queries and named requests. In [all 12 pairs](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/frozen/paired.tsv) the arms returned identical verified endpoints and the same literal, with UA 0. d5 and d9 closed before search. All other d-series gaps remain open.

| Input | Replayed lower | Checked upper | Gap | Guided named trial |
|---|---:|---:|---:|---:|
| d1 | 10,910 | 11,870 | 960 | 11,928 |
| d2 | 490 | 493 | 3 | 494 |
| d3 | 7,750 | 9,365 | 1,615 | 9,394 |
| d4 | 10,474 | 14,240 | 3,766 | 14,349 |
| d5 | 392 | 392 | 0 | — |
| d6 | 839 | 853 | 14 | 856 |
| d7 | 4,203 | 4,247 | 44 | 4,413 |
| d8 | 2,212 | 2,217 | 5 | 2,232 |
| d9 | 1,770 | 1,770 | 0 | — |
| d10 | 603 | 629 | 26 | 632 |
| d4-combined first | 10,863 | 14,240 | 3,377 | 14,349 |
| d4-native first | 10,516 | 14,240 | 3,724 | 14,349 |

Both arms made 12 proof attempts. Guided production spent 33.550 billion units including 9.149 billion on grammar work, against 33.564 billion unguided. Verification spent 3.768 versus 3.651 billion. The guided arm spent a further 110.07 million on requests and 10.64 million on conditional queries. None of the ten named trials qualified for admission. The search menu reached its declared plateau on d7 and d10. Fifteen other slices stopped at time limits and one at incomplete scope. This comparison measures the combined effect of several changes. It cannot isolate the value of one producer.

The proof traces separate 370 advisory probes from 1,570 case rows associated with receipts. Only one probe designated a required clade, on d9. Receipt rows flagged 227 required, 50 forbidden and two excluded cases. The exclusions were at [4,198 on d7](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/frozen/d7/guided/run/proof-000000/grammar.jsonl) and [2,209 on d8](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/frozen/d8/guided/run/proof-000000/grammar.jsonl). Each is below the final lower in both arms. Rows can revisit the same clade at different cutoffs or under different inherited conditions. Only the replayed receipt establishes a global endpoint.

The [d4 ledger](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/frozen/d4/guided/run/LEDGER.jsonl) shows why the best literal and strongest proof should be tracked separately. Admitting the 14,241 donor alongside a 14,242 founder yielded 14,240 before the first proof. Phase C had first proved a lower of 10,516 at 14,241, then 10,479 at 14,240. The shared run with zero extra candidates proved 10,474, losing 42 on the lower. Changing the order of two distinct 14,240 inputs moved the lower by 347 at fixed upper and proof cap. The lower is universal in scope even when its discovery depends on the chosen input.

### A rejected construction supplied a useful proof cut

In a [separate guided d4 run](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/candidate/runs.tsv) on build `13479f01`, changing `--proof-candidates 0` to `1` recovered **10,516–14,240**. The first receipt gave 10,474. After search, the extra proof used the 14,241 donor, whose site costs differ by 49 in total absolute distance from the first profile. Production cost an additional 3,599,999,994 units and verification 581,422,255.

The [14,349 construction](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/candidate/d4/guided/run/request-000000.json) failed admission. Its five-tip mask, ranks 78 and 669–672, became [proposal cut 0](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/candidate/d4/guided/run/proof-000001/grammar.jsonl). The second [replayed proof](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/candidate/d4/guided/run/proof-000001/proof.txt#L114381) started at structural lower 10,515 and resolved that target in one case. Both presence and omission gave at least 10,516. The split accounts for the last unit in this receipt. The witness and committed grammar generation both changed between proofs, so the 42-unit gain cannot be attributed to the cut alone. This is a reason to retain cheap named partitions after rejecting the corresponding trees.

I repeated this [pricing step on fixed inputs](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/ablation/run.log). The generation 5 DAG, witness, 3.6 billion production units and verification budget were identical. The controls disable grammar nominations, use grammar nominations alone, or put the first five named ranks ahead of them. The proposal arm puts the actual requested mask first. All four fresh-process replays returned 10,516–14,240.

| Cut ordering | Cases to exclude 10,515 | Verification work over the full receipt |
|---|---:|---:|
| Ordinary pricing | 3 | 582,600,971 |
| Grammar nominations | 35 | 634,295,848 |
| First five ranks then grammar | 35 | 633,339,320 |
| Request then grammar | **1** | **581,422,227** |

The proposal reduced work at one cutoff. Every arm spent nearly all of its production allowance pursuing further progress. This example supports measuring where a cut helps and separately measuring time to the endpoint. It supplies no evidence of an improved final bound.

### Startmat after deferring raw donor admission

The [revised pair](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/revised-startmat/runs.tsv) used build `668a54de`, two separate CPUs concurrently, 660 seconds total per arm, two 150-second slices and 8 GiB. Path and proof allowances matched the d-series. The request allowance was 3 billion. Both arms exchanged against the donor to reach 59,407. The million-combination limit left chart repair pending. A second search on the checked literal reached 59,406 with UA 1. Each arm replayed three proofs, finishing at **52,243–59,406**, gap 7,163. Each reproduced its respective phase C literal. The two literals differ. The last resumable grammar still cost **59,408**. This recovers the earlier assisted result and leaves the grammar expansion unresolved.

### Which proposal failed?

Every guided request in the frozen pairs and revised Startmat run tried to dissolve a represented clade to realize a crossing one. In all eleven cases the incumbent and minimum two-site restricted costs were both 3. Each trial saved one change on the competing column and lost one on each of two to six original support columns. The [d4 proposal](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/frozen/d4/guided/run/request-000000.json) saved one on 353 and lost one each on 839, 875 and 1201. The whole tree lost 109. The [Startmat proposal](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/qualification/revised-startmat/Startmat/guided/run/request-000000.json) saved one on 28,814, lost two across 3,799 and 5,879 and lost 14 overall. Its construction cost 1,586,374,031 work units.

A useful next comparison would group compatible crossing patterns by the same named partition and exterior. Rank groups by the changes one coherent derivation could save against **all** displaced support. Charge each original column once. Keep the current single crossing and a matched random group as controls, report the number of new legal partitions and reprice every finalist on the whole tree. A cheap branch of a relaxed proof does not guarantee a cheap construction.

## Running the checks

Use the built executable and fresh output paths. The generated test has no archive dependency. The historical commands assume the sibling research checkout. The `--phase-c` control uses the archived budgets without any new options.

```sh
python3 -B tests/topology_certify/grammar_joint_cli.py build/larch3
python3 -B docs/atg/qualify_grammar.py --larch3 build/larch3 --out /tmp/paired-g --cpus 0,1,2,3
python3 -B docs/atg/qualify_grammar.py --larch3 build/larch3 --out /tmp/paired-c --phase-c --cpus 0,1,2,3
python3 -B docs/atg/qualify_grammar.py --larch3 build/larch3 --out /tmp/start-g --cases Startmat --request-work 3000000000
```
