# A lower bound from nested Hamming shells

**The Startmat research interval is 52,738–59,420** with the independently verified literal witness, or **52,738–59,423** with the Source alone. The bound is unrestricted over topologies with the pinned observations and fixed unary ancestor. The new lower endpoint uses standalone proofs on two disjoint sets of columns. Larch3's unchanged automatic receipt still says 48,615.

The first advance, **52,274**, keeps the native partition. A [second experiment](#changing-the-projection) permits distinct observations to coincide on the retained side. It gains another **464** even though the retained floor falls. Its proof uses only distances, connectedness and disjoint pairs and triangles of incompatible sites. No optimization solver is needed for replay.

## Construction and proof

Keep a subset of the original coordinates and project every named observation and the reference onto it. Deduplicate only for this calculation. Let $G$ be the resulting set in Hamming distance $d$, and $k=|G|$. Subdivide any tree edge changing several projected coordinates into unit steps and contract zero steps. Its image is a **connected** graph containing $G$. If this graph contains $p$ distinct additional points, the projected cost is at least $k+p-1$, even with backtracking and repeated labels. The unary ancestor can be one of the repeated labels.

At integer radius $r\ge 1$ connect observed points at distance at most $2r-1$. Use the connected components as candidate sets. Skip the layer if there is only one component. Select any collection whose distinct members have minimum cross-distance strictly greater than $2r$. Write $m_r$ for the number selected. Then

$$
\operatorname{cost}_{\mathrm{kept}}\ \ge\ k-1+\sum_r m_r.
$$

1. A selected component $C$ is proper. Every observation outside $C$ is at least $2r$ away. A unit path to any such observation must hit $d(z,C)=r$ because this distance changes by at most one per step. The point $z$ is unobserved.
2. Two charged components at the same radius cannot share a witness by the triangle inequality. The strict comparison matters. For 00 and 11, 01 can serve both at radius one.
3. For $r<s$, a smaller component $C$ either lies inside the larger component $D$ or is disjoint from it. In the first case $d(z,D)\le r<s$. In the second, $d(C,D)\ge 2s>r+s$. Both exclude reuse. This is what permits **addition across layers**.

The [original design](../../TOPOLOGY-CERTIFICATION-PLAN.md#connector-bounds) already proposed disjoint shells. The [small-block Python implementation](../../tools/topology_score_only/forced_block_bounds.py#L225) chooses radii about fixed unit components. [Native packing](../../src/topology_certify_connector.cpp#L312) uses separated isolated points. The change here is to **merge nearby components as radius grows**. A cluster with many internal short edges can earn a fresh outer shell even if none of its members can afford that radius alone. Consider two distant pairs, 000000, 110000, 001111, 111111. Fixed unit components have maximum radius one. The new rule gets two witnesses at radius one, then one around an entire pair at radius two.

No spectral theorem is required. This is an elementary, finite cut-counting argument inspired by integrating obligations across thresholds in [ATG's cut formula](https://github.com/openai/math/blob/0a7d702ba75db81ba09de7600adeefcd637588c1/preprints/Arithmetic-tensor-geometry-December-11-2026/build/main.tex#L6991-L7048). It works in a different metric. It makes no claim that a tensor wire costs one mutation.

## What changed on Startmat

Use the [private native panel](../../../ogi-phylo-results/topology-native-port.XbBPZMJT/REPORT.md), including 33,039 names and the reference. The second native projection excludes exactly the 6,105 one-based sites in its complement records. There are 33,040 distinct points before **and** after projection.

| Quantity | All coordinates | Retained coordinates |
|---|---:|---:|
| Unit-distance components | 15,517 | 10,671 |
| Charged at radius 1 | 12,967 | 9,127 |
| Charged at radius 2 | 3,306 | 1,753 |
| Charged at radius 3 | 936 | 461 |
| Charged at radii 4–12 combined | 564 | 261 |
| Projected floor | 50,812 | 44,641 |
| Separately checked complement | 0 | 7,633 |
| Unrestricted floor | **50,812** | **52,274** |

The retained counts are 9,127, 1,753, 461, 164, 62, 22, 8, 3 and 2, totaling 11,602. The remaining layers tested have just one component. Thus 33,039 + 11,602 = 44,641. The [native complement verifier](../../src/topology_certify_verify.cpp#L273) recomputed 6,824 singleton units + 781 cover units + 28 projection units. Replace the former retained 40,982 in the same partition. The new result gains 1,184 from switching to all components at radius one, and 2,475 from larger radii. Combining the full-coordinate bound with the complement would count columns twice.

The [19 projection results](shells.tsv) include every d1–d10 full domain and each recorded nonempty complement's retained domain. None of the ten **full** floors beats the current native proof. The highest relative use here is the sparse, many-terminal Startmat case. In particular d9 reaches only 1,632 compared with 1,770 exact. The projection limits are 12 layers on Startmat and at most 512 on the small panel. Truncation weakens the sum safely. There is no maximality claim.

## What was verified

[Python producer](shells.py) reconstructs the named observations from the archived Source, checks the observation and reference hashes, and includes the reference. It computes distances in parallel with integer bit planes. Every common nonreference site discounts the sum of sparse lengths once, and every identical nonreference allele discounts it once more. It records components at odd distance thresholds, with even-distance contacts for a greedy independent set. It retains the better of fixed-degree and updated-degree order. Only positive selected labels are exported.

[Standalone C++ checker](check_shells.cpp) uses sparse posting lists and examines all pairs. It requires distinct projected rows, the empty reference row, proper selected sets and nestedness across layers. Each row in one selected set must agree on its next selected ancestor, which enforces the entire ancestor sequence. For each pair at distance $d$, their charged labels above $\lfloor d/2\rfloor$ must agree. At even distance $2r$ different positive labels at $r$ are forbidden. These conditions suffice even without reproducing the producer's components or greedy choices. The checker verifies only the supplied projection. The driver owns the binding to the archived observations.

Run this from the repository root with the sibling results archive. The combined run checks the pinned verifier executable, replays both native receipts in fresh processes, requires the same observations and complement, and reports the combined arithmetic on stderr. The digest column identifies the selected sets in deterministic projected-row order. The original Source and receipt are required to establish their meaning.

```sh
out=$(mktemp -d)
g++ -std=c++17 -O3 -Wall -Wextra -Wpedantic docs/atg/check_shells.cpp -o "$out/check-shells"
python3 -B docs/atg/shells.py --check "$out/check-shells" --combine > "$out/shells.tsv"
diff -u docs/atg/shells.tsv "$out/shells.tsv"
```

All 19 checks passed. The full command after compilation took about 52 s on this workspace. This includes both native replays and has a different work model from a native producer trial. For distribution, record selected sets in a proof section keyed by projection and observation hash. Reconstruct the rows inside the verifier. Validate every pair before sealing a layer. On a stop keep only the previous completed prefix. A partial set of close pairs is unsafe. The standalone verifier has explicit input limits and performs quadratic pair checks. At larger sizes, first prove separation by exact disjoint coordinate buckets or an equivalent complete method.

## Why the first projection stopped improving

Could better independent sets, or a more precise model of shared witnesses, earn another unit on the retained coordinates? A group of components with a common distance-$r$ point can receive at most one unit in total under this rule. This remains true with nonnegative fractional charges, imposing capacity one per possible witness. Therefore any cover of all components by such groups bounds the total available at that radius **from above**. It need not describe a connected tree.

For the original retained projection a [separate midpoint search](shell_contacts.py) found covers matching the packing on **all nine** nontrivial layers. At radius one it found 13,609 possible shared intermediate points, giving 7,376 distinct contact sets. The verified cover has size 9,127. At radius two a pairs-only cover gave 1,756, but groups with a common midpoint reduced it to 1,753. At higher radii, pairs at distance $2r$ and singletons suffice. Two components at distance $2r$ have a common midpoint on any shortest Hamming path between closest members. The separation of the components precludes an observation there. Thus 11,602 is optimal for this particular independent-layer relaxation. [Cover counts](shell-contacts.txt) · [Retained projection](shells.tsv)

## Changing the projection

Consider the first packing as a list of obligations on distances. Mark each component chosen at radius $r$ with its own nonzero label and use zero for all unchosen components. A pair of rows is tight if reducing its distance by one would violate any of these obligations.

* At distance one the distinct-row count would fall.
* At distance $2r$ a positive label and a zero label would become too close.
* At distance $2r+1$ two distinct positive labels would touch.

Count the tight pairs differing at original $i$ as $h_i$. Let $n_i$ be the number of nonreference states seen at $i$, an unconditional floor since the reference is present. Start with the original 6,105 complementary sites. Offer to that side all retained sites with $h_i\le n_i$, a pool of 3,143. On the enlarged complement solve a fractional matching problem using the [two-block incidence rank](incidence.md) on pairs of original sites. Keep offered sites having more than one nonreference state or carrying positive matching mass. This moves 1,052 sites. Recompute the matching and the whole shell construction from scratch on their respective sides.

The exposure counts are heuristic. Removing two sites together can invalidate a previously slack inequality. The new packing can also repair the loss of a chosen component. No inference depends on the accuracy of this estimate or optimality of the matching.

| Choice | Extra sites moved | Retained | Complement | Sum |
|---|---:|---:|---:|---:|
| Native receipt | 0 | 40,982 | 7,633 | 48,615 |
| First shell replacement | 0 | 44,641 | 7,633 | 52,274 |
| Move only sites with strict inequality, singleton payment plus old complement | 152 | 44,472 | 7,950 | 52,422 |
| Move all eligible, price the new 3,143 separately by pair packing | 3,143 | 40,859 | 11,663 | 52,522 |
| Move all eligible, repack across the old boundary, round once | 3,143 | 40,859 | 11,844 | 52,703 |
| Keep multistate sites and supported binary sites in the offer, round once | 1,052 | 42,962 | 9,753 | 52,715 |
| Same selection, round within disjoint groups | 1,052 | **42,962** | **9,776** | **52,738** |
| Wider pool with $h_i\le n_i+1$, repack everything there, round once | 4,756 | 37,131 | 14,773 | 51,904 |

These are explored proposals on the same input. The table shows selected ablations and a losing wider choice. The saved certificate below is for the winning partition.

### A short proof for the winning partition

1. **Retained side.** There are 31,759 distinct projected points including the reference. The nine charges are 8,837, 1,683, 441, 153, 58, 20, 7, 3 and 2. Hence $31{,}758+11{,}204=42{,}962$. The C++ checker validates the actual sets.
2. **Complement.** The 7,157 sites pay 8,609 from their separate state counts. The observed incidence graph of each selected pair has a cycle. Equivalently, on some subset of its allele vertices the number of observed edges is at least the number of vertices. By the [occurrence proof](incidence.md), one of the two sites must spend an extra change. There are 1,073 disjoint such pairs and 47 disjoint triangles, with no site used in two groups. Each triangle has all three pair constraints, so integer costs force at least two extra changes. This gives $8{,}609+1{,}073+2\times47=9{,}776$.
3. **Total.** Every assignment on every topology restricts to both disjoint projections. Thus $42{,}962+9{,}776=52{,}738$. The final complement proof replaces the old 7,633 in full. No historical complementary debit carries over. The upper endpoint uses the same named observations and actual UA 1.

[Saved proposal](exchange.json) · [Driver and direct group verifier](exchange.py) · [Sparse cycle checker and optional LP proposal](pair_cover.py) · [Replay output](../../../ogi-phylo-results/atg-replay.XaMECliN/exchange.log)

### Replay

In the repository root, use the compiled checker from above. The default command checks the input bindings, recomputes the projected points and charges, and verifies the complementary proof twice. It uses sparse incidence graphs with union-find, then bitsets over all input rows and explicit allele subsets. The latter establishes the integer triangle improvement. The archived receipt supplies the original 6,105 coordinate IDs and the selected observation traversal. The standalone lower bound uses no native proof score. The two native upper receipts were independently replayed as above.

```sh
python3 -B docs/atg/exchange.py --check "$out/check-shells"
```

The optional discovery and cover experiments need NumPy and SciPy. Matching optima can tie, so a different solver can change a proposed partition. The saved proof has fixed sites and groups. This short verifier deliberately accepts only the pair and triangle format used here.

```sh
OPENBLAS_NUM_THREADS=1 python3 -B docs/atg/exchange.py --check "$out/check-shells" --discover "$out/fresh.json"
OPENBLAS_NUM_THREADS=1 python3 -B docs/atg/shell_contacts.py
```

A next search should update exposure and matching prices together. Look for exchanges that release a complementary site from a weak group while preserving several tight retained distances. Also test a joint connection obligation between layers against the old fixed projection where all individual covers are already tight. Any new bound must state exactly which shell witness it prevents from being reused.
