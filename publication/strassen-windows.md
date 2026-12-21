# d10 · Which missing joint witnesses matter?

[Founders](strassen-founders.md) · [The exchange test](strassen-exchange.md) · [Research plan](strassen-A14-A15.md)

**A missing triangle can mean three different things.** Among seven archived winners, 123,379 named triples of clades have a witness for each pair but no single observed tree containing all three. Pooling splits at identical named clades realizes 123,310 of those triples at 629, another 19 at 630 and leaves 50 impossible. All 69 exceptions have a counterpart with the same three incidence columns and minimum 629. The grammar is a finite recombination experiment. Its minimum says nothing stronger about the unrestricted 628–629 interval.

## A temporal test from Campaign XXXI

The [Strassen note on nested time windows](../../strassen/composition/campaign31_persistence.md) at `4e79e3d` motivates measuring whether a previous obstruction persists when observations accumulate. Use the ten archived [paid TBR histories](../docs/atg/horizons_signal.md). Freeze the vertices before seeing the outcomes. Each vertex is a proper named clade present in exactly two initial trees, or in a separate experiment exactly three. Include all observations up to the stated cumulative work **per history**, including the initial tree. Use fixed edge coordinates throughout.

* $W_I$ contains faces witnessed by one observed tree by window $I$.
* $R_I$ is the flag complex of the same edges. A different tree can witness each pair.
* Write $B(X)$ for the span of triangle boundaries over $\mathbb F_2$. With the same vertices and edges, the kernel of $H_1(W_I)\to H_1(R_I)$ is $B(R_I)/B(W_I)$. It counts independent cycles filled by pairwise completion. Higher faces cannot change this calculation.
* For $I\subseteq J$, the dimension of its image at $J$ is $\dim(B(R_I)+B(W_J))-\dim B(W_J)$. This can separate persistent classes from replacements even at equal dimensions.

| Initial support | Vertices | Missing triangles at 0 → 11M | Kernel ranks at 0, 2, 4, 6, 8, 11M | Inherited from start at 11M |
|---:|---:|---:|---|---:|
| 2 | 123 | 2,238 → 4,265 | 30, 27, 21, 12, 12, 12 | 12 |
| 3 | 55 | 2,716 → 3,228 | 1, 0, 0, 0, 0, 0 | 0 |

[All ranks and counts](strassen/d10-windows.tsv). The flag complex has zero first Betti number in both series. Raw missing-triangle counts grow while the number of independent obstructions shrinks. Every surviving class is in the image from the start in these windows. Here the map ranks add no separation over the kernel dimensions. This is a descriptive finding on pooled observations. A homology class carries no action direction or forecast by itself.

## Test the missing witnesses directly

Run a **separate retrospective** test with the seven endpoints at 629. There are 207 clades appearing in two through six endpoints. The 6,090 distinct triples of support signatures expand to 123,379 named queries. Query identity must survive every join. Give each query one bit. Drop a bit at any split that cuts through a strictly contained required clade. Intersect the two child bitsets and the allowed mask. Union only at equal joint Fitch vector and cost for the same parent. Charge the reference edge. Sorting final costs gives the first attainable score for every bit.

| Minimum in the recombined grammar | Named queries | What the absence in history missed |
|---|---:|---|
| 629 | 123,310 | A neutral combination of observed productions |
| 630 | 19 | A compatible combination with a positive joint cost |
| Unattainable | 50 | A genuine obstruction to these productions |

[Counts](strassen/d10-closures.tsv) · [All exceptions with matched 629 examples](strassen/d10-collisions.tsv). There are 25 mixed signature triples. Each pair of every query already co-occurs at 629. Even the three pairwise conditioned minima fail to distinguish these examples. The scalar DP checks every exception and one regular query, with Sankoff rescoring of available witnesses. [A second decomposition](strassen-exchange.md) checks reachability and 629 membership for the whole panel.

For steering, test at the start of **new** histories whether a clade interaction belongs to a region with coupled choices. Compare against founder frequency, raw missing triangles, direct production tests, and randomized observations with matched incidence. Use trailing windows with a common comparison window for maps that fail to nest. Preserve birth, death and replacement of labelled witnesses. Evaluate on later verified edits and score changes with all probes charged. The hindsight labels in this panel must stay out of prefix features.

## Reproduce

From the checkout with the same sibling archives as the [founder audit](strassen-founders.md).

```bash
set -eu
out=$(mktemp -d)
python3 -B tests/topology_family/strassen_windows.py ../ogi-phylo-results "$out"
for f in d10-{windows,closures,collisions}.tsv; do
  cmp "$out/$f" "publication/strassen/$f"
done
```

The [script](../tests/topology_family/strassen_windows.py) pins the input histories, links each step by digest, checks fixed-tree scores and tests a triangle that fills after a fourth observation.
