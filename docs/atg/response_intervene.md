# Choosing when to intervene

**Averaging four simulated refinements under possible arrivals chose the best verified branch on 111 of 120 fresh founders.** Against greedy selection this secondary policy won 38 times, lost once and saved 232 points. The two primary tests of learned partner history and spectral tie-breaking each saved three points with substantial uncertainty.

[All 54 policies](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/oracle/choices.tsv) · [Paired contrasts](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/oracle/contrasts.tsv) · [Action forecasts](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/oracle/fit.tsv) · [Native outcomes](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/oracle/actions/held.tsv) · [Selecting which projections to evaluate](response_intervene_probe.md)

## Consequences of separating the decisions

Lower TREE totals are better. The best realized branch per founder gives 39,900. Regret sums the excess over that retrospective limit. A hit includes matching the best score by holding. Work is the sum of native charges for the selected branches, excluding forecast calculation and separate external replay.

| Fixed choice rule | Submitted | Total | Regret | Hits | Native work, millions |
|---|---:|---:|---:|---:|---:|
| Hold | 0 | 40,269 | 369 | 76 | 873.65 |
| Greedy | 120 | 40,175 | 275 | 76 | 877.84 |
| Direct regression, unrestricted | 82 | 40,207 | 307 | 77 | 885.06 |
| Direct gate on greedy | 74 | 40,197 | 297 | 80 | 879.79 |
| Temporal partner gate on greedy | 70 | 40,194 | 294 | 81 | 878.42 |
| Partner tie choice under that gate | 70 | 40,206 | 306 | 79 | 878.92 |
| Spectral tie choice under that gate | 70 | 40,203 | 303 | 80 | 877.99 |
| Shuffled spectral choice | 70 | 40,196 | 296 | 81 | 878.93 |
| Four-step preview gate on greedy | 51 | 40,051 | 151 | 95 | 875.92 |
| Four-step preview, greedy price with forced submission | 120 | 40,117 | 217 | 80 | 880.26 |
| Four-step preview, unrestricted | 79 | **39,943** | **43** | **111** | 876.97 |

The learned temporal gate changed 22 decisions relative to the direct gate. It won six and lost seven. Its paired saving was +3 with 97.5% interval [−78, +78]. The spectral tie rule changed eight choices over the raw partner readout. A single founder was responsible for all three saved points, with interval [0, +12]. The matched shuffle saved seven more points than the spectral arm. Observed effects give little reason to promote either learned addition.

Even the perfect hold-or-greedy rule could only have reached 40,011. Optimally resolving every immediate price tie after the learned partner gate could have reached 40,151. The preview attained this latter limit inside that restricted comparison. Its largest benefit came from allowing the choice to move across immediate prices.

## The predictive horizon

The second experiment reused exactly the same donor scenarios and simply read each forecast at a different stage. Each policy submits the intervention with the largest expected saving over holding if positive. The final column measures sign accuracy on the 264 interventions with a nonzero realized final effect. Multiple submissions share one founder.

| Read future price at | Total after four jobs | Regret | Hits | Correct direction |
|---|---:|---:|---:|---:|
| Arrival | 40,201 | 301 | 73 | 45.1% |
| First job | 40,080 | 180 | 88 | 55.7% |
| Second job | 40,041 | 141 | 95 | 61.4% |
| Third job | 39,958 | 58 | 107 | 78.4% |
| Fourth job | 39,943 | 43 | 111 | 80.3% |

The full preview saved 232 against greedy with a descriptive 97.5% interval [+145, +326]. Against unrestricted direct regression it saved 264 [+162, +381]. It paid **109 more points at action time** than greedy. It was still 86 points behind on arrival and 193 ahead after the first job. On founder 074 two grafts both scored 374 immediately and at arrival. Greedy chose 0-graft, which reached 313. The forecast chose 2-graft, which reached 296. On founder 068 a split beat the predicted package 321 to 327, the only loss against greedy.

These forecasts were made without knowing the actual donor. Only [after native evaluation](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/oracle/trace.tsv) did we locate the matching donor in each precomputed table. We checked the received bytes on every sibling branch and compared canonical TREE clades with the predicted word. All 1,440 arrival topologies and all 7,200 conditional scores agreed. Only one donor per founder has these native checks. The remaining scenarios are simulated.

Integrating over all donors gives a model estimate of 39,902.825 for the best advance choice versus 39,850.775 if we could see the donor first. The difference of 52.05 points measures the model's value of that information. The actual regret was 43. The [chance that any intervention helps](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/oracle/chance.tsv) gave Brier loss 0.1081 with the shared donor versus 0.1479 when treating interventions as independent. There were 44 positive founders. This probability comparison was added after the forecast lock.

The full preview selected branches costing 0.87 million fewer native work units than greedy. Proof verification alone cost 27.21 million more. Rebuilding the menu records and running the packed forecasts added about 28.9 CPU seconds. These results establish a score advantage under a fixed schedule on this cohort. End-to-end speed is a separate question.

## Transfer checks

