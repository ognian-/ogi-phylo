# S31 · Constructing the families exposed by small obstructions

[Campaign 31](A31-B31.md) · [Census and minimality](S31-census.md) · [Original pilot](../../ogi-phylo-results/larch3-minimal-pilot.HnWA6NNd/README.md) · [All native calls](A31-B31/s31-repair.tsv) · [Refusals](A31-B31/s31-refusals.tsv)

**The 17-tip example now yields a complete grammar from the unchanged input.** It has 31 nodes, two top-level cases and 245,081,460,999,375 named trees at two changes. On a second obstruction the construction works with one marker per block. On a third, it preserves correlations along a chain of 63 modules using a maximum table arity of three. A weaker version of that chain still exceeds the chart limit at 17 tips.

## Research command

Use a [research build](A1-B1.md) of this checkout. `--decompose` is optional on the direct construction without an external certificate. `--factor` can follow it. Repeat the same options on verification. The ordinary commands and the public PR are unchanged.

~~~bash
data=../ogi-phylo-results
tool=$data/larch3-A31-B31.hrSfmI5A/repair/larch3
src=$data/larch3-minimal-pilot.HnWA6NNd/optimal-17.pb
dest=$(mktemp -d)
"$tool" optimal-topologies --source "$src" --out "$dest/family" --direct --decompose
"$tool" verify-topologies --source "$src" --result "$dest/family" --direct --decompose
~~~

`RESULT.json` includes the proof floors, paid site pairs and added clades. `grammar.tsv` and `grammar.json` carry the ordinary named grammar and count. The fixed reference has a charged edge to a free internal root. Every tip retains its name, including any exact copies. No history of internal states contributes a second derivation. A resource stop leaves no published family.

## Three operations

### Reserve binary markers and pair other sites

The [native prepass](../src/topology_family_decompose.cpp) groups equivalent columns by the partition of named tips, with the unary ancestor in color zero. A site with \(s\) observed colors costs at least \(s-1\). With at most one repeated color including the ancestor, every topology attains that floor. Set those columns aside.

For two multistate sites form the bipartite graph of observed color pairs, including the ancestor. Let \(e,v,c\) be the number of edges, incident vertices and components. The joint cost is at least \(e+c-2\). In the grid of pairs, subdivide simultaneous changes. Each new cell can merge at most two prior components. Connecting the observed cells therefore needs at least \(c-1\) extra cells and one fewer step than the final number of cells. Relative to the two separate floors this adds \(e-v+c\).

Spend disjoint copies greedily in site order and retain the whole binary budget. Omitting a binary clade costs at least one extra change per copy. Only a **strict** excess over a feasible upper forces that clade. Both greedy pairing and selection among tied markers can depend on column order. Every admitted clade has to pass its own proof regardless of order.

The five-tip seed has six winners and six additional losers admitted by plain daughter pooling. Put \(k\) disjoint copies on private site pairs with all other tips at A, and add \(r\) identical binary markers for each block. The joint floor becomes \(k(5+r)\). For positive \(r\), equality forces every block. Inside, keep the six correlated winners. Outside, every binary resolution is possible. The exact count is \(6^k D(k)\) with \(D(k)=(2k-3)!!\).

| Input | Previous direct chart | With decomposition | Total command work before → after |
|---|---:|---:|---:|
| 15 tips, one marker | 8,578,647 | 18,774 | 8,674,100 → 113,875 |
| 15 tips, three markers | 8,568,428 | 19,182 | 8,719,192 → 169,270 |
| 20 tips, one marker | refused | 28,998 | 244,136 to refusal → 292,875 to completion |
| 15-tip path, two copies | 9,638,274 | 9,769 | 9,793,617 → 166,702 |

Chart work includes the optional prepass. Total work also charges input processing, insertion, the initial hierarchy, grammar checks and replay. Work is the native operation meter. The experiment includes all 13 block constructions through 125 tips. The original wide hierarchy already found the markers on some large inputs. The paired comparisons isolate the additional contribution.

### Price missing splits together

The chain obstruction requires a different argument. Choose compatible binary markers, heaviest first. For each unused site \(j\), compute its separate optimum \(f_j\) on this tentative hierarchy by relaxing every junction to a palette of attachment states. The hierarchy is a hypothesis. The calculation still has to cover trees missing any subset of its markers.

At a junction choose a palette \(P\) including the incoming color. Connecting it costs \(|P|-1\), and each child chooses its cheapest incident color in \(P\). If a missing split is reinserted, the new junction may copy its parent's palette. This costs at most \(s_j-1\) additional changes. Thus after dropping \(d\) splits the residual credit above the site floor is at least

\[
\max\{0, f_j-(d+1)(s_j-1)\}.
\]

Sum this credit over unspent copies and add the packed floor. Each chosen binary marker already has a single change on the tentative hierarchy and contributes no residual credit. Add the **cheapest** \(d\) marker weights and minimize over \(d\). To test a particular omission, require \(d\ge1\) and include that marker among the \(d\) weights. This bound allows different refinements and different omitted sets to minimize separate terms. The [independent replay](../tests/topology_family/s31_bounds.py) enumerates attachment sets with an explicit incoming-edge charge and removes the target from an ascending weight list.

