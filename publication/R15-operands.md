# R15 · Where do the d10 operands diverge?

**One stronger projection debit gives a native 616 proof with no
refit and no branch.** This matches the [R14 branch panel](R14-branch.md)
on the compact-new checkpoint by a different mechanism. The
historical system refits to 627 without its splits, then verifies at
628 with its original 467 leaves. The best verified tree is 629.
The best bounds are unchanged. No historical row, price, assignment,
parent choice or branch enters the native intervention.

## Native intervention

The retrospective comparison below motivated an attachment pricing test.
The [native menu](R15-operands-native.tsv) uses only the 61,574-row
compact-new checkpoint. It contains all 1,138 distinct operands already
participating in pairs and triples, another 59 directly paid projections
and 1,144 other projections sampled systematically. We sorted the
remaining site sets lexicographically and kept the first and then every
32nd. The sample is descriptive. All participants and paid projections
were included regardless of their width or price.

For each support, reconstruct its full-terminal census, contact and
metric floors. Give the [attachment chart](../src/topology_certify_attachment.cpp)
the sorted distinct words and support width. It sees neither the old
debit nor a target. Compare the result to the largest existing debit on
the same site set. Contact and metric alone raise none. The chart raises
23 by one, including 22 interaction participants. It costs 5,679,085
units in addition to the 148,463,240 for the common computations. All
2,341 queries finish without local caps. Restricting the ledger to its
143 paid supports accounts for 14,164,257 common units and 402,113
chart units. This is a subset of the measurement. We did not rerun
discovery with a smaller budget.

Two of the improvements occur in directly paid triples. Both supports
have width 32 and six components. The [dependency extraction](benchmark-r15-operands-pay.awk)
preserves the checkpoint's 164 positive payments, including their
denominators, and keeps 307 rows after taking the dependency closure.
This selection differs from the incumbent proof included with the
checkpoint. Each proposed upgrade must pass ordinary network validation.
We reconstruct all retained constraints and cuts, check exact packing,
emit a v5 certificate and verify each against the original source with
the R14 executable. The chart result itself earns no credit.

| Debit change in emitted weight ordinal | Exact charge | Verified lower |
|---|---:|---:|
| Neither | 614.95450627 | 615 |
| 1504 from 62 to 63 | 615.07787641 | 616 |
| 1508 from 61 to 62 | 614.97274656 | 615 |
| Both | 615.09611670 | 616 |

The first change strengthens rows 43,925 and 43,927 in the original
checkpoint, with numerators 5,400,379 and 6,936,635 over 100,000,000.
The second strengthens row 46,830 with numerator 1,824,029 over the
same denominator. Thus the exact change for both is 0.14161043.
The only differences between the control and joint certificate are
the two debits and the header. All site coefficients, bonuses and
payments stay fixed. The [payment ledger](R15-operands-payments.tsv)
includes proof hashes and separate generation and replay work.
Generation there starts from the extracted menu and includes reopening
the parent. A full checkpoint read separately used 77,967,067 units
to verify and 17,203,836,457 to reconstruct. Chart screening reopened
the parent for another 77,967,067. The external menu selection and
dependency extraction have no native work meter. No cold-run saving
follows from these measurements. The two ways of reaching 616 cannot
be added.

As a negative check, changing the first debit once more from 63 to
64 causes the verifier to reject the weighted projection before
packing replay. This checks enforcement of the bound, without
establishing its mathematical tightness.

## Retrospective comparison

The two large native systems have almost the same gap despite the extra
1,090 distinct supports in `compact-new`. **Neither bank contains a single
one of the 92 historical operands used in directly paid interactions at
627.** Neither even contains an operand inducing the same joint genotype
partition as any of those 92. This is a more specific diagnosis than
a preference for long projections.

| Bank | Distinct supports | Historical supports present / 1,620 | Same genotype partition / 1,620 | Historical rows present / 2,835 | Among the 141 paid rows |
|---|---:|---:|---:|---:|---:|
| Held | 301 | 0 | 0 | 8 | 3 |
| Prefix | 1,292 | 1 | 2 | 30 | 11 |
| Compact repeat | 36,705 | 2 | 3 | 51 | 19 |
| Compact new | 37,795 | 2 | 3 | 52 | 20 |
| Historical self-check | 2,779 | 1,620 | 1,620 | 2,835 | 141 |