On the same first 32 founders the [altered donor panel](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/triple/choices.tsv) flipped three exposed slots instead of two. The frozen two-flip policy reached 10,419 compared with greedy 10,469, unrestricted direct 10,464 and perfect hindsight 10,411. It matched 30 of 32 menu minima. Against greedy it won nine and lost one, saving 50 with a descriptive 97.5% interval [+7, +112]. The first dispatch attempt exceeded a budget. These scores use the completed rerun under the original policy lock. A [diagnostic calculation](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/triple/trace.tsv) **after** the lock explicitly integrated three flips and scored 10,420. Conditional on the matching actual arrival in that expanded law, all 384 topology and 1,920 stage predictions agreed. Neither the expanded simulator nor its choices were precommitted.

Increasing each slice to two native jobs is a much stronger perturbation. Across the [384 branches](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/producer/actions/held.tsv), every arrival topology and every score at **matching job counts** still agreed through the fourth pure job. Compare the first two slices here with slices two and four on the first 32 primary founders, joining by case and action. The next four jobs allowed paid moves and saved 3,159 further points summed across these branches. Only one of the 384 fourth-job scores remained unchanged at job eight. [Frozen choices](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/producer/choices.tsv) reached 10,195 compared with 10,234 for greedy, 10,213 for unrestricted direct and 10,155 with hindsight. Six wins and five losses gave +39 over greedy [−5, +92]. These data do not establish reliable transfer to a different producer.

The two sensitivity tests reuse founders from the primary panel. They do not provide additional independent samples. Of the 1,678 same-founder pairs with the same arrival word in the eight-job panel, all matched at the end, but every pair had different native charges. The next test should forecast the first paid job conditional on its actual input, with a specific check for where equal arrival topologies cease to suffice.

## Precommitted design

The [decision lock](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/freeze.json) preceded even the first native branch. The [dispatcher record](../../../ogi-phylo-results/atg-response.ipIBLdJA/schedule/oracle/start.json) pins its SHA-256 `055db588f873a536a070d1bc9c17d9f18bee2f41d5f632db4beedecb510eb504`. The [driver](response_intervene.py) fitted on all 420 historical founders with complete four-job trajectories. It excluded the earlier partial replication. It then locked 13 score arrays and 54 policies on 120 new founders. Founder identity, observation digest and four-tree prefix distinguish all 540 menus. Fresh feature extraction reads only the prefix, its price history and candidate submissions. The continuation donor remains hidden.

Each founder offers eleven interventions and hold. Use the same native branch for a policy whenever it chooses that action. Every branch receives the same actual future donor within a founder. Four unguided search slices follow. [Native accounting](response_work.py) charges search, admission, proof construction and verification separately. [Grading](response_intervene_grade.py) compares literal TREE totals after four jobs, with one vote per founder. This analysis concerns one choice at fixed depth. The multi-action budget tests use separate policies.

* **Gate comparison.** Freeze the first action with the largest immediate price drop. Compare submitting that action against holding. The direct and temporal partner regressions each require expected terminal improvement above 0.5 points.
* **Tie comparison.** Freeze the gate from the temporal partner policy. On admitted founders compare raw and filtered partner geometry inside the maximal immediate-price stratum. Both arms still hold whenever the frozen gate abstains.
* Secondary policies choose freely across price strata, force submission, replace the shared identities with shuffles, or average simulated gains over the possible common donors. The simulated policies require positive expected gain. `risk` uses probability of gain less probability of loss. Ties among interventions use the published menu order.

The two primary intervals use paired whole-founder resampling with 4,000 draws and 97.5% two-sided coverage each. Positive totals favor the challenger. Other intervals use the same resampling and are descriptive. All twelve branches on a founder share data and a new arrival.

## Retaining partner history

The direct control already knows the [per-action historical quotes and coverage counts](survive_predict.py). A partner key contains a root partition, its actual stored parent genome and a named sibling choice. The [physical chart](diverge_spectrum.md) evaluates each present or hypothetical intervention with and without that sibling choice at the same parent. The global decrease defines forward gain. Subtract the hold gain to form signed lift. The excess local decrease over the global change gives hidden gain. All prices allow free reassignment of ancestral states.

For each current key retain two masks over the preceding snapshots. One records **availability**. The second records **activity** whenever any of the twelve actions would have received positive forward gain there. Activity implies availability. Count current useful, positive lift, negative lift and hidden responses separately by mask. A missing measurement contributes to no gain transition. On each measured intersection count persistence, activation and loss, signed lift products and absolute lift changes.

In the fresh [feature bank](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/features.npz), 53 founders had a currently useful partner absent from both earlier observations. In 82 founders at least one currently useful partner had no previous activity recorded. Both counts consider positive forward or lift response on any non-hold action. The activity mask by itself loses the availability distinction.

Four matrices have one row per action and one column per current partner. Their entries are lift, hidden gain, gain on previously active partners and gain on partners missing from both past observations. Four more matrices align each old stage with the current one on exact common keys. Their entries are lift product, signed lift change, and current gain separately on formerly useful and formerly flat columns. Concatenate the two aligned old stages along the partner axis. All matrix products use the twelve offers including hold.

