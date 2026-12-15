# D2. Preserve the root choice through contact discovery

[D1 reference prices](d1_results.md) · [D2 plan](spectral-discovery.md) · [Sealed menus](../../../ogi-phylo-results/atg-d2.oLQh8lMS/frozen/sealed.json) · [Grades](../../../ogi-phylo-results/atg-d2.oLQh8lMS/frozen/grade.json) · [Reconstruction](../../../ogi-phylo-results/atg-d2.oLQh8lMS/frozen/replay.json)

**A losing root choice exposes the missing contacts.** On the three frozen Startmat donors, recording single-contact improvements separately at each root found all 68 improving triples with flat proper subsets and all eight four-contact optima. Adding two-contact improvements and reattaching nested repairs found all 216 improving quartets with flat proper subsets. The best assigned tree scored **59,412 including UA 1**, tying the known exchange optimum. The pilot spectrum added no discoveries beyond simpler compatible constructions.

This is retrospective. The D1 paper trail, including example winners and aggregate counts, was known. The new [generator](d2_frozen.py) used the three pinned sources, catalog, and scores with at most two contacts. The [ranking script](d2_frozen_rank.py) sealed all menus and priorities before the [grader](d2_frozen_grade.py) read the archived prices for larger sets. The result concerns the named-partition expansion. It gives no unrestricted lower bound and no evidence of a faster live search yet.

## A practical proposal rule

A contact permits a missing parent-partition to child-partition adjacency on exactly the specified child slot. Preserve the catalog identities and genotype aliases from [D1](d1_contacts.py). Alternative stored genomes do not constrain Fitch assignment. Use the same disjoint child covers, full original weights, unit changes and fixed reference edge. Let $B$ be the no-contact grammar optimum. For each root alternative $r$ keep its own baseline $B_r$ and a realizing trace. For a locally improving small set $A$, save one realizing trace and the gain $d_r(A)$ over that baseline. Suppress a pair when a subset does as well in this same branch.

For a disjoint collection of contact sets, predict the saving

$$
\sum_A d_r(A) - (B_r-B).
$$

Try combinations using at most four distinct marks. Maximize over branches and groupings, allowing no change. Predict strict supports by requiring a positive saving greater than every proper subset's. A flat-proper support additionally requires zero saving for all proper subsets. The key is to pay the price of changing the root once. Root 13 costs 59,418 with no new contact, two above $B$. Three compatible local one-unit savings suffice to win. Each singleton is invisible in a global table of strict individual improvements.

1. **Keep the realizing construction.** Against the branch's original trace, descend unchanged child identities and stop at the first changed slot on each path. Record that slot's address and the complete replacement subtree. One local choice can change several slots.
2. **Check disjoint replacements.** Reject overlapping slot paths. For each edit record every retained ancestor and original pattern where any incoming child response mask changes. Require these sets to be disjoint across edits. At a retained join and pattern, at most one edit changes the input masks. Its local Fitch increment and output mask therefore change exactly as in that one trace. Child cost shifts add independently. Induction through the reference edge proves the predicted cost for this construction.
3. **Allow nesting as a proposal.** Reject two assignments to one slot. Where an address falls inside another replacement, require the same parent partition to occur somewhere in the replacement. Look it up by identity at reconstruction, which permits a different path. The pairwise test can miss a later obstruction or mask interaction. Require actual application of every edit, an exact match of used contact IDs, and a fresh whole-tree score. Never certify a saving solely from this forecast.

The [replayer](d2_frozen_replay.py) checks each selected edge against its physical slot, preserves the exact contact IDs, and recomputes uncompressed original-site responses from observed tip states. It caches immutable subtree results and revisits affected joins. All 415 selected constructions realized their predicted scores. A construction demonstrates attainability. The separate exhaustive D1 reference determines whether a proper subset does as well.

| Predictor | Correct strict triples / called | Flat-proper triples found | Correct strict quartets / called | Flat-proper quartets found | Optima found |
|---|---:|---:|---:|---:|---:|
| Add local gains with no compatibility test | 93 / 279 | 68 | 300 / 3,654 | 216 | 8 |
| Single contacts, disjoint | 84 / 84 | 68 | 48 / 48 | 0 | 8 |
| Singles and pairs, disjoint | 92 / 92 | 68 | 272 / 272 | 192 | 8 |
| Singles and pairs, reattach | 93 / 93 | 68 | 300 / 300 | 216 | 8 |
| Full D1 reference | 93 | 68 | 339 | 216 | 8 |

The last predictor also recovers all seven strict singletons and fifteen strict pairs. Its 39 missing supports are all gain-two quartets containing contact 10572. Investigate pricing triples conditional on that common action. This table is a diagnostic of incomplete discovery. Exhaustive exclusion still needs full coverage.

An independent native Fitch assignment and validation, followed by rereading every named sequence and partition, checked three representatives. The [nested quartet](../../../ogi-phylo-results/atg-d2.oLQh8lMS/frozen/verification/nested/RESULT.json) combines repairs 8117 and 10576 with the pair (2011,3268) at root 13. It scores 59,415. The [optimum](../../../ogi-phylo-results/atg-d2.oLQh8lMS/frozen/verification/optimum/RESULT.json) uses 3371, 8117, 10572 and 12271. The [triple](../../../ogi-phylo-results/atg-d2.oLQh8lMS/frozen/verification/triple/RESULT.json) scores 59,415. Each has 33,039 names and UA 1.

