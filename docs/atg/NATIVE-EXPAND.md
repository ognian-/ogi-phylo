# Adaptive contact expansion in native Larch3

[Public commands](../../README.public.md#expand-a-promising-contact-set) · [Frozen donors](expand_frozen.md) · [Higher-order operators](expand_modes.md) · [Exhaustive controls](expand_generated.md) · [Joint search and proof replay](expand_joint.md) · [Archive](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/)

**Keep expansion opt-in.** It recovered all 39 previously missed improving quartets in one Startmat donor pool. On that pool, incremental recomputation cut the number of second-pass joins by 93.5% and whole-request work by 0.87% compared with a cold second pass. The first pass alone already found the best tree. On constructed cases where expansion does improve the immediate price, that advantage can reverse in the next shared search. There is no new Startmat record or global lower bound.

## How to run it

With a fresh output directory, compare a standalone price against the same command with `--root-cold`, with `--root-expand 0`, and without the expansion and ordering flags. The [shared command](../../README.public.md#expand-a-promising-contact-set) uses the same implementation.

~~~sh
build/larch3 joint --root-repair --source founder.pb --donor second.pb \
  --donor third.pb --root-expand 15 --root-order residual --out expanded
~~~

`--root-expand 0` still combines seeds. A positive argument admits that many additional contacts at most. A separate `--root-expand-work` allowance defaults to a billion units within the total root budget. The chart can still be expensive on a wide partition. A local work stop preserves the first layout and charges all attempted work. The outer caps still cover diagnosis, reassignment, validation and publication. They can stop the entire request.

## What changes in the solver

1. **Start from measured gains.** Run the [existing repair](NATIVE-ROOT.md). The [selector](../../src/larch3_root_expand.cpp) keeps the cheapest measured total per improving support, including the exact fallback when applicable. Each mark identifies a missing adjacency between a particular parent slot and one child partition. The union of these supports is the seed set. A forecast by itself cannot add a seed.
2. **Choose a pivot.** For gain relative to the best unmarked tree, count pairs with $g_{ij}>g_i+g_j$. Pick the mark in the most such pairs. If there are none, use frequency in the improving supports. Ties go to the lowest mark ID. Unmeasured singleton gains count as zero here. With truncated trials the inferred interaction can therefore be spurious.
3. **Choose neighbors.** An eligible new adjacency shares a seed's parent slot or child. Sort by the requested score, then by number of incident seeds, then by ascending ID. Enable just the selected prefix and the seeds. There is one round of growth per request.
4. **Solve the restricted problem.** The pivot may be used once or bypassed. For a contact limit $c$ from two to four, admit up to $c-1$ other marks, even when the pivot is bypassed. The [conditional chart](../../src/larch3_root_chart.cpp) can therefore combine two pairs sharing a pivot and price their union on one actual derivation. It retains conditional ancestral responses and accounts for the fixed reference edge at the root. This is exact within the enabled language on completion. It can miss a good fourth mark outside the menu or a quartet omitting the pivot.
5. **Keep a checked tree.** The [frontier](../../src/larch3_root_frontier.cpp) collapses the optional pivot in the key and removes supports dominated by a subset at equal or lower cost. The trace reports marks actually used, including the pivot when present. A strict improvement over the first pass must trace back through the original slots, reconcile contact sets and edge prices and cover each named tip once. Final export reassigns the whole tree and checks its price. In shared mode the writer still decides admission and the proof engine still checks its own evidence.

The shared index in this experiment is a **realized support on a coherent derivation**. Every site is scored on that tree. The ranking sees a compressed observation of those site consequences. It does not retain the full site-by-production tensor or historical internal labels. Stored ancestral states impose no constraints. An unseen combination has zero recorded weight and may still be useful.

## Reuse and diagnostics

The [dependency scan](../../src/larch3_root.cpp) marks a partition if it owns an enabled contact or can reach an affected child through an unmarked alternative. It runs in dependency order. A clean partition can only contribute unmarked responses. Its original unmarked rows, masks and traceback indices remain valid, including ties on the score with distinct conditional responses. Dirty parents recompute their joins with the new degree and enabled set. Reuse lasts for this request. A later grammar generation gets a fresh chart. The existing [persistent numerical bank](NATIVE-D2.md#persistent-numerical-profiles) has a different lifetime and purpose.

Read `expansion.stop` before interpreting the trace. `no_seeds` skips the extra chart. On completion, `expansion.winner` is a zero-based frontier index or null if the first pass survived. The old `winner` and `exact_row` refer to the first pass. Use `selection_work + index_work + chart_work + frontier_work` for incremental search cost. `mode_work` is already in selection. Use the root request's `work` for cost through export. The joint ledger records compact counts. Standalone `trace.json` adds seed IDs, the scored menu and the conditional frontier.

## Higher-order ranking

[Five native orders](../../src/larch3_root_modes.cpp) compete for the same eligible contacts. Direct counts seed incidence. Random uses a deterministic draw keyed by seed and mark. For the other three orders, each priced improving triple or quartet contributes its actual gain to every contained triple, with repeated triples summed. Let $M_{i,\{j,k\}}$ be that weight for three distinct marks.

* Contraction uses $M\mathbf{1}$ as seed weights. Spectral starts there and applies six normalized $MM^\top$ products using sparse terms. Integer rescaling rounds positive components up. This is a fixed iteration budget with no convergence claim.
* Residual subtracts the least-squares fit $\theta_{ij}+\theta_{ik}+\theta_{jk}$ on all distinct triples. It distributes each seed's remaining squared energy separately among neighbors at its slot and at its child. Pair moments plus sparse corrections avoid a cubic array. Five seeds already saturate the pair fit. A zero signal or unsupported fit size or range falls back to direct. Check `residual_used`.
* In the ledger, `triples` counts contributing offers of size three or four. On Startmat this is 393 offers, yielding 510 distinct triple entries before unfolding. The [operator comparison](expand_modes.md) derives the projection, tests pairwise controls and integrates over cutoff ties. We selected residual after seeing those results.

## What improved

| Experiment | Observation | Implication |
|---|---|---|
| [Historical panel](expand_frozen.md) | F,H,B recovered 415 of 454 strict supports on the first pass. Full expansion added 39. All twelve d-series rows, including d4 order checks, had no seeds. | The coverage improvement is concentrated in one donor pool. |
| [F,H,B budgets](expand_frozen.md#equal-numbers-of-new-contacts) | At four additions spectral found 12 misses, contraction six and direct two. At 16, direct found 38 and spectral 15. Residual reached 39 at 15 additions, direct at 25. | Ordering matters under a small cap. The retrospective residual advantage at full recovery saved only 0.028% of total work. |
| [Full F,H,B chart](expand_frozen.md) | Recomputed 102 internal partitions and reused 36,584. Joins fell from 40,169 to 2,601 and second-pass work from 52,490,037 to 37,526,670. | Most work precedes expansion. Plain repair was cheaper at 1,662,938,729 units. |
| [288 generated grammars](expand_generated.md) | All 4,608 final standalone runs passed exhaustive checks. All 576 warm/cold comparisons matched on frontier and winner bytes. Seed-only repricing recovered the earlier 53 to 52 case. | Exact control is feasible at small size. Unrestricted exchange reached every grammar minimum with the least aggregate work. |
| [Following admission](expand_joint.md) | A lower immediate price sometimes changed the next request and led to a worse final tree. | Compare final checked trees and independently verified bounds as well as root scores. |

## Shared Startmat run

We ran the installed public binary from `a55fc51` on F,H,B with the residual prefix of 15, one round, one slice job, 60 billion root units and 700 million proof units per attempt. The [short run](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/joint.sh) allowed 20 seconds for search and the [longer run](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/settled.sh) allowed 90. Both repaired 59,416 to **59,412 including UA 1** on the first pass. In the [longer ledger](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/settled/LEDGER.jsonl), expansion repriced 86 partitions, did 2,443 joins and returned 124 conditional supports. It consumed 35,048,180 of the root call's 1,707,835,901 work units. No expanded tree beat 59,412.

The writer committed generation one. The following ordinary enrichment left generation two pending in both runs. The longer run stopped with `repair_exhausted`. [Short replay](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/joint.replay) and [longer replay](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/settled.replay) each checked two committed snapshots and two proofs, retaining **48,615–59,412**. The [stronger archived evidence](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/validation/strongest-startmat.json) separately replayed at **52,783–59,406** for the same observations. These short proof budgets do not supersede it. A conditional grammar minimum supplies no all-topologies lower bound.

## Next experiments

[Temporal steering](NATIVE-TEMPORAL.md) now measures both first-pass and expanded trajectories in paired runs. The [held evaluation](temporal_results.md) compares their admission policies and menu orders.

* Preserve access to the first-pass and expanded derivations until a bounded downstream request has priced both. Compare against spending that same work on ordinary exchange and further search. Check whether inexpensive features predict when the extra branch pays for itself.
* Separate missing marks from a wrong pivot. [Case 57](expand_generated.md#earlier-96-cases) needs a wider neighborhood. Case 75 needs another pivot. The [structural feasibility calculation](expand_frozen.md#a-cheaper-feasibility-screen-to-test) can defer expensive candidates while leaving a fallback for other roots.
* Test the residual rule on new natural donor pools before tuning it further. Keep the contraction control, account for ID ties, and budget the first pass and the writer as well as mode construction. No scheduling score can justify pruning a global proof obligation.
