# A32 · Pricing the open d10 boxes

[A31 baseline](A31-proof.md) · [Exact stages](A32-B32/d10-stages.tsv) · [Ten targets](A32-B32/d10-targets.tsv) · [Next priorities](A32-B32/d10-priorities.tsv)

**The upper bound on the number of d10 trees at score 628 fell by 64.12% to $4.7718634\times10^{503}$.** Five parent regions closed and four more improved. Rank 499 was the only target with no gain. The score interval remains 628–629.

| Last operation included | Global upper | Reduction from A31 |
|---|---:|---:|
| A31 | $1.3299647\times10^{504}$ | 0% |
| First five integer searches | $1.1586355\times10^{504}$ | 12.88% |
| Five further searches | $1.0511664\times10^{504}$ | 20.96% |
| Resume 374 and 583 | $1.0130745\times10^{504}$ | 23.83% |
| Two queues with integer moments | $5.8347333\times10^{503}$ | 56.13% |
| Intersect signed groups with pending boxes | $5.7560050\times10^{503}$ | 56.72% |
| Refit surviving groups | $4.7718634\times10^{503}$ | 64.12% |

A candidate is an unordered rooted binary topology on all 297 named observations with a charged reference edge. We retain separate names even when two observations have the same sequence. All bounds below concern trees with score at most 628. A positive upper permits an empty family. We still have a construction at 629.

## Five resumed covers and a separate extension

[Resume the A31 proof](../tests/topology_family/a32_frontier.py) by replaying the old node prices in order, installing each returned inequality exactly when it was earned. For the five planned parents this reconstructs 1,447 certified node prices and 61 pending boxes. An old dual has zero weight on every newly appended row.

A box bounds integer site excesses over the single-column minima, display indicators and choices of projected event alternatives. The objective weights each excess by its pattern multiplicity. For a proposed dual price, subtract the selected inequalities from the objective and minimize each residual coefficient over its interval. Only a value strictly above 628 at scale $10^{10}$ excludes a box. Otherwise keep a valid integer split or return an allocation that satisfies every row and bound. A tree must admit an allocation. An allocation can fail to describe a tree.

| Rank | Incoming boxes | New node prices | Remaining boxes |
|---:|---:|---:|---:|
| 374 | 15 | 1,430 + 228 | 12 |
| 952 | 12 | 767 | 15 |
| 198 | 10 | 246 | 0 |
| 1,303 | 19 | 767 | 20 |
| 368 | 5 | 767 | 4 |
| 499 | 17 | 511 | 12 |
| 583 | fresh | 460 + 416 | 0 |
| 1,746 | fresh | 15 | 0 |
| 271 | fresh | 216 | 0 |
| 1,888 | fresh | 85 | 0 |

The first five parents held 62.3893474% of the A31 cap. **Rank 198 closed.** The next five form an exploratory extension. Restore a further 304 A31 prices at 499. Start the other four at their whole signed parents. All four fresh parents closed, including 583 on resumption.

The grants reflect observed runtime. At 374 retain ten complete visits of at most 511 prices each within a total of 2,047. After a clock slowdown we preserved those visits and repeated the next separation on resumption. A partial exploratory visit of 29 prices is archived under `main-pilot`, outside the scored receipts. Give each other main parent up to 767 prices in visits of at most 511, with at most twelve visits. The extension gets 511 each in visits of at most 255, up to eight visits. The two returns to 374 and 583 have another 511 each and at most six visits. Stop upon exhaustion, an unseparated terminal or a limit. Keep the actual pending stack, including the terminal branch.

[The integer ledger](A32-B32/d10-integer.tsv) counts 56 visits with 5,908 fresh node prices, 1,121,441 pivots and 43 returned integer allocations. Across all visits we added 123 support rows, 19 quartet rows and seven new joined projection rows. The [auditor](../tests/topology_family/a32_audit.py) reconciles prices, splits, terminals, reopened boxes and row banks by address. The recorded CPU charges are 32.63 seconds for per-parent setup and restoration, 1,170.81 for node pricing, 7.78 for terminal joins and 151.74 for support and quartet work. Global loading and the transfer census are separate.

## Which triples transfer

A tight projection on $m$ distinct observed cells including the reference has exactly $m-1$ changes. Contract its zero-change edges. A spanning tree of the observed Hamming graph remains. We charge every projected edge to its changed coordinate and require the clade away from the reference. For each [retained projection](../tests/topology_family/a32_join.py), an independent check reconstructs the clades by deleting edges. A canonical binary refinement of every support is also rescored by column.