## Does spectral ranking buy anything?

The unfiltered additive scores gave 165 candidate flat-proper triples and 2,615 quartets involving 35 contacts. All ranking methods below receive that same shortlist. This already consumes the degree-two chart. No method receives credit for discovering the shortlist via a four-site pilot.

The [pilot](d2_frozen_pilot.py) tallies positive per-pattern savings on the branch-specific singleton traces, using original multiplicity. It selects the four most active representatives, originals 383, 3470, 26530 and 26828. Across all roots the best projected score was 18 for every contact budget through four. Five other four-site panels were similarly flat and twelve sites hit the state cap. Conditioning on the cheapest branch strictly behind the baseline, root 13, gives 20 without marks and 18 thereafter. This exploratory choice followed those negative pilots.

Compile the [exact contact circuit](d2_circuit.py) for this branch, permitting only the 35 marks. Each monomial records exact marks used in a single partition parse. Count parses and sum positive pilot savings relative to 20, independently of dominance in the proposal chart. Restrict intermediate monomials to the downward closure of requested sets and release dead rows. Direct circuit inspection agrees on six sampled sets. Exactly 68 triples and 216 quartets have any realizing parse, while only 60 and 180 have a positive pilot coefficient. Here feasibility alone separates the winners on this particular shortlist.

For a degree-$k$ weight unfold onto $(k-1)$-sets versus one contact, using all $k$ orientations. Outside the candidate domain the masked operator is zero by definition. Scale by the largest coefficient before binary64 SVD. Retain the first two modes and cutoff ties, then average the reconstructed orientations. Degree ranks by the sum of participating column totals. Direct scores use the integer counts or exact ratios. Expected hits integrate uniform ties at the cutoff.

| Priority | Triples at 20 | Triples at 64 | Quartets at 128 | Quartets at 256 |
|---|---:|---:|---:|---:|
| Uniform shortlist | 8.24 | 26.38 | 10.57 | 21.15 |
| D1 partial-trace frequency | 11.81 | 32.80 | 41.63 | 58.80 |
| Pilot savings degree | 17 | 32 | 75 | 107 |
| Pilot savings | 20 | 60.31 | 128 | 181.12 |
| Pilot savings SVD | 17 | 51 | 104 | 180 |
| Mean savings per feasible parse SVD | 20 | 60 | 128 | 180 |
| Feasibility SVD | 20 | 60 | 122 | 216 |
| Feasibility or direct reattachment | 20 | 64 | 128 | 216 |

The savings SVD retained 74% of squared norm on triples and 50% on quartets. The feasibility SVD kept a tied third mode for quartets. Neither justified the extra work. For a cheaper first test, carry the root alternative and use boolean compatibility before buying additional coefficients.

## Costs and scope checks

The discovery pass used 47,657 joins, peak 393 replies and 15.3 solver CPU seconds after 11.1 seconds of setup. Enumeration with reattachment tested 124,460 partial combinations in 0.76 CPU seconds. The circuit separately needed a singleton run and site selection, 288,483 gates, about 2.56 seconds of compilation and 1.91 seconds for restricted expansion. A previous explicit expansion stopped at two million intermediate terms. Replay rebuilt the two-contact chart and visited 47,504 initial nodes plus 7,657 updated nodes to price 415 constructions. Timing varied sharply with host load. The [full D1 four-contact frontier](d1_results.md) used 92,837 joins, peak 15,859 and 95.9 solver CPU seconds. For one optimum, unrestricted exchange already used only 45,994 joins. The comparisons exclude different verification costs and establish no wall-clock advantage.

Removing donor H and rebuilding all contact identities left 1,706 missing adjacencies. The [exact check](../../../ogi-phylo-results/atg-d2.oLQh8lMS/frozen/donors-02/truth.json) confirmed both predicted singletons and the one strict pair. There were no strict triples or quartets. This is a negative control within the same donor lineage. The [small tests](d2_frozen_tests.py) separately exercise a required nested reattachment and 48 randomized panels against exhaustive topology and state prices.

## Reproduction

Use Python 3.11+ with assertions, NumPy for ranking, the trusted sibling archive and a private native build exposing the historical assignment REPL for the last three native checks. Omitting `--verify` still checks all 415 assembled original-site scores.

```sh
export OPENBLAS_NUM_THREADS=1
base=../ogi-phylo-results/atg-d1.tuyBgAhJ
truth=../ogi-phylo-results/atg-bundles.HFoqQ48S/quartets
out=$(mktemp -d)
python3 -B docs/atg/d2_frozen_tests.py
python3 -B docs/atg/d2_frozen.py "$base" "$out" --degree 2
python3 -B docs/atg/d2_frozen_pilot.py "$out"
python3 -B docs/atg/d2_frozen_rank.py "$base" "$out"
python3 -B docs/atg/d2_frozen_grade.py "$base" "$truth" "$out"
python3 -B docs/atg/d2_frozen_replay.py "$out" --verify /path/to/private/larch3 --cpu 10
python3 -B docs/atg/d2_frozen_ablate.py "$out"
```
