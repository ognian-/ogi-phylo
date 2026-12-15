# Constructing donors without opening an unnecessarily large grammar

A single donor can expose many requested edges. Once installed, those edges combine independently with choices at the same physical parent. Minimizing the **number of submitted trees** can therefore create an expensive chart. On 32 synthetic founders we kept all requested choices and all three required tracebacks, including a minimum-scoring tree in the tested grammar. Choosing among equally small plans cut the chart work charged during admission by 44%. Permitting one more donor cut it by 96%. The final scores after two searches were slightly worse in aggregate, with uncertainty spanning zero.

This is a local construction for the grammar optimizer. Its integer optimum counts donors, and its volume estimates how many combinations a chart might process. Neither quantity bounds the global parsimony score.

## What must be simultaneously realizable

Fix a named parent partition. Each existing physical label $h$ has a nonempty set $I_{hi}$ of installed choices in each slot $i$. A donor adds one choice per slot to one existing label. Each request names a choice absent from every label for that slot and requires exposure at some permitted label. Every requested complete traceback must be available at **one** permitted label, which can differ between tracebacks. A choice can stand for a fully resolved descendant, provided the same value identifies the required child realization. This assumes independent slots, persistent additions, reusable installed choices and no downstream competition. Shared descendant obligations, new labels and withdrawals require separate treatment.

The [reference solver](survive_companion.py) and [native command](survive_native_companion.md) search for witnesses at labels. They avoid enumerating complete donors. For fixed assignments of tracebacks and restricted requests, write $D_{hi}$ for the distinct additional choices owed locally and $U_i$ for unrestricted requests still uncovered in slot $i$. The exact count is

$$
d = \max\left(\sum_h\max_i |D_{hi}|,\quad
\max_i\left[\sum_h |D_{hi}|+|U_i|\right]\right).
$$

Each label must have enough rows to fill its heaviest slot, and each column must fit all writes. Both constraints can be tight simultaneously. Allocate each label its local maximum and place any extra rows at label zero. Write the local demands in each column, put the remaining unrestricted values in its vacant cells and fill unused cells with installed choices. The first term cannot decrease as more demands are assigned. In each column a new assignment can replace an unrestricted write with a local one or add a new local write. Neither operation reduces the column demand. This supplies a safe bound throughout the search. Minimizing $d$ over allowed assignments gives the minimum donor count $d_*$, since any feasible submission supplies such witnesses.

The Python solver also permits independent write masks, by intersecting the allowed labels with those able to supply every required entry. An empty intersection proves infeasibility. For larger inputs a greedy pass supplies actual donors and a checked interval even if the remaining assignment search is capped. Use `--nodes 0` for just this pass. The native command returns no plan on a cap. A Python fallback must be requested separately.

## Choosing a smaller product

Given a ceiling of $d_*$ or $d_*+1$, [the secondary solver](survive_companion_volume.py) explicitly assigns all demands, including unrestricted ones, and minimizes

$$
V = \sum_h \prod_i |I_{hi}\cup D_{hi}|.
$$

It prefers fewer donors on a volume tie. The same traceback can contribute at multiple labels. $V$ and the number of distinct reachable trees can therefore differ. To see the scale of the effect, start two labels with choice zero everywhere and request choice one in each of $2m$ slots. A single donor gives $4^m+1$ combinations. Splitting the new choices evenly over the two labels with two donors gives $2^{m+1}$. These plans expose the same choices if we ignore labels. If the all-ones traceback is also required, the split fails that constraint.

For any feasible plan, choose an actual witnessing label for each demand. Retaining only the necessary writes cannot increase volume. The rows can be repacked using the local maxima and historical fillers, so the count cannot increase either. This proves completeness of assignment search. It also permits skipping additional witnesses for an already covered demand. Any write needed later can still be assigned then. Both the volume and the summed local maxima are monotone during this pass. With $L$ labels and $q$ demands the second pass can explore up to $L^q$ full assignments. Its useful regime is a small number of simultaneous obligations, even if each traceback spans many slots. The native option is `--volume-extra 0` or `--volume-extra 1`.

## Independent controls

