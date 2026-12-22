# T18 · memory on moving plateaus

[Campaign](A18-B18.md) · [A17 starting point](T17-retention.md) · [First protocol](../tests/topology_family/t18_protocol.txt) · [Second protocol](../tests/topology_family/t18_reserve.txt) · [Replay](../tests/topology_family/t18_walk.sh)

**Preserving one price-saving combination had a stronger effect than improving the ranking of individual splits.** In a separate follow-up the cost of retaining the combination was 2–13 split records. Across 35 decisions, reserving it recovered all 13 score points an oracle could obtain with the same budget at the final horizon. All gains came from nine d10 cases. Six had no common winning tree between purchase and evaluation. Their archived choices found new contexts.

## A moving, held-out test

The T17 TBR histories contained no changes of topology on ties. In [this experiment](../tests/topology_family/t18_walk.py) shuffle the rooted NNI orientations at every step and take the first unvisited equal-price tree. Each active trajectory has its own seed. Costs include the reference edge. Unchanging columns may be omitted from Fitch pricing. Independent Sankoff replay uses all original observations.

Use six groups of six starts per cohort. Four cohorts independently resolve the multifurcations of the verified d2, d5, d6 and d10 witnesses. Another two start from the same 36 T17 d10 de novo lineages, six successful TBR steps before stopping and at the terminal tree. The first six accepted moves are observed. Only the first three donors of each group continue. This isolates what to save without changing who searches. All **2,592** accepted changes have exactly one exchanged clade and no price change. They took 5,393 probes. [Walk counts](A18-B18/t18-walk-walks.tsv)

Each policy saves exactly 16 or 32 distinct productions absent from the active menu, with two fixed-width child masks apiece. At 16 records this costs 800 bytes on d2 and d5, 544 on d6, and 1,216 on d10. The receipt contains metadata for auditing. Pricing uses only the archived bytes, active trees and immutable observations. Proposed packets restore one old choice down to the first child spans available in the active menu. All methods share a bank of six-parent charts and up to 48 packet offers per group. The [prefix analysis](../tests/topology_family/t18_policy.py) costs 5,980,982 joins before per-arm diagnostics. The [lock](A18-B18/t18-walk-lock.tsv) binds 720 decisions and 11,606 packet measurements before any continuation is generated.

The [grader](../tests/topology_family/t18_grade.py) compares independent runs against a single traversal of a shared grammar. For each response keep separate price and count coordinates for the arms that actually reach it. A transition belongs to the intersection of its two child memberships and its production membership. Do not mix the cheapest child from one archive with a sibling admitted by another. Calculate each distinct child-response product once, then perform the per-arm arithmetic. Across 108 panels this costs 95,530 shared Fitch joins versus 1,327,122 separately, including controls. This ratio excludes the work of updating the coordinate vectors. All arms have the same 50,000-join ceiling per chart. [Per-panel costs](A18-B18/t18-walk-audits.tsv)

## First result

[Primary outcomes](A18-B18/t18-walk-primary.tsv) · [All horizons and budgets](A18-B18/t18-walk-summary.tsv) · [Split usage](../../ogi-phylo-results/larch3-A18-B18.gDtsiCTc/walk/usage.tsv)

The primary comparison keeps 16 splits and grades after twelve accepted moves. Rank by score first, then the number of named winners. A fold change compares with the three contemporaneous active trees after repricing, restricted to cases with equal score. The full historical bank offers seven points total. It has a larger budget.

| Policy | Points saved | Median fold on ties | Wins / ties / losses vs direct |
|---|---:|---:|---:|
| Uniform observed splits | 0 | 1 | 0 / 0 / 36 |
| Uniform previously winning splits | 0 | 1.5 | 0 / 0 / 36 |
| Mean winning usage | 5 | 9 | 3 / 0 / 33 |
| Complementary witness packets | 0 | 24 | 7 / 2 / 27 |
| Packets in shuffled encounter order | 0 | 5 | 0 / 0 / 36 |
| Current packet price and volume | 3 | 40.5 | 0 / 36 / 0 |
| Trailing mean over seven frames | 3 | 45.5625 | 16 / 10 / 10 |
| History adjusted by exterior breadth and survival | 3 | 37.5 | 11 / 7 / 18 |
| Three lazy diffusion steps on packet-boundary incidence | 3 | 40 | 11 / 2 / 23 |
| Diffusion with shuffled history | 0 | 6 | 0 / 0 / 36 |

