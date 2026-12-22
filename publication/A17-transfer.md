# A17 · Two queues for d10 exclusion

[Native implementation](../src/topology_family_transfer.cpp) · [A16 starting point](A16-transfer.md) · [Panel results](A17-B17/d10-transfer.tsv) · [Receipts](../../ogi-phylo-results/larch3-A17-B17.qrfvZtIE/transfer)

**At most 8.268624 × 10⁵⁹² candidates remain for a d10 tree of score 628.** The count fell by a factor of 65,936.5 from A16, and the largest estimated chart fell by a factor of 6.94. The minimum score is still in **628–629**. We counted a disjoint superset of possible score-628 topologies. Every exclusion is conditional on reaching 628 and the superset could still contain no tree of that score.

## Continue at a surviving piece

The A16 frontier has 1,684 pieces across 134 boxes, with a large imbalance even inside individual boxes. The single piece numbered 60 in box 72 carries 38.27% of the entire count. The first nine pieces by count belong to 72, 32, 61 and 196. These nine together hold about 87.49% of the count.

Use the [verified A16 frontier](A16-B16/d10-transfer-frontier.tsv) to reconstruct the actual requirements and bans of all surviving pieces, including the unreplaced A15 exteriors. In each round issue two independent lists of the largest pieces, one by count and one by estimated maximum chart cells. Break ties by box and piece ID. Give each list 32 addresses in the first round and 64 in each subsequent round. Skip a ranking already tried on an unchanged piece. A fresh descendant can re-enter either list.

The native continuation takes a disjoint list of subdomains. It checks A13 ancestry, recomputes the incoming count and chart from the masks, rejects duplicate addresses, and demands an explicit separating decision or crossing requirements for any two entries in the same box. Rebuild the price context in every receiving piece. The 715 historical row identifiers provide candidates for a fresh integer proof.

In each piece, collect currently two-sided binary supports. The mass policy takes up to 32 supports with the fewest trees displaying them. The chart policy takes up to 32 with the smallest chart when required, breaking ties by presence count. Collect both features in either run. Exact local counts include all inherited bans.

1. Price the simultaneous absence of the selected supports. If the price does not strictly exceed 628, retain the entire piece.
2. A strict price proves a disjunction. Order its members from the most expensive presence to the cheapest under the chosen ranking. Try dropping prefixes by bisection. Every accepted suffix must have its own strict receipt. An unsuccessful jump only changes which suffix to try next. No monotonicity of the pricing heuristic is needed.
3. Keep the first retained literal and try deleting the others individually. Each accepted deletion needs another strict receipt. Divide the resulting disjunction into first-presence children, requiring a pivot and banning every preceding pivot. Reprice every nonempty child and discard only strict ones. Exact counting and profiling on the rest produce the new rows.

The two queues can target the same piece. For each parent, keep the option with least count among the incoming piece and those certified refinements whose maximum chart does not increase. Break ties by chart, number of pieces and policy name. Retain the full exterior once. In particular, choosing a whole partition avoids double counting and preserves coverage without assuming that two lists of children coincide. The next round starts from this merged ledger.

## Results and limitations

| Round | Parents per queue | Common parents | Replaced | Surviving pieces | Fraction of A16 | Maximum chart cells |
|---|---:|---:|---:|---:|---:|---:|
| A16 | — | — | — | 1,684 | 1 | 1.344731 × 10⁷² |
| 1 | 32 | 13 | 51 | 1,755 | 0.00708358 | 4.357925 × 10⁷¹ |
| 2 | 64 | 27 | 100 | 1,929 | 0.000117855 | 2.178963 × 10⁷¹ |
| 3 | 64 | 14 | 111 | 2,147 | 0.0000151661 | 1.936856 × 10⁷¹ |

The [queue ledger](A17-B17/d10-transfer-queues.tsv) records all 320 attempted refinements. Of their initial full omissions, 314 are strict. Across all six commands, 3,735 of 5,859 signed probes were strict. Most successful probes support disjunctions or their simplification. Their counts cannot be added as independent exclusions.

On the [54 common addresses](A17-B17/d10-transfer-pairs.tsv), mass yields a smaller count 22 times and chart 10 times, with 22 ties. Chart yields a smaller maximum chart 26 times and mass twice, with 26 ties. The chart queue discovers a 17,683-fold smaller count than mass on piece 22 of box 61. The reverse occurs on piece 1 of box 32, where chart fails the first omission and mass retains only 0.00001118005 of the parent. The two rankings therefore supply complementary information. The address and menu priorities both change between the two queues. The common addresses isolate the menu comparison within this panel, with different realized work and no claim of generalization to another dataset.