The [small oracle](survive_companion_check.py) enumerates legal complete donors and does breadth-first search on the actual installed unions. Its 900 seeded inputs have up to four slots, four labels, five choices per slot and twelve initially absent label-specific choices. It checks every demand directly. The [counts](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/tiny.json) include 840 feasible and 60 infeasible inputs, with 180 write-restricted cases. All minima and infeasibility decisions agreed. The zero-node greedy cost matched 838 of 840 optima. Nineteen intervals were open, including the two suboptimal plans.

Both volume ceilings [agreed with exhaustive unions](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/volume.json) on all 1,680 feasible comparisons. An extra donor strictly reduced the achievable volume on nine small problems. The [native count solver](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/cross.tsv) matched all 720 ordinary problems. The [mask reduction](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion-native/write_reduction.tsv) matched the remaining 120 feasible problems and rejected 60. The [public volume command](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/volume_cli.tsv) reproduced the ordered donor vectors and objectives at both ceilings on 720 ordinary cases and 96 physical instances, 1,632 checks in total.

| Slots | Labels | Choices | Requests | Targets | Python node cap | Proven donor interval | Native at 10 million work |
|---:|---:|---:|---:|---:|---:|---:|---|
| 16 | 5 | 7 | 32 | 9 | 100 | [6, 6] | 6 |
| 64 | 8 | 12 | 256 | 32 | 100 | [5, 19] | capped |
| 128 | 12 | 32 | 2,560 | 100 | 0 | [24, 51] | capped |
| 512 | 8 | 16 | 4,096 | 128 | 0 | [18, 42] | capped |

The [Python stress table](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/stress.tsv) includes plan construction and feasibility checking. The recorded 512-slot case took 1.32 process seconds. Timing varies with worker load. Its interval is wide. The [native work meter](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/native_stress.tsv) and the Python node cap have different units.

## Physical TREE submissions

The [driver](survive_companion_trials.py) generates 32 consecutive founders with 34 named leaves, ten triplets and four anchor leaves. Each triplet admits the three cherries. Two histories at partition A start with all-zero and all-one choices at different root genomes. If their best genomes coincide we change the first site of the second label. A competing partition B pairs the anchors differently and supplies all third choices. Site patterns couple two or three triplets through their common root. Unit-cost four-state Sankoff with the fixed reference scores every one of the $3^{10}=59{,}049$ coherent A trees and the single B history independently. The driver deliberately uses these oracle scores to specify targets. This measures construction cost given a traceback, leaving discovery cost outside the comparison.

- **One** requests five third choices and the best folded A traceback available with those additions.
- **Joint** requests all ten and three A tracebacks. They are the best among all A trees, the best using only zeros and ones, and the best differing from the winner at each of the first three slots.
- **Locked** uses the same demands, assigns the first two targets to labels zero and one respectively, and assigns each request to the label given by slot parity.

For each donor the driver fixes the selected physical parent genome and traces optimal descendant states conditional on it. It submits complete protobuf trees using the native shared grammar. It then reads the committed source by names, child partitions and actual parent genomes, checks equality of installed choices, tests target reachability, and compares the native total with the exhaustive minimum over the resulting grammar. All [96 original admission runs](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/native.tsv) and 64 further joint volume trials passed. Here and below rows sum over founders.

| Demands | Donors | Distinct reachable A trees | Initial score | After admissions | Added chart work |
|---|---:|---:|---:|---:|---:|
| One | 55 | 12,284 | 13,768 | 13,451 | 40,481,355 |
| Joint | 64 | 550,156 | 13,768 | 13,350 | 1,672,329,947 |
| Locked | 122 | 120,954 | 13,768 | 13,350 | 383,203,170 |

The five-request case required two donors on 23 founders. Joint always required two. Locked required three on six founders and four on 26. The smaller chart for Locked prompted the secondary objective. The following comparison keeps the Joint demands and allowed labels fixed throughout.

| Joint plan | Donors | Labelled volume | Distinct A trees | Planner work | Added chart work | Added membership work |
|---|---:|---:|---:|---:|---:|---:|
| Minimum count | 64 | 550,157 | 550,156 | 47,343 | 1,672,329,947 | 1,304,713 |
| [Volume at minimum](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/volume-0.tsv) | 64 | 306,575 | 306,574 | 115,314 | 936,636,905 | 1,295,624 |
| [Volume with one extra allowed](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/volume-1.tsv) | 95 | 19,585 | 19,585 | 259,522 | 66,278,581 | 1,898,127 |

