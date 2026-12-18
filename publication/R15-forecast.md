# R15 · Which new rows obstruct repricing?

**A shortlist can invalidate every sampled price and still have negligible value.** On d1 the 64-row spectral list excluded all 17 exact old-bank covers in both new trials. The entire 2,611-row complement menu raised the best attainable charge by at most 0.00000000330. Even a convex combination of the sampled prices misses a nearly free solution.

We froze a [nomination protocol](benchmark-r15-forecast-plan.md) and [C++ planner](benchmark-r15-forecast.cpp) before scoring the R15 growth and contact histories. The tests use banks from the same datasets as R14. They measure forward performance along those paths. No ranking is trained on outcomes. The R14 comparison is retrospective. The two additional four-step continuations were added after the protocol, using the same planner.

## Matched interventions

All four methods blocked every sampled cover in every batch. That binary score never distinguished them. The table counts payments on new rows, including batches with zero payments. R15 initial includes d3 and d4 plus both d1 trials. R14 includes d1 control and the checked single contact round.

| Menu | Batches | Paid additions | Direct hits | Displaced | Joint | Spectral |
|---|---:|---:|---:|---:|---:|---:|
| R14 retrospective | 19 | 173 | 88 | 87 | 90 | 88 |
| R15 initial | 6 | 27 | 17 | 16 | 16 | 17 |
| R15 continuation | 8 | 58 | 35 | 37 | 37 | 37 |
| Total | 33 | 258 | 140 | 140 | 143 | 142 |

Spectral found 18 paid rows beyond the complete direct lists, 17 strictly below the direct boundary. Those extra hits came with 16 displacements of productive rows. The strongest finding was how much changed when reallocating the budget between families.

* On **d3's first R15 growth step**, all three alternatives to direct recovered all six additions paid in the full packing. Each 64-row subset therefore retains the full charge 7960.41722816 with an old-bank upper bound of 7960.16958710341. Its gain is at least 0.24764105659. The incidence inequality `p35358` ranked 40th in its family. Its deficit varied by only two ticks of 10⁻¹¹ over the 17 prices. Dropping its payment 380436/100000000 at right-hand side 25 costs 0.095109. Yet repricing the direct subset restored 7960.41722797, just 0.00000019 below the full charge. The payment alone did not establish necessity.
* On **d4's first R15 growth step**, the 64-row budget included all 23 incidence candidates and 41 shapes. Both native refits retained two paying additions. Direct reached 11046.16264521, spectral 11046.16264561, and each bank's rational cover capped it at 11046.16264757723. Each returned packing transfers intact to the other three slates. The small charge difference does not establish a stronger bank. Full admission reached 11046.1640768. Simply dropping omitted rows from that full packing proved no positive gain in any arm. Repricing instead established a gain above 0.03553.
* On **d4's first R14 tail step**, the direct and spectral refits both allow a gain of approximately 0.05952. Both verified at 11,046 and each packing transfers to all four arms. The full batch crossed 11,047. Across both paired d4 trials spectral used fewer pricing and reconstruction units (23.13 and 24.90 billion total work versus 24.16 and 26.83 billion). Both comparisons used the same saved basis and 400 billion work cap. They provide no evidence for a stronger spectral bank.
* On **d1**, all lists for mixed and complements blocked every cover. In the complements trial, each selected list even contained at least two pairs of rows that individually spare some covers yet jointly exclude their convex hull. Every new row remained unpaid. Upper bounds on the full-menu gains were 3.39 × 10⁻⁹ for mixed and 3.30 × 10⁻⁹ for complements.

We spent the remaining refit budget on the d3 ambiguity. We did not independently optimize the joint and displaced banks. The native timings reflect substantial thermal throttling. Generating all 33 panels and four shortlists per panel took 114 seconds across the separate single-threaded invocations, including history reading and diagnostics. The matrix was at most 2,927 by 17.

## What changed when d4 finally moved?

We inspected the last d4 continuation batch after learning its outcome. The original nominations were already fixed. All [21 paid new rows](../docs/atg/origins/forecast-r15-rank.tsv) were incidence inequalities. At step 3 the anchor violated **zero of 92** incoming incidence rows. All 32 of direct's universal violations were shapes. At step 4, the anchor violated **61 of 188** incidence candidates, of which 51 violated all 17 covers. The best incidence deficit was 1.07964.

