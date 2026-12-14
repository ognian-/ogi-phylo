# Adaptive chart storage

Set `dag_fitch_chart_limits::adaptive_profiles` to select a representation during preparation. Both controls false keep the dense chart. Explicit `sparse_profiles` takes precedence. The [chart](../../src/dag_fitch_chart.cpp) reports the effective choice in `metrics.sparse_profiles` and whether it used the selector in `metrics.adaptive_profiles`. Additive repair keeps that choice even if the expanded graph would trigger a different cold decision. The [per-row density fallback](native-sparse.md) remains active in sparse mode.

## Decision

Let $P$ count weighted classes, $T$ active terminals, $I$ active internal nodes excluding UA, and $E$ terminal exceptions across classes. Ordinary and fixed-exterior charts reuse the count of stored leaf entries after grouping duplicate columns. This avoids charging repeated sites as if each required a separate packed entry. Typed charts count masks unequal to the reference singleton while validating the input. The selector costs one work unit plus one per typed input mask.

Use sparse rows only when $4 \le P \le 2^{28}$ and $8E \le TP$. This leaves a factor of two below the break-even occupancy for four-byte exceptions. Also require

$$
4E + I\lceil 4E/T\rceil + D + V < IP .
$$

The estimate counts terminal copies and one average response per internal node. $D$ is the representative directory, eight bytes per 32 original sites rounded up, or zero for typed input. $V$ charges for a vote vector and touched bitset when general joins may occur, conservatively including inactive Source shapes. Dense terminals borrow their observations. An unrepresentable estimate chooses dense. Actual allocation still uses the chart provider. The estimate omits frontier widths, shared rows and growth overlap, so it cannot guarantee a peak or a faster solve.

## Replay

Across the [18 pinned inputs](native_sparse.tsv) automatic selection chose sparse on 15 and dense on d7, d8 and d9. Every score, combination count, state count, profile size and chart owner peak matched its selected control. Charged work matched that control plus one. For d1 and d7–d9, all proper-node dictionaries matched the dense chart, and all three modes produced byte-identical verified trees.

| Case | Terminal occupancy | Automatic | Dense ms | Sparse ms | Auto ms |
|---|---:|---|---:|---:|---:|
| d1 | 12.40% | Sparse | 218.30 | 86.71 | 90.99 |
| d6 | 11.93% | Sparse | 14.12 | 5.20 | 4.56 |
| d7 | 15.48% | Dense | 24.91 | 14.75 | 25.52 |
| d8 | 16.16% | Dense | 12.51 | 9.71 | 12.66 |
| d9 | 22.53% | Dense | 4.99 | 4.97 | 5.24 |

These are medians over all six mode orders on a shared machine, covering initialization and solve with relaxation off. The selector avoids both prior owner-peak regressions, saving 58,584 bytes on d7 and 9,632 on d9 compared with forced sparse. d7 pays a time penalty. d8 misses a faster sparse solve that also saved memory. The threshold is retrospective and remains opt-in.

## Reproduction

Use the Release targets below with the sibling results archive. The [fixture](../../tests/incremental_chart_repair/repair.cpp) also checks typed masks at the occupancy threshold, work exhaustion, weighted exterior pricing and an extension that changes the preferred cold policy.

```sh
cmake --build "$BUILD" --target incremental_chart_repair_probe_original test_incremental_chart_repair_original
"$BUILD/test_incremental_chart_repair_original"
python3 tests/incremental_chart_repair/dispatch.py "$BUILD/incremental_chart_repair_probe_original" --timing
```
