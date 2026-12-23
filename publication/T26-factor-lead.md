# T26 · Does losing a cut precede a change in packet use?

**In this replay a local cut loss flagged six of eight changes as they happened. Neither of the two flags at +1 preceded a further change.** All five new changes at +2 came from receivers without a +1 flag. The local test can indicate when a cached factor needs rebuilding. It supplied no early warning here.

This is a retrospective timing diagnostic on the [original d10 panel](T26-response.md). The ten histories supply 78 four-production packets, ten admitted and 68 alternative. Each receiver inserts its own packet in place of the admitted one. It gets every split of the same two successive physical donors from the admitted path. Neither the 78 receivers nor the 156 transitions are independent trials. These results concern the winning families in those restricted grammars.

## Timing

The [summary](A26-B26/t26-factor-lead.tsv) counts one event per receiver and window, even if several cuts fail. Usage means the **normalized joint distribution** of the four original named bits under uniform counting of distinct winners, retaining each bit after a grant. A flag means at least one previously valid cut bounding a marked block has become invalid. At each step we define the monitored boundaries from the preceding state.

| Window | Receivers | Flag and change | Flag only | Change only | Neither |
|---|---:|---:|---:|---:|---:|
| Same step, opening → +1 | 78 | 2 | 0 | 1 | 75 |
| Same step, +1 → +2 | 78 | 4 | 0 | 1 | 73 |
| Flag at +1, change from +1 to +2 | 78 | 0 | 2 | 5 | 71 |
| Same lead test, unchanged through +1 | 75 | 0 | 0 | 5 | 70 |
| Flag at +1, cumulative change since opening at +2 | 78 | 2 | 0 | 6 | 70 |

The last comparison credits two changes **already visible at +1**. Neither changed again. The only admitted packet with changing usage was group 7 at +2, coincident with a local cut loss. The remaining seven changes occurred on alternative receivers. The two misses illustrate why retaining every boundary is insufficient to reuse a histogram. In group 4 packet 2 the proportion using all four rights fell from 1/2 to 1/3 at +1. In group 0 packet 6 the second pair stopped appearing in winners at +2. Both changes occurred within the old boundaries.

## What failed at the cuts

The [audit](../tests/topology_family/t26_factor_lead.py) rebuilds the exact [Cartesian test](T25-factors.md) on every menu. A proper internal clade must occur in every winner. Its counts of distinct projected interiors and exteriors must multiply to the number of winners. A separate intersection over all optimal traces tests mandatory occurrence. A lost cut is classified as a bypass when some winner omits the clade, or as dependence when it remains mandatory and the product equality fails.

* Every one of the 156 transitions lost at least one cut somewhere. This global flag fires even on the 148 transitions with unchanged usage. All 2,052 lost cut occurrences were bypasses. All 61,238 mandatory proper internal clade occurrences across the 234 states passed the product test. The panel cannot assess a warning based on genuine dependence at a surviving clade.
* Assign each production to the smallest valid cut containing its parent, with the root as fallback. The local test watches those blocks' own cuts and the cuts directly below them. The root is excluded. Eight such cut occurrences failed on six transitions. Boundaries can survive while the choice of interiors changes.
* The [state table](A26-B26/t26-factor-lead-states.tsv) records joint multiplicities by bit mask, ordered by the sorted original productions. Each factorized histogram equals a direct count on the uncut winning chart. Prices, counts and nontrivial factor totals match [B26](B26-blockers.md). The separate T26 response receipts also matched all 234 histograms in the archived run. The script compares proportions by integer cross products. It includes the T25 literal controls and a five-tip test where a mandatory clade has two interiors, two exteriors and only three winning combinations.

## Replay

Use the Python environment for B26 with NumPy and completed temporal and packet receipts. The first command writes two report tables and retains those tables plus every named cut as a hexadecimal tip mask under `$campaign/factor-lead/`. The second recomputes and compares the files. No acquisition or forecast fitting is involved.

```bash
python3 -B tests/topology_family/t26_factor_lead.py "$data" "$campaign" "$tables"
python3 -B tests/topology_family/t26_factor_lead.py --check "$data" "$campaign" "$tables"
```
