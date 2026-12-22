# A17 · searching for a d10 tree inside the surviving pieces

[Queue](A17-B17/d10-conditioned-queue.tsv) · [Projected charts](A17-B17/d10-conditioned-charts.tsv) · [Retention ablation](A17-B17/d10-preserve.tsv) · [Search](../tests/topology_family/a17_conditioned.py) · [Repair](../tests/topology_family/a17_preserve.py)

**The best tree in this exploratory sample scores 630.** No new incumbent or exclusion follows. The search did expose a failure of local pruning. Reopening an edge can make an incumbent response look expensive at its own span even when it still wins at the root. Reserving one slot when needed avoided 43 regressions and improved on plain pruning in 46 of 72 comparisons.

## Choice of cells

Use the [A16 ledger](A16-transfer.md) as the common starting point for search and [A17 exclusion](A17-transfer.md). Do not select search cells on the basis of the new exclusion results. Start from the 34 distinct terminal TBR trees in the two founder panels. For each of the 1,684 pieces compute its minimum distance to any donor, counting required clades missing plus forbidden clades present. Pool the first 32 by mass, first 32 by estimated maximum chart size, first 24 by distance and the mass leader of each of the 134 boxes. Break distance ties by mass order. Deduplication leaves 179 pieces. This selection followed exploratory cost trials.

The required clades define a nested hierarchy. At each junction project the donors to one representative of each child, using first and last tips in separate projections. Restore each representative to its full child block. At arity up to five include all local binary splits. Remove banned spans and unreachable productions before pricing. Next add all single rooted NNI contacts in this pool that keep the required edges. These contacts may recombine. Keep the two cheapest distinct Fitch responses per span, with a final reference-edge charge.

| Wave | Nonempty charts | Empty charts |
|---|---:|---:|
| Projection | 23 | 156 |
| With contacts | 178 | 1 |

The two waves required 7,787,587 response joins. The best observed score was 634. An empty projection says only that the supplied splits fail. No beam count, empty projection or failed local repair removes a global candidate.

## Preserving outside value

On the 24 closest pieces project the six closest donors, contract forbidden junctions and solve the resulting local resolutions up to arity nine. Include the best earlier witness when available. Start with the union of the repaired donors and the selected tree. Recombine, then add contacts from the admitted pool, then add contacts around the new winner. Preserve all prior offers.

At width eight compare ordinary local ordering with an extra rule. At every internal incumbent span keep its exact response in the last slot if it would otherwise be absent. A cheaper realization of that same response suffices. Inductively its children are available at no greater cost, so the parent response is available too. Minimize with the reference at the root. This guarantees a nonincreasing score when the incumbent splits are present. It need not preserve all old witnesses or find the best tree of the enlarged grammar.

| Paired observations | Result |
|---|---:|
| Protected better / equal / worse | 46 / 26 / 0 |
| Sum of ordinary minus protected scores | 48 |
| Forced responses | 97 |
| Joins, ordinary / protected | 1,774,344 / 1,774,891 |
| Pieces improving from repaired start to final tree | 5 of 24 |
| Best score, box 42 piece 1 | 630 |

Each comparison uses the same incoming menu and protected history. The 72 differences cannot be added as independent trajectory savings. Box 42 already starts at 630 after repair. Ordinary pruning returns 631 on both contact waves. The extra slot rule retains 630. Every final protected tree was checked against its clades and independently rescored. The best was exported to a physical DAG. The [first pass](../../ogi-phylo-results/larch3-A17-B17.qrfvZtIE/conditioned/) and [protected witnesses](../../ogi-phylo-results/larch3-A17-B17.qrfvZtIE/protected/) are archived.

A stronger experiment would keep this invariant in both arms, then spend the remaining slots on distinct exterior opportunities under identical resource limits. Compare independent trajectories starting at the same repaired trees. Recheck the surviving conditions after each new exclusion round.
