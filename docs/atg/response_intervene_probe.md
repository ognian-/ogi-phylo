# Which simulated refinements does the decision actually need?

**A policy can recover the same single-action decision as a complete four-step preview while leaving some terminal prices unknown.** On the [120-founder intervention study](response_intervene.md), adaptive elimination with a direct mass priority needed 790 of 1,090 distinct forecasts to determine every decision. With a six-query cap per founder, a spectral priority retaining the joint donor matched all 120 decisions in 492 queries. Only 74 of the latter choices followed rigorously from their observed intervals. Other unobserved completions could have changed the remaining 46.

[Exploratory simulation](response_intervene_probe.py) · [Query schedules](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/probe/plans.tsv) · [Per-founder probes](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/probe/cases.tsv) · [Budget summaries](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/probe/totals.tsv) · [Paired uncertainty](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/probe/paired.tsv)

## Eliminate with common unknown costs

Carry the selected arrival topology through the model. Let $Z_{saw}$ indicate whether donor scenario $s$ and action $a$ would start the subsequent jobs from word $w$. The model expresses the final tree score after four jobs as a function $z_w$ of the word. Let $m_s$ count donor probability in exact integer units with a common denominator $D$. Write $M_{aw}=\sum_s m_s Z_{saw}$. The expected value of each action is its entry in $Mz/D$. Thus the entire response table can be reduced to the action-by-word marginals for choosing one action by expected cost. Forecasting the value of a *pair* of actions generally requires the joint law.

Before simulating a word use its initial fixed-tree price as an upper estimate $U_w$. Use the sitewise minimum on all refinements of its unresolved node as $L_w$. In this biallelic family the latter is simply the common price of its ten child branches plus one per site with any child forcing the non-reference base. Such a child always needs at least one change against the reference. At one site the compelled children can all be joined below that single change. Different sites may need incompatible joins, so summing their minima gives a lower bound. After simulation set $L_w=U_w=z_w$.

For two actions $a,b$ form $d=M_a-M_b$. Over all completions respecting the intervals, the greatest possible cost difference times $D$ is
$$
\sum_w \big[\max(0,d_w) U_w + \min(0,d_w) L_w\big].
$$
Eliminate $b$ if this expression is negative, or zero with a deterministic tie favoring $a$. Exact integer arithmetic handles the supplied menus. The cancellation applies even when neither action is fully evaluated. Any word with constant mass across the surviving rows can be ignored. Dominance is valid for this restricted forecast. It gives no all-topology lower bound, no permission to transfer proofs and no guarantee about grammar-dependent producers.

## Two decompositions of the same observations

Recompute priorities on surviving actions after every observation. Remove constant columns and scale remaining columns by their unresolved width $U-L$. For the marginal design center $M$ over the action rows. For the joint design center each $Z_s$ similarly and stack the blocks after weighting them by $\sqrt{m_s}$. A direct control chooses the largest squared column norm. A spectral score takes the diagonal of the filtered right Gram matrix. Rank one and two scores retain the full tied singular space at the cutoff. The ridge filter maps each eigenvalue divided by the largest eigenvalue to $x/(x+0.1)$. The other direct controls use raw frequency, or the largest difference in mass between surviving actions multiplied by remaining width.

At a fixed cap, unresolved words are initially interpolated at their interval midpoints. After one or more probes use the fraction of total observed slack left over after the queried four-step refinements. This provisional estimate can change with each new measurement. The simulation reveals prices to the priority only through the requested word. It counts calls that would have been made. Every terminal forecast was already available from the earlier experiment. The counts omit eigensolver cost and provide no timing claim.

## Exploratory results

Mean-cost excess here is summed over founders in original score units. It compares with the best expected single-action cost under the 50-scenario model. Realized scores use the actual donor. The controls and caps were studied after outcomes were available.

| Priority | Expected excess at two queries | At four | At six | Same actions at six | Queries through exact elimination |
|---|---:|---:|---:|---:|---:|
| Word order | 133.38 | 102.67 | 48.48 | 101 | 909 |
| Raw frequency | 72.66 | 16.81 | 0.97 | 117 | 790 |
| Mass spread × width | 54.48 | 12.18 | 0.08 | 119 | 792 |
| Marginal column norm | 52.83 | 12.36 | 3.01 | 118 | 790 |
| Marginal rank one | 52.39 | 8.43 | 3.63 | 116 | 792 |
| Joint column norm | 54.47 | 14.83 | 0.08 | 119 | 792 |
| Joint ridge leverage | 54.51 | 15.01 | 0 | 120 | 792 |

The most promising spectral controls exchange places across budgets. At four queries the rank-one advantage over direct marginal norms was 3.93 expected points with a descriptive 97.5% paired interval [0, 15.73]. At six the same advantage was −0.62 [−1.94, 0]. The joint ridge advantage over joint norms was 0.08 points at six. Its six-query success was fragile. At eight the interpolant missed three decisions. The direct spread rule reached the same realized total at six even though a single action differed from the complete policy. Across all ten methods, at full elimination every decision matched exactly.

## Older menus

A [second pass](response_intervene_archive.py) used the earlier 420 founders with complete four-job outcomes. The earlier forecasts supply the arrival words and probabilities. For each distinct word the packed implementation reconstructed four simulated jobs. This panel has already informed previous analyses and the binary tie convention. It serves as a sensitivity check.

[Historical counts](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/earlier/summary.tsv) · [Paired differences](../../../ogi-phylo-results/atg-response.ipIBLdJA/intervene/earlier/paired.tsv)

* The frequency rule resolved all 420 expected-score decisions after 2,534 of 3,546 terminal queries. For 75 founders every choice was already determined before the first query.
* At six queries joint ridge matched 415 of the 420 complete decisions. The direct joint norm matched 416. Both used 1,619 queries and established 278 choices by integer dominance.
* Against the direct joint norm, ridge leverage saved 4.78 expected points at four queries [0, +19.13], then lost 0.43 at six [−1.73, 0]. The intervals resample all actions of each founder together. The comparison across several methods and budgets is exploratory.

The direct elimination procedure transfers across the two studies. The spectral ordering remains worth testing at a prespecified cap. A useful next experiment would compare the value of more word simulations with a tighter lower interval from a small group of sites. It should charge the cost of the new interval and the priority calculation. Extending the same cancellation to a producer that reads other grammar alternatives requires identifying what state the producer actually consumes.

[Reproduction commands](response_intervene.md#reproduction)
