# A14 · Joint absence prices on d10

[Native transfer](../src/topology_family_transfer.cpp) · [Receiver pricing](../src/topology_family_target.cpp) · [Prior pilot](strassen-d10.md) · [Frozen tests](A14-B14/d10-transfer.tsv) · [Retargeted run](A14-B14/d10-transfer-revised.tsv)

**The full native search with one revised priority list leaves 5.876597 × 10⁻¹⁰ of the A13 broad candidate count.** That is about a 1.70 billion-fold reduction. The largest estimated chart falls sixfold from 2.869 × 10⁷⁴ to 4.781 × 10⁷³ cells. There are 450 disjoint pieces. D10 still has score interval **628–629**. Every conclusion about clade requirements here is conditional on a tree attaining 628 in the specified box.

## Freezing the comparison

The [eight original questions](A13-d10.md) specify named clades by one-based site and the union of chosen non-reference base bits. Each box uses the sublist with two nonempty answers. The row bank consists of 715 distinct identifiers from A13 broad `best.tsv` and `absence-best.tsv`. An identifier requests a particular original inequality, projected pair or triangle. Donor weights and exclusion flags play no role in the receiving test.

1. Replay [140 receipts](strassen/d10-transfer.tsv) on the seven previously selected boxes and founder control 42. The direct bound, 76 strict dual packings and 63 feasible primal points reproduce every decision and every published count. This gives 77 strict results. Five of them repeat the effect of an earlier singleton.
2. Start again with just the [eight box IDs](A14-B14/d10-transfer-menu.tsv) and the frozen questions. Solve every packing afresh in native code. All 77 strict results and all 63 open results agree with the receipt replay. The 25 singleton, 24 pair and 23 triple clauses leave 156 pieces including 126 untouched boxes.
3. Before changing priorities, repeat on [all 134 inputs](A14-B14/d10-transfer-all.tsv). Of 2,056 prices, 1,240 are strict. Retain 410 singleton, 606 pair and 138 triple clauses. The full panel then occupies **1.580477 × 10⁻⁵** of A13 broad, a 63,272-fold reduction. The remaining 445 pieces include a single unconstrained descendant of box 33 worth 99.99628% of the surviving count.

The original 126 additional boxes were fresh receiving contexts for this test. All belong to the same historical panel used to form the bank. This measures transfer within the panel.

| All 134 boxes, frozen order | Prices | Metered pricing work | Retained fraction | Pieces | Largest cells |
|---|---:|---:|---:|---:|---:|
| First strict prefix through two | 314 | 2,997,035,791 | 0.002394930 | 169 | 9.563 × 10⁷³ |
| All singleton clauses | 902 | 8,458,236,400 | 0.3039028 | 134 | 2.152 × 10⁷⁴ |
| Through pairs | 1,864 | 17,760,922,366 | 1.580478 × 10⁻⁵ | 331 | 9.563 × 10⁷³ |
| Through triples | 2,056 | 19,802,271,370 | 1.580477 × 10⁻⁵ | 445 | 9.563 × 10⁷³ |

The comparison uses subsets of a shared exhaustive run. Pricing work adds the actual checks for each policy, including the unmodified context. The first-prefix arm considers only the first available clade and then the first pair if needed. The cumulative policies also pay for the compulsory first-pair comparison even when redundant. Singleton-only, pair and triple counts each include all surviving branches. See [policy totals](A14-B14/d10-transfer.tsv) for separate chart work, menu construction and the full producer and verifier charges. The frozen eight-box and all-box cases use different work. This is a proof-strength comparison.

## Retargeting after the frozen run

Only `362/4` among the eight priorities is available in box 33. Its omission price is 627.974854, short of a strict rejection. Rebuild the 220 distinct questions of the original evidence panel. Of these 146 have both answers in this box. Keep the original eligible question first. Append the next 17 [ranked omissions](A14-B14/d10-transfer-order.tsv) by descending direct price, then descending base, ascending yes count, binary first and descending textual ID. This is an exploratory choice of menu made after observing the concentration. The separate offline screening cost is outside the native command's meter.

The [revised request](A14-B14/d10-transfer-targeted.tsv) changes only box 33. Run all 134 boxes again from their original A13 inputs. One direct singleton, nine irredundant pairs and four irredundant triples in box 33 leave six pieces there. Direct price alone proves `490/2` necessary with floor 629.92983911, yet the stronger move is to keep several joint tests. The pair `362/4,16/8` gives 628.10993177 on joint absence while each individual test stays below 628. The full command uses 2,776 prices, 1,255 strict. Of its strict tests 411 singleton, 615 pair and 142 triple clauses survive redundancy checking.