Two tight projections must agree on every shared site excess and have mutually compatible clades. For the two pairs in A31 write $S$ for the sum of both triple excesses, counting the two shared sites twice. The observed cells give $S\ge6$. At equality list every possible pair of spanning trees and group their clades by support union. For a proposed conclusion $e_j\ge2$ at equality, record all counterexamples with $e_j<2$. The conclusion is licensed on a receiving parent if every such union contains a banned clade or crosses a required clade. Since the excesses are integers and nonnegative, $2S+e_j\ge14$ then holds throughout that parent.

| Consequence | Compatible joins before signs | Bad joins | Distinct bad unions | Licensed parents |
|---|---:|---:|---:|---:|
| $2e_{306}+4e_{489}+3e_{600}+4e_{624}\ge14$ | 2,271 | 351 | 72 | 1,016 |
| $4e_{372}+2e_{432}+3e_{452}+4e_{619}\ge14$ | 1,674 | 0 | 0 | 1,451 |

The first [inequality](A32-B32/d10-lifts.tsv) transfers to 82.7478131% of the A31 cap. It fails the [sign test](A32-B32/d10-transfer.tsv) at 374. The second holds without any parent restrictions. Both claims concern these d10 patterns.

For each returned point test tight triples with positive excesses on all three sites, requiring at least one pair with a nonzero grid excess. Retain the A31 limit of 5,000 spanning trees. Join triples sharing two sites when the product of their tree counts is at most 350,000. First test the proposed split. On failure release the split, repeat the complete signed join and seek a short separating inequality on the doubly tight face. Lift it by charging the two integer slacks. Refusals have no effect.

In 44 visits to a separation step, 2,655 tight triple instances qualified. Three exceeded the spanning tree limit. Of 11,457 proposed pair checks, 9,565 fit the product limit. The seven conflicts at 374 and 198 all had the same simpler explanation. The triple (336, 471, 489) alone has no spanning tree compatible with the receiving signs. Its nine observed cells have 14 edges and 992 spanning trees. The [single-triple test](A32-B32/d10-singletons.tsv) gives $e_{336}+e_{471}+e_{489}\ge5$ on 917 parents holding 87.2416403% of the incoming bound. Reapply this row where licensed when pricing the unfinished boxes. At 374 the [remaining terminal](A32-B32/d10-ending-probes.tsv) survived another 235 pair checks. Failure to separate an allocation leaves its branch open.

[The dependence check](A32-B32/d10-payments.tsv) deletes each category of appended rows from each recorded dual, keeping all other multipliers fixed, and recomputes the bound on the same box. Five branch prices used a projected row, all on the second visit sequence at 374. Removing those multipliers weakened all five prices and lost one strict exclusion. Removing the current support rows alone lost 1,105 strict exclusions, and removing the current quartet rows alone lost 526. A weakened price could be replaced by a different dual. The `projected` category overlaps the individual categories and follows the original projection rows through both resumptions.

## Immediate or delayed integer moments

Start the [two queue policies](../tests/topology_family/a32_queue.py) on exactly the seven positive signed groups of the five A31 leaders. Freeze their pre-search inputs, including the two transfer checks at every address. Neither queue knows which integer searches will close. Fit once on each surviving group with the common signs, conditional site floors and the inherited and transferred rows.

Each priority is the largest residual upper limited by its parent and all ancestor caps. First apply any common restriction across the surviving members. Otherwise bisect their list in decision order. On a singleton split by presence of its largest priced display. Refit on a changed domain and rejoin by the minimum of the parent's earlier cap and the children's sum. A scalar tail query gets 75,000 products, 400,000 scans and 40,000 slots.

For every new predicate evaluate seven [integer moments](../tests/topology_family/a32_moment.py) at scales 2, 4, 8, 12, 16, 24 and 32. Round the fees to nonnegative integers and charge downward loss over compatible sets of marks. For threshold $h$ and fee sum $w(T)$, each hit contributes at least $2^h$ to the sum of $2^{w(T)}$ over the required hierarchy. Evaluate the latter integer in two expansion orders. Divide by $2^h$ rounding down and cap by the hierarchy volume. The bans were enforced when fitting and can be relaxed in this sum.