For each matrix normalize its action Gram matrix by the mean diagonal. Read out its diagonal, response to centered current gains and effective number of interacting competitors. The spectral challenger adds the same readouts after applying the eigenvalue filter $x/(1+x)$. Its control uses an [availability-preserving shuffle](diverge_spectrum.py) of the entire partner trajectory within parent per distinct offer profile. It keeps all raw predictors fixed. Each ridge fits terminal improvement over hold, with training-only standardization, unpenalized intercept and penalty 0.1. All eleven submissions contribute on each training founder.

## Looking through the refinement producer

The most informative auxiliary comparison carries one possible arriving tree through **every action** and then through several future optimization jobs. For each of the 50 weighted [arrival scenarios](diverge_donor.py), the [physical simulator](diverge_exact.py) identifies the selected topology under each action. Preserve its identity until the final averaging step. A root partition and eight triplet choices determine the initial topology in this family. Compute the path of a distinct topology once per founder. Full topology agreement need not imply equal proof costs or legal continuation in another grammar.

At the unresolved ten-child node, first compress each binary branch to its two-allele Fitch masks and costs across sites. The [refinement preview](response_intervene_pure.py) computes the current fixed-star price and a relaxed price allowing a different resolution at each site. A fixed star pays the smaller of the two numbers of children demanding opposite bases. A free star pays one when both bases are compulsory and zero otherwise. The reference edge contributes its own mismatch in each computation.

Trace the sites with positive slack in decreasing slack, then original column order. Each site requests a family of groups. Accept the whole site precisely when every group is disjoint from or nested with every retained group. At binary nodes a tie including the inherited base chooses that base. This tie can occur even if the subtree in isolation prefers the opposite base. It affected deeper predictions during archival calibration. Reprice the joint hierarchy, then repeat. Compare with [the native pure producer](../../src/larch3_plateau_pure.cpp). This Python calculation assumes biallelic observations, sufficient work to complete the scan and four pure refinements. It does not reconstruct the extended grammar or prove a lower bound.

For prior weights $p_s$ and forecast score $C_{s,a,h}$, the expected benefit of action $a$ at horizon $h$ is
$$
\sum_s p_s(C_{s,\mathrm{hold},h}-C_{s,a,h}).
$$
All fixed-depth choices use this score before the donor arrives. The narrower question of whether any submission will help uses the joint event $\sum_s p_s \, [\min_a C_{s,a,4} < C_{s,\mathrm{hold},4}]$. Treating the eleven responses as independent changes that probability even when every individual forecast stays fixed.

### Packed-site check

An [independent implementation](response_intervene_bits.py) packs sites into integers. Given child sets $S_i$, form the threshold sets $T_k=\{s:\sum_i[s\in S_i]\ge k\}$ using only unions and intersections. At a fixed star the sites paying at least $k$ changes are the intersection of the reference and alternate vote thresholds at $k$. Apply the threshold operation again to the costs of all stars and the reference edge. At each level subtract the relaxed set. Reapplying thresholds to these differences sorts sites by potential. Within equal potential use the least significant remaining bit first. Costs of the original closed branches add a common offset.

The [single-core check](response_intervene_speed.py) reproduced all 360,000 stored predictions from the independent packed implementation. The 72,000 action-scenario combinations required only 1,090 distinct initial words across 120 founders. The [timing pass](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/timing.tsv) alternated the order of the two preview implementations. Dense contraction including its independent initial price check cost 7.71 CPU seconds. Packed contraction took 1.92. Prefix capture and validation cost another 19.91, then the common donor calculation 7.06. The separate temporal feature pipeline including the shuffle took 4.15. These single measurements exclude training, process launch, branch execution and external replay. The host also ran native experiments. In a separate pass, a [cached donor calculation](response_audit_predict.py) with the packed preview [took 2.28 CPU seconds](../../../ogi-phylo-results/atg-response.ipIBLdJA/audit/preview.tsv) after capture and matched every weight, topology and forecast price. These measurements came from separate runs with different concurrent loads.

On [5,040 historical branches](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/history.tsv), conditional on the actual historical donor, the packed implementation matched the arrival and all four subsequent scores. The earliest 2,160 branches were used to calibrate the binary tie convention. The fresh test compares strictly frozen forecasts with the realized donor under an independent roster.

## Reproduction

The [decision program](response_intervene.py) needs the current menu and earlier sibling archives. The later commands require complete native action panels and the sealed predictions. Run from the checkout with NumPy and SciPy installed. Verification recomputes predictions from the allowed inputs and compares the sealed files. The timing check repeats measurement and checks the stored timing digest separately.

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-response.ipIBLdJA
python3 -B docs/atg/response_intervene.py "$Q" --verify
python3 -B docs/atg/response_intervene_grade.py "$Q" --verify
python3 -B docs/atg/response_intervene_speed.py "$Q" --verify
python3 -B docs/atg/response_intervene_probe.py "$Q" --verify
python3 -B docs/atg/response_intervene_archive.py "$Q" --verify
python3 -B -m unittest discover -s docs/atg -p 'response_intervene_test.py'
~~~