The two matches per compact bank have adequate debit and are referenced
only in the leaf cohort. Folding equivalent singleton patterns does not
raise that count. Combining available operands in any order still gives
**zero complete historical pairs or triples**, even using the looser
genotype test. Compact new contains 10 of 13 directly paid shapes and 10
of 62 directly paid weights. It misses all 46 paid pairs, all 19 paid
triples and the one paid cut. The native and historical starting
partitions share 187 block site sets, out of 190 and 189 respectively.
That degree of agreement does not carry over to the long operands.

Three different bottlenecks emerge.

1. **Parent choice.** In both compact banks the median target is 17 edits
   from its nearest support. Only 11 targets are within one edit, 40
   within four. Restricting walks to the historical targets themselves,
   four-edit steps yield 308 connected components. Native parents can touch only
   13, with 59 supports and enough members for three pairs and no triples.
   The two-parent splice diagnostic reduces the median shortfall to ten.
   With eight insertions after a splice, 558 targets and the ingredients
   of 119 pairs and nine triples are in reach. Even this favorable,
   target-informed comparison leaves most interactions out of reach.
2. **When to evaluate.** The [width counts](R15-operands-widths.tsv)
   show that 337 eligible supports at widths 27–30 yield five distinct
   participants in compact new. They occur in just **54 of 9,657**
   operand references, compared with **1,256 of 4,080** in the historical
   receipt. At width 32 alone the counts are 2,395 and 1,163. Extending
   to 32 without retaining intermediate candidates can hide useful
   partners. Even with perfect parent selection and site choices, the
   mutation schedule can expose at most 531 historical supports in one
   invocation from either compact bank, enough for at most 194 pairs and
   no complete triples. Checking every width relaxes that ceiling to
   1,620. The median inherited prefix is only five, so this is a loose
   ceiling. Separately, 1,604 targets admit some sequence of strictly
   splitting additions from scratch, including 90 of 92 paid supports.
   Requiring each addition to split a genotype is rarely a fundamental
   barrier on this panel.
3. **How to price.** Conditional on having the historical sites, diversity
   alone attains 59 of 1,620 debits, contact attains 217 and taking the
   better of contact and metric attains **1,120**, including 54 of 92
   paid supports. Intersecting that arithmetic with the current mutation
   schedule leaves only 405, including **23 of 92**. The 500 shortfalls
   range from one to five. Of these, 225 require the maximum supported
   hybrid network uplift of eleven above distinct genotypes minus one.

### Can native arithmetic recover the other 500?

**Yes, conditional on being given the sites.** In the [rescue test](R15-operands-rescue.tsv)
the chart alone reaches all 500 missing debits, including 38 of the
92 paid operands. It costs 87,716,726 additional units with no caps.
Starting independently from the same contact and metric floors,
[goal-directed hybrid network decisions](../src/topology_certify_hybrid_rows.cpp)
also attain all 500 at 3,201,532,551 units. That path can itself use the
chart after a capped decision. Of those calls 149 exceed two million
units. The 36.5-fold difference applies only to extra pricing. Including
619,530,301 units of common repricing across all 1,620 supports reduces
the ratio to 5.4. These supports were selected historically, and even the
identification of the 500 deficits depends on the historical prices.
The native intervention above therefore runs the chart without that filter.

The [earlier d10 experiments](../docs/atg/cursors_growth.md) already used
the chart to rank offers. The opportunity here is to revisit existing
partners **before** splitting, including those paid only through
interactions. Keep the [independent verification path](../docs/atg/cursors_cover.md)
and charge for every attempted promotion.

## Definitions and checks

The [reader](benchmark-r15-operands-read.cpp) runs once per extracted bank. It
opens and verifies the source and proof with the R14 library, reconstructs
each full discovery bank, and handles the original v6 proof separately
without a checkpoint. Discovery, optimization and branching are disabled
by construction. The [analyzer](benchmark-r15-operands.cpp) works only
after extraction. It checks all 667 site columns on 297 named terminals
and the reference ancestor across openings. It also checks that the 627
refit and the 628 proof use the same 2,835 inequalities in the same order,
including each pair and triple's operand lists, site sets and debits.

