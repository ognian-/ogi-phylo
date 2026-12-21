# A15 · Pricing unresolved d10 assignments

[Implementation](../src/topology_family_transfer.cpp) · [A14 baseline](A14-transfer.md) · [Counts](A15-B15/d10-transfer.tsv) · [Proofs](A15-B15/d10-transfer-proofs.tsv) · [Raw runs](../../ogi-phylo-results/larch3-A15-B15.PsYgo0iE/transfer/final)

**The full follow-up leaves 4.121014 × 10⁻⁷ of the A14 candidate count.** This tightens that count by a factor of 2,426,587. The largest estimated chart falls 20.57 times. The 488 disjoint surviving pieces still contain about 1.938536 × 10⁶⁰¹ possible named binary trees. Each exclusion assumes a tree achieving 628 in the specified d10 box. The **global score interval remains 628–629**.

## Experiment

Start each native run from the verified [A13 broad continuation](A13-d10.md). Reuse the eight original priorities and A14's revised list for box 33. Retain the same 715 historical row identifiers. All prices are reconstructed on the actual receiving hierarchy. A direct or packed integer lower bound strictly greater than 628 suffices. Equality and failed proposals leave the family open.

The four primary requests partition the 134 inputs. Every run also carries the full count of each unselected box. Sum the rows *selected by each request*, once per original box. The follow-up replaces 14 of these rows, each proved again from A13. The [audit](../tests/topology_family/a15_transfer.py) checks coverage, both counters and every replacement.

| Across the same 134 boxes | Pieces | Fraction of A14 | Largest chart estimate |
|---|---:|---:|---:|
| A14 revised | 450 | 1 | 4.781266 × 10⁷³ |
| A15 through pairs | 348 | 0.02232446 | 1.594 × 10⁷³ |
| Through triples | 523 | 8.836164 × 10⁻⁵ | 7.969 × 10⁷² |
| Plus signed tests | 402 | 8.836092 × 10⁻⁵ | 7.969 × 10⁷² |
| Exploratory follow-up | 488 | **4.121014 × 10⁻⁷** | **2.324227 × 10⁷²** |

The primary comparison retains 5.192616 × 10⁻¹⁴ of A13 broad. The follow-up retains 2.421754 × 10⁻¹⁶. These are counts of a superset of hypothetical 628 trees. Estimated chart sizes describe potential dynamic programming state spaces. They do not measure states actually constructed.

### Native screening

The [focus](A15-B15/d10-transfer-focus.tsv) covers 22, 38 and 12. The [held group](A15-B15/d10-transfer-held.tsv) and [seven additional targets](A15-B15/d10-transfer-next.tsv) use the same rule. Generate every distinct union of observed non-reference states in the existing clade question generator. Require two nonempty answers. Remove the already eligible priorities. Rank the rest by the larger of the direct and checked packed omission prices, descending. Break ties by smaller chart on presence, smaller presence count, then site and state bits. Append eight. The screen only proposes a menu. Reprice the selected omissions before applying them. On the [remaining 119 boxes](A15-B15/d10-transfer-carry.tsv) keep the A14 lists.

This charged 19,585,544,198 units of native work for 1,715 screen prices and the associated selection, including generating the questions and computing both branch charts. The prior box 33 list is a fixed control inherited from A14. Its original offline selection cost is outside this meter.

### Signed tests

Check every singleton, pair and triple omission lacking a previously successful subset, including the first-pair control. The primary panel yields 445 singleton, 719 pair and 285 triple clauses. All proper subsets of each retained triple were tried without a strict price. This establishes a limitation of the tested search. A feasible primal certificate would be needed to prove insufficiency of the relaxation.

Partition the clause survivors exactly as in A14. Price each whole piece, including the clades required by that particular assignment. On an expanded menu try *both* answers to each remaining two-sided question in order. If one fails strictly, impose its complement before the next test. If both fail, discard the piece. Otherwise keep both possibilities. This is a single pass.

The 993 additional probes exclude 116 whole pieces immediately and another five via two strict branches. For instance, on box 22 piece 4, after requiring `9/2` and `16/8`, absence of `448/1` costs at least 628.02496546 and presence at least 628.03053307. The two branches cover the surviving premise. Across the whole panel the count changes very little at this stage because a few other boxes dominate.

| Focus box | Retained fraction of its A14 count | Remaining pieces | Largest chart estimate |
|---|---:|---:|---:|
| 22 | 9.090096 × 10⁻⁴⁰ | 2 | 8.406491 × 10⁶⁷ |
| 38 | 1.067801 × 10⁻⁵⁸ | 1 | 1.847129 × 10⁶⁵ |
| 12 | 3.451928 × 10⁻⁹ | 6 | 2.324227 × 10⁷² |