Direct found 13 of the 21, recovering 87.34% of their weight. Spectral recovered 14 and 80.61% of the weight. It added incidence ranks 34, 35, 36 and 43 but lost 25, 27 and 31. The uniquely spectral hit, rank 43, carried only 0.00155661. Joint substituted rank 41. The independent [native deletion study](R15-prices.md) found that both of these last hits could be removed from the 21 paid additions while preserving 11,049. After replacement by older rows, 14 new inequalities were sufficient. Direct found 12 of these and spectral found 11. Here a one-hit advantage would give a misleading view of certification.

**The price signal was present from the opening fit.** Projecting the eventual 21 additions onto the [four earlier panels](../docs/atg/origins/forecast-r15-backcast.tsv), each row violates every sampled cover at every step. Its signed anchor deficit varies across those four fits by at most 2 × 10⁻¹¹. The bank was missing the candidate inequalities. No addition from the three intervening batches received a direct payment at the last fit, and no new cuts depend on them. Removing those 1,996 additions leaves the final charge feasible using the opening bank and 21 new rows. These backcasts were unavailable to the earlier forecasts.

The [parent audit](../docs/atg/origins/forecast-r15-parents.tsv) compared the sets of blocks used by the 21 rows against all 9,463 incidence rows in the opening bank and against the 175 active rows, including paid cut ingredients. The parent IDs are zero-based primitive ordinals. Three facts suggest prioritizing one-block extensions.

* All 21 sets were missing from the bank. For every set, **exactly one** of the 168 distinct active parent sets was a proper subset shorter by one block. No pair of overlapping active proper subsets had the target union. These associations held at both the opening and the third fit.
* Eleven added blocks complete all 21 sets. Block 160 completes four groups. Blocks 158, 460 and 865 each complete three. Every block was already in use somewhere among active parents.
* Three occurrence coordinates were missing from active incidence rows. Column 10632 occurs in `p50859`, 9708 in `p50873`, and 9683 in `p50877`, `p50881` and `p50882`. Dormant opening rows already covered these coordinates. The missing information concerned combinations of known occurrences. A set match alone cannot identify the native generator's actual parent or recover the tip labels.

## Changing the family budget

The [allocation audit](../docs/atg/origins/forecast-r15-allocation.tsv) is retrospective across the 33 menus. It retains the same budget of 64. Each preference orders its favored incidence subset by inherited deficit and fills the remainder by the global deficit order. A flat row here means the deficits span at most 10⁻⁸ across the panel.

| Priority | Hits / 258 | Batches with a strict retained gain |
|---|---:|---:|
| Balanced direct | 140 | 6 |
| Global deficit alone | 27 | 2 |
| Incidence first | 171 | 8 |
| Incidence violating the anchor | 165 | 8 |
| Incidence violating every sampled cover | 176 | 8 |
| Flat incidence violating every cover | 168 | 8 |

The universal preference gave d4's last batch 54 incidence and 10 shape places. It retained every positive addition, hence the full packing at 11048.24043889 and a gain of at least 2.07123571349. A blanket preference for incidence also retained this packing. This motivated a forward comparison against the simpler policy.

## What held up on the next four steps?

We [froze the additional comparison](benchmark-r15-forecast-tail.md) at 14:32:28 UTC before inspecting either two-step continuation. The same planner and allocation code processed both datasets. The [four extra menus](../docs/atg/origins/forecast-r15-confirm-panels.tsv) descend from the preceding d3 and d4 endpoints. They test later stages of these same searches. There were no further LP refits.

| Priority | d3 hits / 19 | d4 hits / 10 | Total / 29 | Full positive slate retained |
|---|---:|---:|---:|---:|
| Balanced direct | 7 | 6 | 13 | 1 of 4 |
| Global deficit | 3 | 5 | 8 | 0 of 4 |
| Incidence first | 9 | 10 | 19 | 3 of 4 |
| Positive incidence | 5 | 7 | 12 | 2 of 4 |
| Universal incidence | 6 | 7 | 13 | 2 of 4 |
| Flat incidence | 6 | 7 | 13 | 2 of 4 |

