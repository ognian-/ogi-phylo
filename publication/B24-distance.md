# B24 · Choosing which starting trees to certify

[Full B23 wave](B23-enrichment.md) · [Previous distance experiments](B23-distance.md) · [Selector](../tests/topology_family/b24_distance_select.cpp) · [Overlap audit](../tests/topology_family/b24_distance_overlap.cpp) · [Replay](../tests/topology_family/b24_distance.sh)

**The three-move exclusion now covers $2.5514195255\times10^{110}$ distinct starting trees**, about 2.16 trillion times the previous count. Two support-selected languages are disjoint despite having exactly the same mandatory clades. Of their union, 66.80% lie outside B22 full.

D10 uses 297 named tips, unordered binary children and a charged reference edge. **No sequence of at most two rooted NNIs improves any of the $2.7081752045\times10^{127}$ trees in the entire B23 wave at 629.** Three moves on the full wave remain unresolved. The unrestricted d10 interval remains 628–629.

## Count the starting trees before buying the proof

B23 kept a fixed number of productions at every state and maximized the inside count subject to that cap. The reachable chart could be quite large even when an extra state occurred in very few complete trees. Here we first price each old state by its exact fraction of complete starting trees. This allows wider menus where the continuation can reuse the same states.

Let $F_i$ be the original number of accepted subtrees at state $i$, and $E_i$ its number of accepting exteriors. Propagate $E$ downward by multiplying each incoming exterior count by the sibling's inside count. Each occurrence of $i$ has a fixed named span. It cannot appear twice in a tree. Thus $F_i E_i / F_{\rm root}$ is an exact fraction. For the entire grammar these marked counts sum to 593 times the root count, including leaves and root.

The [selector](../tests/topology_family/b24_distance_select.cpp) uses two parameters, a denominator $d$ and capacity $c$. Mark a state common when $dF_iE_i \ge F_{\rm root}$. Thresholds are fixed on the original full wave and checked with integers. Then follow this bottom-up procedure.

1. For a state with any production joining two common children, restrict the menu to these productions. Otherwise keep just the highest-volume production. This fallback preserves a derivation across a rare compulsory choice.
2. Within the allowed menu rank by the product of **restricted** child counts. Break ties by the pair of child IDs. Keep at most $c$ productions and sum their products.
3. Starting at the root, remove unreachable states and emit the remaining grammar with the original named spans. The selected language preserves the state distinctions even where multiple states share a span.

The ranking maximizes counts inside the chosen capacities and common-child rule by monotonicity of the child products. It does not optimize the size of the reachable grammar or the cost of the proof. A preliminary sweep of projected menu sizes and approximate counts informed the choice of parameters. The exact calculations reconstruct both support and selection independently of those pilot numbers.

[Baseline counts on the same B23 wave](A24-B24/d10-distance-baseline.tsv) apply B23's original fixed-cap ranking with no support screen. Those rows are sizes only. The [RF calculation](A24-B24/d10-distance-rf.tsv) uses every remaining production after selection. A local combination in the selection ledger is one choice of a production followed independently by one child production or no expansion at each child. This is a structural diagnostic. The RF ledger records actual work separately.

| Minimum child support | Capacity | States | Products | Starting trees | Minimum in the RF ball |
|---|---:|---:|---:|---:|---:|
| None | 3 | 6,771 | 17,521 | $1.32592\times10^{77}$ | Unpriced |
| None | 4 | 26,468 | 99,060 | $1.02907\times10^{90}$ | Unpriced |
| None | 5 | 61,090 | 290,726 | $1.48869\times10^{98}$ | Unpriced |
| 1/1,000 | 10 | 10,410 | 66,204 | $1.17791\times10^{102}$ | 629 |
| 1/2,000 | 14 | 18,609 | 174,784 | $2.55142\times10^{110}$ | 629 |

The first panel, with $d=1{,}000$ and $c=10$, kept 10,410 states and 66,204 products. There were 367 fallback states. It reached $1.1779084\times10^{102}$ starting trees and a minimum of 629. The previous [B23 calculation](A23-B23/d10-distance-rf.tsv) with capacity five on B22 had reached $1.1819195\times10^{98}$ starts with 90,968 states and 438,943 products. Both the source and the selection changed. The new proof tested 129,783,400 products of search entries compared with 593,235,073 previously. The peak number of entries at a single state and contraction budget increased from 1,981 to 6,288, so narrower support can concentrate work locally.

On the **same B23 source**, that first panel represents 7,912 times the fixed-cap-five volume with fewer states and products. The second panel used 320 fallback states. It examined 1,792,957,680 products of search entries with a peak of 9,806 entries and 75,659 exact exterior records. A wider menu at a frequently visited state can thus be expensive even when relatively few states are needed. Neither comparison is matched for computational work.

## Check the selected language and search three moves

The [independent language product](A24-B24/d10-distance-overlap.tsv) matches equal named spans and identical cuts, then sums products of the synchronized child counts. At each matched clade the state transitions of each grammar are deterministic. State IDs across grammars have no shared meaning. The root intersection with B23 must recover the entire selected count. The reverse pass independently accounts for the mass of all 593 marked vertices per common tree. A second intersection against B22 full measures which selected starts are new. Different parameter choices can overlap.

Here the product of the two new panels is empty. Their [union](A24-B24/d10-distance-union.tsv) includes $1.7044209965\times10^{110}$ starting trees outside B22 full. This does not imply disjoint *neighborhoods* or count endpoints.

