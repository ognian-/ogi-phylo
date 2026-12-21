# B14 · How many routes describe one topology?

[Motivation and proof](../docs/topology-count/strassen-moments.md) · [Native implementation](../src/topology_family_moments.cpp) · [Exact counts](A14-B14/b14-moments.tsv) · [Resource counters](A14-B14/b14-moments-cost.tsv)

**The new native counter recovers the full and merged reference counts by matching up to three routes.** On the optimized MADAG the existing physical-parent counter supplies the exact distinct count. A separate experiment finds the largest number of routes to one topology, about 9.44 × 10⁸⁵ on the original DAG and 8.61 × 10⁴⁴ after folding.

## Run and verify

For a DAG with unique named tips and a fresh output directory, run the following with a research build.

```bash
larch3 count-topologies --source input.pb --moments --out count
larch3 verify-count --source input.pb --moments --result count
```

* Add `--leaf-identity node-id` for the nameless optimized input, using the same options on replay.
* `--tuple-limit N` defaults to 1,000,000 per graph and order. The cap covers ordered node tuples plus matching child tuples. If the required states alone exceed the cap, skip their allocation. Stop before a child product would cross the cap. A dash in a moment column records an unavailable value. Only a completed order can justify a shortcut. Hard memory, work, deadline or limb limits still interrupt the operation without publishing partial results.
* `--support` requests all support numerators from the physical-parent counter. The verifier regenerates `moments.tsv` and `RESULT.json` from the source with the same options. The moment receipt is a deterministic replay record. For a portable transition proof use [B2](A2-B2.md) separately.

The JSON fields `routes` and `distinct_topologies` refer to the original input. `moment_shortcut` indicates whether this calculation bypassed the full distinct circuit. If support is requested or neither moment test succeeds, the normal distinct circuit runs. Its answer must agree with any available moment certificate.

## Computation

A route chooses physical children at every visited slot from the universal ancestor (UA). Its display forgets the UA and internal labels, retaining the rooted unordered shape, actual arities and tip identities. For each displayed tree $T$ let $m(T)$ count its routes. The moments $M_k=\sum_T m(T)^k$ count ordered route tuples sharing a single display.

Match nodes by descendant span and exact child partition, then process partitions in increasing clade-mask order with the UA last. Every slot has a distinct span. The number of matching ordered route tuples at a tuple of parents is the product over aligned slots of the sum over compatible child tuples. Sort each slot's choices by their children's partition. A merge of the sorted runs visits only common partitions. A zero slot ends that product immediately. On the optimized DAG this took 494,543 matching child tuples at order three. Iterating all child products before testing partition equality would give 1,290,920,015 candidates over all aligned parent triples.

The second pass folds identical signatures bottom up. Two representatives must agree on their named span and on the complete set of representative children **in each slot**. A hash hit requires full comparison. Deduplicating such choices leaves every display realizable by induction. Multiplicities can change.

With $R=M_1$, the unordered pair and triple counts are

$$
P=(M_2-R)/2,\qquad Q=(M_3-3M_2+2R)/6.
$$

These sum $\binom{m(T)}{2}$ and $\binom{m(T)}{3}$, respectively. If $P=0$, the distinct count is $R$. Otherwise, if $Q=0$, all multiplicities are one or two and the distinct count is $R-P$. The native calculation checks divisibility using exact integers. Both the raw and folded tests must agree when both give an answer.

## Results

| Input | Ordered triples of matching parent nodes, raw → folded | What the test establishes |
|---|---:|---|
| Full | 276 → 220 | Raw $Q=824$. The fold has one route per tree, giving 318 trees. |
| Merged | 7,544 → 6,126 | $Q=0$ in both runs. Exactly one seventh of distinct trees have two routes. |
| Optimized | 138,991 → 55,745 | Both $Q$ values are positive. Exact counting falls back. |
| Prefix 8 with identifying siblings | 1,098 → 1,098 | All 1,024 routes have different displays. The direct prefix can reach 255 states. |
| Prefix 16 | 4,193 → 4,193 | Multiplicity can reach 16. The fallback counts 65,535 trees. |

For the optimized DAG, $M_3$ has 326 digits raw and 227 after folding. The ratio $M_3/M_2$ averages $m(T)$ with weights $m(T)^2$, so some display has at least $\lceil M_3/M_2\rceil$ routes. That lower bound exceeds $8.02\times10^{63}$ raw and is 805,723,465,312,408,242,459,571 folded. A large multiplicity somewhere does not imply a large multiplicity everywhere.

The moments path used more metered work than direct counting on all six count-only fixtures. Full took 421,621 units against 373,249, merged 9,787,680 against 9,176,933 and optimized 86,023,557 against 61,906,039 including fallback. The identifying-sibling fixture reduced peak memory from 283,200 to 107,837 bytes. Keep this option experimental. For B15 try checking low multiplicity on separate components before paying for global tuples.

