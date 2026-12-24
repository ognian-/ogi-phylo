# A28 · Which d10 parents can still contain a tree at 628?

[Matched price study](A28-proof.md) · [Branch comparison](A28-B28/d10-cuts-comparison.tsv) · [Exclusion union](A28-B28/d10-cuts-union.tsv) · [Final 11 boxes](A28-B28/d10-cuts-boxes.tsv) · [Next 32 parents](A28-B28/d10-cuts-priorities.tsv)

**The combined upper is about 6.950448 × 10⁵⁰⁵**, a factor of 3,771.18 below A27. The count could still be zero. All computations here use the 297 named tips, unordered binary children, charged reference edge and score ceiling 628. See [B28](B28-enrichment.md) for the separate construction at 629.

| Cumulative calculation | Positive parents | Approximate upper |
|---|---:|---:|
| A27 | 2,092 | 2.621137 × 10⁵⁰⁹ |
| Best completed paired prices | 1,533 | 1.868819 × 10⁵⁰⁸ |
| Base and integer branches | 1,479 | 3.6941 × 10⁵⁰⁷ |
| Conditional support and display searches | 1,467 | 2.124511 × 10⁵⁰⁷ |
| Larger scalar histograms | 1,467 | 1.943468 × 10⁵⁰⁶ |
| Restrict the rounding loss to compatible displays | 1,467 | 1.871975 × 10⁵⁰⁶ |
| Trim products before multiplication at 2.5 million | 1,467 | 1.006573 × 10⁵⁰⁶ |
| Allow 12.5 million surviving products | 1,467 | 6.950448 × 10⁵⁰⁵ |

The [parent ledger](../../ogi-phylo-results/larch3-A28-B28.6yV6R34x/cuts/limits.tsv) gives exact integers. Of the original 2,092 positive entries, 2,078 improve and 625 close. Each entry is keyed by box, piece and wave-19 path. The stable rank indexes the original 3,205 A26 parents. Position in a new experiment may differ. The two scalar follow-ups used the results of the initial experiments to choose targets. Their extra budgets are excluded from the matched comparison.

## Remember both children

[Rebuild the signed constraints](../tests/topology_family/a28_cut_branch.py) for the largest 128 A27 caps, ordering equal caps by address. The base relaxation closes 16. Give each other parent 95 visited boxes. A branch splits one integer excess into two consecutive ranges. The direct rule maximizes site multiplicity times distance to the nearest integer.

The [historical rule](A28-B28/d10-cuts-history.tsv) uses A27 seed branches. For each site and direction record the child price increase clipped to [0, 0.1] before arithmetic bonuses. Shrink toward the pooled mean with four observations. Multiply the two estimates by the respective distances from the fractional solution to its floor and ceiling. Score a split by ten times the smaller estimate plus the larger. The held run drops all observations from the target's box, including from the pooled mean. These are historical search priorities. A27 has already seen some of these addresses.

| Largest 32, two settled at base | Trials | Further closures | Boxes visited | Simplex pivots |
|---|---:|---:|---:|---:|
| Direct | 30 | 8 | 2,206 | 124,951 |
| Hold out target box | 30 | 14 | 1,643 | 134,429 |
| All historical gains | 30 | 14 | 1,631 | 131,516 |

The gain in closures came with more pivots on this panel. Across the 128, the full rule added **56 closures** in 6,131 visits and 505,598 pivots. It settled rank 1896 in nine visits, removing about 1.428 × 10⁵⁰⁸ from the paired total. All other closures in the direct and held runs overlap these. The [trial ledger](A28-B28/d10-cuts-trials.tsv) includes failures. Recompute the exact multiplier lower bound on each box and the existing modular bonus. A price equal to the ceiling leaves a box open. A pending right sibling also leaves the parent open, even when the last visit is strict.

## Which excess vectors are impossible?

The [support test](../tests/topology_family/a28_cut_support.py) starts from a fractional solution or an affordable integer vector. A projection event j has nonnegative integer slack sⱼ on any real tree. At zero slack the tree must contain every clade of at least one of its licensed alternatives. Remove banned and crossing alternatives, add every clade common to all remaining alternatives of each event and repeat to stability. An empty event or crossed requirements force the sum of those slacks to be at least one.

For a consistent premise, evaluate a site on the forced clades by soft-polytomy parsimony. For a selected event we can strengthen this by taking the minimum over its entire remaining list of alternatives. Let h be this lower bound on site excess x and b the unconditional floor. In

~~~text
x + sum_j w_j s_j >= h
~~~

every wⱼ can initially be h − b. Make up to four fees smaller by recomputing the site floor for every subset of those four premises removed. In order, choose the least nonnegative integer fee covering the loss with that event absent and any subset of earlier events also absent. Check every subset again. Any omitted event outside these four already pays for the full loss. The [auditor](../tests/topology_family/a28_cut_literal.py) checks 58,230 inequalities on literal trees. Receipt replay decodes the clades, repeats propagation and evaluates the unconditional, full and dropped premises by an independent Sankoff calculation.

