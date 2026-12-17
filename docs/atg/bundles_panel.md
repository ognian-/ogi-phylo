# Four starts and two continuations from an unoptimized grammar

**Keeping a challenger helped more than choosing a particular forecasting rule.** On 64 new founders the spectral choice saved 68 points over continuing just the leader, including 19 wins and 45 ties. It saved eight over the runner-up by current price. The paired interval for those eight points includes zero. At a fixed work allowance, the order in which the first four starts are bought can matter more than the subsequent choice.

## Held comparison

The [new founders](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/roster.tsv), seed 7719321, are disjoint by observation identity from 2,240 preceding founders and from each other. Each starts at its first physical tree with no previous search jobs. Their bootstrap scores sum to 26,634. The [plan](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/plan.json) pays four [two-job alternatives](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/prefix.tsv) on the same initial grammar. First comes a branch with no donor, then a compensation pair, then two versions of a complementary pair with independently assigned and shared internal labels. The last two have identical donor topologies. See the [physical menu](bundles_paired.md).

After job two, retain the least costly current tree, breaking ties lexically by arm name. Shared labels led 42 founders, compensation 18, no donor three and independent labels one. Five [locked selections](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/clock/decisions.tsv) choose a challenger from the other three. Price selects the runner-up, random uses a seeded hash, DMD forecasts by dynamic mode decomposition, verified estimates gain before a verified publication limit, and spectral combines the observed prefix with a lifted interaction kernel. The [forecasting report](bundles_clock.md) details the operators, calibration and crossing events. The [forecast seal](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/clock/lock.json) preceded every fresh continuation.

Run two further jobs for the leader, two for its challenger, four for the leader, then four for the challenger. Both finish at job eight. This consumes **20 job slots** including the four initial pairs. Keep the lowest witnessed score and the highest replayed lower endpoint independently. Outcomes of discarded arms after job two are available only for control comparisons. The [paid history](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/history.tsv) contains all four continuations, each acquired once and charged in full wherever used.

| Policy | Total jobs per founder | Final score | At 256M | 256M with planning | Full work in billions |
|---|---:|---:|---:|---:|---:|
| Single no donor | 8 | 18,700 | 18,805 | 18,805 | 9.85 |
| Single compensation | 8 | 18,707 | 18,832 | 18,847 | 8.81 |
| Single independent labels | 8 | 18,717 | 18,831 | 18,846 | 8.81 |
| Single shared labels | 8 | 18,668 | 18,762 | 18,774 | 8.13 |
| Four starts, continue leader only | 14 | 18,603 | 18,764 | 19,291 | 16.98 |
| Leader and price | 20 | 18,543 | 18,719 | 19,250 | 21.76 |
| Leader and random | 20 | 18,542 | 18,717 | 19,248 | 22.03 |
| Leader and DMD | 20 | 18,544 | 18,719 | 19,250 | 21.80 |
| Leader and verified gain | 20 | 18,539 | 18,715 | 19,244 | 21.83 |
| Leader and spectral | 20 | **18,535** | **18,712** | **19,243** | 21.90 |
| Continue all four | 32 | 18,504 | 18,711 | 19,245 | 31.80 |

[Outcomes](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/results.tsv) · [Totals](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/totals.tsv) · [Paired comparisons](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/contrasts.tsv) · [All challenger choices](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/counterfactual.tsv)

Smaller sums are better. At unrestricted completion the spectral choice beat the leader by 68 [33, 111] and price by 8 [−3, 21]. Compared with price it won on five, tied on 57 and lost on two. The 256M advantage over price was seven [0, 19], from two wins and 62 ties. Random beat price by one at completion. Relative to the best possible challenger per founder, spectral left 31 points at completion and 12 at 256M. Price left 39 and 19. These intervals use 5,000 paired whole-founder resamples at seed 7719321, without multiple-comparison adjustment. Retaining a second branch consumes six more jobs than continuing just the leader. A strict win over the leader demonstrates useful diversity and gives only limited evidence on the quality of the selection rule.

## Matched 20-job controls

We [fixed the single-arm extension](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/long-plan.json) before observing the new suffixes. The historical eight-job winner, compensation, is the designated control. Continue each single arm for three further four-job restarts under the same settings. This matches the 20 job opportunities in a two-branch portfolio. The number of admissions, restart overhead and proof effort can still differ. The equal-work comparison therefore remains necessary.

| Matched single arm | Job 8 | Job 20 | At 256M | 256M with planning | Full work in billions |
|---|---:|---:|---:|---:|---:|
| No donor | 18,700 | 18,691 | 18,799 | 18,799 | 14.72 |
| Compensation | 18,707 | 18,701 | 18,828 | 18,843 | 13.60 |
| Independent labels | 18,717 | 18,713 | 18,827 | 18,842 | 13.59 |
| Shared labels | 18,668 | 18,668 | 18,762 | 18,774 | 12.91 |

