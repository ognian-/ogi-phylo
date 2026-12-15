# Qualifying the native contact search

[Driver](qualify_bundles.py) · [Earlier grammar controls](grammar-qualification.md) · [Run archive](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/)

## What would count as progress?

The earlier guided requests all saved a change on the competing column. On the [eleven archived trees](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/previous.tsv), independently counting changes at **every** original position shows the cost of the same constructions. On d1 they saved 15 and lost 73. On d4 they saved 5 and lost 114. On d7 they saved 7 and lost 173. On Startmat they saved one and lost 15. All eleven proposals cost more than the starting tree, even after fresh assignment.

A contact is a candidate named clade inside one simultaneous replacement. The number of contacts here counts these clades. The [earlier exchange experiment](paired-clades.md) counted new adjacencies between existing partitions. In this experiment a lower price for a rejected proposal is useful evidence about the menu. A search win needs an improved checked tree or an improved committed chart. A global bound needs a receipt for the full topology space.

## Controls and checks

The driver pins the same founder, donor, reference, observations, seed and resource settings within each comparison. Inputs come from the [phase C archive](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/paired/PLAN.json). Each start includes the donor. Reversing two tied d4 inputs provides sensitivity checks on the same observations. These are calibration runs on inspected cases.

The short comparison uses one search job in one 16-second slice. It allows 300 million work units per ordinary proof on the d-series and 700 million on Startmat. Request limits are 100 million and 3 billion respectively. The [budget calibration](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/cal/runs.tsv) used the previous release. It reproduced the d1, d4 and Startmat requests and closed d5 and d9 before search. Compare verified endpoints within the same allowances. Longer historical runs obtained stronger lower bounds and could reach a second search.

Each command runs with a single logical CPU. The order follows the alternating phase C schedule. A separate process [replays the receipts](../../tools/larch3_joint_replay.py). For published requests, including proposals rejected at admission, the driver checks literal identity and actual UA, reruns the [sparse fixed-tree dynamic program](../../tests/topology_certify/replay.py), then compares saved and lost changes across original positions. It reports the first request separately from the checked tree and last committed grammar at termination. A capped or missing price is unknown.

## Sixteen prices at the historical request limit

The [primary comparison](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/primary/runs.tsv) used signed order with up to four contacts. It checked the direct and profile-bank calculations for every trial. The first quote retained the existing single request. The **extra** column below gives the cheapest of the other fifteen proposals, without that fallback. Prices are full-tree totals. Only the winner of each request was materialized. Each of the two d4 order checks uses both 14,240 inputs.

| Case | Entering request | Original quote | Best extra | Winner | Verified interval after slice |
|---|---:|---:|---:|---:|---:|
| d1 | 11,870 | 11,928 | 11,928 | 11,928 | 10,725–11,870 |
| d2 | 493 | 494 | 494 | 494 | 484–493 |
| d3 | 9,365 | 9,394 | 9,402 | 9,394 | 7,362–9,365 |
| d4 | 14,240 | 14,349 | 14,377 | 14,349 | 9,031–14,240 |
| d5 | — | — | — | — | 392–392 |
| d6 | 853 | 856 | 857 | 856 | 831–853 |
| d7 | 4,247 | 4,413 | 4,276 | **4,276** | 4,160–4,247 |
| d8 | 2,217 | 2,232 | 2,226 | **2,226** | 2,205–2,217 |
| d9 | — | — | — | — | 1,770–1,770 |
| d10 | 629 | 632 | 666 | 632 | 600–629 |
| d4-combined first | 14,240 | 14,349 | 14,441 | 14,349 | 9,031–14,240 |
| d4-native first | 14,240 | 14,349 | 14,441 | 14,349 | 9,031–14,240 |
| Startmat | 59,408 | 59,422 | 60,010 | 59,422 | 48,615–59,408 |

Both changed winners were single contacts. They avoided some losses while saving zero changes over the incumbent. Each winning quote still exceeded the incumbent, and the controller screened all eleven winners. d5 and d9 closed before requesting a trial. All 26 runs passed replay. All [13 comparisons](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/primary/paired.tsv) ended on the same literal and verified interval within each pair.

