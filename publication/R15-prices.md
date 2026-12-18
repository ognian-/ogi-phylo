# R15 · How much did two d4 rows buy?

The four-site shape `p46698` is necessary to recover the full fractional gain at d4 step 12. Even with **all 847 other additions available**, omitting it costs more than **0.10329077** in attainable packing charge. Keeping just that shape and incidence row `p46669` retains the full gain to within \(4.34\times10^{-10}\). The checked integer tree lower bound stays at **11,047** throughout the step 12 tests. A separate later round below reaches **11,049** with 14 new incidences. The assisted d4 record remains 11,055.

## Freeze the catalogue and withhold individual additions

[R14](R14-prices.md) found two positive new payments among the 848 additions. None of the additions is a cut or a premise of any inherited cut. Deleting all 846 unpaid additions preserves that direct packing exactly. R14's cover showed the shape had value in this restricted pair. It left 327 possible substitutes in the complete catalogue.

We started from the 50,435 inequalities present just before step 12. A single-round reproduction from `d4-more` reproduced every byte of the original history through step 11, including prices, masses, pivots and work. A separate continuation repeated the exercise at step 13 for prospective experiments. It provided no input to the step 12 tests.

The [bank exporter](benchmark-r15-prices-export.cpp) retains every old row in order and selects new primitive IDs from the original history. The [native refit](benchmark-r15-prices-fit.sh) reconstructs the expanded catalogue and checks it against the opening. Each trial restores the same 360 positive payments and 1,713 named basis entries. Inserting primitives shifts 28 cut keys. No trial generates additional rows. The [audit](benchmark-r15-prices-audit.cpp) compares source identities, block and occurrence layouts, weight premises, coefficients, recipe labels, cut dependencies and remapped positive masses. All source and rerun fits must pass signed capacity checks, including zero-budget private occurrences.

## Two-sided evidence

For each finite bank, a feasible packing gives a lower bound on its attainable charge. A nonnegative vector of prices covering every inequality gives an upper bound. For nested banks \(A\subseteq B\), the true gain lies in

\[
\left[\max(0,L_B-U_A),\ U_B-L_A\right].
\]

Here \(L\) denotes a feasible charge and \(U\) a feasible cover cost. The [exact register](../../ogi-phylo-results/larch3-r15.yQd8R5mf/prices/analysis/bounds.tsv) records integer numerators and denominators. A packing may transfer to a larger bank or one containing every paying row. A cover may transfer only if it covers the destination. These comparisons use all measured witnesses after the solves.

| Added to the old bank | Checked feasible charge | Gain interval, rounded outward |
|---|---:|---:|
| None | 442857186 / 40092 | 0 |
| Incidence alone | 425625390 / 38532 | [0.00002908253, 0.00002908332] |
| Shape alone | 639106821 / 57858 | [0.10329173486, 0.10329173565] |
| Both | 212814685 / 19266 | [0.10331985384, 0.10331985465] |
| All except the shape | 425625390 / 38532 | [0.00002908253, 0.00002908332] |
| All except the incidence | 639106821 / 57858 | [0.10329173486, 0.10329173568] |
| All except both | 442857186 / 40092 | [0, 0.00000000040] |
| Original 848 | 212814685 / 19266 | [0.10331985384, 0.10331985465] |

Removing the incidence from the pair loses at least 0.00002811857. It supplies positive value even after the shape has been selected. The sum of the singleton gains exceeds the pair gain by between 0.000000963 and 0.000000965. This small, strictly negative interaction would be hard to distinguish at the precision of the original decimal slates.

Removing the incidence from the entire batch loses at least 0.00002811854. In that run `p46602` receives positive mass alongside the shape, without recovering the loss. With both rows omitted, the remaining 846 together can add at most \(3.95\times10^{-10}\). Their refit returns the corrected old proof byte for byte.