An early implementation accumulated the heaviest omissions first. A four-tip control with ancestor AAAAA and tips AAACC, AACAC, CCACA, CCCAA revealed the error. The corrected lower envelope is six, and the actual optimum is seven. The control now checks both values and every marker's literal omission price.

On the [marked path](../tests/topology_family/s31_census_path.py) with \(m=q+1\) modules, the variable site costs at least \(m-d\) after \(d\) missing separators. With two marker copies, any omission then costs a strict extra change. Each local module has three resolutions. The chain must contain at least one resolution that supports the transition from A to C. This gives \(3^m-2^m\) winners. Correlated states carry that condition through the direct chart. At 127 tips and \(q=62\), the grammar has 936 nodes and **1,144,561,273,421,614,122,849,094,920,619** winners. Most of the 729,404,790 command units precede the 400,087-unit chart.

With **one** marker copy, equality can survive a missing separator. The compiler deliberately leaves the alternatives open. At 15 tips the 60-million-unit run refused. A [separate larger run](A31-B31/s31-higher.tsv) spent 137,649,402 units and returned all 98,496 trees, matching every named output of the segment construction. At 17 tips the ordinary 16-way table boundary remains. The census gives a specialized symbolic solution for this family. Generalizing its handling of optional boundaries is a candidate for the next compiler.

### Compile the perfect family directly

For a site to attain its floor, the minimal subtrees joining the tips of the different colors must be disjoint, including the ancestor as a tip. Conversely, disjoint subtrees can be extended to connected color classes and the remaining internal vertices assigned without extra changes. In a binary unrooted tree two such subtrees meeting at a degree-three vertex must share an edge. A split is therefore legal exactly when it divides at most one color at each site. This criterion applies simultaneously to all sites.

Ignore all sites whose score is the same on every tree, including nonconstant singleton patterns. Name the tips differing from the ancestor at any remaining site **active**. Call a subset whole if it cuts no nonreference color class. In any perfect tree, descend from the root through splits into two whole parts. Stop at a leaf or where the daughters separate members of a nonreference class. Such a stopping subtree cannot contain a passive tip. Its path to the ancestor would meet the path between the separated members. The stopping subtrees therefore form a unique partition of the active tips, together with the passive singleton leaves.

For each active subset, the compiler tests split legality and binary feasibility. It records which whole subsets can stop and emits only live alternatives. Each partition permits every outer refinement because its units are whole. A stop with several possible whole subdivisions must still split a nonreference group at its own root. This restriction makes the alternatives disjoint. The grammar checker, exact counter, score replay and source-bound command verification all run after emission.

The compiler currently tries at most ten active tips and 128 outer partitions. More active tips, too many partitions or no simultaneous perfect resolution route to the usual chart. The 17-tip example has C,C,G,G and thirteen named A tips, with ancestor A. Either both pairs are cherries, or the four active tips form a clade with exactly one cherry of those two types. The count is \(D(n-2)+4D(n-3)\). Ten controls from 5 through 127 tips match, including noncontiguous high-word masks.

## Verification and limits

The [one-site boundary study](S31-boundary.md) covers every canonical color multiplicity at 17 tips, including the first residual arity refusals. It gives a lower bound for disjoint grammar size and a separate index using leaf insertion.

The [guard suite](A31-B31/s31-guards.tsv) checks 2,137 alignments against 220,565 literal named trees and checks 772 individual binary omission bounds. It exhausts one-column partitions through five tips and two-column multisets through four, then adds mixed weights, interacting color classes and the seven-tip ternary rule obstruction. It checks bad options, work exhaustion and a forged proof. The independent language check also matches all 28 new walk inputs and the binary cube. Cases too large to expand use structural premises, native disjointness and score replay, and the analytic counts. For the long paths the independent reader also proves that every derivation contains a transition-enabling split.

The [full-input diagnostic](A31-B31/s31-bounds.tsv) replays the same arithmetic on the original d2, d6 and d10 observations in Python. These have 195, 135 and 297 named tips, beyond the native direct chart's 127-tip limit.

| Input | Single-site floor | With pairs | With omission envelope | Feasible score | Markers proved here |
|---|---:|---:|---:|---:|---:|
| d2 | 316 | 324 | 330 | 493 | 0 |
| d6 | 527 | 542 | 550 | 853 | 0 |
| d10 | 375 | 395 | 403 | 629 | 0 |

The conditional columns in the receipts can exceed a feasible score because they assume all tentative markers. Only the minimized envelope is global. None of these standalone diagnostics advances the recorded global lower bounds. The [d10 proof work](A31-proof.md) tests interactions under much stronger existing premises.

~~~bash
data=../ogi-phylo-results
archive="$data/larch3-A31-B31.hrSfmI5A"
bash tests/topology_family/s31_repair.sh --check "$archive/repair" "$data"
bash tests/topology_family/s31_repair.sh --audit "$archive/repair" "$data"
~~~

The audit reacquires native results in a temporary directory, including the larger run and exhaustive guards. For new acquisition use the executable as the first argument and an unused `repair` directory beside the new `synthetic` directory.