The historical arm predicted three strict savings and realized all three. Winning usage predicted five and had one false alarm. History had 504 stored split occurrences in final winners, all previously used at +1 or +4. It contributed trees outside the current-price arm in 28 groups. At 32 records it tied the direct arm's median factor of 540 but lost 19 head-to-head comparisons and won 13. Diffusion shows a signal relative to shuffled input and falls short of a consistent benefit over the stronger controls.

## Reserve a minimum before ranking

[Fresh protocol and choices](A18-B18/t18-reserve-lock.tsv) · [Pareto chart](../tests/topology_family/t18_reserve.py) · [Outcomes](A18-B18/t18-reserve-graded.tsv) · [Summary](A18-B18/t18-reserve-summary.tsv)

After analyzing the first cohort, freeze an additional experiment. Use 30 new T18 de novo d10 lineages with starts 12, 6 and 0 successful steps from stopping. Add five new groups per alignment on the four resolved-witness panels. The second test has 35 groups, 280 decisions and a fresh continuation of twelve moves per active tree. It uses 16 records and the same three active donors throughout.

For a response at a span, retain the Pareto frontier of internal price and number of stored splits needed by a witness. Combine child charges and add one when a production is unavailable in the active grammar. Disjoint child spans ensure no duplicate charge within a tree. Discard points dominated on both axes at identical response. Charge the reference at the root and choose the least expensive storage among price minimizers fitting the budget. This is exact for **the best score attainable by some archive of that size**. Maximizing the number of tied trees under a single shared storage set remains a different problem. The 35 prefix Pareto charts cost 29,801 joins.

Keep that witness's missing splits, then fill the remaining slots. Compare direct pricing and the average at prefix frames 0, 3 and 6. Both are recomputed with and without the reservation. At the endpoint recompute a fresh budgeted oracle using only old choices for storage and the new active trees. It supplies the denominator below.

| Policy | Score points saved out of 13 | Strict predictions | False alarms | Median fold on ties |
|---|---:|---:|---:|---:|
| Uniform | 0 | 0 | 0 | 1.33 |
| Winning usage | 10 | 7 | 0 | 6.75 |
| Direct | 7 | 5 | 0 | 30 |
| History | 7 | 5 | 0 | 39 |
| Reserve and fill uniformly | 13 | 9 | 0 | 1.33 |
| Reserve and fill by usage | 13 | 9 | 0 | 6.75 |
| Reserve and fill by direct | 13 | 9 | 0 | 22.375 |
| Reserve and fill by history | 13 | 9 | 0 | 29.481 |

Because strict successes leave the tie sample, compare paired outcomes too. Reservation plus history wins eight times, ties 27 and loses zero against ordinary history. Reservation plus direct wins nine times and ties 26 against plain direct. With the identical reservation the historical fill beats direct in 17 groups, ties 11 and loses seven. The current score guarantee is deterministic. Future preservation is empirical.

### What survived?

A [retrospective audit](../tests/topology_family/t18_reuse.py) removes all fill choices and keeps only the price-saving reservation in those nine informative cases. At all 108 intermediate targets the reserved-only menu reaches the independently recomputed budgeted oracle. Of 68 saved split occurrences, one reappears in the live population at +12. All 67 remaining occurrences are required by **every** final winner in its corresponding restricted menu. Their intersection with the purchase-time winning family is empty in six cases. At other horizons we likewise observe 805 out of 805 still-missing occurrences required. [Full intersections](A18-B18/t18-reserve-reuse.tsv)

Repeated steps and start times are correlated. The four alignment tests show transfer of family preservation on equal-price walks. They do not establish that the score gains transfer beyond d10. These are passive walks with no feedback from the archive. A stronger intervention should let an optimizer adopt stored improvements and then face a different future, matching elapsed work and including costs of retrieval and reconstruction.

[Small controls](../tests/topology_family/t18_small.py) check every one of the 105 five-tip trees on 32 tasks. All 160 budget comparisons agree with enumeration, including 56 strict cases. Both locks reject changed choices and source prefixes. The archive has the [primary data](../../ogi-phylo-results/larch3-A18-B18.gDtsiCTc/walk/) and [replication](../../ogi-phylo-results/larch3-A18-B18.gDtsiCTc/reserve/).
