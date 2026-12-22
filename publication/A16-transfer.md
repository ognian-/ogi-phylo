# A16 · Joint d10 exclusions under opposite deletion orders

[Native implementation](../src/topology_family_transfer.cpp) · [A15 starting point](A15-transfer.md) · [Panel results](A16-B16/d10-transfer.tsv) · [Raw receipts](../../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ/transfer)

**The new bound on the number of d10 candidates at 628 is about 5.452041 × 10⁵⁹⁷.** This leaves 0.0002812453 of the A15 count, a 3,556-fold improvement. There are 1,684 disjoint pieces. The largest estimated chart falls from 2.324227 × 10⁷² to 1.344731 × 10⁷² cells, a factor of 1.73. The global minimum is still in **628–629**. Every exclusion assumes a tree achieving 628 in the specified box. These counts describe the surviving superset and do not establish that any such tree exists.

## The matched experiment

Freeze the five count targets 65, 164, 21, 57 and 193, and the chart targets 12, 21 and 139. This yields seven distinct boxes. Hold out both complete lineages from A7 leaves 34 and 35, covering boxes 37, 38 and 40. They stay out of the later reserve selection. A15 outputs and the historical inequality identifiers came from this alignment, so the held comparison addresses only the new policy within d10.

Each run starts from the same A13 broad continuation. Reconstruct the applicable constraints from the actual receiving box. Reuse A15's eight extra priorities and 12 reserve questions selected by fresh omission price, then chart and count. Solve the singleton, pair, triple and signed tests before considering a larger conjunction. Only a strictly verified integer lower bound above 628 excludes a branch. An inconclusive price retains the corresponding possibility.

On each of the 44 remaining pieces with two-sided questions, test omission of the entire available bundle. Every full omission is strict. A strict omission proves that at least one member must occur. To simplify this disjunction, drop a member tentatively and reprice. A deletion survives only if the new price is strict. Compare deleting in descending order of the number of trees displaying the clade with reversing that exact order. Keep the final first-presence partition order fixed. With $n$ available questions, charge one full test and up to $\min(n,24)-1$ deletion tests. This stops short of an order-dependent early exit on a singleton. Both directions spend exactly 673 omission probes. Work differs because first-presence children, price checks and exact recounts have different costs.

| Ten selected boxes | Fraction of their A15 count | Pieces | Largest estimated chart | Full producer work |
|---|---:|---:|---:|---:|
| Descending | 8.856040 × 10⁻⁷ | 112 | 1.695 × 10⁷¹ | 51,701,788,342 |
| Ascending | 1.365398 × 10⁻³ | 147 | 1.162 × 10⁷² | 51,789,687,980 |
| Joint | 1.427880 × 10⁻⁸ | 309 | 1.401 × 10⁷¹ | 63,267,713,201 |

The selected boxes held 89.72% of A15 mass. Across all 134 boxes the three fractions are 0.102823, 0.104047 and 0.102822. The remaining boxes dominate this comparison. The [box table](A16-B16/d10-transfer-boxes.tsv) shows a reversal on box 164. Ascending retains 3.1796 × 10⁻¹⁶ of that box's count and descending retains 6.3363 × 10⁻¹⁶. Combining them leaves 1.5613 × 10⁻¹⁸. Held box 40 closes in all three runs.

## Joining the two proofs

All 44 pairs of simplified disjunctions differ. Reuse the initial full omission once and give each direction its normal deletion allowance. This costs 1,302 omission probes. Test each nonempty first-presence child of each disjunction under all preceding absences.

Each surviving tree has exactly one first displayed member on each side. The two members form a shared index for a disjoint partition of the intersection. Unite the two sets of required clades and the two sets of bans, skip contradictory or empty cells and reprice each nonempty cell with **both** conditions. This also handles a clade that is first on both sides. A full branch count with the effective bans retains the named multiplicities. An identical pair of disjunctions needs only one partition.

Before the new cell prices the intersection already leaves just 1.657384 × 10⁻⁸ of the ten boxes' count. Strict fresh prices close 161 of 470 product cells and remove about 13.85% of that remainder. The final count is about 62 times tighter than descending alone on these ten boxes. The [per-piece comparisons](A16-B16/d10-transfer-bundles.tsv) separate the gain from intersection from that of the additional prices. Combining both proofs uses more work than a single direction and shares the entire preliminary search.

## Further experiments after inspecting the comparison

