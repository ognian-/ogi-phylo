# A15 · When to acquire a new grammar

[Research plan](strassen-A14-A15.md) · [Early histories](strassen-founders.md) · [Native exchange test](A14-exchange.md) · [Full logs and forecasts](../../ogi-phylo-results/larch3-A15-B15.PsYgo0iE/temporal/)

**Two alternatives at one 294-tip clade explain the last point in an early d10 grammar.** Each occurs in exactly half of its trees scoring 629. Without either, the best score is 630. A later test finds **14 of 93** direct 629 witnesses that retain the clade and use neither alternative. This is a useful target for acquiring missing productions and a concrete reason to keep exploration outside the current grammar. Unrestricted d10 remains 628–629.

## What to buy

Take the ten starting trees from the archived paid TBR walks and their ten first successors. Keep one bit per subset of these twenty donors. A named split permits exactly the subsets containing one of its donors. At each joint Fitch profile and price, intersect the permitted bits with both child masks and union across tied constructions. Charge the reference. For each bit take its first reachable final price. The 11,015 profile joins solve **all 1,048,575 nonempty subsets**. The bit width is exponential in donor count.

| Pool | Cheapest input | Best recombination | Subsets attaining that minimum |
|---|---:|---:|---:|
| Initial ten | 634 | 630 | 256 / 1,023 |
| Ten first successors | 633 | 629 | 256 / 1,023 |
| All starts plus optional successors | 633 | 629 | 960 / 1,024 |
| Any mixture | 633 | 629 | 565,248 / 1,048,575 |

[Subset audit](A15-B15/temporal-donors.tsv) · [Eight inclusion-minimal winning sets](A15-B15/temporal-supports.tsv)

Every winning mixture needs both `52-menu` and `57-menu`, with either observation allowed for each lineage. The two starting trees already give 630. Combining the **first successor of 52** with the **initial 57** reaches 629 with 16,777,216 optima. The cheapest TBR extension keeps both initial trees and adds the first successor of `12-menu`, obtaining 1,857,520,926,720 optima. That extension cost 1,082,940 archived TBR units. Its native grammar construction and replay cost another 63,966,569 and 63,972,567 native units. These are separate meters. This retrospective screen excludes initial acquisition and uses all probes to identify the cheapest subset. Each minimal set passed an independent score histogram with Sankoff witnesses and native construction and verification.

The [rule audit](A15-B15/temporal-rights.tsv) multiplies the outside count of each accepting parent by both child counts to find every newly productive split. Forty were absent from the ten initial trees. Three of these occur in multiple first successors. A separate [joint count](A15-B15/temporal-faces.tsv) on the twenty-source pool tracks all three indicators on every tree. Bits 2 and 4 are the two alternatives at the same parent. The first separates 257 and 37 tips, the second 260 and 34. Bit 1 is on a different 15-tip clade. The four nonzero optimum frequencies for masks 2, 3, 4 and 5 are respectively 6/19, 7/38, 7/38 and 6/19. Marginal independence of the two decisions would predict 1/4 each.

## What transfers to fresh starts

Across [15 matched panels](A15-B15/temporal-cross.tsv) of seven trees each, evaluate all 127 nonempty subsets per panel. The historical pair `52-menu` and `57-menu` is the [only pair](A15-B15/temporal-transfer.tsv) matching the seven-tree price on all twelve near and far panels. Eight other pairs succeed on eleven. Overall, 205 of 252 pair-panel comparisons match. All pair and seven-source prices for the selected pair were independently checked with native exchange and replay.

* Four near panels move from 631 to 629 and two to 630. Four far panels move from 640 to 638 and two to 639. Neither distant perturbation improves by pooling. The ordinary direct search reaches 629 on at least one tree in each near and far panel.
* Across the twelve panels the pair grammar costs 172,547,581 native construction units versus 2,667,629,896 for all seven. Verification adds 172,645,707 for the pair. The table reports direct search work separately. The smaller grammar can lose many tied trees.
* This comparison reuses historical lineages. In a separate [contact audit](A15-B15/temporal-contact.tsv), the 105 fresh direct endpoints all retain the named parent. Fourteen reach 629 through another split. Overlap between perturbations prevents an independent success-rate interpretation.

## What persists in time

The [trailing maps](A15-B15/temporal-windows.tsv) keep each walk's last two affordable observations at each checkpoint. Fix proper clades present initially on two or three trajectories. Compute the boundary spans of observed triangles and of triangles with all three edges observed. For two successive windows project both flag spans modulo observed boundaries in their **union**. The intersection dimension is the sum of image dimensions less the dimension of their sum. The [earlier cumulative experiment](strassen-windows.md) used nested windows.

For support two, the missing-witness ranks are 30, 27, 20, 10, 10 and 10. Filling only missing triangles attainable at the window grammar minimum leaves 5, 4, 3, 0, 0 and 0. Unrestricted recombination in the same grammar fills every independent class in every window, even while individual triples remain impossible. For support three, the single class at 6M vanishes in the union with its preceding window.

An independent query bit follows every historical edge and missing triangle. The common-clade test localizes structural absences. At the grammar minimum we also partition by accepting sibling signatures. In these frozen vertex sets **every missing triangle whose three edges are attainable at the minimum is attainable jointly there**. This differs from the retrospective seven-winner panel. The vertex set and donor population matter.

## Can a spectrum predict delayed gains?

