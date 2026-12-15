# D1. Stored labels on frozen physical derivations

[Experiment plan](spectral-discovery.md#d1-retain-the-actual-construction) · [Physical history](label-audit.md) · [Driver](d1_labels.py) · [Counts](../../../ogi-phylo-results/atg-bundles.HFoqQ48S/labels/summary.json)

**The historical label penalty was zero everywhere tested.** This includes all 31 chart stars absent from the ten panels' input trees and all 239 Hamming stars unsupported by either input language. The stored genomes together already attain the freely optimized score on each selected topology. They cannot rank these parses by excess. Yet exchanging genomes between physical nodes with identical child partitions frequently costs something.

## Fixed-tree prices and controls

For each visited internal node $u$ other than UA and each original coordinate $i$, cut every incident edge in turn. Let $v_i(b)$ count neighboring components whose optimal boundary mask contains base $b$. The exterior includes the fixed reference. Across a unit-cost edge, any state outside the neighboring optimal mask costs exactly one additional unit after optimizing the other endpoint. Therefore the cost of forcing the historical base $g_i$ at this one node, with all other internal labels free, exceeds the free minimum by

$$
\max_b v_i(b) - v_i(g_i).
$$

The [driver](d1_labels.py) computes every direction on the same connected physical parse, including the actual incoming edge and all sibling choices. It separately counts endpoint changes when **all** stored genomes are fixed. Both calculations include the reference edge. We report sums of one-node penalties as descriptive statistics. Overlapping penalties cannot be added to a tree bound.

**Genome permutation.** Uniformly permute whole stored genomes among Source roles with identical partitions of named children. This keeps the original-coordinate allele marginals and correlations within each genome. Hold the selected topology and physical edges fixed. For each visited role, average its forcing price over all such genomes, including its own. Linearity gives the exact expected sum over permutations. An eligible star has at least one substitute. A sensitive star has a substitute that raises its cost.

| Frozen sample | Internal star visits | Eligible | Sensitive | Tied node-sites | Observed excess | Permuted mean |
|---|---:|---:|---:|---:|---:|---:|
| 98 input trees, including founders | 27,976 | 3,413 | 2,734 | 27,191 | 0 | 2,860.23 |
| Ten cached winners, subset of inputs | 2,561 | 314 | 258 | 2,441 | 0 | 267.87 |
| Ten fresh chart winners | 2,463 | 316 | 259 | 2,442 | 0 | 268.70 |
| Hamming union chart winner | 12,630 | 129 | 112 | 118 | 0 | 60.17 |

Tied node-sites have more than one minimizing base. No physical internal genome varied within a repeated exact leaf-plus-reference pattern here. The code counts originals directly and stores A,C,G,T histograms for repeated classes with deviations. The synthetic control forces different stored bases on two identical columns and checks every possible assignment on both exteriors.

**Context permutation.** At each of 3,944 physical nodes visited by at least two panel inputs, uniformly re-pair the captured interiors and exteriors. This preserves incoming frequencies and complete outgoing tuples, including their edge marginals. Each graft joins at the same physical node and retains the actual exterior above the incoming edge. These are separate one-node experiments. Across 21,924 visits the 180,962 ordered pairs, including identities, all retained zero excess at the join. The expected number of visits with an unobserved incoming and outgoing combination was 899.03. A zero local penalty does not guarantee unchanged whole-tree cost.

## Tied witnesses and missing history

Eight of ten fresh witnesses changed named topology at the cached score. Seven fresh witnesses used an unsupported star, so a coloring by observed input trees is infeasible on those particular parses. d8 and d9 need no switch. **d6 needs exactly one** at score 853. The exterior has donor trace 2 and the interior founder trace 1. Cutting either edge 875 (332 to 141, 14 internal stars below) or 881 (335 to 332, 17 below) accounts for every one-switch coloring. IDs refer only to the [d6 snapshot](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/traces/chart/d6/trace.jsonl). d5 has six unsupported stars and no exchangeable labels. d8 has no unsupported stars yet six of nine exchangeable stars are sensitive.

The [Hamming control](../../../ogi-phylo-results/atg-grammar.a2rMLQZE/traces/hamming.json) has a different tied 59,420 optimum attainable with two component switches. Its saved chart parse cannot have such a coloring. The premerged union records component legality and a selected witness. Literal donor histories, unchosen tied backpointers, rejected extensions and future gains remain unknown. The panel histories cover admitted inputs, with omitted choices unknown. No active optimizer owner was queried.

**Use the feature before admission.** For a proposed new contact, score an inherited label in its replacement interior and its actual exterior. Compare the resulting change in excess with the full reassigned gain on held-out proposals. Keep the four-state conditional profile even for zero penalty, since a tie can absorb displacement. The frozen results give no evidence for a predictor of future gain.

## Reproduction

Run from the repository root with a fresh output directory and the archived G2 traces. The individual records include the physical IDs, original donor support, per-peer costs and every tied or positive coordinate as one-based position, stored mask, optimal mask and excess. Histogram keys use zero-based representative positions. Source bytes and pinned donors are checked against the selected edges.

```bash
R=$(mktemp -d)
python3 -B docs/atg/d1_labels.py --out "$R/panel" --cases d1,d2,d3,d4,d5,d6,d7,d8,d9,d10
python3 -B docs/atg/d1_labels.py --out "$R/union" --cases hamming
python3 -B docs/atg/d1_labels.py --out "$R" --summary > "$R/summary.json"
```
