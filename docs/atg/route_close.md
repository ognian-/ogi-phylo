# Exact closure around a shared partner

**A seven-contact pilot recovered 59,412 on FHB. Adding one contact cost a point. Choosing the partner first recovered it.** With the larger 32-contact pilot all six [earlier forecasts](route_frozen.md) held on checked trees. Ordinary repair already reaches 59,412. The new result explains how to recover that score from a much smaller panel and why discarding repeated response rows can lose a point.

[Driver](route_close.py) · [Results and witness digests](../../../ogi-phylo-results/atg-route.tAtovJ2i/closure/results.tsv) · [Conditional prices](../../../ogi-phylo-results/atg-route.tAtovJ2i/closure/conditional.tsv) · [Commands](../../../ogi-phylo-results/atg-route.tAtovJ2i/closure/PLAN.json)

## What the extra search buys

F is the 59,416 literal, H the graft DAG and B the portfolio literal. The [native pilot](../../src/larch3_root_seed.cpp) nominated all contacts automatically. We kept at most three anchors whose forced singleton cost exceeds the unmarked price by one on FHB or by up to two on FH. Let \(C(U)\) be the optimum when any subset of the missing contacts in \(U\) is available. An anchor \(a\) votes for \(h\) if \(C(\{a,h\})<C(\{h\})\). The [closure rule](../../src/larch3_root_uphill.cpp) takes the partner with the most votes, breaking ties by total savings then smaller contact ID. At least two votes are required. The extra chart requires that partner and at least two of its first three voters. A strict improvement replaces the earlier proposal.

The original 32-contact FHB pilot always chose the 59,414 pair 3371, 10572. All successful closures required 10572. These are native totals including the reference edge.

| Order | Actual additional contacts alongside 10572 | Score | Closure work | Total work |
|---|---|---:|---:|---:|
| Residual | 3371, 8117, 12271 | 59,412 | 6,203,734 | 1,832,656,996 |
| Distinct rows | 3371, 8117, 12271 | 59,412 | 6,203,734 | 1,832,656,028 |
| Shuffled columns | 3371, 8280, 17878 | 59,412 | 6,441,154 | 1,832,986,447 |
| Sum | 3371, 8117 | 59,413 | 5,142,534 | 1,831,624,692 |
| Greedy | 3371, 8117 | 59,413 | 3,738,141 | 1,830,220,802 |
| Best single reply | 3371 | 59,414 | 0 | 1,826,723,943 |

Reversing the donors to FBH produced the same residual witness bytes. The paired FHB residual run with closure disabled used 1,826,724,731 work units. Total work rose by 5,932,265 with closure, slightly less than the closure charge because publication work also changed. The new chart added just 152 rows. The [earlier ordinary repair](../../../ogi-phylo-results/atg-route.tAtovJ2i/frozen/controls.tsv) needed 1,662,938,729 units to reach 59,412. The residual pilot with closure used 10.2% more work. Ordinary repair used the same four contacts as residual closure and emitted different bytes.

The panel sizes below were chosen retrospectively. The first seven nominations include all six uphill contacts with a singleton saving and their common partner. At size eight, 10576 takes the first pivot on the strength of its pair contexts. It has no vote for 10572. Only two voters remain. At size twelve, three voters again win the pivots.

| Automatic FHB panel | Residual pivots in order | Score | Total work |
|---:|---|---:|---:|
| 7 | 3371, 8117, 12271 | 59,412 | 1,648,132,154 |
| 8 | 10576, 3371, 8117 | 59,413 | 1,650,020,336 |
| 12 | 3371, 8117, 12271 | 59,412 | 1,673,397,572 |

Seven used 0.89% less native work than ordinary repair. This is a small metering difference on a selected grammar. Timings on this shared host do not establish a speedup.

## A conditional matrix that separates equal response rows

On FH all three productive anchors have the same measured response, a one-point saving at 7898. Residual, distinct, greedy, shuffled and best retained only 6042 and scored 59,415. Sum retained 6042, 6183 and 13705. Closure used 6042 and 13705 alongside 7898 to score 59,414. The matched sum control without closure scored 59,415 at 1,627,242,964 units. Closure raised total work to 1,632,263,690. Ordinary repair already scored 59,414 at 1,567,560,527.

A retrospective diagnostic uses **all eligible voters before ranking**. For the most popular singleton partner \(h\), write \(f(S)=C(S\cup\{h\})\) and form

\[
R_{ij}=f(\{i,j\})-f(\{i\})-f(\{j\})+f(\varnothing).
\]

The diagonal is the one-contact saving. An off-diagonal entry measures how much of the sum of two savings disappears when combined. All entries use prices through three contacts. On these two panels, \(R\) is exactly a block matrix of ones within groups and zeros between groups.

| Grammar | Partner | Groups | Nonzero eigenvalues |
|---|---:|---|---|
| FHB | 10572 | {3371, 11615}, {8117, 8280}, {12271, 17878} | 2, 2, 2 |
| FH | 7898 | {6042, 6183}, {13705} | 2, 1 |

