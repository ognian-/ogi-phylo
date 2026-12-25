# A35 · Pricing ten d10 parents and testing two sites on physical trees

[A34 baseline](A34-proof.md) · [Global upper by stage](A35-B35/d10-stages.tsv) · [Parent histories](A35-B35/d10-targets.tsv) · [Next priorities](A35-B35/d10-priorities.tsv)

**The upper bound on the number of d10 topologies scoring at most 628 fell 53.35%, from $3.8815674\times10^{502}$ to $1.8106528\times10^{502}$.** All ten targets improved. Ranks 373, 1324 and 333 closed by integer proofs. There remain 1,422 positive parent bounds with 1,747 signed children. The score interval stays **628–629**.

Signed display decisions account for most of the reduction. The ten targets together fell from 2.0709266e502 to 1.2036818e497. A new component inequality found by changing the order of projections helped exclude 57 branches at the recorded prices. A separate local test found an inequality that catches a real allocation with one unit of slack. The two proof sites helped repair displaced tips on the physical trees, with no gain over blind ordering at the native starts.

## Which trees are covered

A candidate is an unordered rooted binary tree on 297 named observations, with the reference edge charged and parsimony score at most 628. Identical sequences retain their names. A positive upper permits an empty family. We have a construction at 629.

[Restore A34](../tests/topology_family/a35_data.py) with 2,092 parents, of which 1,425 have positive caps and together carry 1,752 signed children. Keep every address, every surviving child's arithmetic volume and each parent's earlier cap. Take the five largest parents 30, 1324, 1518, 1963 and 743, then 736, 297, 776, 333 and 373. They account for 34.67% and 53.35% cumulatively. Rank 30 has five children. Ranks 333 and 373 each have two.

[Replay the first nine](A35-B35/d10-starts.tsv) with the original 63 prices each. These 567 historical prices receive no new credit. Rebuild the old ordinary and joint display rows and verify the six-site component inequality from A34. A correction to [the A34 text](A34-proof.md) concerns the three [growth receipts](A34-B34/d10-rows.tsv) at 1527. The projections with 413 and 417 each have 19 charged words and a summed floor of 11. The one with 448 has 18 words and a floor of ten. All three require seven units of excess. All earlier receipts and prices stand.

[Try the site 156 condition](A35-B35/d10-display-tests.tsv) from 1327 on every recipient. Given a set of free marks $D$, recompute the minimum excess $l$ on the compulsory hierarchy and $h$ with those marks added. Check the simultaneous site calculation against an independent single-site hierarchy solver. For two or more available, compatible marks and $h>l$, append

$$ e_i+(h-l)\sum_{j\in D}(1-y_j)\ge h . $$

Each missing mark pays a copy of the increase. In a narrower signed model, a compulsory mark costs zero complement, and a missing indicator can safely pay the whole complement. All ten accept a new row at 156. The rank 373 trial starts from the whole integer box with this row already present. Its 63-price allowance suffices to close all twelve branches in 23 prices.

## Signed pricing and nested intersections

[Rebuild the signed families](../tests/topology_family/a35_signed.py) as 305 terms, 64 groups by common requirements and 9,436 disjoint positive regions within their respective signed children. Check that the signed expansion has the prescribed volume at each child. Price the 62 surviving groups on their common signs. Bound each group by the minimum of the inherited cap, hierarchy count, sum of the relaxed positive regions, scalar tail and seven integer exponential bounds. Use scalar scale 8 and at most 75,000 products, 400,000 scans and 40,000 slots. The exponential readings at scales 2, 4, 8, 12, 16, 24 and 32 are available immediately, including when a tail refuses. A refusal by itself gives no reduction.

For each of 96 decisions, choose the largest remaining signed node by its cap clipped by the ancestor and parent caps. Split on the highest priced free mark and recompute each child's common requirements and prohibitions. Preserve every ancestor cap when adding children. Keep at most twelve display decisions on any route. The [matched readings](A35-B35/d10-pricing.tsv) remove individual types of bound from this same decision tree. They do not predict how independently steered searches would behave.

