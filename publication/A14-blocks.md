# A14 d2 · Which optimal subtrees can survive every exterior test?

[Native implementation](../src/topology_family_blocks.cpp) · [Regional proof](A14-regions.md) · [Original experiment](strassen-d2.md) · [Follow-up sweep](A14-sweep.md)

**At most 8.096665 × 10⁻¹¹ of the A13 d2 ledger can be optimal after the ten shared subtree tests.** The native run reproduces the [regional counts](strassen/d2-blocks.tsv), [eight additional requirements](strassen/d2-required.tsv) and [all 101 box counts](strassen/d2-boxes.tsv) byte for byte. Of 6.308098 × 10²⁰² candidates at most 5.107456 × 10¹⁹² remain. Boxes 8, 88, 95 and 109 contain no unrestricted optimum. The score remains 493. The exact count is open.

## Counting and pricing

Use an unconditional, pinned continuation with the upper score equal to the certified lower bound. Intersect the explicit required clades of the live boxes. Consider each immediate child of this common root containing 4–16 tips, with at most ten children at any internal junction. These disjoint cuts permit separate substitutions. For each cut make one common response chart, and certify eliminations against the common exterior hierarchy. A box can impose additional interior obligations. Intersect its actual named shapes with the response classes surviving the common test.

Independently count the legal binary resolutions at every junction after projecting its bans. Multiply these factors within each cut and compare them to the grammar's full named count. The remaining factors count the contracted exterior. Their product with every unfiltered cut must equal the original box count, which is independently recomputed by inclusion–exclusion. Replacing local factors by their retained counts gives the upper bound. Summing over the disjoint boxes needs no correction for overlap.

The eight requirements come from intersections over **every** tied witness in the surviving grammar. They lower the maximum chart estimate in 107 from 6.8852 × 10²⁴ to 4.3033 × 10²⁴ cells. Repricing all 97 remaining boxes with these requirements gives no further whole-box exclusion.

The [six original counterexamples](A14-B14/d2-block-counterexamples.tsv) leave two opposing boxes for `313/1` and three for `433/4`. Box 8 falls to the regional test. The five nonempty opposing subdomains receive fresh prices, all at or below 493. In 52 and 53 both answers are possible, so the opposing count uses an additional ban. An inconclusive price leaves the branch open.

For any requested question, a zero regional count or strict price on the negative answer makes the positive answer necessary within the box. Recount all such requirements jointly on its hierarchy and regional grammar. The [expanded experiment](A14-sweep.md#recount-the-joint-implications) finds another globally necessary clade, `908/2`. Combining all 35 questions with the independently priced exclusion of 99 reduces the count upper bound to **5.115122 × 10⁻¹¹** of A13. This post-forecast result requires additional work. The initial regional run did not use the expanded menu.

## Why the exterior matters

The focus experiment takes the largest-arity eligible cut directly below the largest junction in box 107. Its 12 tips have 34,459,425 legal binary shapes. The three interfaces reproduce the [pilot comparison](strassen/d2-responses.tsv).

| Exterior | Distinct response functions | Winning functions | Eligible named shapes |
|---|---:|---:|---:|
| Arbitrary parent bases | 27 | 23 | 89,775 |
| Observed exterior bases | 10 | 9 | 59,535 |
| Rerooted 107 hierarchy | 4 | 3 | 31,185 |

For an explicit test, order the 88 child slots by least named tip rank. Start a left comb with the cut and two other children in increasing slot order, then use the remaining children in their original order. Resolve every other free junction outside the cut as a left comb. Check every introduced clade against all bans and charge the fixed reference. For each of 3,741 contexts, test all seven retained raw vectors. In **3,604** contexts every vector ties. In **136** contexts one vector wins alone. In **one** context another wins alone. The following [full-tree examples](A14-B14/d2-block-placements.tsv) use the row IDs of this specific run.

| First two neighbours | Row 4610 | Row 4641 |
|---|---:|---:|
| 0, 1 | 791 | 791 |
| 26, 64 | 791 | 792 |
| 33, 39 | 804 | 803 |

Common summaries can conceal very rare reversals. These placements show a distinction in a constrained continuation experiment. They are far above 493. A separate probe pairs slot 40 or 43 with slot 42 first. Although the two candidate slots agree on the unrestricted local signature, the second placement violates one ban.

## Reproduce

Use the research build with the sibling archives identified by [the case runner](../tests/topology_family/a14_case.sh). The first command runs the original two-question experiment. The second reconstructs and byte-checks its artifacts.

```bash
case_runner=tests/topology_family/a14_case.sh
"$case_runner" "$tool" d2 produce "$out" --blocks --local-focus 107 --priority 313/1,433/4
"$case_runner" "$tool" d2 verify  "$out" --blocks --local-focus 107 --priority 313/1,433/4
```

The native command is `plan-topologies --frontier --reuse PRIOR --extend DIGEST --continue-boxes --blocks` with the usual source, certificate, output and resource options. `--local-focus` selects optional junction diagnostics and `--priority` selects optional omission probes. All inputs are read from the pinned continuation and its source and certificate. Probe order is recorded in `blocks.json`. Replay uses `verify-plan` with `--result` in place of `--out`.

For the complete control panel, use a fresh output directory and run from the repository root.

```bash
tests/topology_family/a14_blocks.sh "$tool" "$run"
data=../ogi-phylo-results
python3 -B tests/topology_family/a14_regions.py "$data/larch3-r21.e5SIe8JE" \
  "$data/larch3-A13-B13.Qmik1IPg/run/plan-d2" "$run/d2" --case d2
python3 -B tests/topology_family/a14_blocks.py "$data" "$run/d2"
python3 -B tests/topology_family/a14_blocks_report.py "$run" "$tables"
```

The [independent audit](../tests/topology_family/a14_blocks.py) verifies the opposing counts, replays all 102 price proofs and scores the placement panel by rerooting through the reference. The same checker accepts the `908` and `all` directories from the [expanded sweep](../tests/topology_family/a14_sweep_amended.sh). The [replay checks](../tests/topology_family/a14_blocks_replay.sh) cover edited proof artifacts and a work stop. [Metered work](A14-B14/d2-block-work.tsv) includes diagnostic probes. The [exact controls](A14-B14/d2-block-controls.tsv) recompute the 120-digit d5 count, all 21,870 d7 optima and 162 d8 optima using the existing partitioned path. The regional test leaves those three candidate ledgers unchanged because they have no qualifying common root children.