The merge favors count within a per-parent chart cap. In round two, the chart arm alone attains a smaller maximum of 1.936856 × 10⁷¹ and retains 0.00266682 of A16. The merged solution accepts a larger chart on box 61 to retain just 0.000117855 of A16. The next round recovers that chart size at a much smaller count. The [frontier by box](A17-B17/d10-transfer-frontier.tsv) now places 56.13% of all remaining candidates in box 196 and 12.16% in 32. Boxes 72 and 61 together carry less than 1%.

The largest single chart is now on piece 7 of box 32. Both policies try the same 32 bans there, with an inconclusive packed price of 627.9994348. Both also stall on piece 18 of box 196 with only 16 two-sided binary questions. Reordering the same complete omission cannot change that receipt. The next test should change the available inequalities or partition these parents using a new separator and reprice both signs. A second opportunity is to intersect distinct first-presence partitions for the same parent before choosing a whole partition, as in [A16](A16-transfer.md). A matched comparison of singleton omission prices with the two present rankings also remains open.

## Replay and proof boundary

Use a Release research build. The [driver](../tests/topology_family/a17_transfer.sh) creates an empty result directory, derives requests from archived inputs and runs each native producer and verifier. The [independent checker](../tests/topology_family/a17_transfer.py) reconstructs the menus, bisection choices, signed propositions, integer dual or direct prices, first-presence children, topology counts and chart estimates. It also checks that the specified source pieces match the pinned earlier ledger. The driver expects the same prior campaigns as [A16](A16-transfer.md), including the A15 and A16 transfer receipts.

```bash
set -eu
tool=/path/to/research-build/larch3
data=../ogi-phylo-results
out=$(mktemp -d)
tests/topology_family/a17_transfer.sh "$tool" "$out/run" "$data"
tests/topology_family/a17_transfer_negative.sh "$tool" "$out/run" "$data"
```

For one native queue, pass the generated request to the [A13 continuation launcher](../tests/topology_family/a14_case.sh).

```bash
priority=654/8,628/4,376/2,362/4,231/4,651/2,359/4,319/2
for step in produce verify; do
  A14_DATA="$data" tests/topology_family/a14_case.sh "$tool" d10 "$step" "$out/one" \
    --transfer "$out/run/input/mass.tsv" --priority "$priority"
done
```

The TSV header is `box piece required forbidden mass max_cells ranking policy` separated by tabs. The campaign uses `ranking` equal to `mass` or `chart` and `policy` equal to `jump`. The linear alternative attempts the ordinary descending deletion order. The priority list is inherited from the earlier interface. The local ranking is recomputed from all eligible binary supports.

A native `larch3.transfer.v4` report has scope `queue`. Its input digest commits to the requested pieces. Its count covers only those pieces. The queue rows give the boundaries of consecutive runs in `transfer-pieces.tsv`, whose child IDs restart for each parent. The [final ledger](../../ogi-phylo-results/larch3-A17-B17.qrfvZtIE/transfer/survivors.tsv) assembles the survivors and untouched pieces with fresh per-box IDs for the next round. The full-panel claim requires the predecessor coverage and the exact replacement audit. A standalone queue replay cannot certify what lies outside that queue.

The [work table](A17-B17/d10-transfer-work.tsv) includes repeated setup in each native command. Producers used 103,651,199,834 work units and verifiers 103,696,285,345. Peak managed storage was 31,825,593 and 39,409,408 bytes per process respectively. External ledger assembly, Python checks and the cost of the prior campaigns are separate. A [96-file manifest](A17-B17/d10-transfer.sha256) binds the six requests, native outputs, five comparison tables and assembled survivor ledger. The campaign ran the individual steps on a shared host. The combined shell driver was syntax-checked.

All six native replays and all six independent audits passed. The [negative checks](../tests/topology_family/a17_transfer_negative.sh) rejected an altered incoming count, a repeated address and the same subdomain under a second address. Reissuing the requests and reconstructing the ledger and comparison tables from the receipts reproduced every file byte for byte. The [build record](../../ogi-phylo-results/larch3-A17-B17.qrfvZtIE/transfer/checks/README.md) distinguishes the two campaign builds. The second included a temporary, unused singleton ordering experiment. All six requests used the same bisection rule. A separate integrated build also replayed the third mass queue with identical work.
