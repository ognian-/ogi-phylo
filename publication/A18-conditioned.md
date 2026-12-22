# A18 · Exterior responses inside the d10 cover

[Trajectories](A18-B18/d10-conditioned.tsv) · [Work](A18-B18/d10-conditioned-work.tsv) · [Joint grammars](A18-B18/d10-conditioned-union.tsv) · [SPR pairs](A18-B18/d10-conditioned-pairs.tsv) · [SPR grammars](A18-B18/d10-conditioned-hull.tsv) · [A18 membership](A18-B18/d10-conditioned-cover.tsv)

**The best conditioned tree still scores 630.** The global d10 interval remains **628–629**. A new exact quotient makes it possible to measure how much a restricted search misses. For the closest repaired tree, 73,113 legal one-step offers give a grammar with 1.717 × 10¹²⁴ named topologies under arbitrary recombination. Its minimum is 630. Its 1.585 × 10⁷⁶ minimizers all occur in a much smaller grammar. These counts apply only inside the given production menus. They remove no global score-628 candidates from the cover.

## Independent protected trajectories

Rebuild the [A17](A17-conditioned.md) nearest 24 repairs from the same 34 terminal donors, using the same six nearest projections and the earlier beam winner when beneficial. Seven pieces changed in the [A17 ledger](A17-transfer.md). Separately issue their closest surviving descendants and the largest unselected piece in each of boxes 196, 32, 72 and 61. The 35 cases overlap and serve as paired controls. Each original start agrees with A17. Every trajectory step, joint witness and SPR grammar witness still lies in a piece of the independent [A18 cover](A18-transfer.md). Search used the A17 restrictions throughout.

Both [arms](../tests/topology_family/a18_conditioned.py) retain all previous offers. Reopen all allowed rooted NNI contacts in the initial grammar, then around the most recent winner for three further waves. At each wave price every legal disjoint rooted SPR from that arm's incumbent. Give a best strict move priority. Use seeded ordering within price groups and prefer new graft clades, taking up to four strict offers, filling to eight with neutral offers and to twelve with unit uphill offers. Both arms took twelve every time. Add the entire chosen trees. Protect the cheapest direct witness at every span, allowing a cheaper realization of the same Fitch profile. Minimize at the root with the reference. Equal-cost realizations favor splits outside the protected tree to open new trajectories.

Each arm retains four responses per internal span before reaching the root. Local ordering uses inside cost. Context ordering uses inside cost plus the best completion among up to two legal outside trees. One comes from the protected tree. The other propagates from the reference down the grammar, selecting a single outside witness against a proxy child at each span. A proxy uses the protected child when available and a greedy feasible realization elsewhere. These prices guide finite pruning. Both arms compute the exterior rankings for diagnostics. Matched width, contact limits and seeds give different realized work once the witnesses diverge.

| Across 35 starts | Local | Context |
|---|---:|---:|
| Improved endpoints | 11 | 12 |
| Original 24 improved | 6 | 7 |
| Direct score units saved | 48 | 49 |
| Additional chart units saved | 12 | 12 |
| Forced responses | 7,144 | 1,181 |
| Legal SPR prices | 32,660,657 | 32,666,128 |
| Chart child pairs | 3,073,989 | 2,891,629 |

The score sums describe within-path changes over overlapping tasks. On box 32 piece 3, neither initial sweep found a strict move. Context recovered 636 from 637 in the first common menu. Local stayed at 637. A17's wider protected chart also found 636. On box 196 piece 18 local reached 648 two steps sooner. Context caught up at step four. All 35 endpoints differ in named topology between arms, with 34 score ties. Across the original 24, context beat A17 on five pieces by nine units in total and tied it on the rest. The extra SPR work and changed width preclude attributing that comparison to exterior ordering.

## Exact compression by exterior response

A tree in a menu has one unordered binary split at every internal named clade. Remove duplicates, unproductive rules and unreachable spans. Distinct derivations then count distinct rooted named topologies. All admitted trees honor the required hierarchy. Splits cannot straddle a required clade, and the menu omits banned clades.

At each span and site, compute all reachable inside Fitch masks bottom up, ignoring cost. From the reference downward, combine each exterior mask with each sibling inside mask and union over parent rules. This gives a set of possible exterior masks \(Q_s\) at site \(s\). The exterior includes the reference edge. Choices at different sites can be coupled.

For an inside response \(p\) with cost \(c\), write

\[
d_s(p,q) = [p_s\cap q=\varnothing],\qquad
b_s(p)=\min_{q\in Q_s}d_s(p,q).
\]

