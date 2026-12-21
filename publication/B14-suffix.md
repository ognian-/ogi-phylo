# B14 · What remains observable after a display prefix?

[Research plan](strassen-A14-A15.md) · [Derivation](../docs/topology-count/strassen-moments.md) · [Native measurements](A14-B14/b14-suffix.tsv) · [Budget stops](A14-B14/b14-suffix-stops.tsv)

**The native suffix quotient reproduces all three distinct counts and 10,824 clade-support rows** on the [pinned DAGs](../docs/topology-count/counts.json). On the optimized graph the largest prefix falls from 14 to 7 states. Gates fall by 18.17%, while the work meter with support falls by only 0.44%. Counting without support costs 0.60% more work on this graph. Keep the existing default and make suffix reduction an explicit option for cases with many overlapping realizations.

## Run and verify

```bash
larch3 count-topologies --source DAG.pb --out new-result --suffix --support
larch3 verify-count --source DAG.pb --result new-result --suffix --support
```

Omit `--support` on both commands for totals alone. Add `--leaf-identity node-id` on both for unnamed positional tips. The route column still counts actual physical routes. The distinct column and its support numerators retain exact named tree identity and displayed arity.

The verifier regenerates the canonical suffix result from the source. For the [independently checked transition proof](A2-B2.md#portable-counting-proof), run both commands with `--proof` in place of `--suffix`. That format still records physical owner sets. A compressed bit identifies a continuation relation, so the two modes are mutually exclusive.

## Which states can be merged?

Fix one partition of a clade into named slots. A prefix can have several compatible physical parents. Each such parent's remaining possibilities are a product of its accepted child classes in the remaining slots and its incoming addresses. An address identifies the physical node above it and the exact slot there. Union these products over the possible parents. Testing a new child class restricts the product in that coordinate and then drops the coordinate. Both operations preserve equality of the unions.

The [native reducer](../src/topology_family_suffix_internal.hpp) builds an index of all incoming slots and checks address containment for each ordered pair of parents in a partition. Scanning slots backwards, for every child class accepted by parent A intersect the candidate supersets of A with the owners accepting that class. After each step the relation gives exactly the individual products containing each other. Record one common representative for mutually containing products and the strict supersets of each product.

The [forward compiler](../src/topology_family_count.cpp) intersects owner sets before each reduction. Drop covered products and replace equal products by their canonical representatives, even if those representatives did not occur in the prefix. The union is unchanged. At the final slot only incoming addresses matter. A representative therefore suffices for every query made by the next ancestor. Every distinct prefix still extends deterministically. Summing counts of disjoint prefixes and marking completed clades gives exact support in the existing reverse pass. Individual physical owner membership would require a separate replay.

All plans are private to one compilation. An incoming edge edit rebuilds the index and plans. The per-partition logical size of the containment and reduction tables is capped at 8 MiB. Larger partitions retain exact unreduced prefix intersections. The overall memory and work limits apply to all storage and processing, including the input index, reverse scan, forward reductions and arithmetic. The plan-size field concerns only the local tables. The command's peak-byte field measures the full managed footprint.

## Results with support

| Input | Largest prefix, original → suffix | Arithmetic gates | Metered work | Peak bytes |
|---|---:|---:|---:|---:|
| Prefix 8 | 255 → 2 | 793 → 73 | 55,817 → 32,209 | 147,016 → 92,849 |
| Prefix 8 with identifying siblings | 255 → 255 | 2,650 → 2,650 | 120,037 → 131,823 | 292,496 → 296,656 |
| Prefix 16 | 65,535 → 2 | 196,665 → 153 | 8,093,261 → 107,922 | 36,802,608 → 151,100 |
| Full | 1 → 1 | 2,091 → 2,091 | 401,584 → 411,501 | 640,052 → 650,876 |
| Merged | 3 → 3 | 6,950 → 6,949 | 10,414,444 → 10,476,570 | 8,879,718 → 8,879,718 |
| Optimized | 14 → 7 | 116,385 → 95,236 | 103,633,977 → 103,174,279 | 108,798,333 → 108,100,416 |

On the optimized graph the plan alone costs 1,004,006 work units. It indexes 135,971 incoming edges across the graph. The reductions remove 3,159 strictly covered owner occurrences and change 2,456 representative occurrences. The identifying-sibling fixture preserves all 255 distinctions because each can be queried by the ancestor. In that case the extra work buys no gate reduction.

**A multiword test.** At 130 slots each owner requires a star in one particular slot and allows a star or cherry in the others. All owners share the UA address. The distinct family contains exactly $2^{130}-1$ trees, with $130\cdot 2^{129}$ routes. Each cherry has distinct numerator $2^{129}-1$ and route numerator $129\cdot 2^{128}$. The suffix compiler and verifier check all 260 support rows within the same ten-million-unit budget, using 8,922,837 and 8,961,703 units respectively. The original producer exhausts the budget. At seven million the suffix producer also stops, leaving no result.

The [measurements](A14-B14/b14-suffix.tsv) include count-only results, B2 proof size, verification work, peak memory and single-run elapsed times. The timings are descriptive. The three historical inputs have very different overlap structures.

## Reproduce

From the research checkout with a native research build, use a fresh output directory.

```bash
python3 -B tests/topology_family/b14_suffix.py /path/to/larch3 new-work "$HOME/matsen/larch/data"
```

The [test driver](../tests/topology_family/b14_suffix.py) checks explicit small displays, 64 additional seeded DAGs, all production support numerators against independent oracles, and structural counters against the Python suffix calculation. It tests changed incoming edges, stale results, corrupted counters, reordered records, duplicate stars, resource stops, and the fallback on a 5,500-owner partition. The original run is [archived here](../../ogi-phylo-results/larch3-A14-B14.nva7PCJK/suffix/).
