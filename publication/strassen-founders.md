# What box 42 tells us about a d10 founder

**The 32 perturbed warm starts recovered 629 equally often inside and outside
box 42.** All 23 final 629 witnesses in [A4](A4-B4.md) matched the box.
Nine already scored 629 at entry. The [archived trials](A4-B4/optimize.tsv)
give a useful check on interpreting the final concentration.

| A4 start | Started in 42 | Started elsewhere or unmatched |
|---|---:|---:|
| Warm controls reaching 629 | 9/9 | — |
| Warm, 12 more clades released | 7/16 | 7/16 |
| Cold controls reaching 629 | 0/9 | — |
| Cold, 12 more clades released | 0/15 | 0/17 |

The 82 rows use 71 byte-distinct starts and share shuffles. These are
descriptive frequencies. The start label tests displayed clades, including
on polytomies. Box 42 requires 22 clades and bans 38 in the [A13 broad
partition](A13-d10.md), built for a hypothetical 628 tree. Matching a
629 tree to its clade predicates confers no proof at either score.

## Recombining seven founders

The [ten archived TBR trajectories](../docs/atg/horizons_signal.md) supply
79 observations including the starts and final scans. All match 42. They
span 69 distinct topologies and 69 site cost vectors at scores 629–640.
Seven trajectories finish at 629. Each of those trees has 295 proper
internal clades on 297 named tips. Their union has 812 clades and their
intersection 136. Moving between two endpoints loses 101–134 clades
(median 118).

Give each clade one bit per endpoint in ledger order, starting at the low
bit. The 78 distinct nonconstant signatures yield 6,090 unordered triples
with a witness for each pair and none for all three. The first triple in
numeric order is 3, 5, 6. Its pairs occur respectively in `12-menu`,
`34-menu` and `48-menu`. Choose the smallest clade for each signature,
breaking ties by numeric tip mask.

Pool the observed unordered child splits at each identical named parent.
This permits new combinations. Each tree determines its root split and
recursively both subtrees, so counting products of child counts and
summing over splits counts each topology once. Every generated clade was
observed. Every mandatory proper descendant stays wholly in one child
until reached, since all the source trees display it. Apply the same rule
as a filter to require the three additional clades.

| Grammar | Profile joins | Named binary trees | Trees scoring 629 |
|---|---:|---:|---:|
| 813 parents, 975 splits | 2,400 | 7,689,101,093,520,633,180,979,200,000 | 2,756,148,702,220,415,328,583,680,000 |
| Require the triple | 2,359 | 244,098,447,413,353,434,316,800,000 | 87,496,784,197,473,502,494,720,000 |

**The triple occupies exactly 2/63 of every score class from 629 through
633.** Its historical absence predicts neither impossibility nor a shift
in this score distribution. The chart keeps the full Fitch mask vector
and internal cost on one shared topology, retains every cost and charges
the reference edge. It checks structural totals separately and rescores
one witness per final state by Sankoff. Counts apply only to this enriched
grammar. Physical DAG display still requires a shared physical witness.
The [global interval](R21.md) remains 628–629.

## A test for useful distinctions

[Campaign XVII](../../strassen/composition/campaign17.md) asks whether
histories with the same observations admit a common optimum, ties included.
Apply this to a fixed budget and finite edit menu. For each history keep
all first actions attaining its best verified continuation, including
stopping when tied. Exclude illegal actions. Intersect the sets over
histories. An empty intersection identifies a decision the summary cannot
always get right. Save the smallest such group and the first affordable
observation that separates it. Distinguish incomplete scans from exhaustive
menus. Record topology, accumulated productions, cursor and budget.

* Pair new release masks and shuffles, grouping duplicate starts. Match
  warmness and initial deficit. Track movement across boxes without
  restricting moves. Measure time to recover 629 separately from reaching
  628. Test neutral edits in both legal orders, then move the window or
  allow a distant third edit. Record newly legal actions and changed edge
  messages. [Two TBR moves](../docs/atg/stitches_signal.md) already failed
  from one 629 anchor through intermediate price 631. The [five-unit
  barrier](../docs/atg/horizons_growth.md) concerns final 628 site costs
  relative to its specified anchor.
* For d1, d3 and d4 include [two-ended reconnection](../docs/atg/turns_signal.md)
  and compare with seeded neutral, direct and [fixed and switched
  schedules](../docs/atg/horizons_results.md). Charge every probe,
  failed order and verification. Use [the two equal-price Startmat
  grafts](R19-graft.md) as a warm replay check. Evaluate on new founders
  before using any feature for steering.

## Reproduce the [audit](strassen/d10-founders.tsv)

Run from the checkout with sibling `ogi-phylo-results` archives
`larch3-A4-B4.VoyOAP9S`, `larch3-A13-B13.Qmik1IPg` and
`atg-horizons.MyeWrJQf`, or supply their common root as an argument.

```bash
python3 -B tests/topology_family/strassen_founders.py | diff -u publication/strassen/d10-founders.tsv -
```