Both arms make 80 decisions. Delayed pricing applies the moment caps after selection. Immediate pricing applies them before the next decision. When both arms reach the same address, require identical signs and reuse its quote. Charge its work to both arms in the comparison and once in the union. Keep the best cap at every visited address and rejoin both searches from their leaves.

The [two schedules](A32-B32/d10-queue.tsv) began at $8.2975628\times10^{503}$ on the five main parents. Delayed pricing spent all 80 decisions at 374. Its final moment pass yielded $6.8700075\times10^{503}$. Immediate pricing spent 18 decisions at 374, 38 at 952 and 24 at 198. Its result was $4.0028802\times10^{503}$. Both schedules would have retained the entire incoming cap had we used their scalar queries alone. The extra 24 decisions at 198 illustrate where the separately funded proof search could save work by announcing an early closure.

The delayed arm requested 111 prices and the immediate arm 125. The [prefix trace](A32-B32/d10-trace.tsv) gives a matched comparison at exactly 111 fits. Immediate pricing had already obtained its full gain after 72 decisions. The [union](A32-B32/d10-groups.tsv) improved slightly to $4.0015515\times10^{503}$ before applying the integer exclusions.

| Work | Delayed | Immediate | Distinct across both |
|---|---:|---:|---:|
| Fits | 111 | 125 | 214 |
| Fit CPU seconds | 295.87 | 222.68 | 458.40 |
| Tail CPU seconds | 9.39 | 8.86 | 16.39 |
| Moment CPU seconds | 11.30 | 8.97 | 17.89 |
| Tail refusals | 67 | 49 | 102 |

The [work table](A32-B32/d10-work.tsv) includes 22 common quotes. The seven moments together were inexpensive relative to fitting and cost slightly more than the capped scalar reads. Clock throttling affected the arms differently. These timings do not establish an execution speed advantage.

## Pricing the unfinished boxes

[Price each pending branch](../tests/topology_family/a32_boxes.py) directly by replacing the search objective with a clade cost. Bound the contribution of every other variable by its own branch interval. The resulting integer dual supplies a necessary display predicate for candidates assigned to that branch. Keep any displays fixed by the branch, and intersect the alternatives at each site whose excess must be zero. Iterate until stable or contradictory.

At a main parent the rows of a small table represent the live signed groups. Its columns represent the pending integer boxes. In each cell combine the signs, then test the branch price, the group price and their sum before rounding. Take the strongest of their moment bounds. A contradiction gives a zero cell. For an extension parent use just the branch bounds.

A topology may have several integer assignments. Choose one for each topology and thus one pending column. Its signed group is unique. For any subset $S$ of rows, use the known row caps for rows outside $S$. For each column pay the smaller of its own cap and its sum of cell caps over $S$. Every chosen assignment is covered. Minimizing over all subsets is the minimum cut of this small bipartite graph. Finally retain the previous parent cap whenever it is stronger.

The [63 pending boxes](A32-B32/d10-box-work.tsv) took 19,010 pivots, 18.24 CPU seconds to fit and 17.54 for conditioning and 1,911 moment calculations. Pricing the boxes alone made no further change to a parent. At 1,303, combining the two signed groups with 20 pending boxes reduced $9.1833734\times10^{501}$ to $1.3105387\times10^{501}$. The [best cut](A32-B32/d10-boxes.tsv) used the intersections for group one and the earlier cap for group four. Here the minimum cut tied the sum of the best separate row caps.

## Refit after integer separation

The [last pass](A32-B32/d10-live.tsv) returned to the seven positive groups across the five remaining targets. Install the rows earned during each parent's integer visits. Preserve every earlier parent and group bound. Refit each root and use immediate moments for a further 32 decisions. At 368, six decisions reduced the cap from $9.8840140\times10^{502}$ to $4.2598304\times10^{500}$. The other 26 went to 374 without further gain. At 1,303 the new root price lowered the cap on group one to $3.3459236\times10^{501}$. The previous intersection still gave a stronger parent bound.

The [work receipt](A32-B32/d10-live-work.tsv) records 42 fits in 165.29 CPU seconds, with a further 6.01 for the scalar queries and 6.08 for moments. The scalar queries refused 26 counts. This pass used fresh prices as well as a new decision budget. Its gain cannot be attributed to the added rows alone.

## What the pair test missed at 374

After freezing the totals we found a [six-site obstruction](../tests/topology_family/a32_terminal.py) to the last allocation returned at 374. The six columns contain 17 distinct cells including the reference. Every connecting tree needs at least 16 changes on them. Their individual floors sum to nine, so every d10 tree satisfies