For each decision use the ordered occurrences `(parent, first, reply)`. On the synthetic histories these are neutral parent and named improving splits. On fresh d10 they are a first action or ordered pair and the second edit's cut and destination. The incidence column contains three positive entries. The oriented boundary column contains the three signed edges of this ordered face. For either matrix A, apply

\[
K=A^\top D^{-1}A/3,
\]

where D counts each row's occurrences. Repeated columns retain their multiplicity. Separately transport a signal from paths starting at the current reply, averaging over available paths. Reverse transport swaps the roles. These links indicate shared names and confer no edit legality. Compute local means and root mean squares after one and four applications to the second gain, the change in gain and the constant signal. Matched controls shuffle reply identities within a founder, preserving their frequencies and avoiding loops.

Fit ridge on within-founder differences with equal founder weight and standardized penalty 0.25. Fit each operator to the remaining direct residual. Keep the original features intact. Direct inputs include paid gains, reply availability, overlap and physical grammar changes on the synthetic sample. The d10 inputs instead summarize the actual second-step menu, gains, profile changes, latent contacts, disjointness and mixed contrasts.

**Fresh d10.** Hold out every lineage with the same numeric prefix together. The complete historical labels cost 786,906 probes. The common prefix costs 1,010 per start for the full initial NNI scan, six unavailable actions and 414 ordered tests. Retain the best paid tree including stopping. Only 16 of 105 starts can improve in the third step, each by one point. Buying all third steps under a single chosen first action finds 13 by price and 16 by direct, every operator and all shuffles. Buying just one ordered pair's 22 probes finds 12 by price, 13 by direct and 13 by each unshuffled operator. Across the 16 informative starts incidence raises mean access AUC from 0.963 to 0.969. Direct and incidence both find all 16 within eight pair scans. [All controls](A15-B15/temporal-d10.tsv) report additional probes and rankings.

**Synthetic founder holdout.** Train on the [prior experiment](../docs/atg/memory_temporal.md) with 474 late and 116 early labels. Fit the clocks separately and transfer to the two held caps for each schedule. Forecast all 468 candidates on the independent roster, pool symmetric equal-price forecasts and grade only the 165 measured candidates on 63 founders. One founder had no offer. A full-menu proposal outside the paid set has unknown performance. The [score table](A15-B15/temporal-scores.tsv) reports these unsupported choices, paired errors, eight-job regret and regret at the last checkpoint affordable at 64M suffix work. Each forecast measures relative ranking within founder.

| Rule | Early 1M | Early 5M | Late 1M | Late 5M |
|---|---:|---:|---:|---:|
| Refit direct | 163 | 76 | 53 | 49 |
| With incidence | 152 | 71 | 51 | 47 |
| With shuffled incidence | 152 | 71 | 53 | 49 |
| With signed boundary | 175 | 82 | 54 | 50 |
| Archived direct | 106 | 60 | 53 | 39 |
| Archived direct plus forward correction | 68 | 67 | 55 | 41 |
| Same with shuffled transport | 116 | 66 | 53 | 39 |
| Archived direct without reply summaries | 97 | 67 | 39 | 36 |

The last comparison applies the same learned offset to a different baseline. On early 1M it changes ten measured choices, winning six and losing two. One founder contributes 23 of the 38 saved points. Two of its full-menu forecasts are unmeasured. At 64M the measured regret falls from 94 to 56. This gain reverses on every other clock and on early 1M with the physical direct baseline. The 41 methods include exploratory combinations on a previously examined holdout. The next test should preregister forward reach on a clock with early access and pay for its entire nomination set.

## Other discovery controls

The [witness replay](A15-B15/temporal-witness.tsv) traces six archived schedules each on d1, d3 and d4. Among clades with at most 32 named tips and at least three concrete genotypes, none on d1 or d3 and just two per d4 witness have connected Hamming-one graphs. None have a spanning-tree exchange cycle. In the two [prepared Startmat grafts](R19-graft.md), 919 and 936 connected cuts become 932 and 942. All eight cyclic cuts persist in each. For a fixed exterior parent, connecting the nearest observed genotype and spanning the graph realizes the number of distinct genotypes less one plus the attachment distance. The path to the first observed genotype and the other distinct genotypes give the matching lower bound. No tested single contact beats the stored assignment. Overlapping cuts, repeated genotypes and binary refinements preclude interpreting cycle rank as a count of topologies. These are warm controls.

## Reproduce

Use the A15 founder outputs including the full orders, search and direct runs. The [pinned executable](../../ogi-phylo-results/larch3-A14-B14.nva7PCJK/replay/larch3) runs the exchange producer and verifier. Python uses the standard library for offline analysis only. Full forecasts, individual decisions and subset ledgers stay in the archive.

```bash
set -eu
a=../ogi-phylo-results
b="$a/larch3-A14-B14.nva7PCJK/replay/larch3"
f="$a/larch3-A15-B15.PsYgo0iE/founder"
d=$(mktemp -d)
p=tests/topology_family/a15_temporal
python3 -B "$p.py" "$a" "$d"
python3 -B "${p}_witness.py" "$a" "$d"
python3 -B "${p}_windows.py" "$a" "$d"
python3 -B "${p}_donors.py" "$a" "$d" --native "$b"
python3 -B "${p}_rights.py" "$a" "$d" --founders "$f"
python3 -B "${p}_cross.py" "$a" "$f" "$d" "$b"
python3 -B "${p}_actions.py" "$f" "$d"
for file in publication/A15-B15/temporal-*.tsv
do
  cmp "$file" "$d/${file##*/}"
done
```