[The 254 prices](A35-B35/d10-work.tsv) used 605.26 CPU seconds to fit. Scalar tails spent 14.28 seconds. They returned 169 bounds and stopped at 75,000 products on 85 calls. The seven moments per price used a further 16.23 seconds. Recorded CPU times exclude initial input loading and family assembly. We observed intermittent throttling on a shared machine.

Hierarchy counts alone would retain 1.9371e502 on these nine parents. Scalar tails reach 9.5460e501. Moments reach 6.5039e498. The two together reach 1.6595e497. Scalar readings suffice for the best result at 30, 1324, 736 and 333. Moments suffice at 1518, 743 and 776. At 1963 and 297, the best reading changes between routes in the same decision tree.

| [Cumulative decisions](A35-B35/d10-curve.tsv) | Upper on the ten targets | Upper on all parents |
| ---: | ---: | ---: |
| Incoming | 2.0709266e502 | 3.8815674e502 |
| After 373 | 1.9371434e502 | 3.7477842e502 |
| Roots only | 1.1923669e502 | 3.0030077e502 |
| 16 | 6.1451535e501 | 2.4251561e502 |
| 32 | 5.2952054e500 | 1.8635928e502 |
| 48 | 3.6322484e499 | 1.8142730e502 |
| 64 | 2.1436475e498 | 1.8108552e502 |
| 96 | 1.6595082e497 | 1.8106574e502 |

Before any longer grants [intersect the surviving hierarchy](../tests/topology_family/a35_profiles.py) with all open integer boxes. In each cell, propagate required and forbidden clades and the possible zero-excess displays to closure. Charge zero on contradiction and otherwise count all hierarchies satisfying the resulting requirements. Keep each signed node's cap, route each assigned tree to one feasible integer box, and bound the result by a cut in a nested flow network. Verify an integral flow matching that cut. Compare root only, depth two where available, and full depth. A tree with multiple feasible assignments still needs only one route.

[Resume](../tests/topology_family/a35_integer.py) positive parents in decreasing order of that result. Allow 191 further prices per parent over up to four visits. A split partitions the integer assignments. Scale dual multipliers by $10^{10}$, subtract the weighted constraints from the cost, and minimize the residual on the box. Only a price strictly above 628 excludes a branch. An integer allocation keeps its box open. Try charged growth, joined supports, support or quartet cuts and reduced joint display floors, then recheck it. Repeat the intersections with the final stacks. For a route meeting one through five live boxes, estimate how much its deletion would lower the full bound. Buy at most four such interventions per parent and up to 15 integer prices per cell on routes with a strictly positive potential reduction.

The [first intersection](A35-B35/d10-start.tsv) tested 1,474 cells on 169 signed nodes. The 71 conflicts left every cap unchanged. The [nine longer passes](A35-B35/d10-integer.tsv) began with 86 boxes. They spent 1,534 prices on 752 splits, 775 strict branch exclusions and seven allocations. New inequalities excluded all seven allocations. Rank 1324 closed after 171 prices, rank 333 after 26. The [63 remaining boxes](A35-B35/d10-stack.tsv) include three at rank 30. Search used 466.64 CPU seconds after setup.

Of the [1,061 final cells](A35-B35/d10-finish.tsv), 30 were contradictory. Again no parent improved by hierarchy counts alone. We tested 48 candidate route deletions. The [eight selected interventions](A35-B35/d10-interventions.tsv) on 30 and 776 bought 111 further prices in 13 cells, closing six cells. Only the last intervention changed the parent upper. At 776 the five boxes left on route `r11101` of group one each closed at their [first price](A35-B35/d10-inner.tsv). The gain of $6.400759\times10^{478}$ is real and too small to affect the displayed global total. Neither the route nor any one cell represents an entire parent.

