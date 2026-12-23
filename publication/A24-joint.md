# A24 d2 · Conditional branch costs on one resolution

The supplemental upper bound on the number of named rooted binary optima at the certified score **493** falls from **8.064648 × 10¹³⁴** to **1.036401 × 10¹³²** across the original 97 boxes. This is a **778.14×** reduction, with **141.26×** from the five requested substitutions alone. The [constructive lower count](A18-B18/d2-union.tsv) is unchanged. The [exact assembly](A24-B24/d2-joint-upper.tsv) preserves box 99, leaves 88 contributions untouched and reports the requested five substitutions separately.

| Box | A23 | A24 |
|---|---:|---:|
| 107 | 6.291234 × 10¹³⁴ | 9.192078 × 10¹³⁰ |
| 108 | 7.266807 × 10¹³³ | 1.205517 × 10¹⁰⁶ |
| 128 | 6.285606 × 10¹³³ | 1.650701 × 10¹⁰⁹ |
| 3 | 2.020575 × 10¹³³ | 6.297705 × 10¹³¹ |
| 129 | 1.662422 × 10¹³³ | 4.459057 × 10¹⁰⁵ |
| 91 | 2.906709 × 10¹³² | 4.855084 × 10¹²⁹ |

The first step applies [A23's mixed-branch tests](A23-joint.md) and clipped pairs to boxes 108, 128, 129, 9, 78 and 76. Extending the available excess range on pair 23 from one to four in box 91 also helps materially. The [pair charts](A24-B24/d2-joint-pairs.tsv), [prices](A24-B24/d2-joint-mixed.tsv) and [splice points](A24-B24/d2-joint-tails.tsv) give these seven contributions. The resulting total is the `pairs` column. The remaining columns explore boxes 107 and 3.

## A third measurement on the same branches

The [native chain recurrence](A24-d2.md) measures three binary Fitch scores simultaneously. Group indices are one-based. Box 107 releases slot 5 of group 1 and slot 11 of group 4, using zero-based slots. A released observation can only reduce the projected score. Three [literal resolutions](A24-B24/d2-joint-witness.tsv) with exactly twelve credits show that low scores on groups 1 and 2 can coexist with a high score on group 4, and conversely. These are resolutions of the relaxed junction. The witness claims no lift to a full optimum.

Write $C$ for distinct-site credit, $T$ for its target, and $s=C-T$ for the allowance. Group $g$ charges $p_g=m_g\max(0,f_g-2)$ for a binary projection of score $f_g$ representing $m_g$ sites. Any surviving resolution satisfies $\sum p_g\le s$. In box 107 at $C=T=12$ the leading pair admits $5.323\times10^{134}$ resolutions. Requiring all three scores at most two leaves $5.858\times10^{129}$. In box 3 the same calculation at $C=T=21$ gives $1.311\times10^{133}$ and $7.158\times10^{130}$. Box 3 uses all eight A23 mixed grants. Its [chain adapter](../tests/topology_family/a24_joint_chain.py) exchanges the first two axes and reverses one color convention to fit the same ten states without releasing any observations. The `coupled` column adds these [direct prices](A24-B24/d2-joint-slices.tsv).

## An optional split can spend its own credit

Consider a credit at site $i$ and a second site $j$ already charged two changes with no one-change grant. Suppose each possible credited cut of $i$ separates a side containing forced observations of both colors at $j$. When that cut is present, a path inside its mixed side must pay one change. On the other side select one representative per pure incident branch. Their connecting paths avoid the first path. If these representatives require two or more changes, $j$ pays at least three, cancelling the credit at $i$.

A one-change exterior requires a separating edge. We enumerate its possible clades, accounting for indifferent slots and assigning the entire mixed side to either side of the separating split. Let $Y$ indicate display of any such clade across all candidate cuts. The combined charge for the two sites is at least $4-Y$. Indeed when $i$ earns no credit the old charge is four. When it earns credit and $Y=0$, the extra change at $j$ is compulsory. Thus we can **replace** the old grant by $Y$ in the ordinary signed chart, even when some successes of $Y$ occur without the original credit. This last case makes the new credit potentially larger than the old one.

The [replacement routine](../tests/topology_family/a24_joint_exchange.py) verifies the mixed paths, enumerates every completion and rejects repeated site charges. In box 107 the ordered pairs are (427, 1042), (424, 862), (926, 23), (214, 1179), (340, 535), (550, 274) and (655, 1171). We use either three or seven from this list. Box 3 uses (457, 337) and (157, 788), distinct from the eight existing activations and all measured groups.

## Count the survivors of several necessary tests

* **Credit intervals.** After $k$ replacements a resolution in old slack interval $[a,b]$ has new slack $u\in[a-k,b+k]$. Any charged subtotal common to the two inequalities is bounded by $\min(b,u)$. Sum these upper bounds over the reachable nonnegative new buckets and optimize a partition of old slack. The `exchange` column applies this to the A23 contributions. The [partition ledger](A24-B24/d2-joint-cover.tsv) and [shifted counts](A24-B24/d2-joint-transfers.tsv) preserve the winning terms. Overlap between contributions only increases an upper bound.
* **Price tuples.** In box 3 enumerate affordable vectors of prices for groups 12, 3, 4, 6 and 7, with group 4 a multiple of two. For instance at slack one, group 4 costs zero. Either triple 124 costs zero or the whole allowance goes to pair 12, forcing triple 347 to cost zero. At higher allowances we solve a [weighted set cover](../tests/topology_family/a24_joint_cover.py) over affordable vectors. An offer `k/groups/cap/p/h` covers vectors of measured price $p$ and total spend at least $h$. Its cost counts that bin across reachable new credits with $u\ge h$. The actual total spend is always computed with physical multiplicities. The second 347 profile measures the slice with zero excess on group 7 and at most one excess on group 3. A temporary weight of two excludes positive excess on group 7. The cover uses this observation only on that slice, retaining the actual weight of one for affordability. The [receipts](A24-B24/d2-joint-tuples.tsv) cover every vector through slack ten or fall back to the earlier certified slice. The `intervals` column pools this cover with direct triple and replacement estimates.
* **Price bands.** Below the multiplicity of group 4, its excess must vanish. Partition the old prefix by the exact price of pair 12 and both scores clipped at two. For the cell of price $p$ every replacement must yield $u\ge p$. Its count is therefore bounded by the minimum across all complete measurements of that cell, including triples. Adding these cell minima and the old suffix yields the `best` column. In box 107 the [selected bands](A24-B24/d2-joint-bands.tsv) for old slack zero through three leave a [prefix](A24-B24/d2-joint-prefix.tsv) far smaller than the remaining suffix.

## Verification and limits

The [audit](../tests/topology_family/a24_joint_report.py) checks overlap, earlier margins, independent generating-function pair totals, inclusion–exclusion for each all-score-one triple and every credit at all-score-one in 107. Box 3 uses the unconditional intersection check. The conditional inversion there exceeded its component limit. A trial to raise chain 124 in box 3 to allowance one reached the 6,480 MiB cap. No partial chart contributes. The [small controls](../tests/topology_family/a24_joint_small.py) check all 10,395 named eight-terminal resolutions including 630 triggered failures, 315 triggered successes and 2,358 successes without the trigger. They also check eight synthetic price populations and eleven rejected mutations.

Box 3 now contributes 60.77% of the total. Its largest remaining exposures are credits 23, 29 and 30. A useful next test would measure a second excess on 347 with a separate histogram for a positive excess on group 7. Boxes 43, 107, 103 and 63 contribute a further 29.14%. In 107, old slack four and above accounts for 97.17% of its remaining contribution. The triple chart would benefit most from measuring a positive excess on group 4 there.

The frozen run takes a new output directory and checks the signed histogram hashes before all pricing and witness checks. The fresh run regenerates the new profiles serially using two CMake test executables and the pinned earlier archives. It includes the expensive 107 allowance-two chart. Python remains part of this research workflow.

~~~sh
R=../ogi-phylo-results
tests/topology_family/a24_joint.sh "$R" /tmp/a24-joint-audit "$R/larch3-A24-B24.zSsgzIxi/joint"
A24_JOINT_TOOL=build/test_topology_family_joint_prices \
A24_CHAIN_TOOL=build/test_topology_family_joint_chain \
  tests/topology_family/a24_joint.sh "$R" /tmp/a24-joint-fresh
~~~
