# T30 · Does the next winner reveal which rights to buy?

**Release chose a best endpoint 39 times in 40. Its one miss cost a point.** Against taking the first offer without a screen, Release increased the number of winners at the same score 11 times and tied 28 times. In the remaining case First reached 629 and Release stopped at 630. First therefore reached 629 one more time overall. Using the release prediction from an independently sampled donor reduced the number of best choices to 24.

## Prospective test

[T29](T29-live.md#was-the-prediction-informative) gave a retrospective reason to stop pricing hypothetical refills. A cheaper rule could count the rights that the sampled tree itself would release. The [T30 protocol](../tests/topology_family/t30_live_protocol.txt) and [implementation](../tests/topology_family/t30_forecast.py) were sealed in `live/protocol.sha256` before the [new founders](T30.md) were collected. The digest starts `b45679c7c074`. The founder receipts include that same lock.

Forty fresh d10 UPGMA starts, 55101–55140, produced ten groups of four. Each group used the fixed cutoff-14 gate followed by the common history through a confirmed stall. Two separately seeded streams then each sampled two noncanonical winners from the stall and granted the productions of the corresponding physical donors. Call these streams lanes 0 and 1. Within each lane we repeated the live experiment twice with independent seeds. This gives **40 comparisons clustered in ten founder groups**. The four runs in one group share the founders and their stall. All counts concern named winners of the current grammar.

### Five deployments

- **First** takes the best additive purchase through four new rights from the two dormant sources. The [footprint calculation](T28-live.md#a-price-for-each-named-footprint) orders purchases by lower price, more ties, fewer rights and then lower bit mask. First uses the smallest mask.
- **Second** takes the second mask tied on price, count and size when available. It falls back to First.
- **Release** draws a uniform winner from each of these two candidate grammars and counts the newly purchased rights in that winner. The candidates share a rank because they start with equal counts. Pick the larger release count, breaking ties in favor of First. A singleton goes straight to First.
- **Transfer** makes that decision using the other replicate's independent pair of draws from the same lane. It then uses its own draws to evolve the selected grammar. This tests whether the signal transfers to another donor.
- **Wait** takes the first grant before buying through five.

The [frozen offers](A30-B30/t30-forecast-offers.tsv) and [choices](A30-B30/t30-forecast-choices.tsv) precede every post-trigger native call. The [run](../tests/topology_family/t30_live_run.py) evolves both alternatives on their own winners. One native TBR pass produces each donor. Its productions become free, releasing any overlapping payments. After one grant, refill through five outstanding new rights, keeping all other payments. The total including inherited payments cannot exceed sixteen. Draw the second winner from that branch's actual current winner set. Both grants include the full physical, sampling and native chart costs. Identical physical calls can share a receipt. Each deployment pays for every use.

The second lock, `live/prospective.sha256`, starts `3ddc6447a08a`. All 20 [post-probe states](A30-B30/t30-live-groups.tsv) offered two tied candidates. Sixteen pairs cost four rights per installation and four pairs cost three. Across the 40 decisions the sampled release counts tied 16 times. First led 12 times and Second led 12 times.

### Work and outcomes

A smaller score wins. At equal score a larger named winner count wins. The primary comparison is Release against First at 4M TBR, 3M profile and 64M grammar units per deployment, counted from the common trigger. The [work ledger](A30-B30/t30-live-budgets.tsv) retains only fully affordable stages. It also gives quarter and half caps, the exact resource vectors spent by First and Wait on each replicate, and unlimited answers. The [intervals](A30-B30/t30-live-frontier.tsv) cover every proportional budget from zero to the full cap. The clock reaches a checkpoint at the maximum of 48 times TBR, 64 times profile and three times grammar.

The [standalone path bills](A30-B30/t30-live-endpoints.tsv) include the chosen installation, both draws, both calls and the actual refill calculation. The [T29 tariff](T29-live.md#costs) prices the opening and subsequent operations. To screen a pair, charge both first draws at installation, three multiword masks per tested production and one comparison. Credit the chosen draw at its physical use only for Release. Transfer requires two separate screening draws and its own actual draw. Neither screened policy ranks native installations or prices a hypothetical refill. Independent [grant decompositions](A30-B30/t30-live-effects.tsv), [winner and blocker audits](A30-B30/t30-live-audit.tsv) and unchosen outcomes are evaluation costs.

The 80 first draws cost 55,563,614 grammar units. The comparisons added 4,600. Release earned a credit of 27,779,806, leaving **27,788,408 net screening units** across the 40 runs. [Measured screening](A30-B30/t30-forecast-measured.tsv) took 0.892 seconds of CPU and 1.393 seconds of wall time in this acquisition. The median for a pair was 21.1 ms of CPU. These timings include both draws and selection. They exclude finding the two optima and the subsequent native calls. The numerical replay uses work counts because timings depend on host load.

## Results on fresh draws

The [comparisons](A30-B30/t30-live-summary.tsv) reached both physical calls in every run at half and full caps. Each row sums 40 separate deployments. The winner counts in different deployments can overlap.

| Policy | Best of pair | Score sum | At 629 | Wins/ties/losses vs First | TBR | Profile | Grammar |
|---|---:|---:|---:|---:|---:|---:|---:|
| First | 29 | 25,191 | 13 | 0/40/0 | 39,162,458 | 45,456,259 | 316,969,321 |
| Second | 27 | 25,196 | 10 | 11/16/13 | 35,454,450 | 45,460,326 | 317,660,011 |
| Release | 39 | 25,192 | 12 | 11/28/1 | 38,419,731 | 45,456,409 | 348,421,607 |
| Transfer | 24 | 25,193 | 12 | 2/31/7 | 37,675,541 | 45,457,786 | 372,344,519 |
| Wait | — | 25,197 | 11 | 0/13/27 | 34,690,626 | 45,461,583 | 242,176,353 |

Among the 24 [informative comparisons](A30-B30/t30-forecast-results.tsv), Release picked the better outcome 23 times. First did so 13 times and Transfer eight. Release beat Transfer 16 times, tied 23 and lost once. Release beat Wait 34 times, tied five and lost once. The [group ledger](A30-B30/t30-live-paired.tsv) shows that the 11 improvements over First occurred in seven of the ten groups. Group 7 supplied the only loss.

**Matching the actual bills changes the comparison.** Under First's exact per-run resource limits Release did not complete both calls on any run. The affordable stages won seven comparisons against First, tied 29 and lost four, with an aggregate four-point deficit. Under Wait's own limits Release tied seven times and lost 33 times against Wait. There is no general saving from screening.

### Why the decision depends on the donor

Within the same lane, the two [independent replicates](A30-B30/t30-forecast-independence.tsv) selected different offers ten times in twenty. All twenty pairs used different sampled winners and different physical donors on each of the two calls. The final price and count agreed in just eight pairs.

All 80 first draws predicted exactly which new payments the donor would release. Together they released 130 new payments and 16 inherited payments. For 59 offerings the donor returned the sampled tree unchanged. The other 21 received 155 genuinely new productions in total. Holding the donor's additions fixed and undoing the releases would have reduced the attainable winner count in 52 cases without changing any price. Holding releases fixed and removing new productions would have lost a price improvement in all 21 cases with additions.

Group 7, lane 0, replicate 1 shows the limit of the prediction. Second correctly predicted two releases and reached 18,432 winners at 630. First predicted zero releases, but its donor brought seven new productions and reached 6,144 winners at 629. Release chose Second. A prediction that is exact about payments can miss the better tree.

### Are equal counts the same winners?

After freezing the primary comparison we [intersected the endpoint families](A30-B30/t30-exchange-overlap.tsv). Different prices imply no common winners. With equal prices we priced the literal intersection of the two grammars. Only a common tree at that same price contributes. The two candidate branches ended at identical prices and counts in 16 runs. Thirteen had identical winner sets. In the other three, some winners differed. Among eight matching price/count pairs on independent replicates of Release, seven matched exactly as sets.

The two [group 6 founder histories](A30-B30/t30-founder-lanes.tsv) entered the test with 8,192 winners each at 630 and none in common. In replicate 0 Release reached 98,304 and 49,152 winners at 629, sharing all 49,152 of the smaller set. In replicate 1 one lane stayed at 630 and the other reached 629.

## Retrospective test for the next campaign

After observing the one score loss, we [priced every rooted nearest-neighbor interchange](../tests/topology_family/t30_forecast_probe.py) leaving the installed grammar of each first draw. These calculations used the sampled winner, its installation and its exterior costs before the physical call. We inspected the outcomes to decide which signals to test. The follow-up has [separate receipts](A30-B30/t30-forecast-nni.sha256) and contributes nothing to the prospective choices or costs.

**No strict NNI improvement was visible.** Across the 80 draws we found [46,216 exterior rotations](A30-B30/t30-forecast-nni.tsv), of which 24,263 were neutral. Yet the native TBR call improved 21 times. Checking both samples for a strict NNI advantage [only when Release would switch](A30-B30/t30-forecast-nni-pairs.tsv) added 31,039,982 grammar units across 12 switches and changed no decisions.

The [difference in neutral counts](A30-B30/t30-forecast-neutral.tsv) was more informative. In 11 pairs the First donor improved while the Second donor did not. First had exactly two more neutral exterior rotations in every one of those pairs. The remaining 29 pairs had equal physical gains. Their neutral counts were equal 28 times and differed by one once. For the missed decision in group 7 the counts were 305 and 303.

### Measuring the difference cheaply

The [paired calculation](../tests/topology_family/t30_forecast_neutral.py) uses the four conditional Fitch profiles incident to each rotation, including the exterior toward the reference. Subtree costs outside these four profiles cancel when comparing the old and rotated pairings. Once a move is known to leave its own grammar, equal ordered quadruples have the same neutrality test. Give each occurrence weight +1 for First and −1 for Second. Only quadruples with a nonzero total need a price. This preserves multiplicity. We checked the resulting difference against the two independent full scans on every pair.

Across the 12 potential switches, 13,851 exterior rotations gave 7,348 different quadruples and **873 nonzero terms**. Scanning the trees, testing both production names, reading all four packed profiles, computing the exterior messages and charging six joins per surviving term cost 9,569,645 units including the comparisons. This is 69% below the full scan bill.

We [tested two veto thresholds](A30-B30/t30-forecast-neutral-prices.tsv) in hindsight. If Release would switch, stay with First when it has at least the indicated number of extra neutral exterior rotations.

| Extra neutral rotations | Vetoes | Best of pair | Score sum | Wins/ties/losses vs First | Grammar |
|---|---:|---:|---:|---:|---:|
| One | 2 | 39/40 | 25,191 | 10/30/0 | 358,180,736 |
| Two | 1 | 40/40 | 25,191 | 11/29/0 | 358,125,475 |

Both thresholds recovered 629 in group 7. The lower threshold also rejected a volume gain in group 0. With First's exact bills both thresholds had six wins, 30 ties and four losses. **The perfect selection is a retrospective result.** Every asymmetric native improvement favored the first mask. A fresh test should freeze the two-extra rule and include randomized offer order, distinct rank streams and the original First and Release controls. This would test whether the signal travels beyond this mask ordering and whether it earns its cost.

## History exchange and replay

The [exchange index](A30-B30/t30-exchange.tsv) summarizes each lane. The [builder](../tests/topology_family/t30_exchange.py) reconstructs the grammar from each purchase and literal donor, checks both outstanding sets and independently prices every distinct menu in a lane. The raw `exchange` directory provides the following joins.

| File | Meaning |
|---|---|
| `paths.tsv` and `triggers.tsv` | Gated founder keys, both pre-live donor identities and the named dormant bank. Join `trigger` to `id` in the [founder states](A30-B30/t30-founder-states.tsv). |
| `states.tsv` | One row per visit, linked to its preceding `parent` and founder `trigger`. The base starts a new branch. Physical grants identify the exact source history and native input and output digests. |
| `menus.tsv` and `rights.tsv` | Named productions for each grammar, and the optional and inherited bit alphabets local to a group and lane. |
| `candidates.tsv` | Pregrant purchase, first sample and predicted release count, linked to each later state. Actual releases and new productions are outcome labels. |
| `decisions.tsv` | The chosen branch, its parent and final state, screening bill and credit for each deployment. |

The `grammar` hash names the whole set of installed productions. The `payments` hash combines the outstanding obligations, matching the founder convention. The `payment` hash keeps the new and inherited sets separate. The `version` hash combines grammar, payment and dormant bank. Even at identical versions the seeded decisions retain the group, lane, replicate and step. Neither a winning tree key nor the grammar by itself identifies all of those inputs.

~~~bash
data=../ogi-phylo-results
live=$data/larch3-A30-B30.H0IyfLus/live
script=tests/topology_family/t30_live.sh
bash "$script" --check "$live" "$data"
bash "$script" --audit "$live" "$data"
~~~

The check reads the [archive pins](A30-B30/t30-live-archive.sha256), independently reconstructs the decisions and fees from the frozen masks, rebuilds the ledgers and histories and runs the [five-tip controls](../tests/topology_family/t30_forecast_small.py). The audit also repeats all forecasts, trajectories and native jobs. Use `--native` for native replay alone. For fresh acquisition first complete the sibling `temporal` prefix, then use the command without a mode on a new live directory. To stop after all predictions use `--freeze`, then `--continue` to run the physical histories.

Both checks independently repeat the [paired neutral diagnostic](A30-B30/t30-forecast-neutral.sha256). Five-tip enumeration verified 4,596 purchases and rejected three deliberately damaged choices or bills. The physical replay covered 120 histories, 560 states, 240 grants, 137 native chart jobs and 208 physical calls after lane-local deduplication.
