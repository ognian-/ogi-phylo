# A19.2 · Optimal block costs before opening a family

The [native range analysis](../src/topology_family_tight_ranges.cpp) recovered all 393 recorded block intervals and tightness counts from the R21 witnesses, certificates and compulsory hierarchies. It also counted the optimal named trees. The archived optimum DAGs entered the independent audit only after the analyzer outputs were sealed. These are retrospective controls on the [pilot](A19-plan/pre-summary.tsv). All three optimum scores were already certified.

| Panel | Optimum | Trees | Blocks | Always tight | Sometimes | Never | Open after site bounds | Open after charging |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| d7 | 4,247 | 21,870 | 138 | 89 | 4 | 45 | 22 | 22 |
| d8 | 2,217 | 162 | 141 | 121 | 1 | 19 | 14 | 12 |
| d9 | 1,770 | 3 | 114 | 106 | 0 | 8 | 14 | 13 |

A block with $d$ distinct observed rows, including the fixed reference, is tight at cost $d-1$. The last two columns concern the relaxations before tying all characters to one tree. The joint chart resolves every remaining interval.

## Why the tie counts work

Each compulsory clade collects its maximal proper children, including individual uncovered tips. At a junction the first child of a subset anchors one side of its unordered partition. Every binary refinement has a unique path through these partitions. Distinct leaf names stay distinct even for equal observations.

First compute each site's cost extrema over all refinements, retaining every possible Fitch mask and both cost endpoints at that mask. Include the incoming edge from the fixed reference. A constant full-tree cost can be retired even if the intermediate response varies. Its contribution is a fixed offset to the score and to its recorded block.

The joint chart now keys a subtree by the masks at every remaining site. A cheaper realization at the same key strictly improves every exterior using that subtree. At equal total cost keep the exact integer tree count and each block's minimum, maximum and count at its minimum. A join adds block costs and multiplies counts. A tied alternative contributes its count at the minimum only when it attains the best minimum. Finalize by pricing the reference, joining all root ties and restoring offsets. If a block's minimum exceeds $d-1$, its tight support is zero. Different blocks can attain their extrema on different trees.

| Panel | Live sites before → after | Joint attempts before → after | Stored profiles before → after | Peak table before → after | Joint work units |
|---|---:|---:|---:|---:|---:|
| d7 | 1,474 → 108 | 99,623 → 60,717 | 6,870 → 5,176 | 274 → 170 | 26,676,912 |
| d8 | 765 → 34 | 4,206 → 1,768 | 719 → 422 | 172 → 50 | 583,883 |
| d9 | 1,109 → 29 | 602 → 426 | 201 → 151 | 34 → 26 | 123,722 |

The [matched ablation](../tests/topology_family/a19_tight.py) fixes the hierarchy, ordering-independent partition set and total upper cap. Before retirement it removes only universally constant columns recognized by at most one repeated state. Both arms include the reference join and exclude tips and final tally from stored profiles. The native joint work includes extrema, arbitrary-precision counts and bridge checks. It excludes the separate site solve, which made 3,930,217, 224,390 and 84,585 pair updates. [Whole-command measurements](A19-B19/tight-runtime.tsv) include receipt replay and clade discovery. These work counts do not measure a speedup over a DAG producer with different obligations.

## What bridge information can prove

At the distinct-row floor a contracted mutation tree must connect all observed rows with exactly $d-1$ unit steps. The Hamming-one graph must therefore be connected and every bridge of that graph must occur. Orient each bridge side away from the reference. On a binary tree, a side occurs exactly when no tree clade crosses it. Thus each chart join can multiply the counts of children avoiding every crossing for a block, zeroing the result if the newly formed clade crosses one of its sides. Addition across tied alternatives gives the number passing the entire bridge conjunction.

Bridge compatibility is necessary. It remains insufficient on 24 d7 blocks, four d8 blocks and five d9 blocks. The differing d7 cases include three of its four variable blocks.

