# A22 prospective d10 forecast grading

[Method scores](A22-B22/d10-forecast-grades.tsv) · [Paired cases](A22-B22/d10-forecast-comparison.tsv) · [Mass](A22-B22/d10-forecast-retained.tsv) · [Work](A22-B22/d10-forecast-work.tsv) · [Proof transfer](A22-B22/d10-forecast-sparse.tsv) · [Evidence](../../ogi-phylo-results/larch3-A22-B22.UlN4aieW/forecast/)

**Keeping four parent offers then refreshing gives 35 strict exclusions, one more than either direct list.** The two controls each win one case the other misses. Retention recovers both. The smaller menus show that each of those wins can be proved using just the retained or just the refreshed part. No case needs both parts. Parent shuffle and parent primal each close 36, so this wave provides little evidence for a specific retention quota or a spectral advantage.

| Arm | Offers | Violations | Excluded out of 83 | Eligible mass excluded |
|---|---:|---:|---:|---:|
| Parent direct | 2,656 | 2,404 | 34 | 41.361% |
| Child direct | 2,651 | 2,651 | 34 | 31.127% |
| Retain four | 2,651 | 2,623 | 35 | 41.371% |
| Retain seven | 2,651 | 2,607 | 35 | 41.371% |
| Random four | 2,651 | 2,623 | 35 | 41.371% |
| Parent modes | 2,656 | 2,392 | 35 | 41.371% |
| Child modes | 2,651 | 2,651 | 35 | 31.139% |
| Parent primal | 2,656 | 2,377 | 36 | 41.589% |
| Parent shuffle | 2,656 | 2,400 | 36 | 41.383% |
| Retained part alone | 332 | 304 | 32 | 41.345% |
| Refreshed part alone | 2,319 | 2,319 | 34 | 31.127% |
| Pooled candidates | 4,787 | 4,358 | 37 | 41.599% |

Only four parents distinguish the nine main policies. Rank 8 accounts for most of the direct methods' mass difference. Rank 67 goes the other way. Child modes catches 66 along with parent primal and shuffle. Rank 95 is unique to parent primal. The same 35 cases close for `mix4`, `mix7`, `rand4` and parent modes. The separate lists collectively cover every pooled exclusion. Three children (44, 58 and 82) offer fewer than 32 current choices, hence the five missing slots for each refreshed policy.

The 37 pooled wins and 13 distinct binary exclusions reduce wave 12 from 1,182 to 1,132 pieces. They remove **0.0104533%** of its entire remaining mass and leave the largest chart unchanged. The percentages in the table have a much smaller denominator, the 83 selected pair-feasible representatives.

## Question and common control

In [A21](A21-modes.md), reserving four old offers and refreshing the other seats recovered every known closure in a retrospective support test. A22 asks whether this policy improves the *exact price* over either complete direct menu on the next wave. [The forecaster](A22-modes.md) locked the parent rankings before wave 12. Refresh policies use the observed child signs and one feasible control point. Only the rule for constructing such a menu was frozen ahead of those observations.

The source is A21's 1,126 signed d10 regions at target 628. The heaviest 96 were chosen by count with integer box and piece and lexical path ties. Two parents disappear in ordinary wave 12. For each of the other 94 take the heaviest surviving child, applying the same tie rule to unchanged and split parents. This gives one matched observation per represented parent. Shared boxes and ancestry limit statistical independence.

The pair control on each of the 96 original parents and 94 representatives uses 6,007 source rows and the entire 2,578-event pair relaxation. The [oracle](../tests/topology_family/a21_forecast_oracle.py) adds violated rows until a strict packing exists or a rational point survives. Every strict packing has integer site loads within capacity and objective above 628. Every negative label has a feasible point of cost at most 628, including a separate [integer separation check](../tests/topology_family/a20_allpairs.py) over all 3,321,753 unordered event pairs. A feasible point concerns this relaxation only.

* Ten parents have strict pair proofs. Two were already emptied in wave 12. The other eight cover ten child addresses by sign inclusion.
* Eleven of the 94 representatives close under their own pair prices. Eight overlap the ancestor exclusions. The additional three are ranks 36, 64 and 73.
* This leaves 83 matched triple opportunities. Control work on the 94 representatives was 264 solves, 53,022 pivots, 19,184,753 candidate comparisons and 12,032 added edges.

## Capacity and proof rules

Each of nine policies buys up to 32 ordered distinct triples per eligible child. The four parent methods use the sealed order. Two methods refresh entirely. The other three retain the first four, first seven or a seeded sample of four parent direct offers, then fill in child direct order skipping duplicates. A retained offer still consumes a seat when one event has disappeared or a pair already fails. Each active offer requires individually live events, all three pair joins and an empty shared join. The verifier replays the [literal condition](../tests/topology_family/a20_coherence.py) on paid terms, including terms inherited from the parent. Overlapping sites keep their multiplicities. Only a single extra unit is justified by a triple obstruction.

The two smaller menus `kept4` and `fill28` test the retained and refreshed pieces of `mix4` separately. The union of the nine lists is a more expensive upper comparison. It is also an opportunity to share verification work. Strict support and feasible points are reusable within one signed address when they actually certify the recipient. Two [extensions](../tests/topology_family/a22_forecast_reuse.py) make this test more general.