A block of ones has rank one. Thus one representative per group spans the observed responses conditional on the partner. **All 20 FHB triples and the single FH triple** in the independent four-contact frontier obeyed \(f(S)=f(\varnothing)-\#\{\text{groups hit by }S\}\). The eight FHB triples hitting every group gave 59,412. This suggests selecting the partner before allocating the final three seats and retaining one voter per group, then checking the resulting tree. Exact group detection is sufficient here. The matrix need not be positive semidefinite in general, and no pair matrix determines every higher interaction. Keep a separate search for [hidden quartets](route_frozen.md#where-the-quadratic-forecast-breaks). The first study above identified these groups offline.

## Test the partner before choosing voters

The [native follow-up](../../../ogi-phylo-results/atg-route.tAtovJ2i/conditional/results.tsv) used `--uphill-order conditional --uphill-close`. It chooses the partner from the full panel, then repeatedly adds the remaining voter with greatest positive

\[
g(i\mid A)=R_{ii}-\sum_{j\in A} R_{ij},
\]

where \(A\) contains the voters already chosen. This is the increment of the quadratic savings model \(\sum_{i\in A} R_{ii}-\sum_{i<j\in A}R_{ij}\). It gives the exact optional savings for the first two voters. Optional prices may omit the partner. The third voter also requires an extrapolation from pair information. Each proposed combination still needs the forced chart and a checked realization. Under the observed block pattern, the rule awards one unit for the first representative of a group and zero for any duplicate while selecting up to three. It takes the lowest contact ID on ties and uses the ordinary best reply if no partner has two votes.

We [forecast](../../../ogi-phylo-results/atg-route.tAtovJ2i/conditional/forecast.tsv) the selected contacts and outcomes from the first study before running this order. The same historical panels motivated the rule and supplied the forecast, so this is a check of implementation and attainability.

All ten [observed outcomes](../../../ogi-phylo-results/atg-route.tAtovJ2i/conditional/realized.tsv) matched, including two negative controls. The residual column uses the first closure study where panel sizes match. A dash means that size had no residual comparison.

| Grammar | Panel | Votes | Conditional pivots | Residual score | Conditional score | Conditional work |
|---|---:|---:|---|---:|---:|---:|
| FHB | 6 | 5 | 3371, 8117, 12271 | — | 59,412 | 1,643,975,325 |
| FHB | 7 | 6 | 3371, 8117, 12271 | 59,412 | 59,412 | 1,648,132,130 |
| FHB | 8 | 6 | 3371, 8117, 12271 | 59,413 | 59,412 | 1,652,455,559 |
| FHB | 12 | 6 | 3371, 8117, 12271 | 59,412 | 59,412 | 1,673,396,618 |
| FHB | 32 | 6 | 3371, 8117, 12271 | 59,412 | 59,412 | 1,832,656,942 |
| FH | 3 | 2 | 6042 | — | 59,415 | 1,582,597,116 |
| FH | 4 | 3 | 6042, 13705 | — | 59,414 | 1,585,081,917 |
| FH | 32 | 3 | 6042, 13705 | 59,415 | 59,414 | 1,631,063,474 |

The six-contact FHB pilot used 1.14% less work than ordinary repair. It already contained a voter from each group. All five automatic FHB sizes and the 32-contact donor reversal emitted identical bytes. On FH the three-contact panel retained both voters from one group. Only the first had positive incremental value. Adding 13705 restored the second group. Even with four nominations FH still used more work than ordinary repair.

In the second negative control we explicitly gave the solver the [historical 12-contact panel](route_frozen.md#fhb-at-equal-allowance) minus 10572. All 204 directed savings on partner pairs remained. No singleton had two votes. The fallback scored 59,415 with contacts 3371, 8117 and 10576, using 1,563,323,981 work units. This explicit panel bypasses nomination costs.

## Reproduction and limits

The 18 initial and ten follow-up runs share one observation basis, so their agreement does not measure transfer to fresh inputs. The panel budget was five billion native units per call, seed 799403361. All produced verified witnesses. Each score is a feasible upper bound. These calls establish no global optimality claim.

The driver checks input and binary hashes, rebuilds the grammar from named leaves, reprices forced singletons and compares the full pair table, rankings, votes and improving supports against the historical frontier. For each distinct witness digest within a grammar it independently checks the literal, observations, reference, optimal assignment and actual missing contacts. The optional optimum in the historical frontier is a valid comparator for the stricter closure query here because a minimizing support uses the required partner and at least two voters.

Use the sibling results checkout, Python 3, Linux `taskset` and GNU `timeout`. The original installation, initial closure build and conditional build remain separate. Change CPU IDs if needed. The archived plans record absolute paths. On a different checkout path, use fresh captures for grading.

```sh
Q=../ogi-phylo-results/atg-route.tAtovJ2i
D=docs/atg/route_close.py
taskset -c 4,6 python3 -B "$D" grade "$Q/closure"
taskset -c 4,6,8 python3 -B "$D" grade "$Q/conditional"
OUT=$(mktemp -d)/closure
taskset -c 4,6 python3 -B "$D" run "$OUT" --binary "$Q/final/install/bin/larch3" --cpus 4,6
taskset -c 4,6 python3 -B "$D" grade "$OUT"
taskset -c 8 python3 -B "$D" run-conditional "$OUT.next" --binary "$Q/conditional-build/install/bin/larch3" --cpus 8
taskset -c 4,6,8 python3 -B "$D" grade "$OUT.next"
```