1. **More boxes.** Apply the joint policy to the next 18 mass or chart targets. This brings the full panel to 0.01055309 of A15. Boxes 130 and 205 close. The largest chart moves to 72.
2. **Reserve transfer.** Count which questions became first-presence children in the two partitions of the seven original target boxes. Remove the eight initial questions and order the remainder by number of distinct contributing boxes, total uses, then site and state bits. Supply the [first 20](A16-B16/d10-transfer-votes.tsv) as a reserve without screening the new boxes or expanding their triple menus. The 13 additional receiving boxes retain 1.697808 × 10⁻⁵ of their A15 count. In the held lineages this cheaper method retains 7.286357 × 10⁻⁷, far above the fresh joint search's 2.559643 × 10⁻⁴². It leaves 40 open and its count in 38 is much higher than that box's very small A15 bound. Keep the original joint results for the held boxes. This comparison changes both screening and the triple menu. It cannot isolate their individual contributions.
3. **Local rarity.** Box 196 now accounts for 97.58% of remaining volume. Inspection of the provisional 49 product cells showed that the first 19 account for 99.708% of this box. Rebuild that run from A13. On these 19 cells, rank the still two-sided binary clades by their actual local presence counts. All were two-sided in the enclosing box, so the original support pool suffices. Take up to 32 rarest, try their joint absence and simplify a successful disjunction from largest to smallest presence count using the same cap. Reprice the nonempty first-presence branches. All 19 initial tests succeed. Preserve the other 30 cells in full. This raises the box's piece count to 73 and reduces its fraction of the A15 box count from 0.603819 to 0.00235653.

The [new frontier](A16-B16/d10-transfer-frontier.tsv) puts 43.73% of remaining mass in 72, 23.56% in 61, 16.50% in 32 and 13.61% in 196. These are also the top four charts. The first three are natural tests for a prospective rarity rule. Select by current piece count and chart before running any child omission, and compare equal numbers of probes on local rarity, omission price and their intersection.

## Replay

The new controls are native C++ research options. Use the same A13 broad and R21 inputs as [the case launcher](../tests/topology_family/a14_case.sh). The example compares the two deletion directions and the fused search for three targets.

```bash
set -eu
tool=/path/to/research-build/larch3
out=$(mktemp -d)
list=654/8,628/4,376/2,362/4,231/4,651/2,359/4,319/2
for arm in down up meet; do
  request=publication/A16-B16/d10-transfer-focus.tsv
  options=()
  if [[ $arm == up ]]; then options+=(--reverse-delete); fi
  if [[ $arm == meet ]]; then request=publication/A16-B16/d10-transfer-focus-meet.tsv; fi
  for step in produce verify; do
    tests/topology_family/a14_case.sh "$tool" d10 "$step" "$out/$arm" \
      --transfer "$request" --priority "$list" "${options[@]}"
  done
done
```

The matched request uses tab-separated `box grow bundle omissions combine priority`. The cap includes the full omission. A `combine` value of 1 asks for both orders with shared initial pricing. The optional `refine` field before `priority` selects a positive number of surviving cells in deterministic output order for local rarity. The supplied format uses `box omissions combine reserve` with a comma-separated list of clades. The default list and reserve together must fit 32 questions. Each order leaves all undecided cases open. A command-level resource failure publishes no result.

The [runner](../tests/topology_family/a16_transfer.sh) creates 18 native runs. The [independent checker](../tests/topology_family/a16_transfer.py) verifies the A15 ledger, integer witnesses, both deletion orders, disjoint first-presence intersections, exact counts and chart estimates. It reuses a witness check across policies only for identical required and forbidden masks, receiving box and complete integer receipt. The final comparison replaces selected A13 domains in the prior ledger exactly once. It does not sum the untouched rows from separate runs.

```bash
tests/topology_family/a16_transfer.sh "$tool" "$out/run" ../ogi-phylo-results
python3 -B tests/topology_family/a16_transfer.py "$out/run" "$out/tables" --jobs 4
tests/topology_family/a16_transfer_negative.sh "$tool" "$out/run"
pins=$PWD/publication/A16-B16/d10-transfer.sha256
(cd "$out/run" && sha256sum --quiet -c "$pins")
```

All [234 deterministic outputs](A16-B16/d10-transfer.sha256) are pinned. The [work table](A16-B16/d10-transfer-work.tsv) charges every repeated setup, screen, price and count in the native commands. All producers together used 362,900,783,387 units and all verifiers used 363,056,144,903 units. The peak managed storage per process was 29,322,949 bytes for production and 46,452,183 for verification. The [build record](../../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ/transfer/checks/README.md) lists the three successive research builds. All 18 native replays and independent audits passed. The final executable also replays the original A15 focus panel and the ascending held run. The [negative checks](../tests/topology_family/a16_transfer_negative.sh) reject a changed deletion order, missing bans on a product and a zero omission cap. The initial targeting, later choice of boxes and vote ranking from stored records are external to this meter. The follow-ups are exploratory. In the bundle table the incoming and priced columns refer to the product stage before any local rarity pass. The final box and panel tables include that pass.
