# A34 · Closing d10 parents and pricing the survivors

[A33 baseline](A33-proof.md) · [Global upper by stage](A34-B34/d10-stages.tsv) · [Parent histories](A34-B34/d10-targets.tsv) · [Next priorities](A34-B34/d10-priorities.tsv)

**The upper bound on the number of d10 topologies scoring at most 628 fell 75.45%, from $1.5808096\times10^{503}$ to $3.8815674\times10^{502}$.** All twelve main and returning parents improved. An exploratory panel contributed thirteen more improvements. Fifteen parents closed by integer proofs. The score interval remains **628–629**.

| Stage | Upper on all parents |
| --- | ---: |
| Incoming A33 | 1.5808096e503 |
| Five requested integer passes | 1.3228531e503 |
| Next five and two returns | 1.0859015e503 |
| Common signed prices | 1.0282146e503 |
| 80 decisions and targeted intersections | 8.4839856e502 |
| 22 exploratory integer passes | 5.9594776e502 |
| 32 decisions on five exploratory survivors | 3.8815674e502 |

The first ten targeted parents together went from 7.3240e502 to 1.2693e496. A new component inequality proved useful on additional parents, while the two basic ways of reading signed prices complemented each other across both panels.

## The proof population

Each candidate is a rooted binary tree on 297 named observations, with unordered children, a charged reference edge and parsimony score at most 628. Identical sequences keep their distinct names. A positive upper permits an empty family. We have a construction at 629.

[Restore the A33 ledger](../tests/topology_family/a34_data.py) of 2,092 parents, including 1,440 positive bounds with 1,767 signed child addresses. Check each predecessor, address, arithmetic volume and available cap. Each improved bound remains clipped by the earlier one. At rank 372 the two signed children stay separate until the parent sum. Of the [A29 group bounds](A29-proof.md), only group one at 586, group three at 1546 and group two at 2106 retain positive weight on their respective parents. At 952 and 1527 retain the A33 group caps and all inherited forced displays on each surviving signed region.