Use the vector of all \(d_s(p,q)-b_s(p)\) over sites and their exterior masks as the class key. Charge \(c+\sum_s b_s(p)\) when comparing members. Within a class, the charge difference is the exact full-score difference under **every coherent exterior**. This follows by cutting the joining edge, where the only extra cost is mask disjointness. No independence across sites is needed.

Keep one concrete profile with its original cost for each cheapest class, summing multiplicities on ties. A discarded dearer realization improves under replacement in every complete tree containing it. Any tied realization contributes the same final score under every completion, so one representative can carry the total count upward. Multiply child counts and sum across distinct rules. At the root only the literal reference remains, and all responses have the same residual key. The [implementation](../tests/topology_family/a18_condition_hull.py) uses bitsets of coordinates by mask. A work or state cap would leave the score and multiplicity blank. Every published chart completed.

Repricing the final union of both arms on each of the 35 cases exactly matched the better arm each time. The 35 unions used 110,378 internal classes and 270,850 child pairs, with a peak of 17 classes at one span. These counters omit the two support passes and signature construction. Each union was priced once after four waves. The result points to production discovery as the next bottleneck on this panel.

## Two searches from box 42 piece 1

The [native offline oracle](../tests/topology_family/a18_condition_spr.cpp) prices a cut and disjoint graft by combining three arms at a junction. Each site pays zero for triple intersection, one for pairwise overlap without triple overlap, and two otherwise. The remaining arm is updated along the regraft traversal. Enforce every lost required clade and every new banned clade during traversal. Constant-price columns with at most one repeated state, counting the reference, contribute 121 fixed units.

The 630 repair has 214,942 legal first moves and no strict improvement. Keep every neutral or unit uphill move. Deduplicating by the named tree digest gives 2,309 neutral and 8,351 uphill intermediates. The [two-step search](../tests/topology_family/a18_condition_pairs.py) priced 2,290,350,820 legal second moves, with no endpoint below 630. This covers disjoint named edits that respect the restrictions at both steps. It excludes ancestral graft targets and larger first rises.

Separately, take the grammar of the starting tree and every first move priced at or below a ceiling. Recombine recursively without an edit-distance restriction. Each grammar contains the preceding one.

| Ceiling | Moves | Rules | Peak classes | Child pairs | Minimum |
|---:|---:|---:|---:|---:|---:|
| 630 | 2,624 | 4,519 | 2 | 4,553 | 630 |
| 631 | 11,131 | 17,912 | 5 | 26,018 | 630 |
| 632 | 23,135 | 36,853 | 14 | 82,270 | 630 |
| 633 | 37,347 | 59,331 | 26 | 185,825 | 630 |
| 634 | 53,293 | 84,134 | 104 | 457,314 | 630 |
| 635 | 73,113 | 114,874 | 212 | 1,064,486 | 630 |

The neutral grammar contains 8.267 × 10⁷⁵ minimizers. Allowing unit uphill offers nearly doubles that count. From 631 through 635 the exact counts are identical. By inclusion, every larger grammar has **the same entire minimizing set**. This suggests separating plateau expansion from scalar score improvement. Next, materialize tied backpointers for the 631 grammar and traverse its exterior classes to nominate second-generation contacts from diverse recombinations. A new production can enlarge the exterior mask sets and split a former class. Retain the original productions and rebuild affected equivalences before reusing counts or prices.

## Checks and replay

The scanner agreed with literal application on 108 small constrained trees covering 15,732 edit attempts and 8,970 admitted moves. Compact and full-coordinate prices agreed on the first two d10 action lists and the 35 first-sweep summaries. Twelve six-tip grammars matched literal enumeration of all 945 trees each for the minimum and its multiplicity. The [audit](../tests/topology_family/a18_condition_check.py) rebuilt all 3,360 chosen edits and checked each trajectory witness against its offered rules. Independent four-state Sankoff rescored 490 distinct named trees across the seeds, trajectories, exact unions and SPR grammars. A physical tree passed the independent export parser.

The [driver](../tests/topology_family/a18_conditioned.sh) expects the earlier campaign archives and a C++20 compiler on a little-endian host. An optional third argument supplies the A18 transfer ledger. The [18 output hashes](A18-B18/d10-conditioned.sha256) omit logs and the locally compiled helper. The campaign ran the component commands separately. The combined driver was syntax-checked. [Archived outputs](../../ogi-phylo-results/larch3-A18-B18.gDtsiCTc/conditioned/) include the per-step menus as edits, tree clades and the physical witness.

```bash
tests/topology_family/a18_conditioned.sh ../ogi-phylo-results "$(mktemp -d)/run"
```