The [frozen allocation](../docs/atg/origins/forecast-r15-confirm.tsv) tied balanced direct in total hits. On the first d4 batch it retained all four positive additions and at least 0.17355 extra charge. On the second it recovered three of six. Incidence-first kept all six and at least 0.03402 extra charge. On the second d3 batch no allocation retained a gain by deletion. Among the [original four controls](../docs/atg/origins/forecast-r15-confirm-scores.tsv), joint and spectral tied at 14 hits, each gaining one on d4.

The next test should vary the **generation** order of one-block extensions and retain an incidence-first baseline. To find difficult new complements, add the feasible cover from a successful repricing to the next panel whenever the panel predicts a large obstruction but reoptimization costs little charge. This would test whether learning from those misses improves nominations beyond a new set of local exchanges.

## What was available to the planner?

The [splitter](benchmark-r15-forecast-plan.sh) passes only the complete preceding frames and the next batch's row descriptions to the planner. The planner sees neither that batch's prices and payments nor its fit metadata. Each selection is saved in original order with hashes before assessment. An independent experiment reported the identity of the sole final d4 payee after the code freeze. We made no change to the planner or quotas.

The [cover builder](benchmark-r15-forecast-cover.hpp) rounds the old prices at scale 10¹¹. It repairs inequalities on private coordinates first, then increases site prices. It checks every signed inequality with integer arithmetic. Sixteen deterministic sweeps start separately from that anchor. Each attempts to move price away from coordinates touched by the menu, limiting every move by the exact slack of all affected old inequalities. An occurrence move across blocks can be accompanied by a site transfer between the same blocks. All moves preserve total site price. The saved files record the full anchor, each changed coordinate and every signed deficit. The evaluator reconstructs and rechecks every cover.

For row i and cover j, the matrix is

$$
V_{ij}=\max(0,b_i-A_i x_j).
$$

All new rows have unit divisor and positive coefficients. Each selection splits 64 places equally between incidence and shape candidates, redistributing unused places. Direct ranks by signed deficit on the anchor, then input order. Each alternative retains the first three quarters of each direct quota rounded up. It fills the remaining slots from **outside the complete ordered direct list**. The stricter counts in the table also exclude the direct boundary tie.

* **Displaced** takes the next rows in direct order.
* **Joint** greedily scores a candidate by \(\sum_j V_{ij}/(1+\sum_{s\in S}V_{sj})\), where S contains earlier choices in its family. A price already under strong pressure receives less weight.
* **Spectral** multiplies that score by \(1+\ell_i/(\ell_i+\bar\ell)\). We center each row over covers and project each channel off an intercept, signed anchor deficit, family, width and mean log degree in the old bank. The leverage \(\ell_i\) is the sum of squared coordinates in the leading three left singular vectors, preserving ties. We compute it using the small Gram matrix on covers. Zero residual energy gives no bonus.

The [panel ledger](../docs/atg/origins/forecast-r15-panels.tsv) records the source digests, matrix energy, retained rank and coordinate updates. The [score table](../docs/atg/origins/forecast-r15-scores.tsv) retains all 64-row decisions, payment labels and rational brackets.

## Why the exact checks matter

The [evaluator](benchmark-r15-forecast-score.cpp) tests the coverage of each price. It also examines every pair of selected rows that individually fail to exclude all covers. With **signed** deficits \(d_i\), it intersects the open conditions \(t d_{ij}+(1-t)d_{kj}>0\) over j for \(0<t<1\). Nonempty intersection proves that no price in the convex hull of these covers satisfies both rows. All interval comparisons use exact cross products. A count of zero leaves more complex obstructions unresolved. This is an explanatory diagnostic added after freezing nominations.

To bound attainable packing value below, delete each omitted new term in the full rational packing. This preserves capacities because the omitted coefficients are positive and all cuts are inherited. We recompute every signed load and the resulting objective exactly and retain the stronger of this and the old packing. The old bank's rational cover bounds its optimum above. A positive difference certifies an increase in the selected finite bank's optimum. A zero lower endpoint can reflect a poor retained packing.