The [frozen-price audit](A35-B35/d10-payments.tsv) deletes each class of multipliers, leaves all other weights unchanged and rechecks every ordinary price. The A34 component row is used on 29 signed prices and 45 new ordinary prices. Removing it loses 14 strict exclusions. Deleting the reissued site 156 row loses 19 at 297 and 776 combined. Across all classes 317 of the 787 new strict whole-parent exclusions rely on the appended bank at these weights. The individual counts overlap. A refit could find a different proof.

The [ordinary growth pass](A35-B35/d10-growth.tsv) spent 97,464,929 extension tests and 12,568 unions for eight rows at 743. Of 1,728 [support pairs](A35-B35/d10-probes.tsv), 1,476 were checked and six conflicts at 297 yielded [six inequalities](A35-B35/d10-joined.tsv). Every conflict already has an empty side on this address. Test these individual triples before a general join on similar addresses. The returned cuts also include ten support rows and one further condition at 156 with a different mark pair at 776. The original site 156 pair and this new one share one mark. These local rows require fresh licensing elsewhere.

## A stronger component condition at equal subset budgets

Write $c_i=f_i+e_i$ for the paid site changes. The floor $f_i$ is the number of states including the reference minus one, and $e_i$ is nonnegative excess. For a projection $S$, let $N$ count distinct charged words and $s=c(S)-N+1$ denote slack. For a proper subset $C$ of the sites, remove Hamming edges changing colours in $C$. Let $r$ count the remaining components and $d$ the distinct observed tuples on $C$. Test

$$ c(C)+\min(r-d,|S\setminus C|-1)\,s \ge r-1 . $$

