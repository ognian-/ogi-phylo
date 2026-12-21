# A14 d2 · Which questions are worth pricing?

[Original forecasts](A13-d2.md) · [Frozen ranks](A13-B13/d2-next.tsv) · [Native sweep](../src/topology_family_sweep.cpp) · [Regional tests](A14-regions.md)

**Two pairs per box in the forecast order leave 2.41718% of the selected candidate count.** All 74 pairs leave 2.41259%. The short run consumes 19.0% of the full balanced run's production work, with proof verification metered separately. These are three related boxes from one dataset. The optimum score stays 493. Its exact multiplicity is open.

## Frozen comparison before regional exclusions

Use [A13 main](A13-B13/d2-main.json) as the pinned input. Select 99, 107 and 109. Exclude all A13 trial outcomes from their entire A7 lineages 342, 462 and 484 when forecasting. Match prior answers by signed named masks across question aliases and either pair orientation. Denominators count only nonempty trials. Recompute the four exact counts in the receiving box.

- `balanced` takes pairs in the original order by decreasing smaller marginal count, introducing one more question at a time.
- `mass` takes pairs by decreasing largest answer count.
- `history` ranks by the sum of count times historical rejection frequency over nonempty answers. Unseen answers contribute zero.
- `largest` uses the mass order and prices only the largest answer of each visited pair.
- `signed` uses the history order and prices only the answer contributing most to that pair's forecast. Break ties by size, then the order YY, YN, NY, NN.

The first three policies price every nonempty answer in a visited pair. Pair rank ties always retain balanced order. Every rejection requires a fresh strict price in this box. An unpriced answer stays eligible. Negate rejected assignments into clauses, split the conjunction into disjoint boxes and reprice every nonempty part. Keep the 98 unselected boxes unchanged. The sweep writes evidence for the selected boxes separately from the original ledger.

| Probe allowance per box | Policy | Pairs | Answers | Production work | Selected fraction | Whole-panel fraction |
|---|---|---:|---:|---:|---:|---:|
| 25M | Balanced | 6 | 24 | 319,052,126 | 1 | 1 |
| 25M | Mass | 6 | 24 | 328,953,562 | 0.518187 | 0.520983 |
| 25M | History | 6 | 24 | 319,925,650 | 0.024172 | 0.029835 |
| 25M | Largest | 15 | 15 | 278,426,603 | 0.518188 | 0.520984 |
| 25M | Signed | 15 | 15 | 285,589,328 | 0.039141 | 0.044717 |
| 100M | History | 15 | 60 | 498,572,292 | 0.024171 | 0.029833 |
| Full | Balanced | 74 | 296 | 1,686,186,776 | 0.024126 | 0.029789 |
| Full | Signed | 74 | 74 | 596,563,671 | 0.039096 | 0.044672 |

[All fifteen runs](A14-B14/d2-sweep.tsv) · [Box-level results](A14-B14/d2-sweep-boxes.tsv)

Each allowance pays for menu creation, counting, applicable history capture and lookup, exact ranking and trial work. Capture cost is shared across targets. Test the allowance before a pair and finish a started pair. Final partitioning and fresh prices are also charged to the command. Consequently the table compares equal probe allowances with different actual total work. There is no stop on the first fully rejected pair in this experiment. A zero budget in the tables means the entire menu. Every archived rank and predicted fraction matched. An independent replay checked all 1,496 winning prices and all partitions across the fifteen commands.

**The first pair explains the difference on 99.** `451/4` × `1138/2` is balanced rank 24 and history rank 1. Its four answers all fail, even though no historical YY trial failed. The single-answer policy takes NN and leaves a surviving complement of 1/33 after repricing. In contrast, the first two history pairs eliminate the whole box. On 109, history leaves 0.010686% after two pairs. On 107, even all ten pairs remove nothing. This limits the value of improving the ordering further without changing what is conditioned upon.

## Repeat after testing the interiors

The following arms were chosen after the frozen comparison. First establish the [eight additional regional requirements](strassen/d2-required.tsv) and the four eliminated boxes. Remove 109 from this comparison because the regional test has no survivor there. Append all eight requirements before creating the new menus. The amended denominator counts legal resolutions under those requirements and can include locally dominated shapes.

