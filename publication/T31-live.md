# T31 · Does a neutral neighborhood protect a donor decision?

**Release chose the better final grammar on 30 of 32 informative pairs. The neutral veto never fired.** Both misses cost a score point, and both arose at the second grant. At Release's own per-run bills the extra screen cost one more score point. Use Release as the cheaper reference for another test.

## Prospective rule

[T30](T30-live.md#retrospective-test-for-the-next-campaign) had one score loss from buying the rights most likely to be released. A retrospective veto recovered the point. In that study every asymmetric first-call improvement favored the smaller mask. We [fixed the rule](../tests/topology_family/t31_live_protocol.txt) before collecting [fresh founders](T31.md), randomized which mask came first and tested it under two ways of sampling actual winners.

At each [two-probe checkpoint](A31-B31/t31-live-groups.tsv), consider up to four additional rights from the two dormant donors. The [additive calculation](T28-live.md#a-price-for-each-named-footprint) orders purchases by lower grammar score, more named winning trees, fewer rights and smaller mask. Take the two smallest masks tied on the first three criteria, keeping a singleton if necessary.

Each group has two lanes. Each lane supplies four replicates. In replicates 0 and 1 we use a **shared rank** when drawing a uniform winner from each offer's grammar. Replicates 2 and 3 use **independent ranks** seeded separately for each mask. Within each of these pairs we randomly choose which offer goes first in the even replicate and use the opposite order in the odd one. Random streams stay attached to masks under reversal. Each replicate uses fresh draws. There are ten founder groups. Treating the 80 comparisons as independent would overstate the evidence.

We [froze the first draws](A31-B31/t31-forecast-offers.tsv) and [all choices](A31-B31/t31-forecast-choices.tsv) before the first post-trigger TBR call. We used the following deployments.

- **First** and **Second** take either position without screening. **Low** and **High** use the smaller and larger masks respectively, regardless of position.
- **Release** counts the new rights in each sampled winner. It switches from First to Second only for a strictly larger count.
- **Veto** cancels a proposed switch if First has **at least two more neutral exterior nearest-neighbor interchanges** on its sampled tree. **Full** uses two full scans to make the same test. **Reverse** presents the same pair and samples in the opposite order to Veto. It supplies a paired comparison on the same histories.
- **Wait** takes the first grant before buying through five.

After buying, use the sampled winner for one physical TBR pass. All productions in the resulting tree become free. Overlapping payments are released. Refill through five optional rights, retaining all other obligations and never exceeding 16 total. Draw again from the branch's actual repaired grammar and take the second grant. Each alternative has its own donors. We compare the final score first and the number of named winners at equal score second. Earlier checkpoints enter only through the specified budgets.

## Cost of a decision

Under the [T29 tariff](T29-live.md#costs), the [standalone path](A31-B31/t31-live-endpoints.tsv) pays for quotations, native charts, draws and physical calls. A screen charges both draws at installation, three multiword masks per tested production and one comparison. Credit the chosen draw once at its actual use. Identical native jobs can share a receipt. Each deployment pays for each use. The [audit](A31-B31/t31-live-audit.tsv), unchosen outcomes and retrospective comparisons have separate roles and do not enter these bills.

Only a proposed switch incurs the neighborhood charge. For each rooted rotation test whether either replacement production lies outside the installation. For each exterior rotation read the four conditional Fitch profiles, including the exterior toward the reference. Give the ordered quadruple weight +1 for First and −1 for Second. An identical quadruple has the same neutrality test in either tree. Sum weights, preserving multiplicity, and price only nonzero sums. The [paired calculation](../tests/topology_family/t30_forecast_neutral.py) charges for the scans, production lookups, packed profile reads, exterior messages, six joins per surviving term and a final comparison. As a control we also [fully priced](../tests/topology_family/t24_predict.py) every exterior rotation on every offer and checked every signed difference before post-trigger acquisition.

For each [budget](A31-B31/t31-live-budgets.tsv), keep the last fully affordable stage. The full cap is 4M TBR, 3M profile and 64M grammar units per deployment after the common trigger. We also used quarter, half, uncapped and the exact per-run bills of First and Release. The [intervals](A31-B31/t31-live-frontier.tsv) cover every proportional limit through full. Each stage needs the maximum of 48 times TBR, 64 times profile and three times grammar in ticks.

## What the screen saw

The prospective lock starts `2fb137c0f628`. Groups 1, 6 and 9 had one best purchase per lane. Those 24 runs permit no choice. The remaining seven groups gave **56 paired decisions**. Each rank regime has 14 low-first pairs and 14 high-first pairs. We retained the singletons in the deployment and work totals. Their only mask appears as Low in the `low_first` counter.

Across the 136 candidate draws, full pricing found 78,790 exterior rotations, including 41,455 neutral and zero improving moves. The [signed differences](A31-B31/t31-forecast-signatures.tsv) matched all 56 pairs. The absolute difference was zero 40 times, one 13 times and two three times. All three differences of two came from group 3 with shared ranks.

**No proposed switch met the veto condition.** Release proposed 18 switches. On one of these Second had two more neutral rotations. First never had two more on a proposed switch. Presenting the pairs in reverse produced 17 proposed switches and again zero vetoes. A comparison on these draws can measure the extra charge and its consequences under caps. It provides no physical outcome in which Veto overruled Release.

The screened pairs cost 76,495,856 grammar units for the first draws and 6,536 for release comparisons, with a credit of 38,253,264. This leaves 38,249,128 net units for Release. Across the 18 proposed switches, 20,869 exterior rotations gave 11,475 distinct quadruples within pairs. Only 2,123 needed pricing after cancellation. That surcharge was **17,612,628 units for Veto and 46,732,059 for Full**, a 62.31% reduction. The surcharge buys no change of action on this panel.

[Local timings](A31-B31/t31-forecast-measured.tsv) for drawing and marking the 56 pairs totaled 1.398 CPU and 1.917 wall seconds. On the 18 switches the paired calculation took 0.276 CPU and 0.394 wall seconds. Full scans took 0.398 CPU and 0.502 wall seconds. The medians were 14.54 and 22.21 ms of CPU per pair respectively. These measurements alternate the order of the two scans. They exclude finding the purchases, evaluating the final conditional and issuing any native jobs. Host load varied.

## Outcomes after two grants

The [choice results](A31-B31/t31-forecast-gates.tsv) count equal endpoints as hits for either candidate. The 80 observations include 24 singletons and 24 further pairs tied on both score and count. Restricting attention to the 32 informative pairs, First selected the better result 15 times, Second 17, Low 14 and High 18. Release, Veto and Full chose it 30 times, **15/15 with shared ranks and 15/17 with independent ranks**. Reversing the same pairs changed 21 choices, yielding 31/32 on informative outcomes. This paired diagnostic supplies no additional independent trials.

The [full limits](A31-B31/t31-live-summary.tsv) allowed two grants on every path. Lower score wins. At equal score more named winners is better. Score sums are descriptive totals over these 80 deployments.

| Method | Best of pair | Score sum | At 629 | Wins/ties/losses vs First | TBR | Profile | Grammar |
|---|---:|---:|---:|---:|---:|---:|---:|
| First | 63 | 50,358 | 54 | 0/80/0 | 69,208,494 | 90,907,068 | 628,996,951 |
| Second | 65 | 50,355 | 54 | 17/48/15 | 71,453,171 | 90,903,916 | 624,012,998 |
| Low | 62 | 50,357 | 54 | 7/65/8 | 69,961,046 | 90,905,636 | 627,383,493 |
| High | 66 | 50,356 | 54 | 10/63/7 | 70,700,619 | 90,905,348 | 625,626,456 |
| Release | 78 | 50,357 | 54 | 15/65/0 | 69,955,229 | 90,906,648 | 670,553,813 |
| Veto | 78 | 50,357 | 54 | 15/65/0 | 69,955,229 | 90,906,648 | 688,166,441 |
| Full | 78 | 50,357 | 54 | 15/65/0 | 69,955,229 | 90,906,648 | 717,285,872 |
| Reverse | 79 | 50,356 | 54 | 16/64/0 | 70,703,744 | 90,905,735 | 686,272,198 |
| Wait | — | 50,369 | 47 | 3/13/64 | 60,915,527 | 90,912,676 | 481,825,475 |

Release improved the score once and the volume 14 times against First, with gains in [all seven groups](A31-B31/t31-live-paired.tsv) offering two alternatives. Against Second the record was 15 wins, 63 ties and **two score losses**. Taking Second achieved the lowest score sum of the nine methods. Release beat Wait 70 times, tied eight and lost twice.

The [two missed opportunities](A31-B31/t31-forecast-results.tsv) were independent draws in group 3, replicate 3 in each lane. Neither first donor added any new production and both pairs had equal neutral counts. In lane 0 Release preferred four releases over two. In lane 1 it broke a two-to-two tie in favor of First. After the second grant, the selected paths gave 1,179,648 and 589,824 winners respectively at 632. Each rejected path gave 294,912 winners at 631. The stronger score on the second call takes priority over the extra winners on the first path.

**At matched costs** the veto charge mattered. At Release's per-run bills Veto completed 62 paths. It tied 79 times and lost a point once, in group 3 lane 0 replicate 1 where it had to stop at the repair stage. At First's bills Release and Veto each completed 24 paths. Their respective wins/ties/losses against First were 13/63/4 and 9/66/5. Each suffered three score losses. At the quarter limits neither completed a path and at half each completed 78.

### What the actual donors changed

[All 136 sampled predictions](A31-B31/t31-live-effects.tsv) matched the exact optional release masks. The first donors released 273 optional and 26 inherited rights. Of those donors, 115 returned their input unchanged. The other 21 added 156 genuinely new productions in total. Holding the releases fixed and withholding the additions loses a score point in all 21 cases. Holding additions fixed and undoing the releases lowers the winner count 106 times at unchanged score. In the four pairs where the first native gains differed, the larger neutral count always favored the improving donor. This first-call relationship did not resolve either second-call miss.

The [endpoint intersections](A31-B31/t31-exchange-overlap.tsv) use the literal common productions at equal score. Of the 24 tied two-offer pairs, 21 shared exactly the same winner set and three differed. On the 40 within-lane comparisons of replicates with the same rank regime, 20 matched on price and count. Nineteen matched on the entire winner set.

## Could the frozen panel have triggered a veto?

After seeing the empty veto cell we [counted the opportunities](../tests/topology_family/t31_forecast_power.py) exactly on the same installations. This is a retrospective design diagnostic. It uses no TBR outcomes. It is separate from the deployment costs and does not change any prospective choice.

For a fixed purchase, build the minimum-score chart with ties in sampler order. Each subtree expansion receives the sister mask and profile and the exterior profile above its parent. Those values and the two child profiles suffice to test both rotations of its incoming edge. Count a rotation only when at least one of its two new productions is absent from the installation. Every directed rotation is tested at exactly one child edge. The root receives the reference profile and contributes no incoming rotation.

Each subtree rank has three additive labels, the number of purchased productions used, neutral exterior rotations and improving exterior rotations. A leaf contributes zeros. Concatenate tied expansions in their original order, add left and right labels in the sampler's Cartesian product order and add the current split's labels. Encode the three sums as digits in base 1,024. The purchase limit and the number of possible rotations each lie below the base, so no digit carries. Constant arrays need only a repeated value. This [calculation](A31-B31/t31-forecast-charts.tsv) expands rank labels while avoiding the construction of each winning tree.

For shared ranks, align the two arrays by index. For independent ranks, multiply the marginal label multiplicities. On each [ordered pair](A31-B31/t31-forecast-pressure.tsv), add the exact mass satisfying both conditions, strictly more releases in Second and at least two more neutral rotations in First. Given independently sampled replicate ranks, the probability of zero vetoes is the product of the complementary probabilities. Condition on the actual founder grammars, purchases and presentation schedule. These probabilities describe random draws under those conditions. The realized seeds and all reported physical observations stay fixed.

**A shared-rank veto was impossible anywhere on T31.** We checked all 1,368,576 aligned rank pairs in both orders. In group 3 with High first, half the ranks meet the neutral threshold, and a quarter favor switching on release count. Those events have empty intersection. The independent case covers 392,203,206,656 pairs by multiplicity. Only three of the 14 two-offer lanes have any probability of a veto.

| Independent ranks | Probability if Low first | Probability if High first |
|---|---:|---:|
| Group 3, lane 0 | 1/288 | 11/192 |
| Group 3, lane 1 | 1/288 | 11/192 |
| Group 5, lane 1 | 5/64 | 5/64 |
| Eleven other two-offer lanes | 0 | 0 |

Across the 56 paired trials, the [exact expectation](A31-B31/t31-forecast-power.tsv) is **5/18 vetoes**. The probability of none is **75.003%**. The one retrospective veto in T30 came from a panel whose original two low-first shared replicates gave an expectation of 9/16 vetoes and a 55.987% chance of none. Repeating the same number of donors on fresh founders need not give comparable opportunities.

The [marginals](../../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/live/power/margins.tsv) also establish zero improving exterior rooted NNIs across all 3,286,016 winning ranks of the 34 T31 installations and 12,036,096 ranks of the 40 T30 installations. These totals count occurrences, including repeats across menus. They give no guarantee against a more general TBR move. The T31 census used 125,094 profile joins and 38,402,490 rank writes under the [diagnostic counters](A31-B31/t31-forecast-charts.tsv). All 216 archived offer draws across the two campaigns matched their labels. The five-tip check repeated 42 ranks and their same-rank and product histograms directly.

For the next prospective comparison, first measure the mass where both conditions hold. Give that stratum and matched nonveto controls their own fresh physical draws. Retain the uniform sampling weights and price the census separately. The two score misses here also motivate testing whether a second draw from the repaired grammar can expose a gain missed by the first donor.

## Funded proposals

The [history exchange](A31-B31/t31-exchange.tsv) joins each two-probe founder to all of its candidate paths. The [builder](../tests/topology_family/t31_exchange.py) reconstructs the literal menu and both sets of obligations after each installation, grant and repair. Each branch starts at its trigger, then records an immediate parent for each later visit. Each physical grant carries the exact sample rank, selected source, returned donor and native file digests. The archive's [exchange directory](../../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/exchange/) contains the following files.

| File | Reuse contract |
|---|---|
| `triggers.tsv` and `paths.tsv` | Join `trigger` to the [founder state](A31-B31/t31-founder-states.tsv) by ID. Check both probe donors, their sources, the starting witness, obligations and reserved bank. |
| `menus.tsv` and `rights.tsv` | Literal named productions with local bit alphabets for optional and inherited rights. |
| `states.tsv` | Grammar, winner, obligations, parent and physical lineage. The version hash includes the grammar, separate payment sets and bank. |
| `candidates.tsv` | Frozen mask, rank and sampled winner. The actual release and additions are outcome labels. |
| `decisions.tsv` | One funded path per rule, with charges and any credit. |

The [U31 consumer](../tests/topology_family/t31_payments.py) samples the installed grammars again and uses full neutral counts to replay the decision without looking at the donor response. At each visit it asks which **additional** names to buy without withdrawals. For the fixed dormant bank, the available slots are the smaller of five minus outstanding optional rights and sixteen minus all outstanding rights. The [proposal ledger](../../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/payments/) retains all proposed purchases, repairs, votes and full-cap transactions.

The exchange linked 216 paths and 1,000 visits. The 432 grants used 412 distinct lane-local donor jobs. We recovered all 80 decisions and 216 observed repairs. Each [reuse test](A31-B31/t31-payments.tsv) compares ordered visits within a lane. A stale immediate answer changes the additional purchase, its price or its count.

| Reuse key | Entries | Ordered visit pairs | Stale | Over capacity |
|---|---:|---:|---:|---:|
| Grammar | 134 | 9,990 | 3,466 | 1,733 |
| Payment only | 258 | 8,516 | 2,886 | 0 |
| Grammar and available slots | 318 | 6,148 | 0 | 0 |
| Grammar and full payments | 387 | 5,630 | 0 | 0 |

Once a proposal is selected, a grant can make any named production free. The next payment sets are obtained by exact set subtraction. We [replayed each donor](A31-B31/t31-payment-grants.tsv) against other visits in its lane with identical grammar and room. This test distinguishes the reusable additive answer from the obligation update.

On 2,617 alternate visits, payments differed in 224 cases, the identities of releases in 159 and the outstanding sets after the grant in 129. **Even the next available capacity differed 63 times.** In group 0, lane 0, visits `T31/0/0/0/refill/a/repair` and `T31/0/0/3/refill/b/repair` had the same menu, inherited obligations and one available slot. Both immediate quotes bought nothing. Their optional masks were `6000000180` and `6000000600` in hexadecimal. The actual grant to the first visit touched optional mask `180`. That donation releases two rights in the first case and none in the second, leaving three slots versus one.

For the [funded transactions](A31-B31/t31-payment-budgets.tsv), each receipt binds the parent visit, grammar, payments, version, method, cap and prior spending. A transaction checks all three costs against the remaining vector before changing state. We tried to pay each positive charge with one unit missing and retried each committed transaction on its successor. We also matched every funded endpoint against the independently computed last affordable checkpoint.

Across the 4,320 budgets, 1,323 stopped before the second grant. All 33,363 underfunded component tests and 15,138 stale receipt tests were rejected. The separate transaction ledger lists the 2,800 commits at the full cap.

## Replay

~~~bash
data=../ogi-phylo-results
out=$data/larch3-A31-B31.hrSfmI5A
t=tests/topology_family
bash "$t/t31_live.sh" --check "$out/live" "$data"
"$PYTHON" -B "$t/t31_payments.py" --check "$out" "$data"
"$PYTHON" -B "$t/t31_forecast_power.py" --check "$out" "$data"
bash "$t/t31_live.sh" --audit "$out/live" "$data"
~~~

The live check verifies the [locks](A31-B31/t31-live-archive.sha256), independently reconstructs decisions from the two full scans and rebuilds costs, endpoint comparisons, menu intersections and histories. The [literal five-tip controls](../tests/topology_family/t31_forecast_small.py) covered 15,120 neighbor checks, 1,260 signed differences, 175 decision cases and four deliberately damaged votes or bills. The [payment checks](A31-B31/t31-payments.sha256) and [opportunity checks](A31-B31/t31-forecast-power.sha256) have separate receipts.

The optional audit repeats all forecasts, trajectories and native jobs. Use `--native` for native replay alone. We ran the acquisition and deterministic checks here. We left the duplicate native execution for the separate deep audit.

For a fresh acquisition first complete the sibling [founder panel](T31.md#reproduction), then run the first three commands without `--check` under the new campaign directory. The live command can be split into `--freeze` and `--continue` to inspect the sealed decisions before any post-trigger native job. The inherited physical worker prints `T30 live` when a lane finishes. Its files, decisions and seeds use the T31 identifiers above. The two retrospective checks use the same Python environment as the [campaign replay](A31-B31.md), including NumPy for the rank arrays.