To see the second coefficient, subdivide changing edges into unit Hamming steps and contract unchanged edges. At most $s$ distinct new words join the $N$ observed words in the resulting tree. Neighbours differing from one new word at the same coordinate form a clique. Thus in the graph with colours in $C$ removed, a new word can join at most $|S\setminus C|$ existing components. Removing the $c(C)$ edges of these colours in the tree leaves $c(C)+1$ pieces covering every remaining component. This gives the second coefficient. The [first coefficient](A34-proof.md#a-component-test-on-tight-projections) follows from the case $s=0$ and the ordinary bound $c(C)\ge d-1$ otherwise.

[Compare two schedules](../tests/topology_family/a35_colour.py) on the four A34 allocations and on every new allocation returned for separation. Start from the same tight triples with positive excesses and positive grid excess on some pair. The tight schedule uses every tight four-site extension, then the first two tight positive and two tight zero-excess extensions in pressure order. Cap each level at 24,000 distinct projections. Use A33 pressure to replay the prior trials and A34 pressure for new ones.

The other schedule admits zero or one unit of slack. Rank extensions by how many existing cells split, then prefer one unit of slack and use pressure order to break remaining ties. Generate all eligible four-site extensions, then keep up to four of each excess class per seed. At each width keep as many distinct projections as the tight schedule. Test all $2^{|S|}-1$ nonempty sets of retained colours on each. Charge extension inspections and timing separately. Both schedules evaluate both coefficients. Separate ordinary projection failures from component failures and directly rebuild every retained obstruction from the alignment.

[The matched trials](A35-B35/d10-colours.tsv) gave complementary results.

| Allocations | Arm | Projections | Slack one | Colour tests | Returned rows | CPU seconds |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 4 prior | Tight | 164,327 | 0 | 7,931,233 | 2 | 51.79 |
| 4 prior | Split count | 164,327 | 151,990 | 7,931,233 | 4 | 150.24 |
| 7 new | Tight | 279,422 | 0 | 13,648,394 | 99 | 84.87 |
| 7 new | Split count | 279,422 | 261,897 | 13,648,394 | 16 | 245.12 |

Across the two panels the tight schedule inspected 5,510,944 extensions and the split schedule 31,495,455. Only 13,144 of the 443,749 projections per arm overlapped at the same allocation. On 22,163 trials where the raw charge on removed colours fell short of $r-1$, the new coefficient was smaller than $r-d$. No additional allocation failed by that improvement. All [returned inequalities](A35-B35/d10-colour-rows.tsv) hit at zero slack.

The split order recovered the A34 disconnected projection at 1440 and 1327 and added one substituting site 500 for 296. This also has 17 charged words and two components. Its excess bound is

$$ e_{306}+e_{367}+e_{432}+e_{459}+e_{489}+e_{500}\ge8 . $$

Install it on all nine longer passes, after the signed queue. Deleting its multiplier loses 57 strict exclusions, including 42 at 297. The choice of projections mattered even though the stronger coefficient gave no extra rejections.

The tight schedule exposed a different obstruction at 1324 and 776. On $S=\{163,167,306,336,489,575\}$ the 14 observed words form a connected graph. At zero slack, deleting edges changing 489 leaves five components despite only three states at 489. The allocations pay three changes at 489, one short. This gives

$$ 2\sum_{i\in S}e_i+e_{489}\ge14 . $$

Five further colour choices on this projection also fail. All 62 nonempty proper projections at both allocations pass the [ordinary and colour tests](A35-B35/d10-subsets.tsv). Deleting the six rows together loses 16 strict exclusions at 1324. Across the new allocations, the two schedules produce 105 distinct inequalities and 111 installations after within-parent deduplication. Their removal loses 79 strict exclusions. The split schedule misses this particular projection and contributes additional rows elsewhere.

The [transfer list](A35-B35/d10-transfer.tsv) includes all 107 distinct component inequalities and eight ordinary growth rows. For each, test if any one other row implies it over nonnegative excesses. Compare normalized coefficients over the reals. For integers, maximize payment to the other row by unbounded knapsack subject to violating the target by at least one. Keep one representative of an equivalence class. Both tests retain 70 rows, comprising 24 disconnected, 38 conditional and eight growth rows. Zero in a column marks a retained row. A positive entry identifies a sufficient retained row. This leaves implications involving combinations of rows open.

## How much can one new word actually save?

The following [separate probe](../tests/topology_family/a35_center.py) has no credit in the population bound. Let $\nu$ be the maximum net decrease in component count attained by inserting a single word into the graph with colours in $C$ removed. Count distinct old components touching a possible new word and subtract one, keeping zero when no insertion helps. A useful word must be adjacent to two components via different coordinates. Every symbol of such a word occurs somewhere in that coordinate, so trying all one-step changes to observed symbols suffices.

One can tighten the slack coefficient further to

$$ \min\left(r-d,|S\setminus C|-1,\max\left(\nu,\frac{r-d}{2}\right)\right). $$

The third term works by cases. At zero slack the original component count applies. At slack one the graph can gain at most one distinct word. For slack at least two the ordinary bound $c(C)\ge d-1$ suffices.

Take reference 0000, tips 1000, 0010, 1010, 1110, 0001, 1001, 0101, and changes $(3,1,2,2)$. These pass the ordinary counts and all 65 A35 colour tests on every projection. Remove edges changing the second site. The six words with second coordinate zero form a connected component. The other two words differ at three allowed sites and cannot have a common neighbour. Thus $r=3$, $d=2$, $\nu=0$. The stronger row $2c_2+c(S)\ge11$ excludes the proposed payment of ten. The 10,395 rooted seven-tip trees yield 38 distinct change vectors. All satisfy the row and some attain equality.

Use the two disconnected six-site sets from the A34 allocations and the first six-site conditional hit on a new allocation. Replace one site at a time by any other active site. Including the originals, this gives [2,955 sets per allocation](A35-B35/d10-center.tsv). Across all eleven allocations the 342,342 colour tests exposed 5,459 candidates for the one-word calculation. In 811 cases the new coefficient was smaller. Three [additional violations](A35-B35/d10-center-rows.tsv) share the same row.

For $S=\{163,306,336,489,575,600\}$ and $C=\{163,489,575\}$ there are 15 words in a connected graph. Removing $C$ gives nine components, eight distinct tuples on $C$ and $\nu=0$. Consequently

$$ 2c(C)+c(S)\ge30,\qquad
3e_{163}+e_{306}+e_{336}+3e_{489}+3e_{575}+e_{600}\ge14 . $$

At 1440, 1327 and 297 the payments are $c(C)=7$ and $c(S)=15$, giving only 29. Each allocation passes all ordinary counts, the previous colour conditions on every subset and this stronger test on every proper subset. At 297 both matched full searches had returned zero rows. The new row was found **after** the integer and signed prices were frozen.

## Two proof sites on physical trees

Take the two [A34 separating sites](A34-B34/d10-pressures.tsv) 489 and 600. Their sorted state frequencies including the reference are $(292,5,1)$ and $(291,4,3)$. [Select four comparison pairs](A35-B35/d10-match.tsv) greedily by least absolute frequency difference among three-state sites. Reject repeated patterns even under a permutation of letters. Resolve ties by site number. The resulting pairs are 17/11, 3/573, 30/10 and 66/222. Individual distances range from zero to four of the 298 observations in summed absolute counts. Site 600 has no remaining exact match.

[Construct 20 root windows](A35-B35/d10-windows.tsv) on each of the pinned d10 founder and cold R21 witness, expanding a random nonsingleton clade with probability proportional to size until 14 rooted blocks are visible. Keep distinct sets of blocks. Use both the existing order and a seeded random rooted binary order on each set. [Enumerate every legal rooted SPR neighbour](../tests/topology_family/a35_steer.py), verify the set by a second construction, and fix a common blind tie order. Rank by the sum of Fitch charges for the two projected sites, including the reference. Interior block charges are constant.

Pay 1, 4, 16 or 64 full 667-site reads in order and retain the best including the start. In addition to equal-read blind selection, give a second blind arm one extra read per 667 projected site evaluations, rounded down over the full candidate list. This matches the nominal number of site joins to within one full read. Packed Fitch work need not scale linearly with sites. The [comparison table](A35-B35/d10-steer.tsv) counts wins, losses and ties for the proof pair against the named arm. An optimum includes the start, while hits count only queried neighbours reaching it. The offline oracle compares the full and compact boundary calculations on every neighbour. Graft each distinct retained improvement and re-evaluate all 297 original tips and the charged reference.

All five pair scores were constant in every one of the 80 root-window trials, across 36,760 candidate moves. They recovered the same total score improvements as the blind order, 2, 14, 38 and 50 at the four budgets. The refund order got one extra full read per trial and recovered 6, 18, 40 and 50.

### Expose the tips directly

To see whether aggregation hid the signal, [remove one named tip at a time](../tests/topology_family/a35_leaf.py) and score every one of the 591 possible reattachments, including above the root. Reconstruct the original tree on its native edge. For each of the 594 tip and tree combinations, start once at that edge and once at a uniformly selected different edge. There are 590 candidates per start. Cache Fitch messages on both sides of each reduced-tree edge. Join the two messages, then the removed tip. The cost on the reduced tree is constant across edges, so rank by the marginal charge on the two screened sites. Pay two joins per site per query. Check the original, displaced and best retained attachments and one oracle minimum against explicit grafting and full recount, 2,889 checks in all.

All five screens now vary in every trial. From the native starts, the binary founder has score 641 after resolving the original 644 input. Nine leaf neighbourhoods admit improvement. The R21 witness has score 629 and none admit improvement. All arms recover the same total gains of 0, 0, 2 and 2. The [single-tip comparison](A35-B35/d10-tips.tsv) shows a different result on displaced starts.

| Full reads | 489 and 600 | Blind | Blind with refund | Range of four matches |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 1,720 | 1,427 | 1,976 | 1,548–1,606 |
| 4 | 2,986 | 2,558 | 2,741 | 2,652–2,772 |
| 16 | 4,092 | 3,716 | 3,744 | 3,793–3,919 |
| 64 | 4,949 | 4,836 | 4,843 | 4,895–4,933 |

Each entry sums score recovered over 594 separate displacements. At four reads the proof pair beats blind on 22 starts and loses once. [Only 22 displacements](A35-B35/d10-tip-strata.tsv) concern tips carrying a minority state at either proof site. Those account for 406 of the 428 additional score units. At four reads the first matched pair reaches 43 displaced neighbourhood optima against 38 for the proof pair, despite recovering less total score. Against the refund order at this budget the proof pair wins on 16 displacements and loses on 75. Its large gains on a few tips outweigh the losses in the total. All trials reuse the same two trees and the same deterministic tie streams. Their gains cannot be added to make a new incumbent.

These Python screens do not save time. Across all native and displaced tip starts the proof screen alone spent 9.39 CPU seconds, plus 1.30 seconds for full packed prices through 64 reads. Blind ordering and 64 reads took 1.32 seconds. The cost comparison excludes shared messages and offline audits. Test a cached or packed screen only on active tip and site combinations, keeping blind controls and actual timings.

## Replay

~~~bash
data=$(realpath ../ogi-phylo-results)
out=$data/larch3-A35-B35.uaa3dHT0/proof
bash tests/topology_family/a35_proof.sh --ledger "$out" "$data"
bash tests/topology_family/a35_proof.sh --check "$out" "$data"
bash tests/topology_family/a35_proof.sh /scratch/fresh-proof "$data"
~~~

The [driver](../tests/topology_family/a35_proof.sh) authenticates [84 archived tables](A35-B35/d10-proof.sha256) for the published run. Ledger mode checks the prior handoff, branch counts and names, signed readings, integer flow cuts and full address totals. It trusts the pinned dual and physical score receipts. Deep replay also rebuilds each issued price, restriction, colour search and physical trial, using the recorded proposals. The default fresh run reuses proposals and remeasures the signed and physical queries. For new proposals set `A35_REFIT=1` and `A35_FIT_PYTHON` to an interpreter with highspy, NumPy and SciPy. Solver versions can change the proposals and subsequent searches.

The [literal controls](../tests/topology_family/a35_literal.py) check 3,855 removed-colour sets and 559,125 topology tests, 5,850 packed extension scores and 118 one-row implications by enumeration. They also check 1,296 complement translations, 158 joint display conditions over 113,010 literal inequalities, 128 signed sums on 945 topologies and 192 nested flows. The light accounting rejects 13 deliberate alterations of branch and visit receipts.

The ledger and deep replay passed in 41.30 and 1,108.70 seconds of wall time respectively. A fresh-directory preflight verified all 34 copied input tables byte for byte and rejected reuse of that directory. We stopped the preflight before launching a separate full remeasurement.

## Next priorities

Start with [1303, 2229, 47, 564 and 120](A35-B35/d10-priorities.tsv), together 29.98% of the upper. The next five, 1406, 1798, 337, 375 and 2021, take this to 48.09%. Recover the 148 A31 and 767 A32 prices at 1303, its 20 pending boxes and the two surviving groups 1 and 4. Keep both signed children at 564 and 120. Try a short whole-parent pass on new addresses and a broad signed queue. The first 32 decisions already reduced the A35 global upper by 51.99%. Retain the scalar tail and immediate moments on every active route.

Test the 70 retained global rows plus the new one-word inequality. Recheck both 156 conditions on recipients. At new allocations favour tight projections, supplement with split counts and try single-site replacements around recorded conflicts. Test exact one-word neighbours wherever the simpler colour charge falls short. Keep the two schedules and independent branch payments separate. Use the single-tip result to test minority-directed repair on other alignments before making a general steering claim.