The cover from the shape omission violates precisely one of the original 848 additions, the omitted shape, by approximately 0.5. Every possible substitute from the R14 list is now covered. The pair's cover has 275 violations larger than \(10^{-7}\) elsewhere in the batch, even though its primal already comes within \(4.34\times10^{-10}\) of the full bank's upper bound. **Counting violations under one selected price vector can greatly overstate the remaining opportunity.**

The seventh refit independently appended all 848 rows and found a better cover for the original bank. This narrowed the residual between the pair and the full bank from \(1.212\times10^{-7}\) to \(4.34\times10^{-10}\). The [omission intervals](../../ogi-phylo-results/larch3-r15.yQd8R5mf/prices/analysis/deltas.tsv) use that tighter bound. The shape's loss is in [0.10329077089, 0.10329077175] and the incidence's loss is in [0.00002811854, 0.00002811941].

## Recovering the missing fractions

For each candidate the audit rounds numerical dual prices on the packing scale, \(10^{11}\) and \(10^{13}\). It fixes occurrence-only inequalities first, then increases site prices where necessary. Every accepted cover passes exact integer checks. On the finer grid the count of tiny violations can change, so the exact costs and the identities of substantial violations are reported separately.

When the remaining width exceeds \(10^{-8}\), the audit also searches integer scales through two million on the positive support. A floating-point screen proposes a scale only when each normalized payment is within 0.2 of an integer on that scale. The acceptance check starts again from the exact stored fractions, rounds each using integer arithmetic, and recomputes every signed capacity and the entire objective. It keeps the first strictly better feasible packing.

| Bank | Original charge | Recovered charge, approximately |
|---|---:|---:|
| Old | 11046.02379284 | 11046.02379527088 |
| Original 848 | 11046.12711394 | 11046.12711512509 |
| All except the shape | 11046.02382325 | 11046.02382435378 |

A [separate replay](benchmark-r15-prices-replay.sh) rewrites only the positive masses and reduced hybrid charge in copies of the three v5 proofs. The installed R14 verifier [accepted all three](../../ogi-phylo-results/larch3-r15.yQd8R5mf/prices/replay/replay.tsv). The corrected 847-row receipt even matches the incidence-only receipt byte for byte. The full and pair-only receipts differ while attaining the same exact charge. No rounding improvement changes an integer endpoint. Feasible covers certify statements about these finite LPs only.

## Equivalence and discovery

The audit tested both original payees for exact aliases and equal-mass two-for-two exchanges against the entire bank. Each candidate exchange must preserve the right-hand side and every site and private occurrence coefficient after division by row scales. A linear fingerprint only locates candidates. Exact integer comparison decides equality. No exchange of either kind was found. This restricted search cannot exclude longer cycles or unequal coefficients. The omission bounds apply to every feasible packing in their respective banks.

The incidence carries about 0.0272% of the pair's gain when removed last. A forecast that counts both labels equally discards this distinction. Future experiments can train separately on activation, the certified loss after removing an addition and the amount that remaining inequalities can replace. For a fixed bank, a low-cost screen can attempt exact substitutions, test the residual omitted rows against several feasible covers, then reserve full pricing for unresolved cases.

## Separate d4 result after three flat rounds

The R15 `growth/d4-more` run opened with 52,581 inherited inequalities. Rounds 1–3 added 516, 697 and 783 rows. All four initial charges were \(788232542/71358\), about 11,046.16920317. The third round's repaired cover costs \(110461692031763393/10^{13}\). It covers all three earlier prefixes by inclusion. This bounds the combined gain from the first 1,996 additions by \(3.605\times10^{-9}\).

Round 4 added another 864 rows and raised the raw charge to 11,048.24043889. The repaired charge \(1206600435/109212\) and cover \(110482404406148524/10^{13}\) put this round's [finite packing gain](../../ogi-phylo-results/larch3-r15.yQd8R5mf/prices/late/bounds.tsv) in **[2.07123743458, 2.07123744212]**. Of the 2,860 additions, 21 receive mass, all round 4 incidences. None of the earlier additions is needed in this proof. Their role in changing prices or generating round 4 remains open.