| Box | Free questions | Pairs | Complete signed assignments | Surviving assignments | Fraction of amended count retained by either method |
|---:|---:|---:|---:|---:|---:|
| 99 | 5 | 10 | 32 | 0 | 0 |
| 107 | 3 | 3 | 8 | 4 | 1/21 |

[Native comparisons](A14-B14/d2-sweep-amended.tsv). `amended` prices every pair then the complement. `complete` partitions directly on all remaining questions, up to 12, and prices every nonempty assignment. Its pricing is in the finish column and the pair columns are zero. The run proof and work columns apply to both boxes together. Exhaustion of this menu still leaves 4.3033 × 10²⁴ estimated chart cells in 107.

All four surviving assignments on 107 display `908/2`. Test its absence directly after the eight requirements. The single price in 107 is 3957/8, above 493. Across the entire panel **all 101 opposing domains are excluded**, by an empty regional survivor set or by a strict recomputed price. This supplies a ninth required named clade. The 1/21 reduction in ordinary count cannot be applied proportionally to the regional bound. For example, in the nine-tip cut `0x440000000000200100000020003420` in 107, exactly 45 of 66 eligible shapes display the newly required clade.

## Recount the joint implications

To measure how much more single-question pricing can find, test all 35 unresolved clade questions across 101 boxes. For each box add the clades whose absence fails, then recompute the full intersection with the regional survivor test. The additional globally required question beyond the eight regional consequences is again `908/2`. Most further requirements hold only in individual boxes. Apply the independent exclusion of 99 once.

The full single-question run issues 1,766 prices and uses about 11.1 billion work units. Targeting `908/2` alone issues 194 prices and costs about 1.71 billion work units. These include the regional calculations. The separate pair test excluding 99 must also be charged when comparing combined policies. Since `908/2` was chosen after the first sweep, this cost comparison describes replay with a known priority.

| Necessary conditions | Upper fraction of A13 candidates which can be optimal |
|---|---:|
| Regional test alone | 8.096665 × 10⁻¹¹ |
| Regional test plus original pair exclusion of 99 | 7.505677 × 10⁻¹¹ |
| Regional test plus `908/2` | 5.520453 × 10⁻¹¹ |
| Regional test plus `908/2` and exclusion of 99 | 5.117507 × 10⁻¹¹ |
| Regional test plus every box's single-question implications | 5.115164 × 10⁻¹¹ |
| All those implications and exclusion of 99 | **5.115122 × 10⁻¹¹** |

[Joint counts](A14-B14/d2-sweep-closure.tsv) · [Opposing boxes by question](A14-B14/d2-sweep-opposing.tsv). The strongest upper bound is about 3.22667 × 10¹⁹², a factor of 19.55 billion below the A13 candidate count. Box 107 accounts for 99.954% of it. Next, focus on new conditional subtrees or informative site interactions inside that junction. The three remaining question coordinates alone have already been jointly priced.

## Reproduce

From the repository root with the archived A7, A13 and R21 inputs in the sibling results directory. The native implementation reads only the pinned continuation and its current tree and certificate. The independent Python audits also use the historical inputs. Use new output paths.

```bash
set -eu
tool=/path/to/larch3
t=tests/topology_family
root=$(mktemp -d)
"$t/a14_sweep.sh" "$tool" "$root/forecast"
"$t/a14_sweep_replay.sh" "$tool" "$root/negative"
"$t/a14_sweep_amended.sh" "$tool" "$root/followup"
python3 -B "$t/a14_sweep.py" "$root/forecast" "$root/check"
python3 -B "$t/a14_sweep.py" "$root/followup" "$root/check" --amended
for arm in 908 all; do
  python3 -B "$t/a14_blocks.py" ../ogi-phylo-results "$root/followup/$arm"
done
python3 -B "$t/a14_sweep_closure.py" "$root/followup" "$root/check"
for f in publication/A14-B14/d2-sweep*.tsv; do
  cmp "$f" "$root/check/${f##*/}"
done
```

The negative replay checks that unaffordable probes retain all selected boxes, invalid policies and insufficient command work fail, and verification rejects altered ranks, cells, complementary boxes and prices.