1. For a strict price with integer margin \(M=N-628D\), an unavailable triple with multiplier \(p\) can be replaced by its three original event floors at identical site loads. The numerator falls by exactly \(p\). This includes single-site nonnegativity. A transfer is strict precisely when the total discount in this construction is less than \(M\).
2. A feasible point for every pair remains so under a common convex combination with another such point on the same signs. Intersect the interval of rational mixing weights satisfying each purchased triple. Check the resulting combination by integer cross multiplication. Allowing a different weight for each triple would be unsound.

Each remaining decision gets a separate LP proposal with all active purchased triples and renewed pair separation. Failures require explicit witnesses. All rows in `cases.tsv` record the exact donor, paid triples, residual margin and scale, or the point references and interpolation coefficient. The work table measures actual shared acquisition in one fixed order. The solve and comparison counts exclude witness verification and the separately reported ranking work. Seat budgets alone do not equate running times.

## Fixed-price transfer diagnostic

The [sparsity calculation](../tests/topology_family/a22_forecast_sparse.py) uses the completed ledger and has no role in selecting a menu. For every purchased list, restrict each verified strict donor on the same signs to its available debits. Starting from the price with all triple debits removed, restore available terms in decreasing multiplier order. The first positive margin is a smallest support for this donor under floor replacement. A larger multiplier cannot recover less margin than a smaller one. Reoptimizing prices may find still shorter proofs.

The [transfer table](A22-B22/d10-forecast-sparse.tsv) distinguishes full pooled support (`union_support`), a positive discounted pooled margin (`union_discount`, including full support), and any certificate from another solved menu (`other_source`). The histogram chooses the smallest such support across all recorded donors, including the corresponding menu's own price. `sparse.tsv` gives the donor, support, integer margin and exact scale for every strict primary decision. This checks how a shared database of proof terms can accelerate later comparisons on identical signs. Moving terms to new children needs independent licensing there.

The pooled price covers 17 of the 35 mixed wins by direct support inclusion. Removing dispensable debits raises this to **28 of 35**. Across all 996 menu decisions, the implementation reused 190 full supports, 525 points and 118 discounted prices. No additional decision used interpolation. The remaining 163 models needed 222 solves, 84,759 pivots and 2,939 added pair rows.

Of the 37 strict pooled cases, a single triple beyond the binary relaxation suffices in 33. Recorded prices for ranks 8, 21 and 67 reduce to two terms and rank 66 reduces to three. These are upper bounds for reoptimized proof size. For rank 95 the sufficient term is `(3764,5710,5972)`, which is also part of a two-term price at rank 8. Two other recurring triples, `(23,4028,5773)` and `(4028,5773,5999)`, occur 11 and 9 times in the selected pooled supports.

## Exploratory cross-address transfer

Gather the 36 distinct terms across all nine policies' selected sparse supports and the pooled supports. Try this dictionary on top of the original pooled offers at each of the 46 surviving representatives. The [cross-address audit](A22-B22/d10-forecast-bank.tsv) checks licensing again under the new signs. Of 1,656 potential uses, 465 already occur in the pooled LP, 406 have a dead event, 180 collapse to binary conflicts, 262 admit a common join and 343 are new valid obstructions.

Ignoring licensing would suggest 242 violated terms on 26 children. Only 54 violations survive, on 11 children. Repricing those 11 with *all* available new obstructions takes 18 solves, 6,010 pivots and 112 extra pair rows. **Every child remains feasible** for this larger relaxation. The other 35 witnesses already satisfy all the licensed terms. The experiment reuses outcomes and has no prospective credit. A good next control is a dictionary of repeatedly paid *event pairs* with a third event chosen on the recipient's surviving projections. Test discovery on new parent groups, alongside frozen complete terms and direct reranking.

## Reproduction

The [stage driver](../tests/topology_family/a22_forecast.sh) reads sibling directories `proof` and `modes`. Run the following in a fresh A22 tree after the parent seal and wave 12. Here `data` is the results root and `run` is the new A22 directory.

```sh
t=tests/topology_family
"$t/a22_forecast.sh" control "$run/forecast" "$data"
"$t/a22_modes.sh" grade "$data" "$run" "$run/modes"
"$t/a22_forecast.sh" prices "$run/forecast" "$data"
"$t/a22_forecast.sh" --check "$run/forecast" "$data"
"$t/a22_forecast.sh" bank "$run/forecast" "$data"
"$t/a22_forecast.sh" --check-bank "$run/forecast" "$data"
```

Control and prices replay archived proposals using Python integer arithmetic. The optional generator uses `A22_REFIT=1` and `A22_FIT_PYTHON` with SciPy's HiGHS interface. Alternate solver builds can change the byte pins even when the resulting proof is valid. The worker setting `A22_WORKERS` accepts 1 or 2. The hash-only check covers both input stages, the raw receipts and all summary tables. The report tests a zero-margin rejection, a valid debit discount, a one-point rational intersection and an infeasible perturbation.

A second run from the archived price proposals in an empty forecast directory reproduced every table byte for byte, including the bank stage. A deliberate change to the replay copy of `menu-prices.tsv` failed the hash check. The original receipts were untouched.

The primary exclusion files have different scope. `ancestor-excluded.tsv` lists all surviving descendants under strict parent controls. `excluded.tsv` lists representatives proved strict by their own pair controls or the pooled triple test. Use their set union before combining with other d10 evidence. The optional bank stage writes a separate empty `bank-excluded.tsv`. The retained counts measure the conditional candidate cover of wave 12. Neither feasibility nor survival establishes that a topology exists at 628.