All 21 payees violate the previous repaired cover. Multiplying their violations by their recovered payments gives a [gross contribution](../../ogi-phylo-results/larch3-r15.yQd8R5mf/prices/late/ranked.tsv) of about 2.54389. The four largest are `p50890` (0.39479), `p50859` (0.37475), `p50881` (0.34167) and `p50882` (0.29010). These contributions ignore the reallocation of old payments. Some rows even admit exact exchanges, for example \(p50892 + p34335 = p42866 + p50880\) as coefficient and right-hand-side vectors.

### Keeping the integer endpoint with 14 new rows

We transformed the final payment schedule without any further pricing. Direct deletion of the two cheapest positive incidences by mass times right-hand side, `p50897` and `p50880`, costs \(21820/109212\). One more direct deletion from this fixed schedule would lose the higher endpoint.

For each new incidence, we also found the pre-round-1 incidence with the largest right-hand side whose occurrence coefficients are contained in the new row. These rows have unit scale and nonnegative coefficients. Moving its payment to the older incidence can only free capacity. The loss is the payment times the right-hand-side difference. For 19 of the 21 candidates the difference is one, for two it is two. Taking the [seven cheapest replacements](../../ogi-phylo-results/larch3-r15.yQd8R5mf/prices/late/replace/substitutions.tsv) costs just \(20878/109212\), merging one existing payment.

| New incidences retained | Checked charge | Verified lower bound | Gap to 14,227 |
|---|---:|---:|---:|
| 21, reweighted | 1206600435 / 109212 | 11,049 | 3,178 |
| 19, direct deletion | 1206578615 / 109212 | 11,049 | 3,178 |
| 14, with substitutions | 1206579557 / 109212 | 11,049 | 3,178 |

The retained new rows are `p50848 p50851 p50852 p50854 p50857 p50859 p50873 p50877 p50881 p50882 p50887 p50889 p50890 p50904`. The unmodified R14 verifier checked the [first two proofs](../../ogi-phylo-results/larch3-r15.yQd8R5mf/prices/late/replay.tsv) and the [14-row proof](../../ogi-phylo-results/larch3-r15.yQd8R5mf/prices/late/replace/replay.json). This establishes sufficiency for this endpoint. Minimality and individual necessity remain unresolved. The assisted d4 record is still six points stronger.

## Work and reproduction

The seven [native controls](../../ogi-phylo-results/larch3-r15.yQd8R5mf/prices/analysis/work.tsv) used 194,495,316,698 producer units, including 56,304,317,190 for append and 75,871,171,464 for pricing. Verification used 5,890,212,347 units. This uses the first R15 append executable, SHA-256 `e530e5cc4c5171ca792a067f71566b9fa2b28290d69bbb807ddfbf74c5581d6a`. The step 11 parent reproduction adds 35,165,799,541 producer and 841,390,073 verification units. The step 13 reproduction and the independent proof replays are separate. The offline finite-bank checks and fraction search are outside the native counters. Each refit had 400 billion producer and 100 billion verifier units, 4 GiB and 3,600 seconds.

Run with the two archives, Bash, GNU tools and a C++20 compiler. The final arguments are available CPU numbers. The main script also supports `core` to audit the six omission and subset controls already on disk or `audit` to include the full append control.

```bash
set -euo pipefail
A=$HOME/github/ogi-phylo-results
R=$A/larch3-r14.Gf6cTdtK
E=$A/larch3-r15.yQd8R5mf
P=$(mktemp -d)/prices
publication/benchmark-r15-prices.sh "$R" "$E" "$P" all 6 12
publication/benchmark-r15-prices-late.sh "$R" "$E" "$P" 12
publication/benchmark-r15-prices-replace.sh "$R" "$E" "$P" 12
for part in analysis replay late late/replace; do
    (cd "$P/$part" && sha256sum --quiet -c SHA256SUMS inputs.sha256)
done
```