Both Startmat exchange jobs ran out of slice time before producing an offer. The calibration exchange reached 59,407 once in the same nominal time. The [longer historical pair](grammar-qualification.md#startmat-after-deferring-raw-donor-admission) reached 59,406. This variability makes the short slice useful for isolating the first request and unsuitable for comparing long searches.

Across all 176 prices including repeated d4 inputs and fallbacks the bank spent 12,403,532 work units versus 41,659,826 for direct pricing. It recorded 275,432 row hits, 21,053 misses and zero fallbacks. Total menu work under double checking was 70,949,681. Complete requests rose from 1,696,443,377 to 1,767,482,405 units. The [Startmat request](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/primary/Startmat/check/run/request-000000.json) illustrates the scale difference. Its complete bill was 1,617,002,854 work units, of which 30,598,663 went to the menu.

## Why did the extra prices lose?

The signed estimate credits excess on targeted patterns and debits protected one-change supports. A new clade can also dissolve internal groups that carry repeated changes. On [d4](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/primary/d4/check/run/request-000000.json), contacts 69 and 143 together looked 45 changes cheaper from credit 51 and debit 6. They displaced 188 clades and the resulting tree cost 20,498, a loss of 6,258.

The [ordering diagnostic](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/risk-primary.tsv) omits both d4 repeats and the first fallback. Among the remaining 135 proposals, 57 had credit above debit and none tied or beat the incumbent. For each owner and contact count, compare pairs with unequal exact prices. Give one point for predicting the cheaper member and half for a tied prediction.

| Predictor on the same priced pairs | Points out of 152 |
|---|---:|
| Signed margin then debit | 91 |
| Number of ancestors opened | 91 |
| Number of displaced clades | 122 |
| Displaced clades then signed margin and debit | 126.5 |

This is a retrospective comparison on a prefix chosen by the signed policy. Many pairs share a contact. For a prospective test, precompute each incumbent clade's mask of incompatible events. Group identical masks and charge their population once if a proposed bundle intersects them. Compare unit charge to the sum of incoming edge changes in that group. Retain exploration among wide replacements, since a displaced clade's losses may be recoverable. Only exact repricing can decide admission.

## Sixty-four prices on four inspected cases

The [extended comparison](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/extended/runs.tsv) used 500 million units per request and six arms per case. All 24 runs passed replay with 28 receipts. All three pricing modes agreed on the method, opening, IDs, total and UA of all [256 signed quotes](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/extended/paired.tsv). The bank used 6,483,254 units against 45,849,159 direct, with 72,865 hits, 5,129 misses and no fallback. Whole requests used 49,648,488 against 89,014,393 units, a 44% saving. These are metered costs. The bank also takes memory and the short jobs give noisy timings.

| Case | Original | Signed | Random | Direct order | Signed with G4 |
|---|---:|---:|---:|---:|---:|
| d1 | 11,928 | 11,927 | 11,928 | 11,928 | 11,927 |
| d4 | 14,349 | 14,284 | 14,284 | 14,284 | 14,284 |
| d6 | 856 | 856 | 856 | 856 | 856 |
| d10 | 632 | 632 | 632 | 632 | 632 |

On d1 the [nested contacts 1268 and 2109](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/extended/d1/check/run/request-000000.json) at zero-based index 26 saved 18 and lost 75. The signed prefix did not price 2109 alone, so the effect of coupling those contacts is unresolved. On d4 a single contact 584 at index 37 lost 44. Every final literal and interval still matched the short comparison. [Repeating the ordering diagnostic](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/risk-extended.tsv) on the longer signed prefixes gives 810.5 out of 1,741 for signed versus 1,486.5 for displacement. The 252 extra prices include 136 with a positive margin and no neutral or strict result. These samples overlap the short comparison.

## Delaying the minimum over a shared rooted triple

The [G4 arm](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/shapes.tsv) separately allowed 300 million units for shape discovery per case. It spent 73,120,253 in total plus 20,285,925 in native verification. Each row compares minimizing each block independently with choosing a single rooted triple for all blocks. The last two columns count quotes realizing the first preferred triple and give the cheapest such full-tree price.

| Case | Independent | Three shared totals | Existing lower | Realizations | Cheapest |
|---|---:|---|---:|---:|---:|
| d1 | 4,942 | 4,956 / 4,954 / 4,958 | 10,725 | 61/64 | 11,927 |
| d4 | 3,429 | 3,456 / 3,433 / 3,458 | 9,031 | 64/64 | 14,284 |
| d6 | 567 | 570 / 571 / 570 | 831 | 40/64 | 857 |
| d10 | 383 | 385 / 387 / 387 | 600 | 50/64 | 640 |

All four panels improved their independent bounds. None exceeded the existing lower bound. Combining lower bounds by maximum was essential since their site charges overlap. On d1 and d4 the incumbent already displayed the preferred shape. On d6 it displayed the first optimum and the winning quote displayed the other optimum. On d10 matching the preferred shape cost at least eight above the best quote. A follow-up should retain every minimizing shape and price the cost of reconnecting each to the exterior. This comparison included extra proof work, so it cannot establish a search speedup.

## Reranking losses versus changing the construction

Two follow-ups used the primary 16-price allowances and checked pricing. These reused the inspected inputs. All eleven requests concerned an existing clade. The suggested direction was absence, yet both branch lower bounds were at most the cutoff. The proof left either construction feasible at this level of relaxation.

* [Exposure](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/additional-exposure.tsv) retains the original first quote. It ranks the other fifteen by the estimated cost of copying incoming changes to the children of displaced forks. It propagates those charges along contiguous displaced paths. On d4 this lowered mean excess over the incumbent from 4,642 to 53 and found the 14,284 quote at index 1. On Startmat it lowered mean excess from 3,270 to 457. Even the cheapest extra quote there cost 59,831. Every exposure winner was screened.
* [Preservation](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/preserve/requests.tsv) uses all sixteen slots for compatible prune-and-regraft moves that keep the clade. These join pieces of patterns with excess cost. The proof direction remains `absent` while the construction direction is `preserve`. This changes the search space as well as the priority.

| Case | Input | Signed | Exposure | Preserve | Request admission on preserve |
|---|---:|---:|---:|---:|---|
| d1 | 11,870 | 11,928 | 11,927 | 11,870 | Unchanged |
| d2 | 493 | 494 | 494 | 493 | +2 nodes, +17 edges |
| d3 | 9,365 | 9,394 | 9,386 | 9,365 | +3 nodes, +26 edges |
| d4 | 14,240 | 14,349 | 14,284 | 14,240 | +4 nodes, +14 edges |
| d6 | 853 | 856 | 856 | 853 | +2 nodes, +5 edges |
| d7 | 4,247 | 4,276 | 4,276 | 4,248 | Screened |
| d8 | 2,217 | 2,226 | 2,226 | 2,220 | Screened |
| d10 | 629 | 632 | 632 | 630 | Screened |
| d4-combined first | 14,240 | 14,349 | 14,284 | 14,240 | +4 nodes, +14 edges |
| d4-native first | 14,240 | 14,349 | 14,284 | 14,240 | +4 nodes, +14 edges |
| Startmat | 59,408 | 59,422 | 59,422 | 59,408 | +2 nodes, +5 edges |

Preservation tied the input eight times. Seven submissions enlarged their grammars, five after removing repeated d4 inputs. None reduced the exact chart score on admission. d1 illustrates the distinction between an equal-score tree and genuinely new grammar choices. It moved two changes between positions but left the grammar unchanged. The next test should compare these neutral additions with equally priced neutral reattachments sampled without pattern guidance and record whether a later strict derivation uses their new productions.

Including repeated inputs, total request work was 1,767,482,405 for signed, 1,792,149,102 for exposure and 1,759,329,091 for preservation. This excludes admission. Across the eight submissions the chart work counter increased by 34,439,744 and membership work by 33,834,036. d5 and d9 again closed before requesting a trial.

The [independent clade checks](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/additional-preserve.tsv) confirmed all eleven retained clades and all eleven omissions on exposure. Both arms finished on the same checked literals and intervals as the signed control. The installed binary and replayer subsequently reproduced the original replay reports for [63 runs](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/installed-main.tsv) and [13 preservation runs](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/installed-preserve.tsv), covering 80 proof receipts across 76 runs. This checks the archived evidence. Timed searches can still vary.

## Reproduction

Run from the checkout with the sibling results archive available. Substitute logical CPU numbers available on your machine.

```sh
python3 -B docs/atg/qualify_bundles.py --larch3 build/larch3 \
  --out /tmp/primary-bundles --cpus 0,2,4,6
python3 -B docs/atg/qualify_bundles.py --larch3 build/larch3 \
  --out /tmp/extended-bundles --cpus 2,4,6 --cases d1,d4,d6,d10 \
  --arms direct,bank,check,random,order-direct,check-shape \
  --bundle-trials 64 --request-work 500000000
python3 -B docs/atg/qualify_bundles.py --larch3 build/larch3 \
  --out /tmp/alternate-bundles --cpus 0,2,4,6 --arms check,exposure,preserve
```

The archive records each invocation and digest in `PLAN.json`. The two later arms ran separately as they became available, against the same primary signed comparison. The following commands inspect the frozen requests. The [additional check](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/additional.py) compares literal and source pins, selected clade, branch bounds, cutoff and positions, and reconstructs membership from descendant names on the submitted tree.

```sh
Q=../ogi-phylo-results/atg-bundles.HFoqQ48S
(cd "$Q" && sha256sum --quiet -c qualification.sha256)
python3 -B "$Q/risk.py" "$Q/primary"
python3 -B "$Q/risk.py" "$Q/extended"
python3 -B "$Q/shapes.py"
python3 -B "$Q/additional.py" exposure preserve
taskset -c 0,2,4,6 python3 -B "$Q/installed.py" "$Q/install/bin/larch3" \
  primary extended exposure preserve
```