| Panel | Block | Joint interval | Tight trees | Trees passing all bridges | Witness excess |
|---|---:|---:|---:|---:|---:|
| d7 | 12 | 34–35 | 7,290 | 21,870 | 1 |
| d7 | 30 | 26–27 | 7,290 | 7,290 | 0 |
| d7 | 84 | 17–18 | 10,935 | 21,870 | 0 |
| d7 | 94 | 14–15 | 10,935 | 21,870 | 1 |
| d8 | 33 | 20–21 | 54 | 162 | 1 |

Promoting every witness-tight block to a requirement on d7 would retain just 3,645 trees. The independent enumeration checks this loss and preserves the alternatives on blocks 30 and 84.

## Replacing overlapping charges

Two blocks whose necessary bridges cross cannot both be tight. Each unit of excess assigned to one block can satisfy every incident conflict. Branching on a vertex or all its neighbors computes the minimum vertex cover. Replace the recorded disjoint-pair charge with that cover. Only connected blocks contribute edges, and on this panel only disconnected blocks have connector or chart payments.

| Panel | Plain | Connectors + chart | Conflicts | Paid pairs → cover | Recorded → cover price | Site minima | Hierarchy price |
|---|---:|---:|---:|---:|---:|---:|---:|
| d7 | 4,104 | 25 + 2 | 29 | 5 → 6 | 4,136 → 4,137 | 4,220 | 4,221 |
| d8 | 2,168 | 19 + 2 | 201 | 4 → 6 | 2,193 → 2,195 | 2,209 | 2,212 |
| d9 | 1,760 | 2 + 0 | 3 | 1 → 1 | 1,763 → 1,763 | 1,764 | 1,769 |

The hierarchy price uses the maximum of the site sum, block floor, verified local payments and exclusions by mandatory clades. It removes every already-paid vertex before solving the residual cover. The same calculation with a proposed loose endpoint pays that block once. Proposing a tight endpoint forces its neighbors loose. A bound strictly above the optimum excludes that proposal. The three extra loose classifications are d8 blocks 10 and 18 and d9 block 27. All three are disconnected. The cover strengthens aggregate projection prices without adding a classification on this panel. Every price is below the standing optimum. No global bound increased.

## Replay

From the repository root with the archived datasets in the sibling results directory, run the following command using a fresh output directory.

```sh
tests/topology_family/a19_tight.sh /path/to/larch3 /tmp/a19-tight ../ogi-phylo-results
(cd /tmp/a19-tight && sha256sum -c /path/to/ogi-phylo/publication/A19-B19/tight-predictions.sha256)
```

The analyzer and canonical verifier use native code only. For a single d7 run the command is

```sh
s=../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/panels/validation/cold/d7/solution
set -- --source "$s/witness.pb" --certificate "$s/certificate" --bounded-chart --block-ranges --slack --repack
larch3 optimal-topologies "$@" --out /tmp/d7-ranges
larch3 verify-topologies "$@" --result /tmp/d7-ranges
```

For d8 and d9 omit `--repack`. The bound and witness must agree. Current limits are concrete DNA, at most 127 leaves with `--slack` or 63 without, and 1–512 recorded disjoint blocks. Above arity 11 the command emits conservative site bounds and labels with `complete=false` in RESULT.json. Joint fields stay unknown. The d9 control without `--slack` has arity 12 and preserves 111 unresolved conditioned labels. Resource failures stop without publishing a partial chart.

The shell harness seals all 24 artifacts, runs canonical verification, and rejects altered artifacts, a falsified support, a different hierarchy and resource exhaustion. The separate Python audit recomputes 46,754 site intervals using full four-state Sankoff responses. It deletes unit edges to find bridges and branches on endpoints to check the covers. Finally it opens the pinned A2/A3 DAGs, interns exact unordered named topologies, and independently prices every tree by a four-state recursion. See the [source identities](A19-B19/tight-pins.tsv), [summaries](A19-B19/tight-summary.tsv) and [all block results](A19-B19/tight-blocks.tsv).
