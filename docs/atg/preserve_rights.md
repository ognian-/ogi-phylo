# Holding the published winner fixed while varying future access

[Design](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/rights/plan.json) · [Frozen proposals](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/rights/lock.json) · [Matched deliveries](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/rights/roster.tsv) · [Named topology audit](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/rights/audited.tsv)

The [previous comparison](bundles_paired.md) associated nearly all the score difference after two jobs with a change of winning topology at an admission tie. Here we increased the grammar's named tree count from 408 to 1,780 on 64 fresh founders while holding the published tree fixed. The paired runs yielded equal scores on **every founder through eight jobs**. A separate exploration of nearest-neighbor interchanges from other trees in the grammar found gains on eight founders that a scan from the published tree missed.

## Intervention

[preserve_rights_panel.py](preserve_rights_panel.py) runs the previous generator with seed 7719322. The four upstream [proposal pairs](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/paired/lock.json) per founder inform the separate opening experiment. This study uses its cheapest binary scaffold and anchor pairing. It scans all 256 triplet orientations there, chooses the lowest-scoring topology with smaller orientation code breaking ties, and uses that tree as the first donor in both arms. The second donor is its eight-triplet complement. This deliberately pays for a template optimum to control the input to search. It is an experiment on what to retain after choosing a winner.

[preserve_rights.py](preserve_rights.py) examines all 512 subsets of the nine internal scaffold vertices. A subset imposes agreement of both donor genomes at each selected vertex over the **entire** alignment. The joint Sankoff recurrence uses four ordered pairs of the two observed alleles per column and charges Hamming cost along both edges. At forced vertices only equal allele pairs are allowed. The same mask applies to every column. Label debt is the sum of both assigned literal scores minus their separately optimized scores. Physical chart evaluation always allows free internal reassignment on one coherent derivation.

A batch traceback recovers every actual agreement, including accidental matches at unforced vertices. We check the cost again with all realized equalities required. For each mask we compute which orientation codes can be constructed from either parental role. At a shared vertex its children can switch roles separately. The thin and broad choices have equal debt and the same set of optimal codes. We first require a strict nested difference in accessible topologies, then prefer a unique optimum and the least available debt, then maximize the count difference, minimize the thin count and break residual ties by mask index. This comparison exhausts the **deterministic traceback family** for each scaffold. Other optimal assignments of the same constraints can have different genomes.

All 64 founders admitted a strict contrast. Of those, 41 needed no debt. The remaining 23 contributed 72 units in each arm. The individual donor charges also match except on test-055, where the three units shift between donors. There were 62 unique optima and two four-way ties. The offline upstream proposal sweep took 24.38 summed process seconds and the additional mask search and validation took 18.92 seconds. These costs are separate from native work.

## Independent checks

[preserve_rights_open.py](preserve_rights_open.py) restores each singleton, admits the two donors with zero optimizer rounds, and verifies all 128 receipts. [preserve_rights_audit.py](preserve_rights_audit.py) independently enumerates every complete derivation from its actual physical slots. It identifies each rooted named topology by its set of clades and verifies strict containment for every pair. The broader grammar exposes 1,372 more topologies. The label changes can replace physical edges, so the containment claim concerns named derivations. The checks also compare the full winning tree, including child order, observations, ancestral labels and parent-to-child assignments. Test-055 has a serialization difference only. All other initial winners are byte identical.

The [prospective forecast](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/signal/lock.json) was locked before paid continuation. [preserve_rights_continue.py](preserve_rights_continue.py) restores both grammars with the same seed 788039, immediate 5M path jobs and a fresh 3M proof cap with 120M verification per attempt. On test-044 the restart chose a different tied orientation, 234 instead of 106, on **both** arms. All 64 actual job-one inputs were byte-identical across arms. The first reporting pass had assumed that a restore must keep its earlier winner. After observing the common tie change, we retained the earlier receipts and original commands and recorded the change separately. The pre-dispatch forecast was left untouched. A zero-round pilot had rejected path-specific settings. Only the subsequent search calls use those options.