## Can we exhibit the most ambiguous topology?

The [exploratory Python calculation](../tests/topology_family/b14_moments_witness.py) constructs two witnesses per graph. The [display table](A14-B14/b14-moments-witness.tsv) gives exact counts and the branch choices needed to reconstruct the trees.

**Conditional moments.** Choose the next split maximizing the ratio of restricted third and second moments. The previous ratio is a weighted average over splits, so this never lowers it. Keep the two measures on the same sequence of decisions. At a fixed parent tuple, divide out the chosen slot's unconstrained count, descend with all sibling and ancestor weights, then multiply in the constrained slot count. All divisions are exact. After the last choice the ratio equals the number of routes of a single tree. The optimized input yields 2.20535 × 10⁸³ routes raw and 1.41726 × 10⁴² folded. These are attainable lower bounds on the maximum.

**Pareto frontier.** Group physical nodes by the same clade and partition as for moments. For each topology keep one vector of its route multiplicities at the physical nodes of that partition. At a child slot, project the vector onto each parent by summing entries for that parent's legal targets. Form prefix products coordinate by coordinate, preserving the common parent across every slot. Discard zero vectors. Keep one witness per maximal vector.

Every later projection is a sum with nonnegative coefficients and every later join multiplies by a nonnegative vector. Replacing a vector by a dominating one cannot decrease any continuation. Conversely, every retained vector comes from one legal topology, recovered by child backpointers. Induction therefore proves the largest entry at the unary UA is the **exact maximum**. This elimination rule would lose ties and other displays in a distinct-tree counter.

| Input | Maximum raw | Maximum folded | Largest prefix frontier, raw → folded |
|---|---:|---:|---:|
| Full | 8 | 1 | 1 → 1 |
| Merged | 2 | 2 | 3 → 3 |
| Optimized | 9.43970 × 10⁸⁵ | 8.60501 × 10⁴⁴ | 7 → 6 |

The two optimized maximizers differ. The raw maximizer has only 2.924 × 10³¹ routes under the fold. A fold that preserves all topologies can change which tree receives the largest weight in a route-weighted search.

At each clade with several partitions the witness stores a zero-based rank in lexicographic order on child-mask tuples. Decode in preorder, visiting children by increasing mask. Any one witness can be checked by a scalar pass on the original physical nodes. Reject mismatching partitions, sum legal child counts within each slot and multiply over slots. The independent small-tree controls check the maximum against exhaustive route enumeration.

## How common is high multiplicity?

An [exact histogram pilot](../tests/topology_family/b14_moments_histogram.py) retains the multiplicity vectors with entries saturated at three. Truncation commutes with nonnegative sums and products followed by the same truncation. Here we retain **every** nonempty vector, including dominated ones, and count the distinct named trees realizing it. Each tree determines a single partition and a single tuple of child trees. Consequently the UA groups are disjoint and give [exact counts](A14-B14/b14-moments-histogram.tsv) for one, two and at least three routes.

In the original optimized DAG, fewer than 4.8 × 10⁻⁴² of distinct trees have at most two routes. Even after folding, **99.9999996862% have at least three**. The aggregate moment test fails across almost the entire family. The largest completed prefix in the histogram DP rose from 39 to 66 on folding. A smaller input graph can have a wider continuation table.

For B15, prioritize ambiguity checks **within** separate components. Many globally ambiguous trees could arise from independent local choices with only one or two routes in each component. This requires a verified factorization of the display language.

## Reproduce the comparison

```bash
python3 -B tests/topology_family/b14_moments.py /path/to/larch3 NEW_DIR "$HOME/matsen/larch/data"
cmp NEW_DIR/moments.tsv publication/A14-B14/b14-moments.tsv
python3 -B tests/topology_family/b14_moments_witness.py "$HOME/matsen/larch/data" NEW_DIR/displays.tsv
cmp NEW_DIR/displays.tsv publication/A14-B14/b14-moments-witness.tsv
python3 -B tests/topology_family/b14_moments_witness.py "$HOME/matsen/larch/data" NEW_DIR/displays.tsv --verify
python3 -B tests/topology_family/b14_moments_histogram.py "$HOME/matsen/larch/data" NEW_DIR/histogram.tsv
cmp NEW_DIR/histogram.tsv publication/A14-B14/b14-moments-histogram.tsv
```

The [test driver](../tests/topology_family/b14_moments.py) uses a separate recursive computation for all six raw and folded graph pairs and literal enumeration for small inputs. It checks all 10,824 real support rows, 64 seeded controls, two histograms with equal first and second moments, a 64-slot graph with $2^{64}$ routes to one tree, a one-tuple budget boundary, a higher-moment limb stop and mutations of the result. Omitting the data directory runs just the generated cases. The timings are single observations. Native execution and verification require neither the external data directory nor Python.