* [First retries](A28-B28/d10-cuts-first.tsv) used the completed first 32 branch histories. Retry unresolved parents in the first 16 and later parents in that prefix with integral endpoints. Eleven parents took 15 trials of up to 191 visits. Seven closed. At rank 1844 the first retry returned an affordable integer vector. Seven new conditional inequalities separated it and the second tree closed in 21 visits. At rank 1329 we separated both recorded vectors and still exhausted the budget.
* [Later retries](A28-B28/d10-cuts-later.tsv) used the completed 128 histories and another ten parents with integral endpoints. Five closed in 13 trials of up to 127 visits. Both sets of retries update priorities using the earlier attempts on the same panel. They measure additional proof power, with no claim of held-out search performance.
* [Joint display search](A28-B28/d10-cuts-display.tsv) instead gives every grant and physical clade a shared integer variable. At each node recompute the lower bound by minimizing the exact affine Lagrangian over that box. The search can branch on sites, physical marks and auxiliary choices. Five of twelve selected parents close, all already covered. The [feedback trials](A28-B28/d10-cuts-bridge.tsv) reintroduced site cuts from joint endpoints at ranks 502 and 952 and also tried 1241, 1107 and 1194. None closed. The opening 109 visits on 502 repeat its display trial to capture the witness. At that address eight violated rows, then three, still left a feasible relaxation. A physical topology realizing that vector has yet to be found.

In all, 84 distinct parents have whole-parent integer exclusions. Eighteen already had zero price caps. Combining the exclusions with the price ledger therefore removes 66 more parents. No signed tree partition was expanded.

## Recovering large histogram refusals

The [first extension](../tests/topology_family/a28_cut_round.py) orders the positive paired caps after the base, branch and support trials. On the first 64, evaluate both raw prices at scales 12 and 24 and their unrounded sum at scales 8 and 12. Each attempt allows 2,500,000 coefficient products and 1,000,000 cumulative slots. A refusal retains the previous bound. This extends the [fixed-budget study](A28-proof.md) after seeing refusals on ranks 502 and 952.

Write D for the common denominator, a for the exact threshold numerator, v for a raw fee and w for its integer approximation at scale s. A displayed clade can lose at most max(0, sv − Dw) to downward rounding. Sum the **maximum compatible loss** in each mandatory region. The maximal-clade recurrence maximizes over omitting the largest mark or taking it together with compatible internal and disjoint marks. Relaxing bans can only raise this maximum. If the total is L, every necessary hit has integer price at least ceil((sa − L) / D). The original looser histogram gives both tails.

Of [384 attempts](A28-B28/d10-cuts-round.tsv), 265 finished. The basic scalar readings improved 43 parents. Compatibility tightened 36 tails, improving the best bound at 11 parents. The runs charged 204,866,095 products and 12,232,652 slots in aggregate. The exact rounding controls used 128 trials on all 945 six-tip trees, with 73 stricter thresholds.

The [sparse pass](../tests/topology_family/a28_cut_sparse.py) takes the 16 largest remaining caps and repeats all six directions at the tighter thresholds. Order the shorter factor by deficit from the compatible maximum. For each entry in the other factor, binary search the last deficit that can fit. Higher deficits can never return to the requested tail because all following shifts are nonnegative. Only multiply the surviving prefix. The sorting and index work is extra, so equality of product ceilings does not imply equality of elapsed time.

Of [96 attempts](A28-B28/d10-cuts-sparse.tsv), 91 finished. All 63 previously completed counts matched. Sorting skipped 111,798,137 products in accepted multiplication calls and charged 170,871,577. Three parents improved at 2.5 million products. Six improved again or for the first time at 12.5 million. Across both ceilings seven distinct parents improved. On 1107 and 1194 all six previous trials had refused. Their bounds went from roughly 5.14 × 10⁵⁰⁵ and 3.63 × 10⁵⁰⁵ to 3.13 × 10⁵⁰³ and 3.12 × 10⁵⁰³. A further 128 literal controls matched both multiplication methods.

## How much still depends on joint counting?

The [ablation](A28-B28/d10-cuts-transfer.tsv) keeps the integer exclusions and all completed supplementary receipts fixed. Omitting direct joint counting worsens 111 parents and gives 9.3776 × 10⁵⁰⁵. Omitting the cover instead worsens 139 and gives 6.9533 × 10⁵⁰⁵. The cover still helps many parents even though it removes little of the final sum. This is a retrospective attribution on fixed trials. Switching methods earlier could change which parents receive extra work.

## Continue safely

The first three [priorities](A28-B28/d10-cuts-priorities.tsv) hold 63.62% of the final sum and the first 32 hold 99.46%. Start with 586 and 1632 in box 43 and 100 in box 53. Parent 586 exhausted 255 display visits, 1632 already benefits from a joint price and 100 has four signed descendants. Use the [1,811 surviving domains](../../ogi-phylo-results/larch3-A28-B28.6yV6R34x/cuts/domains.tsv) to look up original wave-20 signs in the [A27 proof](../../ogi-phylo-results/larch3-A27-B27.vrbzyRru/proof/). Sum child bounds before imposing each parent cap once. The arithmetic column retains the old domain bounds. Never allocate a scalar cap as identified tree mass to subtract from a sibling.

The [separate regrouping check](../tests/topology_family/a28_ledger_test.py) combines the trial summaries with the original signed children. It agrees in every box and rejects seven corrupted ledgers, including charging the same cap separately to several siblings. The first command below checks pins, recomputes the accounting and exercises literal and malformed controls. The second also reconstructs every stored certificate and recomputes both histogram extensions in scratch space. It uses no numerical solver. The [driver](../tests/topology_family/a28_cuts.sh) can also populate a fresh sibling of an already rebuilt proof directory. See the [campaign replay](A28-B28.md#replay) for environment and refit options.

~~~bash
data=../ogi-phylo-results
export PYTHON=${PYTHON:-/tmp/st34/venv/bin/python}
out="$data/larch3-A28-B28.6yV6R34x"
bash tests/topology_family/a28_cuts.sh --check "$out/cuts" "$data"
python3 -B tests/topology_family/a28_ledger_test.py "$out" "$data"
bash tests/topology_family/a28_cuts.sh --audit "$out/cuts" "$data"
~~~