Start the first panel of 1466, 586, 1546, 1440 and 936 in decreasing A33 order. It accounts for 27.35% of the incoming bound. The second panel of 1327, 372, 2106, 497 and 828 takes that to 46.33%. Return separately to 952 and 1527 to test the [outstanding quartet and display conditions](A33-proof.md#what-the-integer-returns-revealed). A final exploratory panel takes positions 11–32 of the old priorities. It tests transfer to parents outside the search that generated the new inequalities.

## Live integer branches

[Replay the branch stack](../tests/topology_family/a34_frontier.py) with each saved inequality installed at its original time. At 586 this restores 255 A28 prices and eight pending boxes. At 952 restore 1,865 prices, 12 boxes and the last A33 allocation. At 1527 restore 191 prices and 16 boxes. Start each other parent with one whole box. A box bounds integer site excesses, physical clade indicators and auxiliary grants. A split partitions its assignments exactly. Scale dual multipliers by $10^{10}$, subtract the nonnegative combination of inequalities from the site cost, and minimize each residual coefficient on its interval. Only a strictly proved value above 628 excludes a box. An integer allocation keeps its box open. Retire a parent only after all of its boxes close.

Install the [six-site and five-site inequalities](A33-proof.md#from-the-six-site-obstruction-to-a-propagator) everywhere. Carry the A31 joins and the A32 triple where the recipient's clade conditions suffice. Test the four A33 joint display conditions at every parent. For site $i$ and required marks $D$, recompute the lowest excess $l$ on the parent's hierarchy and $h$ after adding $D$. Remove compulsory marks from $D$, and use this additional row when at least two free compatible marks remain, all have indicators, and $h>l$.

$$e_i+(h-l)\sum_{j\in D}(1-y_j)\ge h.$$

Each mark absent pays one copy of the increase. In a narrower signed model, a compulsory mark has zero complement, while an unrepresented mark can safely pay a full copy. Check every installed floor both with the simultaneous site calculation and with a separate [single-site hierarchy solver](../tests/topology_family/a27_lift_follow.py). Negative column IDs in the [display receipts](A34-B34/d10-display.tsv) encode complements.

Allow 191 new prices in at most six visits of up to 95 per parent on the first two panels. At 952 and 1527 allow 127 prices over at most five visits of up to 63. At the start of a visit, separate any outstanding allocation using tight growth, support joins, support or quartet cuts and reduced joint display floors, then recheck its box. The exploratory panel allows a single pass of 63 prices per parent after installing the new global rows.

## A component test on tight projections

Let $S$ contain sites with individual floors $f_i$ equal to the number of states minus one, including the reference. Write $c_i=f_i+e_i$ for the paid changes. Let $N$ count distinct observed tuples on $S$, again including the reference. On any tree, $c(S)\ge N-1$. At equality contract unchanged edges. Exactly $N$ vertices remain, one per observed tuple, and each edge changes just one site. Thus the projected tree spans the observed Hamming graph, in which adjacent words differ in a single coordinate.

Remove edges changing sites in $C\subseteq S$. Let $r$ be the number of components in the remaining graph and let $d$ count distinct observed tuples on $C$. Every component has constant projection on $C$, so $r\ge d$. At equality the spanning tree used at least $r-1$ changes in $C$. Otherwise $c(C)\ge d-1$ and the slack in the full projection is at least one. Both cases imply the global inequality

$$ c(C)+(r-d)\big(c(S)-(N-1)\big)\ge r-1. $$

For a disconnected graph take $C$ empty and $d=1$. This forces at least $N$ changes. For a connected graph a nonempty $C$ can still expose a false allocation. Take reference 000 and tips 001, 010, 011, 100, 111. Changes $(1,2,2)$ pass the ordinary cell counts on every subset. Removing edges of the first colour leaves the square starting with 0 and two isolated words starting with 1. Thus $r=3$ and $d=2$, so $2e_1+e_2+e_3\ge 3$. This rejects $(0,1,1)$. The total of five changes remains attainable under a different allocation.

The [component search](../tests/topology_family/a34_projection.py) starts from tight triples with positive excesses and positive grid excess on a pair. It grows every tight four-site extension, then tries two further levels in [A33 pressure order](A33-B33/d10-all-pressures.tsv), taking up to two tight zero-excess and two tight positive-excess extensions per set. Cap each level at 24,000 distinct projections. Build unit Hamming edges one coordinate at a time and maintain connected components while adding colours. Try every nonempty subset of retained colours. Recheck a retained inequality directly from the alignment.

The four available allocations include the one carried from 952. On the [same allocations](A34-B34/d10-projection-work.tsv), the A33 packed growth procedure made 55,007,077 marginal tests and 8,681 seed unions. The three [new growth rows](A34-B34/d10-rows.tsv) at 1527 each add 372, 528 and one of 413, 417, 448 to the seed $(471,489,600)$. Each has 19 cells and floor 11, requiring seven excesses where the allocation pays six. Direct support joins completed 911 of 1,110 proposals with no conflict. Growth used 45.39 CPU seconds and joins 2.70.

Across 7,931,233 [colour tests](A34-B34/d10-colours.tsv), two disconnected projections gave the [same new inequality](A34-B34/d10-colour-rows.tsv). The allocations at 1440 and 1327 each pay 16 changes on sites $(296,306,367,432,459,489)$, exactly covering the 17 charged tuples by the ordinary count. There are two connected components. Their combined floor is nine, so

$$ e_{296}+e_{306}+e_{367}+e_{432}+e_{459}+e_{489}\ge 8. $$

On both allocations [all 62 nonempty proper subsets](A34-B34/d10-subsets.tsv) pass the ordinary count. Four proper subsets are tight and all 84 applicable colour tests pass. No conditional violation on a connected projection appeared in this search. The component search cost 42.36 CPU seconds. Both source parents had closed independently before the new row was licensed. The row first enters the signed refinement after the initial common prices. Its clearest effect is in the subsequent exploratory panel.

## What paid for an exclusion

| [Integer work](A34-B34/d10-integer.tsv) | Prices | Pivots | Strict | Closed parents |
| --- | ---: | ---: | ---: | ---: |
| Main five | 468 | 86,061 | 232 | 3 |
| Next five | 286 | 50,521 | 143 | 4 |
| Two returns | 254 | 51,946 | 125 | 0 |
| Exploratory 22 | 1,048 | 213,149 | 472 | 8 |
| **Total** | **2,056** | **401,677** | **972** | **15** |

The 2,056 prices also made 1,081 binary splits and returned three allocations. Search used 377.65 CPU seconds, setup and restoration 37.21 and support, quartet and joint display separation 4.35. The main panel retired ranks 1466, 1440 and 936. The next panel retired 1327, 2106, 497 and 828. The exploratory panel retired 519, 1084, 344, 1083, 813, 1717, 1284 and 1767.

[Delete one class of rows](../tests/topology_family/a34_meter.py) from a saved certificate while preserving the original box and other multipliers. A loss of strictness measures dependence of that certificate on those rows. Another fit might recover it. Different classes can affect the same price.

| [Removed from saved prices](A34-B34/d10-payments.tsv) | Prices affected | Strict among them | Lost strictness |
| --- | ---: | ---: | ---: |
| Earlier six-site row newly installed | 130 | 63 | 46 |
| Earlier five-site row | 90 | 46 | 26 |
| Three new growth rows | 0 | 0 | 0 |
| **New component row on 22 fresh parents** | **206** | **94** | **86** |
| A32 triple | 55 | 30 | 13 |
| Transferred A31 joins | 19 | 9 | 1 |
| New support rows | 104 | 63 | 61 |
| Carried quartet cuts | 28 | 18 | 11 |
| Joint display conditions | 14 | 6 | 2 |
| All rows added in A34 | 604 | 308 | 239 |

Removing the component row lost 25 strict prices at 1273, 24 at 1138, 21 at 297 and 10 at the fully closed 813, with six further losses at 1518, 1963 and 743. Removing the three revalidated A33 quartet cuts cost 11 strict prices at 952. Of [136 display tests](A34-B34/d10-display-tests.tsv), 71 installed a condition, 37 lacked free indicators, 20 crossed a requirement and eight reduced to at most one mark. Two strict prices depended on these conditions, one at 1527 and one at 436. At 1327 a new display combination raises the excess floor at site 156 from one to three. No recorded integer price used that new combination.

## Price the surviving signed groups

Reconstruct the twelve parents from the [A27 signed indicator](../tests/topology_family/a33_groups.py) and group terms with the same compulsory clades. Partition by their prohibitions. Check disjointness and positive unit weights on the surviving regions. The 312 terms in 64 groups give 6,583 regions before restoring earlier exclusions. Only six groups need a [new common price](A34-B34/d10-common.tsv) after the integer closures and earlier signed caps.

A feasible topology must pay a certified clade fee $w(T)\ge h$. Use compatible clades to bound the maximum loss in rounding the fees down. For each price, try the scalar tail with at most 75,000 products, 400,000 scans and 40,000 slots. Immediately compare it with integer moments at scales 2, 4, 8, 12, 16, 24 and 32. For each scale, divide the sum of $2^{w(T)}$ over the required hierarchy by $2^h$ and round down. At scale eight also compute the [signed weighted sum](../tests/topology_family/a33_signed.py), restoring prohibitions in the terms and applying cancellation before the division. Check both traversal orders, each with a limit of 500,000 products and 200,000 coefficient entries. A refusal retains the earlier bound.

Three scalar tails and three signed sums completed. The decisive result was at 372, where the scalar tests retired the first child and capped the second at $5.4457832\times10^{500}$. [Screen each remaining region](A34-B34/d10-pieces.tsv) with the common price and earlier licensed predicates, retaining previous mandatory clades. Among 316 screened regions, 298 survived, costing 100,197 slots and 11.15 CPU seconds with no refusals.

[Refit the common signs](../tests/topology_family/a34_refine.py) of the surviving regions. At every decision take the largest remaining bound after applying parent and ancestor caps. Branch on the highest priced display, splitting its presence from its absence. Rejoin using the minimum of the old cap and the children's sum. Use at most 80 decisions and depth twelve. Every [recorded decision](A34-B34/d10-actions.tsv) was a display split and 41 immediately reduced the selected node's own bound.

For each new predicate also [restrict an earlier price](../tests/topology_family/a34_weights.py) to this domain. At a root use the saved group price where available, otherwise the common price. At a child use its parent's price. Charge compulsory fees exactly and remove prohibited and crossing marks. Test the old predicate and the sum of both before rounding at scales 4, 8, 16 and 24. Separately test signed moments for the new price at scales 8 and 24 and the sum at scale 8.

| Rank | Decisions | Fits | Scalar tails | Moments | Both | All readings |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 586 | 17 | 35 | 3.3020e495 | 1.0425e497 | 3.3020e495 | 3.3020e495 |
| 1546 | 13 | 27 | 7.9238e495 | 1.1470e497 | 7.9238e495 | 7.9238e495 |
| 372 | 5 | 11 | 1.4763e495 | 5.0716e496 | 1.4763e495 | 1.4763e495 |
| 952 | 28 | 57 | 8.0507e496 | 4.3690e497 | 8.0507e496 | 8.0507e496 |
| 1527 | 17 | 35 | 3.1337e497 | 3.1337e497 | 8.5395671e495 | 8.5395669e495 |

This [comparison](A34-B34/d10-pricing.tsv) uses the same prices and decisions throughout. The earlier or summed predicates improved three [local readings](A34-B34/d10-refined.tsv) including route `r110` at 586, but none improved the final recombination. The signed moments gave a small further improvement at 1527. The 165 fits used 255.86 CPU seconds. Reading scalar tails took 6.29 seconds with 18 refusals, and all seven ordinary moments together took 7.66 seconds. The extra paired and signed tests took 133.75 seconds, including 19 refusals on 495 signed calls. The largest gain from reading more than one test came at 1527, where combining the two basic methods reduced the cap by a factor of about 37.

## When to pay for a conditional search

For each retained topology pick one legal assignment of all auxiliary variables. It lands in one pending box and one signed leaf, respecting every ancestor split. Use the [nested flow](A33-proof.md#one-topology-one-assigned-box) to upper-bound any such assignment. Each signed row sends flow down its decision tree. A reversed copy per box receives the assigned flows, enforcing all applicable intersection caps up to the root. Give each column the current parent cap. Verify a feasible flow of value equal to the returned cut.

[Intersect](../tests/topology_family/a34_gates.py) every positive signed node with every pending box on its parent. Apply the fixed marks, zero-excess events and hierarchy floors to closure. On a consistent intersection cap by the mandatory hierarchy's volume. Then restrict the signed node price and read moments at 8, 16 and 24. Across [1,774 intersections](A34-B34/d10-box-work.tsv), 135 were contradictory. None of the 4,917 moment readings changed the resulting parent cuts further. Root or depth-two gates did not lower a bound. At full depth the hierarchy tests alone lowered 586 from 3.3019687e495 to 3.2926783e495.

Test a signed node only if one to five of its box intersections remain positive along the whole route. Temporarily close those gates and recompute the cut. Where the bound would fall, try the largest predicted reduction per gate first, then recompute after each attempt. Allow four selected nodes per parent. Use at most 15 integer prices per cell with the additional signed rows and conditional site floors. Stop at the first unclosed cell or when the predicted reduction is reached. Only a complete cell exclusion earns a zero. The [temporary deletion test](A34-B34/d10-interventions.tsv) is a scheduling rule.

Of 30 hypothetical deletions, seven were selected. At 372 all four attempts stopped at the first cell. At 952 all four gates on route `r110` closed, reducing its bound by 3.4287827e487. At 1527 all five gates on each of `r1100110` and `r11001010` closed, for reductions of 1.2617442e480 and 3.1740466e456. These [inner proofs](A34-B34/d10-inner.tsv) cost 13,554 pivots and 11.17 CPU seconds for 74 prices, 34 strict exclusions and 14 fully closed intersections. The two parent improvements are small relative to their costs. In contrast, the full-depth hierarchy test at 586 cut 9.29e492 without new fitting.

## Transferring the inexpensive tests

The 22 exploratory searches reused the new growth and component rows. Eight closed in their short integer grant. Run one [additional queue](../tests/topology_family/a34_reserve.py) on the first five unresolved parents in A33 order. Reconstruct the 194 signed terms in 14 groups, check their volumes and partition them into 1,747 positive regions. Preserve the A33 parent caps. Refit the common signs immediately and allow 32 decisions for these parents together. This time use only the ordinary scalar tails and seven moments. All five bounds improve.

| [Rank](A34-B34/d10-reserve-pricing.tsv) | Incoming | Decisions | Scalar | Moments | Both |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 436 | 4.5149e501 | 0 | 4.5149e501 | 8.7466e498 | 8.7466e498 |
| 1273 | 4.3990e501 | 13 | 7.7614e499 | 1.2164e501 | 7.7614e499 |
| 461 | 4.3540e501 | 5 | 9.2305e496 | 3.1922e500 | 9.2305e496 |
| 1138 | 4.0104e501 | 7 | 3.1944e499 | 7.2865e500 | 3.1944e499 |
| 26 | 3.7572e501 | 7 | 1.3798e500 | 2.1091e501 | 1.3798e500 |
| **Total** | **2.1035e502** | **32** | **4.7625e501** | **4.3821e501** | **2.5637e500** |

The 78 [fits](A34-B34/d10-work.tsv) took 107.14 CPU seconds and 80,761 pivots. Scalar reads took 2.29 seconds including 15 refusals. Moments took another 2.89 seconds. At 436 the moment bound already wins at the root groups. On the other four parents the scalar readings yield tighter final bounds. The choice of tests reflects the earlier twelve-parent observations. The same [decision sequence](A34-B34/d10-reserve-actions.tsv) was used for every reading, so the results measure differences on these visits only.

## Reproduction and limits

[The ledger](../tests/topology_family/a34_report.py) retains all 2,092 parent keys in [limits.tsv](../../ogi-phylo-results/larch3-A34-B34.5CDG4dw9/proof/limits.tsv). All 2,058 untouched caps equal their A33 predecessors. [domains.tsv](../../ogi-phylo-results/larch3-A34-B34.5CDG4dw9/proof/domains.tsv) retains all 1,752 child addresses of the 1,425 positive parents and their original arithmetic volumes, including siblings with zero effective weight. Sum the parent caps for the candidate bound. The child volumes serve as address and coverage checks.

From the research checkout use Bash, Python with NumPy and the sibling results archives.

~~~bash
data=$(realpath ../ogi-phylo-results)
out="$data/larch3-A34-B34.5CDG4dw9/proof"
export PYTHON=/tmp/st34/venv/bin/python
bash tests/topology_family/a34_proof.sh --ledger "$out" "$data"
bash tests/topology_family/a34_proof.sh --check "$out" "$data"
~~~

The [driver](../tests/topology_family/a34_proof.sh) authenticates [143 archived receipts](A34-B34/d10-proof.sha256) for the published run. The ledger trusts the recorded dual, volume and moment receipts and checks their accounting. It rejects 13 deliberate corruptions to visits and exact price addresses at 586. Deep replay also reconstructs each issued price, restriction, signed sum, growth trial, component test and intersection bound. Omit the mode and choose a fresh directory to reuse the saved proposals and remeasure the signed queries. For new proposals set `A34_REFIT=1` and `A34_FIT_PYTHON` to an interpreter with highspy, SciPy and NumPy. The proposals can change with solver versions. Timing measurements reflect intermittent throttling on a shared machine.

The ledger passed in 33.26 seconds of wall time and deep replay in 586.54 seconds. A separate fresh-directory run took 427.61 seconds. Of 143 tables, 129 matched byte for byte. The remaining 14 differed only in timing fields. All counts, work counters, price identities and address ledgers agreed.

[Small controls](../tests/topology_family/a34_literal.py) cross-check 3,044 subset tests on 120 five-tip alignments and verify 211 component inequalities, including 198 with a nonempty removed set, over all 105 rooted binary topologies each. They also test 1,296 translations of complement terms and 158 joint display conditions over 113,010 literal inequalities. All 128 signed weighted sums agreed with explicit enumeration on 945 six-tip topologies. All 192 nested tables matched direct enumeration, and the intervention controls recovered both a one-cell and a two-cell cut reduction.

## One extra word can matter

A [small control](../tests/topology_family/a34_literal.py) suggests how to extend the tight search. This observation has no credit in the A34 population bound.

Subdivide each edge changing several projected sites into unit Hamming steps and contract unchanged edges. The resulting tree has $c(S)+1$ vertices. It contains all $N$ observed words, so at most $s=c(S)-N+1$ distinct new words can occur. Let $C$ be a proper subset of $S$. Add the new words one by one to the Hamming graph with colours in $C$ removed. Neighbours differing from a new word at the same coordinate form a clique. Thus the new word touches at most $|S\setminus C|$ previous components. Adding it can reduce the component count by at most $|S\setminus C|-1$. Removing the $c(C)$ edges of these colours in the subdivided tree leaves $c(C)+1$ pieces covering every component of the enlarged graph. Combine this inequality with the earlier one to obtain

$$ c(C)+\min(r-d,|S\setminus C|-1)\,s \ge r-1. $$

Take reference 0000 and tips 0111, 0101, 0110, 0010, 1011, 0011, 1110. Change counts $(1,3,1,3)$ pass the ordinary counts and all 65 earlier colour tests over every nonempty projection. For $C=\{1,3\}$ the full set has $N=8$, $r=5$, $d=3$ and $s=1$. The stronger inequality gives $c_1+c_3+c(S)\ge11$. The vector pays only ten. The 10,395 rooted seven-tip trees give 34 change vectors, all satisfying the stronger row and some attaining equality.

## Next priorities

Start with [30, 1324, 1518, 1963 and 743](A34-B34/d10-priorities.tsv), together 34.67% of the remaining upper. The next five, 736, 297, 776, 333 and 373, take this to 53.35%. Replay the 63-price stacks on the first nine. Retain all five children at 30 and both at 333 and 373. Price signed groups using scalar tails and immediate moments before adding longer grants. Use the existing 63-price whole-parent pass on new addresses. At 1303 recover the earlier A31 and A32 history if the queue reaches it.

Retain the component row on all new branches. On new allocations, try connected and disconnected tests during growth, allowing one unit of slack, ordering extensions by the number of near-tight cells they split. Compare with the present schedule under equal subset budgets. Recheck the new display condition at site 156 on possible recipients. At this scale use full-depth hierarchy intersections before additional signed sums or inner prices. Target any further fitting at routes with measurable influence on the recombined upper.

For an independent physical trial, sites 489 and 600 occurred on [fresh separating rows](A34-B34/d10-pressures.tsv) at each of the four parents that supplied allocations. Compare against a frequency-matched control. The [full installation counts](A34-B34/d10-all-pressures.tsv) include repeated copies of global inequalities and overrepresent those sites.