The chart and membership columns subtract the three founding admissions. The volume plans lowered chart work on 17 and 32 founders respectively, with no increases. Only 31 needed the extra row to improve on the best volume at the minimum. The additional admissions increased membership work. Volume depends on a local product, while chart work also depends on profile reduction, the order of admissions and other parts of the grammar.

## What survived two searches

The [follow-up](survive_companion_search.py) used the same founders and a [fixed plan](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/follow/plan.json). Each action was followed by two unguided single-job searches with seeds 788039 and 788040. No new external donor arrived. Every post-admission source digest matched the corresponding physical trial. All 96 runs replayed independently with 288 verified proofs. Each arm summed to the same floor of 2,811. The terminal checked score equalled the verified upper in each run.

| Joint plan | After admission | After first search | Terminal upper | Total controller work | Sum of solve seconds | Sum of replay seconds |
|---|---:|---:|---:|---:|---:|---:|
| Minimum count | 13,350 | 11,836 | 10,937 | 1,884,310,250 | 21.15 | 21.61 |
| Volume at minimum | 13,350 | 11,834 | 10,944 | 1,130,143,342 | 18.87 | 20.59 |
| Volume with one extra allowed | 13,350 | 11,848 | 10,953 | 237,203,533 | 18.83 | 20.67 |

[Controller work](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/follow/sums.tsv) includes cumulative chart, trace, producer, membership, publication, profile, pricing, recovery, proof production, verification and guidance debits. Planner charges are shown separately above. Oracle generation, Python submission preparation and external replay are outside this meter. Times sum per-run elapsed time with up to three concurrent processes. A large reduction in chart work does not imply a proportional reduction in runtime.

Relative to minimum count, the two volume plans respectively improved, tied or worsened the terminal score on 2/27/3 and 3/24/5 founders. [Summed score savings](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/follow/effects.tsv) were −7 and −16, with 95% paired founder bootstrap intervals [−23, 6] and [−53, 15] using 10,000 resamples. This exploratory follow-up reuses the data motivating volume minimization. A thinner product can discard useful future opportunities. For a cost-sensitive optimizer, preserve individually valuable tracebacks explicitly and measure subsequent search before adopting either policy.

A [second complete run](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/follow/comparison.tsv) reproduced the physical tables, 1,632 native plan checks, all 96 score trajectories and chart charges, and all 288 proof texts after removing timing fields. The reported controller totals changed by +228, +256 and +238 units respectively. The verifier charges two units per extra proof byte, matching the change in decimal timing field lengths on every run. Compare scores and work components separately when rerunning.

## Reproduction

From the repository root, use a fresh output directory and the adjacent results repository. The recorded interpreter was Python 3.14 with NumPy 2.5.5. The old controller is pinned for the admission probes. The count-only build ran the follow-up. The later volume command independently reproduced the Python plans already submitted.

```sh
q=../ogi-phylo-results/atg-survive.CYM2Q0qV
out=$(mktemp -d)
writer=../ogi-phylo-results/atg-realize.tKbsBRi2/final/install/bin/larch3
cli=$q/donor/install/bin/larch3
check=docs/atg/survive_companion_check.py
trial=docs/atg/survive_companion_trials.py
for mode in controls stress secondary cross
do
    python3 -B "$check" "$out" "$mode" --exe "$cli"
done
python3 -B "$trial" "$out" "$writer" --solver "$cli"
for k in 0 1
do
    python3 -B "$trial" "$out" "$writer" --solver "$cli" --extra "$k"
done
python3 -B "$check" "$out" refine --exe "$q/volume/install/bin/larch3"
python3 -B docs/atg/survive_companion_search.py "$out" "$q/donor/install" --compare "$q/companion"
```

To audit existing results use `(cd "$q/companion" && sha256sum --quiet -c SHA256SUMS)` and `python3 -B docs/atg/survive_companion_search.py "$q/companion" "$q/donor/install" --report`. The latter checks stored replay outputs, receipts and pins. The fresh run above invokes the verifier again. The [archive](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/companion/) includes offers, final admission sources, ledgers, complete follow-up proof directories, commands, solver input files and summaries.