[Matched individual branches](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/long-results.tsv) · [Matched totals](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/long-totals.tsv) · [Matched paired contrasts](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/long-contrasts.tsv)

The spectral portfolio saved 166 points [105, 233] against 20-job compensation with 33 wins, 28 ties and three losses. It spent an additional 8.30 billion native units. At the same 256M native allowance per founder, spectral saved 116 [22, 215]. Charging the Python planning tariff at this allowance reversed the comparison to a loss of 400. The full trajectories favor spending some jobs on different starting grammars when enough work is available to finish both continuations. The weaker difference between challenger rules leaves the ranking method open.

## Publication costs and proof ownership

Each restart uses the previous foundry release with path-first at 5M, unguided seed 788039, slice size two, cumulative proof production 3M, verifier allowance 120M per attempt and no optional proof candidates. Every solver call has an independent replay. The audit checks the branch import, named observations, scoring including the reference edge, exact settlements, publication charges and replayed owner binding. In the main study 768 invocations after bootstrap produced 2,176 audited publication checkpoints and 2,048 jobs. They yielded 1,299 verified proof records, with 44 invocations yielding none. Including all [extended controls](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/long-segments.tsv), we checked 1,536 invocations, 4,480 publication checkpoints, 5,120 jobs and 2,031 proof records. There were 92 invocations without a verified proof.

Native work includes acquisition once per founder plus the entire charged sequence, including all discarded prefixes. The spectral portfolio spent 5.68 billion units on discarded prefixes, including 4.47 billion in proof production and verification. Each work cut credits only affordable published checkpoints. These retrospective prices permit a comparison at a common allowance. They do not measure interruption behavior inside a solver call.

The planning sensitivity adds the full measured Python menu cost whenever donors are available. Trained rules also pay the full [forecast cost](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/clock/cost.json) amortized over 64 founders when they reach selection. The `full` sensitivity additionally charges the external replay for each reached invocation. The historical conversion of 12.5M native units per CPU second is a proxy. Shared-machine clock speed varied substantially.

**The prefix order deserves its own experiment.** Only one founder could complete all four prefixes at 64M. Fourteen could not at 256M. Four founders lost even the first two-job publication when the planning charge was added at 256M. They explain 527 of the spectral policy's 531-point deterioration. In a retrospective [sweep of all 24 fixed orders](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/order.tsv), buying shared, compensation, no donor and independent labels in that order changed the spectral 64M native sum from 21,492 to 20,194. At 256M with planning it changed 19,243 to 18,734, while the registered single shared-label control gave 18,774. The challenger forecast stays identical whenever all prefixes are affordable. These post hoc order choices need a fresh confirmation.

The initial replay supplied lower endpoints on 60 founders totaling 12,394. Spectral increased 20 of those by 22 points in total, the same aggregate gain as price. The verified policy raised 18 for 23 points, and continuing all four raised 21 for 26. The spectral portfolio kept seven [proof owners](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/owners.tsv) from discarded prefixes. Four were also attainable on its survivors. The other three covered otherwise missing endpoints on test-037, test-038 and test-061, with values 102, 143 and 127. Recoveries are counted separately from improvements on matched owners. These are synthetic portfolio intervals. No historical global record is claimed.

## Reproduction

From the repository root, use the same adjacent archives. Input pins include absolute paths. The following commands recheck the archived experiment.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
R=$(realpath ../ogi-phylo-results/atg-bundles.I7Sm4FPE)
python -B docs/atg/bundles_panel_tests.py
python -B docs/atg/bundles_panel_prefix.py "$R" --check
python -B docs/atg/bundles_panel_starts.py "$R" none --check
python -B docs/atg/bundles_panel_starts.py "$R" donors --check
python -B docs/atg/bundles_panel_continue.py "$R" suffix --check
python -B docs/atg/bundles_panel_audit.py "$R" --check
python -B docs/atg/bundles_panel_grade.py "$R" --check
python -B docs/atg/bundles_panel_owners.py "$R" --check
python -B docs/atg/bundles_panel_order.py "$R" --check
python -B docs/atg/bundles_panel_continue.py "$R" long --check
python -B docs/atg/bundles_panel_audit.py "$R" --long --check
python -B docs/atg/bundles_panel_grade.py "$R" --long --check
~~~

For a fresh purchase in a new sibling archive, run [generation](bundles_panel_generate.py) and initialization first, followed by the physical menu and temporal plan. Buy the starts, lock the fresh forecasts, and then run the suffixes and analyses in the order above without `--check`. The long continuation script uses one worker per requested CPU. Adjust `--cpus` to the available set.