A **row match** means the same inequality over the same site coordinates.
Divide the signed coefficients and right side by their positive common
gcd. The original common denominator cancels. All historical rows are
site-only. A native row with private occurrence columns cannot match
directly. A match can come from another family. We do not test implication
by combinations of rows. The [row table](R15-operands-rows.tsv) groups
historical ordinals by weight (0), shape (4), pair (8), triple (9) and
rounded cut (14). It counts direct positive row payments in the 627
refit and direct references across all 628 leaves. Neither count expands
a cut into its contributing rows or measures the value lost by removal.

An **operand** here is a site set charged as a unit projection in an
interaction. The historical 1,671 pairs and 246 triples contain 4,080
operand references to 1,620 distinct supports. We check the coefficient
sum and the debit plus interaction bonus for every pair and triple.
For each native bank we include every named, positive, integral unit
projection of width up to 32 in the proof weights or transient projection
rows, even when dormant. We keep the largest debit per site set. This
deliberately gives discovery the benefit of the entire available pool.

The [coverage table](R15-operands.tsv) also counts two relaxations.
An alias groups single sites by the equality partition of all terminals,
including the ancestor, up to renaming states. Multiplicities are
preserved. The joint partition test compares the equality classes of
complete genotypes across a support. This can match different site sets
and different prices. Neither substitution preserves the site budgets
automatically. The `paid627` subset includes each support in a directly
paid interaction at the refit. The `leaf_only` subset requires a direct
interaction reference in at least one leaf and no such refit payment.
The pair and triple subsets can overlap. In the [bank table](R15-operands-banks.tsv)
`lower` identifies the source receipt before the panel, and the historical
self-control is the original receipt.

## What changes could reach more supports?