**Lineage check.** Reserve all A13 descendants of A7 nodes 2, 9 and 176 for applying the same eight-question rule. Nodes 2 and 9 cover entire A7 leaves. Their combined retained fraction is 1.028360 × 10⁻²⁴ of A14. Node 176 belongs to leaf 25, which has other branches in this campaign. Its three descendants retain 2.303944 × 10⁻¹³. Boxes 3, 136 and 137 close entirely. The [ancestor table](A15-B15/d10-transfer-boxes.tsv) follows the archived seed IDs through A12 fixed, A11 early and A10. These are held branches for the A15 rule only. A14 outcomes were visible and the row bank is shared within d10. This design cannot measure transfer to an independent alignment.

### Larger omission bundles

After inspecting the primary count and chart estimates, revisit [five boxes](A15-B15/d10-transfer-deep.tsv) and grow the menus of [five](A15-B15/d10-transfer-expand.tsv) and [four](A15-B15/d10-transfer-extra.tsv) additional boxes. The follow-up also reserves the next 12 ranked supports for each box. The reserve avoids an exhaustive triple sweep over the enlarged list.

1. For a piece left open by signed tests, collect its still two-sided menu and reserve questions. Test their joint absence. If inconclusive, retain the whole piece.
2. On a strict proof, try deleting each assumption once in descending order of the number of trees displaying it in this piece. Accept a deletion only after a fresh strict proof. This aims to leave a disjunction of rare clades. It does not certify minimality.
3. Split by the first displayed member of the resulting disjunction. Reprice each nonempty positive child with every preceding member absent. The all-absent child has a strict receipt. Recount each open child with its effective bans.

All 46 attempted joint omissions were strict. Fourteen retained bundles have four to eight members. There are 139 nonempty first-presence branches, 13 of which are excluded by their own prices. On box 72 piece 1, joint absence of `359/4,662/2,63/2,384/4,9/2` has the checked lower bound **628.00370080**. Three of these five questions came from the reserve. Box 72 retained almost its entire A14 count before this follow-up and 1.122163 × 10⁻⁵ afterwards. See the [46 receipts](A15-B15/d10-transfer-bundles.tsv) and the raw joint ledgers for their full premises.

The revisions gain a factor of 214.4 on the primary count. The next mass targets are 65, 164, 21, 57 and 193, together about 74.6% of the remainder. The largest charts occur in 12, 21 and 139. Test a fresh screen on these boxes before increasing the maximum arity globally. A useful control would reverse the deletion order while fixing the full omission test and keeping both branch counts.

## Cost and replay

The [work table](A15-B15/d10-transfer-work.tsv) includes repeated setup and full native verification. Four primary producers use 93,798,123,215 units. All seven use 166,992,401,161, including 38,220,813,722 in screening. Verification uses 167,036,994,007 units. Peak managed storage per process is 29,314,318 bytes for production and 38,681,364 for verification. The focused and exploratory results use different work. Selection of the follow-up boxes from the primary table was manual.

Use the research build and the same pinned A13 and R21 inputs as [A14](../tests/topology_family/a14_case.sh). The ordinary native operation accepts a TSV with fields `box grow priority`, separated by tabs, or `box grow bundle priority` to reserve additional questions. A dash in the priority field uses the command default. The total number of live inputs, additions and reserves per box is capped at 32. A zero growth request still tests whole assignments. A resource failure publishes no new result. The v2 report includes the request digest. The new `transfer-screen.tsv` and `transfer-joint.tsv` store the ranking inputs and signed witnesses. The latter records every required and forbidden mask. Its piece number refers to the incoming triple partition.

```bash
set -eu
tool=/path/to/research-build/larch3
out=$(mktemp -d)
list=654/8,628/4,376/2,362/4,231/4,651/2,359/4,319/2
for step in produce verify; do
  tests/topology_family/a14_case.sh "$tool" d10 "$step" "$out/focus" \
    --transfer publication/A15-B15/d10-transfer-focus.tsv --priority "$list"
done
tests/topology_family/a15_transfer.sh "$tool" "$out/run" --bundles
python3 -B tests/topology_family/a15_transfer.py "$out/run" "$out/tables" --bundles
python3 -B tests/topology_family/a15_transfer_replay.py "$tool" "$out/run"
pins=$PWD/publication/A15-B15/d10-transfer.sha256
(cd "$out/run" && sha256sum --quiet -c "$pins")
```

The [runner](../tests/topology_family/a15_transfer.sh) uses four parallel primary requests and three parallel follow-ups. Omit `--bundles` on both calls to run just the primary panel. The separate standard-library Python audit reconstructs the prices, choices, partition and counts. All seven native runs and independent audits passed. The [negative checks](../tests/topology_family/a15_transfer_replay.py) reject altered screen and joint numerators, a growth request over 32, a zero reserve in the bundle format and an interrupted screen. The original A14 eight-box menu replays under the extended code.