An [independent Python readback](../tests/topology_family/b24_distance_shared.py) proves the disjointness even after dropping every state distinction. The two panels have 10,122 spans in common, including identical sets of 415 compulsory spans counting tips and root. Starting at the tips, a span can support a common tree only if a shared split has two children already able to support common trees. This leaves 8,338 spans. The [smallest compulsory failure](A24-B24/d10-distance-mandatory.tsv) has 34 tips. All ten splits of the first menu are also present among the second menu's fourteen. For [every one of the ten](A24-B24/d10-distance-witness.tsv), one child fails the recursive test. Consequently expanding capacity and relaxing the support screen together can replace the entire starting language.

Use the [B23 contraction algorithm](../tests/topology_family/b23_distance_rf.cpp) without any further menu cap. Contract up to three old internal edges and resolve the resulting multifurcations arbitrarily. Half the rooted Robinson–Foulds distance counts the lost old clades and is bounded above by the number of rooted NNIs. The contraction search therefore covers every endpoint of three or fewer rooted NNIs. It can cover additional endpoints as well.

Every original production is a common choice for all sites. Up to five visible branches are keyed by complete response vectors. A hit using the entire budget is compared against actual accepting exteriors. If the third contraction opens a child, its sibling and upper exterior remain a pair until refinement. In particular, combining them first could miss an improving resolution. As in [B23](B23-distance.md), replacing private tip bases by the set of nonprivate bases subtracts exactly 149 on every topology. The price reported here includes that offset. A minimum over a neighborhood does not count how many different trees lie in it.

## Two moves on the full wave

The [complete expansion](A24-B24/d10-distance-expanded.tsv) refines 377,808 compact states and 11,559,211 compact products to 2,316,434 states with full Fitch responses and 239,120,108 products. It checks every parent span, count and charged root score. The proof uses all of these states independently of the three-move selection.

The projection saw 2,173,926 raw states with more than one possible exterior mask at some site. Across these states 18,015,942 individual cells varied. There were 1,488 distinct complete subtree mask vectors, the same count as in B22. The number of ordered child-vector pairs increased from 113,673 to 115,363.

The [adjacent test](A24-B24/d10-distance-adjacent.tsv) examines the two orders and both orientations at each of two incident edges, in both [chain and balanced shapes](A24-B24/d10-distance-shapes.tsv). The [separated test](A24-B24/d10-distance-separated.tsv) bounds the effect of a second rotation on the exterior of a first one, returning to named products at their [joint placement](A24-B24/d10-distance-bounds.tsv). Projecting the possible exteriors separately by site is conservative for an exclusion. The first rotation is allowed to raise the price. Two operations on the same edge return to the start or reduce to one operation.

The adjacent test covered 979,195,224,795,648 orientations. It needed 89,998,427 complete windows and produced no negative bound.

The other sweep covered 514,560,146,406 single orientations. Of 11,886,605 candidates needing explicit prices, none improved on the original exterior. The relaxed exterior after another move left 3,136,600 orientations in 961 groups that could still save a change. There were 9,420,995 attempts to propagate the changed response. Of 73 retained messages, 62 merged with existing ones. The resulting 972 messages including the initial groups led to 4,592,705,576 separated queries and 11,567,059 complete bounds, with zero negatives. Together the sweeps exclude an improvement throughout the two-move neighborhood.

The [marked-choice tally](A24-B24/d10-distance-coverage.tsv) distinguishes starting trees and identifies the commuting orders of separated moves. It gives $1.59782\times10^{130}$ singles, $8.11276\times10^{130}$ ordered adjacent choices and $4.65704\times10^{132}$ separated choices. Endpoints can repeat. The [compact check](../tests/topology_family/b24_distance_overlap.cpp) sums the mass of each compact production multiplied by the number of incident edge pairs at its parent. This agrees with the raw bottom-up counts on both B22 and B23.

## What to try next

The 34-tip obstruction suggests preserving already certified menus at compulsory spans when widening the search. For each proposed change, compute the exact local product intersection to charge only the newly covered starting trees. Compare this policy to deliberately selecting disjoint languages. Reuse an old contraction table only if the corresponding interior menu and all relevant exterior records still agree. Measure search entry products and maximum table sizes as well as root volume. The second panel shows why state count alone cannot price a proof.

## Reproduction and checks

Use a C++20 compiler, GMP and Python 3.11 or later.

~~~sh
tests/topology_family/b24_distance.sh /scratch/b24-distance ../ogi-phylo-results
~~~

The adjacent port control independently tested 6,075,000 two-step changes and 3,037,500 first-step changes over all 759,375 five-mask inputs. The [Sankoff controls](../tests/topology_family/b23_distance_sankoff.py) reproduced the [64 previously checked minima](A23-B23/d10-distance-sankoff.tsv) on small multistate languages.

The measured campaign ran in stages under the A24/B24 archive's distance directory. The two-move passes used the unchanged B22 binaries. The driver rebuilds the standalone checkers, verifies pinned inputs, regenerates scratch files and checks [deterministic receipts](A24-B24/d10-distance-pins.sha256). It deletes the large raw grammar and cache. Reserve 10 GiB of scratch disk and 13 GiB of available memory for a serial run. Host contention and clock throttling preclude a matched speed claim.