These distance experiments use the target **after** extraction. Counts describe
the geometry of this particular retained proof. They cannot forecast a
new proof's score, or establish that a specific historical row is needed.
The [earlier refits](ORIGINS.md#d10) are relevant context. The 918 rows
outside pairs and triples already fit to 621.465526. The same system plus
individual operands fit to 624.608688, and adding pairs reached 626.408167.
Thus matching a pair menu alone would leave another large discrepancy.

* [Distance](R15-operands-distances.tsv) counts insertions, deletions and
  substitutions. For target T and seed S it is the larger cardinality
  minus the size of their intersection. The alias distance uses class
  multiplicities. At threshold k an interaction counts only if every
  operand lies within k. For a deliberately optimistic splice, remove all
  off-target sites free of charge and keep the 16 largest distinct
  intersections, breaking ties by lexicographic seed order. Choose the
  best union of up to two, then count missing sites. This oracle uses
  target identities. It is neither an exhaustive two-parent optimum nor
  an implemented discovery policy.
* [Components](R15-operands-components.tsv) connect historical supports
  at distance at most k. A component is reached if any member lies within
  k of a native seed. Count every member of that component, allowing
  arbitrarily many successful steps through retained supports. An actual
  search might instead cross omitted intermediate supports or fail to
  admit any useful step.
* The [edit audit](R15-operands-edits.tsv) reprices historical operands
  using the same full-terminal contact and metric computations as
  [mutate_operands](../src/topology_certify_growth.cpp). The diversity
  comparator uses distinct genotypes minus one. In each case we subtract
  the singleton floor and test whether the original debit is reached.
  This addresses arithmetic conditional on being given the support.
* The `split_order` test asks whether the sites could be inserted in
  some order, each increasing the number of distinct genotypes. A site
  can come last precisely when two terminals disagree only there within
  the current support. Remove all such sites repeatedly. Removing one
  never invalidates another remaining site's witness. An empty remainder
  therefore characterizes existence of a splitting order from scratch.
  This test ignores preferences and prices.
* The `one_call` column gives an optimistic upper bound specific to the
  mutation routine. Keep already available sets or start from any
  catalogue parent of at least two sites, drop at most one, then append
  one or more missing target sites. The routine checks the first insertion,
  multiples of eight and saturation. There are more than 32 distinct
  variable patterns on d10, so within this width cap saturation requires
  distinguishing all 298 terminals. The `every_width` variant removes
  the timing condition. Both ignore the actual parent shortlist, drop
  schedule, greedy choice, split gains, pricing and acceptance. The
  `prefix` quantiles measure the largest number of target sites inherited
  before at least one insertion under this one-deletion rule, with zero
  for no candidate. The `one_call_priced` count additionally requires
  an adequate existing debit or a permitted opportunity to reprice
  with sufficient contact or metric debit. These bounds describe only
  that generator. Other generation paths have different schedules.

## Experiment to run next

Freeze fresh native lineages and disjoint validation lineages before
running any variant. Keep the historical support and every diagnostic
ledger out of the executable's input. Treat d10 as development data.

1. First test the cheapest intervention. Reprice the paid supports
   before branching, including the partners inside paid pairs and
   triples. Order candidates by the sum of their direct payment weights
   across all uses times their proposed debit increase. Validate the
   most promising changes against unchanged payments. Reserve enough
   for proof replay. Run a second arm allowing a full refit and measure
   the extra gains and costs separately.
2. Compare ordinary mutation to staggered intermediate probes with the
   same number of full censuses. Rotate residues modulo eight across
   parents, keeping the first insertion and a quota at full width.
   Within a census budget, track both offers and actual admissions by
   width. Separate discovery from pair or triple nomination.
3. Independently compare single-parent regrowth with diverse seeds and
   two-parent regrowth. Use complements in which terminal pairs the
   supports distinguish, then remove redundant sites with high current
   price. Retain several histories of which integer survivors a support
   challenges. Sample some near-tight operands with different response
   profiles even when neither has individual profit. Test both direct
   complementarity and residual modes under the same shortlist size.
4. Price the proposed supports against the same frozen cover and
   survivor panel. Measure the extra work of any stronger tests,
   including failures. Reprice the selected interactions jointly,
   verifying each debit and bonus. Compare gains for stand-alone weights,
   pairs and triples separately, then test branching against fixed banks.
   Keep the no-change controls, charge all stages and count only gains
   from independently replayed proofs.

## Reproduction

The [driver](benchmark-r15-operands.sh) uses the archived R14 build's
compiler, release headers and static libraries for the reader, and a
C++20 compiler for the standalone research analyzer. It checks
[pinned hashes](R15-operands-inputs.tsv) for each opening and ledger.
Each opening hash is SHA-256 of GNU sha256sum lines for `source.pb`,
`proof.txt`, then `discovery.bin` if present, with relative filenames.
The checked data live outside the repository in `$F/checked`. We
extracted the ledgers in stages, then ran the second command below
against all six sealed ledgers on CPU 0. Both modes repeat the native
pricing, four proof constructions and four independent checks.
The detailed output
`operands.tsv` contains one row per target per comparison, with one-based
site identities. The smaller tables suffice to read the reported counts.

~~~bash
A=$HOME/github/ogi-phylo-results
S=$A/larch3-r13.0nYf7N7K
E=$A/larch3-r14.Gf6cTdtK
F=$A/larch3-r15.yQd8R5mf/operands
W=$(mktemp -d)
P=publication/benchmark-r15-operands.sh
"$P" "$S" "$E" "$W/full" 4
# Repeat pricing, proofs and comparisons on the sealed ledgers
"$P" "$S" "$E" "$W/audit" 4 "$F/final-ledgers"
cmp "$W/audit/coverage.tsv" publication/R15-operands.tsv
for table in banks rows widths edits components distances rescue native payments; do
    cmp "$W/audit/$table.tsv" "publication/R15-operands-$table.tsv"
done
sed '/^topology_certify_weight_row S ordinal=1504 /s/numerator=63 /numerator=64 /' \
    "$W/audit/first.txt" > "$W/excessive.txt"
status=0
env PATH=/nonexistent "$E/final/build/larch3" verify \
    --source "$E/d10/main/compact-new/seed/source.pb" --proof "$W/excessive.txt" \
    --verify-work 120000000000 --seconds 3600 --memory-mib 4096 \
    2>"$W/rejected.log" || status=$?
test "$status" = 2 && grep -F 'weighted projection goal did not replay' "$W/rejected.log"
~~~