$$e_{471}+e_{489}+e_{570}+e_{585}+e_{600}+e_{653}\ge7.$$

The allocation pays six. Every one of the 62 nonempty proper subsets passes its own distinct-cell test. This row needs no signed premises. It invalidates the allocation. The branch containing it may still have other allocations, so the population ledger takes no credit.

To find this row, begin with all 68 qualifying positive tight triples on the terminal. The union of every pair passes the distinct-cell test. Try adding each of the 53 sites with zero excess to each seed, keeping the 3,276 additions that preserve equality. For each seed test pairs of those additions. There are 76,906 tight pairs. Extend each once by any other positive site. The 9,536,344 trials give just one distinct failing set. One path starts at (471, 489, 600), adds 585 and 653 without slack, then exposes the deficit at 570.

## Verification and replay

[The ledger](../tests/topology_family/a32_report.py) starts from the authenticated A31 [archive](../../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/proof/) and retains all 2,092 original parent addresses. It verifies the cap of each parent against the inherited signed volumes. The [new limits](../../ogi-phylo-results/larch3-A32-B32.KvjqtxmH/proof/limits.tsv) leave 1,446 positive parents. The [domains](../../ogi-phylo-results/larch3-A32-B32.KvjqtxmH/proof/domains.tsv) carry their 1,775 signed child addresses and arithmetic forward. All 13 deliberate corruptions of visit totals, addresses and price sequences were rejected.

[Literal controls](../tests/topology_family/a32_literal.py) use all 105 rooted binary trees on five named tips for 768 charged alignments. Among signed profile pairs with matching shared excesses, 223 joins remained possible and 59 failed. For ancestor 0000 and observations 1001, 1011, 0100, 0101 and 1100, triples 123 and 234 separately admit their restrictions of $(0,1,0,0)$. No topology realizes both. The valid inequality $e_1+2e_2+2e_3+2e_4\ge3$ rejects this vector at value two. Another 96 controls use all 945 six-tip trees for moment arithmetic. All 128 small integer tables matched literal enumeration of feasible assignments.

From the research checkout use Bash, Python with NumPy and the sibling results archives.

~~~bash
data=$(realpath ../ogi-phylo-results)
out="$data/larch3-A32-B32.KvjqtxmH/proof"
export PYTHON=/tmp/st34/venv/bin/python
bash tests/topology_family/a32_proof.sh --ledger "$out" "$data"
bash tests/topology_family/a32_proof.sh --check "$out" "$data"
"$PYTHON" -B tests/topology_family/a32_terminal.py "$out" "$data" --search
~~~

The [driver](../tests/topology_family/a32_proof.sh) authenticates the [receipts](A32-B32/d10-proof.sha256). The ledger relies on the saved price, partition and count records. Deep replay also reconstructs each branch decision, projection licence, earned separation and price, and repeats every tail query and moment. Choose a fresh directory and omit the mode to reuse saved proposals, replay their integer implications and remeasure the queue queries. This keeps the original solver and branch times. For new proposals set `A32_REFIT=1` and `A32_FIT_PYTHON` to an interpreter with highspy, SciPy and NumPy. Different solver versions can change the search. CPU times reflect shared use and intermittent clock throttling.

The ledger and full replay passed. The full replay took 260.6 seconds of wall time. A separate fresh-directory run took 261.1 seconds and reproduced all 101 tables apart from remeasured timing fields. The terminal study reads the frozen carry point separately. Its search took 41.9 seconds. Omit `--search` to verify its inequality and all proper subsets directly.

## Next priorities

Resume 374, 499 and 952 with their 12, 12 and 15 pending boxes. Together they hold 37.19% of the remaining cap. Adding 353 and 1,205 takes this to 49.40%. Install the six-site row before resuming 374. Test growing tight projections before enumerating compatible spanning trees. Compare the work per separating row and the number of strict exclusions retained on replay. Test intersections with finer signed groups at each return. Keep immediate moments and retire closed work before refitting.

Site 30 appeared in 43 [new rows](A32-B32/d10-pressures.tsv) across eight parents, site 588 in 17 across seven, site 489 in 42 across six and site 628 in 37 across six. These frequencies can order projection trials and suggest physical moves. Test their effect against an equal-work control before using them to steer the walk. Only the licensed inequalities and replayed prices contribute to the bound.