[Native refits](../docs/atg/origins/forecast-r15-refits.tsv) take the same checked predecessor, reprice just the selected expansion with restored basis keys and verify the resulting proof in isolation using the R14 executable. [Cross-checks](../docs/atg/origins/forecast-r15-cross.tsv) test the transfer of each packing and cover to every candidate list via the original primitive indices. All inherited cuts, coefficients, block coordinates and selected recipes must agree. A zero cover value in the transfer table means that at least one target row blocked that cover. Only the native proof checker establishes a lower bound for trees. The rational upper bounds in these tables apply solely to the finite packing programs.

The archive contains [replay inputs and outputs](../../ogi-phylo-results/larch3-r15.yQd8R5mf/forecast/). Charge columns in ticks use denominator 10¹¹. In the score table, dropped and admitted packing numerators use `full_d`, and the retained lower endpoint uses `best_d`. The gain differences printed in decimal are for reading. Use the integer columns for exact comparisons.

## Reproduction

Run from the research repository. The archive uses the [protocol snapshot](../../ogi-phylo-results/larch3-r15.yQd8R5mf/forecast/plan.sha256) for the initial experiment and a [second snapshot](../../ogi-phylo-results/larch3-r15.yQd8R5mf/forecast/tail.sha256) for the additional test. The nomination executable is the same in both. The allocation pass runs separately on the sealed menus and reads labels only after deciding all lists. The replay step uses the original R15 append build and the R14 verifier.

~~~bash
set -euo pipefail
export LC_ALL=C
A=$HOME/github/ogi-phylo-results
R=$A/larch3-r14.Gf6cTdtK
E=$A/larch3-r15.yQd8R5mf
W=$(mktemp -d)
T=$W/plan
P=publication/benchmark-r15-forecast
"$P-roster.sh" "$R" "$E" "$T"
main=("$T"/*-d[134]-[1-4])
"$P-allocate.sh" "${main[@]}" >"$W/allocation.tsv"
"$P-assess.sh" "$T/score" "$W/first" "${main[@]}"

for d in d3 d4; do
    for f in 1 2; do
        "$P-plan.sh" "$T/nominate" "$E/growth/$d-tail" "$f" "$T/confirm-$d-$f"
    done
done
"$P-allocate.sh" "$T"/confirm-d[34]-[12] >"$W/confirm.tsv"
"$P-assess.sh" "$T/score" "$W/confirm" "$T"/confirm-d[34]-[12]

for arm in direct spectral; do
    "$P-fit.sh" "$E/append/larch3" "$R/growth/d4-tail" "$T/next-d4-1" "$arm" 3
    "$P-fit.sh" "$E/append/larch3" "$R/growth/d4-more" "$T/tail-d4-1" "$arm" 3
done
"$P-fit.sh" "$E/append/larch3" "$R/growth/d3-tail" "$T/next-d3-1" direct 3
"$P-replay.sh" "$R/final/install/bin/larch3" "$T" "$W/replays" \
    next-d3-1-direct {next,tail}-d4-1-{direct,spectral}

F=$E/growth/d4-more/HISTORY.tsv
awk -v frame=4 -f "$P-rank.awk" \
    "$T/follow-d4-4"/{violations.tsv,direct.txt,displaced.txt,joint.txt,spectral.txt} "$F" >"$W/rank.tsv"
{ printf 'prefix\trow\trank\tanchor_ticks\tminimum_ticks\tmaximum_ticks\n'
  awk -f "$P-backcast.awk" "$W/rank.tsv" "$T"/follow-d4-{1,2,3,4}/prices.tsv \
      "$T/follow-d4-4/BATCH.tsv"
} >"$W/backcast.tsv"
g++ -std=c++20 -O1 "$P-parents.cpp" -o "$W/parents"
"$W/parents" "$F" >"$W/parents.tsv"
for f in rank backcast parents allocation confirm; do
    cmp "$W/$f.tsv" "docs/atg/origins/forecast-r15-$f.tsv"
done
~~~

Published tables combine the independent runs in lexical case and arm order. Compare rows after sorting, omitting elapsed times and process-specific paths. In the rank table, zero means outside the frozen list. Rank within a challenger counts its retained direct prefix followed by its own greedy picks.