## Results

The [two-job panel](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/rights/native.tsv) compares same-score openings of 20,282 across the 64 founders. The original founders summed to 26,851. Both arms finished two jobs at 19,234 and retained a verified lower sum of 12,253 on the same 59 owners. No lower bound is imputed to an uncovered owner. The [paired analysis](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/rights/effects-2.json) identifies 533,446,172 units of producer work in each arm. Broad saved 10.27M work on the two-job calls, including a 10.76M reduction in verification. The cumulative advantage was 9.25M after charging the common opening and both arm-specific acquisitions within their respective paths. Each arm pays for its own grammar and retains the best proof from any preceding stage. Work excludes independent external replay and offline planning. CPU time varied with thermal throttling.

The [four-job panel](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/rights/four.tsv) repeated the restart after job two. Both arms finished at 18,998 and retained 12,257 across the same 59 owners. Every final witness file remained identical between the two arms. The [cost audit](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/rights/costs-4.tsv) separates physical DAG size, solver counters and verifier charges. Despite admitting 1,372 more topologies, broad stored 111 fewer nodes and 84 fewer edges across the opening DAGs because matching two nodes reuses their representation. Across those initial deliveries, broad paid 467,536 extra chart units. During jobs one to four it spent 1,124,095 extra chart units and 20,129,496 fewer verification units. Those components move in opposite directions and the verifier accounts for most observed savings. This is a measured association across receipts. Graph complexity, ledger size and verification branching can all affect work.

The [four-job cumulative comparison](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/rights/effects-4.json) favors broad by 18.11M [9.52M, 28.65M] out of 8.57B thin units. These exploratory 95% intervals resample complete founders 5,000 times with seed 7719322. They have no multiplicity correction. This isolated intervention uses deliberately chosen template winners, equal total labeling debt and a bounded two-parent construction. The alternative topologies differ in addition to the physical representation. Claims about transfer to unrestricted grammars or d1–d10 require another study.

The [eight-job comparison](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/rights/effects-8.json) restores once more after job four and carries out two consecutive two-job rounds. Job-six scores sum to 18,924 on both arms. At job eight both reach 18,921, with a retained lower sum of 12,258 on 59 covered owners. Producer work is exactly equal across arms on each of the 64 founders. At the final checkpoint 60 of 64 paired files are byte-identical. The ordered and labeled trees still match in all 64 cases. Total native work including acquisition is 10,861,324,937 on thin versus 10,839,373,642 on broad. The 21.95M advantage [12.31M, 33.21M] is about 0.20%. The final [work reconciliation](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/rights/costs-8.tsv) includes every commit and proof charge.

The [prospective access and residual forecast](preserve_signal.md) used historical matched owners only. Extra recombinations arose on very few fresh paid trajectories. A no-change forecast led the first two-job access comparison. This distinguishes the availability of alternative incumbents from passive reuse when all producers start at the same winning tree.

## What was left unsearched

After seeing this flat response we ran a separate exploratory test. [preserve_rights_nni.py](preserve_rights_nni.py) enumerates both rooted nearest-neighbor interchanges on every internal edge of each accessible binary source at the opening. The initial multifurcating star is outside this binary neighborhood. All arm scores use free states on the whole alignment with the same fixed reference. A second calculation using local Fitch masks must find exactly the same named trees beating the incumbent, and the best literal is checked by four-state Sankoff and file readback. The incumbent control uses the **actual restored** topology, including the common tie shift on test-044.

| Sources allowed | Binary sources | Exchanges | Distinct improving trees | Sum of best scores |
|---|---:|---:|---:|---:|
| Incumbent only | 64 | 3,328 | 332 | 20,010 |
| Thin | 344 | 17,888 | 540 | 20,007 |
| Broad | 1,716 | 89,232 | 939 | 19,996 |

