# Indexed path repairs in native Larch3

The [native producer](../../src/larch3_plateau_pairs.cpp) reproduces the [host experiment](optimizer-host.md#indexing-paths-beyond-two-releases) on its saved 59,418 Startmat tree. A single repair saves one change. Two jointly verified edits save two and yield **59,416 / UA 1**. On the stronger 59,409 tree this menu found no improvement. These are frozen-tree tests, with no SPR, donor admission or Source mutation.

## How paths are selected

In the ordinary inside Fitch fold, record an endpoint once for each original where the child masks have empty intersection. That vertex pays at least one change. Group endpoints by ancestor and original. Join different branches at their lowest common ancestor, including an endpoint there, or join a descendant to an ancestor whose inside and exterior masks are disjoint. Both constructions locate two charges on a single original. They identify a possible saving if the original can be explained with one change.

Visit paths with three to six released edges and at most 48 intact atoms. Group all nominations of the same opening, check two-state feasibility including the exterior, and allow flattening to spend up to 40 changes. Then generate [replacement clades](repairs.md) and price each layout across the active originals. The optional portfolio selects up to eight disjoint carrier subtrees and recomputes affected ancestor states including the reference edge. Even disjoint edits can interact. A literal must pass full reassignment, observation and score checks before publication.

The index omits extra side branches, longer paths and repeated charges at one endpoint. A completed pass concerns only this proposal menu. In particular it gives no unrestricted lower bound.

## Frozen results

The [public Release run](../../../ogi-phylo-results/atg-ab.AcpRA1PF/paths/checked/summary.tsv) used three independently resolved losses per skeleton and the portfolio unless marked otherwise. Quotes count distinct layouts **within** a fixed opening. Strict quotes may share a carrier.

| Input | Indexed | Two-state | Eligible | Quotes | Strict | Checked result |
|---|---:|---:|---:|---:|---:|---|
| Historical 59,420 | 2,775 | 2,727 | 2,425 | 30,199 | 8 | 59,417 / 1 |
| 59,418, one loss | 2,779 | 2,731 | 2,429 | 26,185 | 7 | 59,416 / 1 |
| 59,418, three losses | 2,779 | 2,731 | 2,429 | 30,199 | 7 | 59,416 / 1 |
| 59,418, single offer | 2,779 | 2,731 | 2,429 | 30,199 | 7 | 59,417 / 1 |
| 59,416, host or native output | 2,747 | 2,700 | 2,400 | 29,666 | 0 | Unchanged |
| 59,412 | 2,641 | 2,594 | 2,221 | 29,233 | 10 | 59,410 / 1 |
| 59,409 | 2,589 | 2,542 | 2,190 | 27,830 | 0 | Unchanged |
| d1–d10 historical cold witnesses | 5,526 | 4,843 | 2,931 | 36,598 | 0 | All unchanged |

One and three loss rows on 59,418 produced identical native witness bytes. The d-series count includes one uninterrupted d4 scan with 31,363 layout quotes, avoiding the partial retry in the [host comparison](../../../ogi-phylo-results/atg-d-series.LJznLdHb/paths/summary.tsv). The d4 pass used 171 million search units. The successful three-loss Startmat pass used 152 million for search and another 1,380 million for publication checks. A scheduler needs to account for both.

## Reproduction

For live optimization, add `--repair --path-releases --repair-portfolio --repair-loss-rows 3` to `larch3 optimize`. The path job has its own 500 million search units, including up to 400 million for repair. The live deadline can shorten the pass. A cap leaves unfinished work open. The ordinary paid levels remain available and defaults are unchanged.

For the [frozen driver](../../tests/larch3_plateau/producers.cpp), use a build with tests enabled. The [archive](../../../ogi-phylo-results/atg-ab.AcpRA1PF/paths/checked/manifest.json) pins inputs, executable, arguments and strict outputs. Replay from the repository root with a fresh target.

```sh
cmake --build "$BUILD" --target test_plateau_producers -j2
bin="$BUILD/test_plateau_producers"
"$bin"
results=../ogi-phylo-results
tree="$results/atg-native.BSPHH5Oj/host/record-combined/verify/witness.pb"
out=$(mktemp -d)
"$bin" --frozen-repair "$tree" "$out/witness.pb" paths portfolio 3
python3 -B "$results/atg-ab.AcpRA1PF/paths/replay.py" "$out/panel" --binary "$bin"
```