| Revised order | Box 33 fraction | Whole-panel fraction | Pricing work |
|---|---:|---:|---:|
| First strict prefix through two | 0.3333405 | 0.002384394 | 3,000,083,525 |
| All singleton clauses | 0.3333333 | 0.3038923 | 8,653,752,504 |
| Through pairs | 6.754411 × 10⁻⁹ | 6.001918 × 10⁻¹⁰ | 19,548,618,032 |
| Through triples | 2.573014 × 10⁻¹¹ | 5.876597 × 10⁻¹⁰ | 28,000,744,315 |

Triples have substantial local value in box 33. Across the revised panel their extra gain is about 2.09% of the count left by pairs. The next mass targets are 22, 38 and 12 with 28.88%, 28.61% and 19.24% of the revised bound. Box 12 also sets the largest estimated chart, followed by 38 and 13. These [per-box results](A14-B14/d10-transfer-revised-boxes.tsv) make a case for testing a small new menu on each dominant box before widening the entire search to higher arity. Freeze separate founder and ancestor lineages for an assessment of generalization.

## Proof obligations

* Reconstruct the observed hierarchy and every effective omission before testing a price. The local floors, applicable rows, projection gaps and pairwise conflicts supporting each grid triangle are recalculated. On the prior optimality assumptions, a strict bound on joint absence proves at least one requested clade must be present. Equality survives.
* Native search uses the existing bounded packing solver. Its proposed weights are rechecked with integers on the original rows. A second check groups equal site partitions and confirms the objective and every capacity after undoing the integer row scales. A result labelled `open` is inconclusive. Only an independently checked primal point certifies that the specified LP itself cannot go past the threshold.
* Every new clause uses one receiving box as premise. Omit supersets of a proved clause, except the prefix comparison. This tests each proper subset before a new triple is retained. The receipt trial certifies LP insufficiency on the proper subsets of its 23 triples in box 42. In the native search a failed price alone does not establish that property.
* Simplify positive clauses using actual clades and crossing conflicts. Impose units. For the remaining clauses branch both ways at the most frequent clade with numeric tip mask as tie-breaker. Each complete piece resolves a unique history of disjoint decisions. Count all named refinements with the exact residual counter and rebuild its chart estimate. Carry untouched boxes in full.

## Reproduce

Use the research build with the same verified A13 and R21 inputs as [the campaign runner](../tests/topology_family/a14_case.sh). The following calls solve and replay the revised case without a receipt file or Python.

```bash
set -eu
tool=/tmp/larch3-ab13-build/larch3
out=$(mktemp -d)
list=654/8,628/4,376/2,362/4,231/4,651/2,359/4,319/2
for step in produce verify; do
  tests/topology_family/a14_case.sh "$tool" d10 "$step" "$out/run" \
    --transfer publication/A14-B14/d10-transfer-targeted.tsv --priority "$list"
done
```

The `--transfer` argument accepts the pilot receipt table or a line-delimited TSV with header `box` for fresh native pricing. With header `box<TAB>priority` a second field of `-` takes the default list, otherwise it supplies the complete replacement list for that box. Each list has at most 32 distinct proper clades. Output files include the request and bank source hashes in `transfer.json`, exact arithmetic witnesses in `transfer-prices.tsv`, proof IDs and masks in `transfer-clauses.tsv`, final disjoint masks in `transfer-pieces.tsv` and all arm counts in `transfer-counts.tsv`. Verification replays the same request and checks the artifacts.

The [complete comparison](../tests/topology_family/a14_transfer.sh) runs both versions of the eight-box case and the two 134-box searches. Additional Python audits use the standard library and existing research readers. They rebuild the questions, conditional prices, clauses, pieces and counts. The negative tests exercise infeasible primal points, a wrong question, scale changes, an overdrawn dual, incorrect objective and work exhaustion.

```bash
tests/topology_family/a14_transfer.sh "$tool" "$out/panel"
python3 -B tests/topology_family/a14_transfer.py "$out/panel" "$out/tables"
python3 -B tests/topology_family/a14_transfer.py --targeted "$out/panel" "$out/tables"
python3 -B tests/topology_family/a14_transfer_replay.py "$tool"
```