The [full scan](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/rights/nni/summary.tsv) found 607 additional improving trees outside the incumbent neighborhood across 62 of 64 owners. Broad improves the best exchange over thin on six founders and over the incumbent on eight. On the latter eight, the best new neighbor comes from a source worse than the incumbent by one unit on three founders, two units on three and four units on two. Searching only equally priced alternatives misses all 14 points. The combined direct and independent checks took 5.12 summed process seconds including proposal materialization.

A [screening experiment](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/rights/nni/screen.tsv) transfers ranked exchange positions between different orientations of the same ordered scaffold. First price all 52 incumbent exchanges. Rank their structural positions by score, breaking ties by traversal order. Reprice the top positions on other trees up to a source slack limit. Structural positions here are addresses in an ordered tree, so the associated tip sets can change with orientation.

| Source slack | Positions reused | Exchanges charged | Additional savings | Expected random savings |
|---:|---:|---:|---:|---:|
| 1 | 4 | 3,612 | 7 | 0.61 |
| 2 | 4 | 3,868 | 9 | 0.84 |
| 4 | 4 | 4,496 | 10 | 1.37 |
| 4 | 8 | 5,664 | 11 | 2.68 |
| 4 | 32 | 12,672 | 14 | 9.58 |
| Unlimited | 52 | 89,232 | 14 | 14.00 |

For each selected exchange position, take its best score over eligible sources or the incumbent best if lower. The random baseline averages the minimum over a uniform subset of positions shared by all sources. With positions sorted by score, position of zero-based rank \(i\) is the smallest selected with probability \(\binom{51-i}{k-1}/\binom{52}{k}\), using fixed tie order. The [screen](preserve_rights_nni_screen.py) grades against the full price table. Its exchange count is an estimate of the calls a selected policy would make. It excludes acquiring the source scores, enumerating the alternatives and constructing the proposals.

For [native confirmation](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/rights/nni/native.tsv) we selected the eight founders on which broad beat the incumbent scan. Both interventions restore the same broad grammar, add a single winning NNI donor and run two 5M path jobs. All 16 admissions matched the predicted prices and passed independent replay. The admission sums were 2,611 versus 2,597, becoming 2,491 versus 2,486 after two jobs. Five leads survived and three reversed. Native work was 254.01M versus 253.33M. The same eight pre-existing broad runs without an NNI donor totaled 2,498 after two jobs. On test-059, for instance, the broad exchange initially scored 330 versus 334 from the incumbent, yet ended at 318 versus 316, while the existing branch without a donor reached 315. This outcome-selected demonstration cannot estimate prospective policy value.

A useful next test would freeze slack two and the best four structural positions on a fresh panel. Charge the complete proposal and continuation cost. Preserve both the current winner and one competing parent until the two-job return is checked. The existing study shows that the alternative parents contain useful moves and that immediate rank can reverse.

## Recheck

From `docs/atg` with the original absolute archive paths and Python environment

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
T=$(realpath ../../../ogi-phylo-results/atg-preserve.NpNf9xFy)
python -B -m unittest preserve_rights_test
for module in preserve_rights_panel preserve_rights preserve_rights_open preserve_rights_audit
do
    python -B "$module.py" "$T" --check
done
python -B preserve_rights_cost.py "$T" --horizon 4 --check
python -B preserve_rights_cost.py "$T" --horizon 8 --check
for module in preserve_rights_nni preserve_rights_nni_screen preserve_rights_nni_live
do
    python -B "$module.py" "$T" --check
done
for h in 2 4 8
do
    python -B preserve_rights_continue.py "$T" --horizon "$h" --check
    python -B preserve_rights_grade.py "$T" --horizon "$h" --check
done
```

The check modes rebuild the analytical choices or inspect pinned commands, verified receipts and physical snapshots. The seven tests cover vectorized versus scalar tracebacks, brute-force pair selection, incompatible debt and tied support, recovery of named clade sets, matched interval calculation, complete rooted exchange enumeration and the exact expected random minimum.
