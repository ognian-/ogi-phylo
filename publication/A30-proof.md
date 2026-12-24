# A30 · Pricing the common requirements of d10 candidates

[A29 starting ledger](A29-proof.md) · [Exact stages](A30-B30/d10-stages.tsv) · [Actions](A30-B30/d10-actions.tsv) · [Remaining priorities](A30-B30/d10-priorities.tsv)

The candidate set contains rooted binary topologies on 297 named tips, with unordered children, a charged reference edge and score at most 628. The construction at 629 still sets the score ceiling. A positive upper bound here permits an empty candidate set.

## Results

**The overall upper fell 47.75%, from about $1.41078246\times10^{505}$ to $7.37172667\times10^{504}$.** All four targeted caps improved. Their combined upper fell from about $6.7470\times10^{504}$ to $1.0914\times10^{502}$, a factor of 618.19. Rank 100 closed completely. Of 2,092 inherited parents, 1,466 now have positive caps, covering 1,807 physical child addresses.

| Rank | Incoming cap | After the matched study | After positive pieces | Final cap |
|---:|---:|---:|---:|---:|
| 1,451 | $2.4882\times10^{504}$ | $2.7314\times10^{503}$ | $8.2566\times10^{502}$ | $6.4028\times10^{501}$ |
| 1,211 | $2.2478\times10^{504}$ | $5.9509\times10^{503}$ | $1.2436\times10^{502}$ | $1.1237\times10^{500}$ |
| 100 | $1.0716\times10^{504}$ | $1.0716\times10^{504}$ | 0 | 0 |
| 1,273 | $9.3947\times10^{503}$ | $3.4046\times10^{503}$ | $1.2787\times10^{503}$ | $4.3990\times10^{501}$ |

All entries are rounded. The matched study column pools all completed readings under their individual limits. The positive pieces and later splits are follow-ups. At this stage ranks 1,241 and 1,475 held 22.12% of the remaining upper. The first five, adding ranks 1,155, 163 and 891, held 41.71%. The subsequent [U30 searches](U30-d10.md) closed three of those five as well as 1,451 and 1,211. Use [the combined priorities](A30-B30/u30-priorities.tsv) to continue.

## Common requirements first

Four parents held 47.82461% of A29's remaining upper. The [input checks](../tests/topology_family/a30_data.py) freeze the completed A29 extension, the original A27 signed filters and the A29 bounds on all four children of rank 100. Only the child ending in +111 was still open. Keep the three exclusions and rejoin all four children before capping their parent. This study uses no U30 integer results.

Each open child is a signed sum of regions. Group terms with identical required clades and keep every prohibition common to the group for the price fit. The [A29 decision procedure](../tests/topology_family/a29_signed.py) gives a positive disjoint partition of each group. The terms of an individual group must use the same price test, but different groups can keep their own best bounds. Seven child addresses, four live children and nine live groups remain distinguishable in the [child](A30-B30/d10-children.tsv) and [group](A30-B30/d10-groups.tsv) ledgers.

Let $F_i$ be the set of trees displaying the common requirements of group $i$. Write $G_i$ for its actual support, $H_i$ for the trees passing its price test, and $P$ for the score constraint. The price is certified on the group. Then

$$|P\cap G_i|\le |H_i\cap G_i|\le |H_i\cap F_i|.$$

The right side keeps the group-specific price but drops every prohibition during counting. Any extra accepted trees can only raise it. This upper needs no extrapolation of price validity beyond $G_i$. The middle quantity costs a signed count over the terms, including negative coefficients. Discard an incomplete sum in full.

### A matched comparison

The [query driver](../tests/topology_family/a30_measure.py) gives each group and menu three million coefficient products, sixteen million candidate scans and one million cumulative slots. Require exactly the same price predicates for all routes. The direct route begins with the signed sum. The common route stops after the relaxed count. The immediate refinement route (called “first” in the table) follows a positive common count with a signed retry, spending only the remaining allowance. If the retry reaches a limit, keep the common result. Alternate which route runs first across groups and menus. Each comparison starts at the same A29 caps.

| Route across 27 group and menu pairs | Pairs yielding a bound | Calls | Products | CPU seconds | Target reduction |
|---|---:|---:|---:|---:|---:|
| Direct signed | 22 | 27 | 22,426,729 | 60.82 | 41.7083% |
| Common alone | 27 | 27 | 3,202,956 | 13.69 | 66.1763% |
| Common then immediate refinement | 27 | 42 | 23,080,596 | 103.42 | 66.2030% |

**The common pass captured nearly all the attainable gain in this comparison.** On rank 1,211, two joint signed sums exhausted the product limit. The corresponding relaxed counts completed. When both complete, the signed count never exceeds the common count. The change in aggregate performance came from which calls finished.

The [cost table](A30-B30/d10-match.tsv) also compares ordered prefixes under the lower of the two complete bills for direct and immediate refinement in each resource. This charges failed calls and stops before the next unaffordable group and menu pair. Unvisited pairs retain their incumbents. At simultaneous product, scan, slot and CPU ceilings the immediate route reached 17 pairs and a 32.8301% reduction. The direct route retained 41.7083%. A retrospective batch order takes all common readings first and then signed refinements in the original order. It retained 66.1805% in 35 calls. The batch comparison reuses the recorded subcall costs. CPU observations were affected by changes in host clock speed. The product-only comparison gives 64.9867% for immediate refinement and 66.1805% for the batch order.

### Price menus and costs

The [fits](../tests/topology_family/a30_price.py) reuse A29's display variables, tight projected-event alternatives, single-site floors and compatible-pair floors. Each restricted address rechecks its projection licences. Integer multipliers and exact variable bounds recover the price. Downward rounding losses at scale eight are charged over compatible marks.

The single menu uses the base conditional price on the group. The inherited menu adds A28's block and conditional prices on the original parent. The local menu instead adds two other fits on the same group. One triples the objective weight of clades unpriced by the base proposal. The other cycles through factors 1, 4, 8, 2, 1, 3 and 7 in increasing clade-mask order, offset by the rank. This last perturbation was chosen after a support-only reweighting repeatedly produced duplicate proposals in a pilot. Exact duplicate rounded predicates are used once. Only the resulting verified inequalities matter to the count. No pair-floor row received a positive multiplier in these 27 proposals.

The [accounting](../tests/topology_family/a30_read.py) charges observed query work, including failed attempts. Preparation of common prices and auditing zero-price masses are outside the matched comparison. The [licence table](A30-B30/d10-licences.tsv) records fitting separately. The [action table](A30-B30/d10-actions.tsv) gives a fixed accounting order of common, direct and retry observations followed by positive partitions and display splits. It records both the group incumbent and its parent's incumbent. All four parent caps stay independent. The global ledger changes by the sum of their reductions.

## Repricing positive pieces

After the comparison, five groups had positive bounds. The [piece study](../tests/topology_family/a30_leaves.py) decomposes four groups by decisions on disputed prohibitions. Rank 100's remaining child is already a single positive region. Split it on the five largest fees of the base price, breaking ties by mask and skipping impossible displays. Check the partition against every compatible subset of those five clades.

Each of the [290 resulting pieces](A30-B30/d10-pieces.tsv) receives one new local price with the single-site floors. This smaller fit omits the pair-floor search. First count the local hits on its required hierarchy. Unless this gives zero, also compute the signed hit with both inherited prices and the new local reading. Each attempt receives 750,000 products, four million scans and 400,000 slots. If neither completes, retain the number of resolutions of the required hierarchy. Add the best complete piece bounds before taking the minimum with the earlier group bound.

Of the 290 local fits, **244 prove exclusion by themselves**. Their integer thresholds exceed the sum of all available fees, even before checking which clades are compatible. These include all 32 branches of the surviving rank-100 child. The common counts finished on the other 46 pieces. Of the 46 extra direct queries, 33 exhausted their product limits and eleven exhausted their slot limits. Only two completed. The summed bounds at this stage were about $8.2566\times10^{502}$ for rank 1,451, $1.2436\times10^{502}$ for rank 1,211, zero for rank 100 and $1.2787\times10^{503}$ for rank 1,273.

The [follow-up](../tests/topology_family/a30_branch.py) chooses a positive piece by descending bound, limited by the bounds seen on its path. Split on the greatest local fee, with smaller mask first in a tie. Fit both children separately. Each common query receives 75,000 products, 400,000 scans and 40,000 slots. A refusal retains the number of resolutions before applying bans. Stop after 128 splits or when no eligible piece below depth eight remains. The [split table](A30-B30/d10-branches.tsv) reports the number of splits and the resulting number of leaves per group. On return, cap each pair's sum once by its earlier bound. An open terminal piece always retains a bound.

The 128 decisions generated 256 new prices. Of those, 103 already exceeded the sum of all fees. Every common query completed. Only one more of the original 46 positive pieces closed completely, but the four-parent upper went from about $2.229\times10^{503}$ to $1.112\times10^{502}$. The 256 fits took 136.0 recorded CPU seconds. Their common tail queries together took 1.09 seconds.

The last [signed check](../tests/topology_family/a30_finish.py) takes the twelve largest positive common counts at depth eight. It reinstates all prohibitions and requires the branch price together with both inherited prices. Give each check the piece allowance, keep its earlier cap on refusal and rejoin the path before crediting any gain. Nine checks completed and three reached the slot limit. These checks reduced the remaining four-parent upper a further 1.82%. The matched comparison excludes this follow-up and all piece-specific refits.

## Verification and replay

The [second accountant](../tests/topology_family/a30_audit.py) works from term signs and counts, verifies disjointness and branch coverage, and recombines siblings in descending depth. It checks all 681 positive regions of the original nine live groups and rejects eleven damaged records, including a changed coefficient, a lost sibling exclusion and an unpriced split. The [literal checks](../tests/topology_family/a30_literal.py) run on all 945 six-tip named trees. Across 96 signed groups and 326 positive cells the exact readings match direct enumeration. The common relaxations are strict in 86 groups. Dropping bans after splitting gives 35 strict overcounts.

Use Bash, Python 3.11 or newer, NumPy and the earlier local archives from the research checkout.

~~~bash
data=$(realpath ../ogi-phylo-results)
out="$data/larch3-A30-B30.H0IyfLus/proof"
export PYTHON=/tmp/st34/venv/bin/python
bash tests/topology_family/a30_proof.sh --ledger "$out" "$data"
bash tests/topology_family/a30_proof.sh --check "$out" "$data"
~~~

The final [limits](../../ogi-phylo-results/larch3-A30-B30.H0IyfLus/proof/limits.tsv) keep the incoming and final cap separately for each parent. The [surviving domains](../../ogi-phylo-results/larch3-A30-B30.H0IyfLus/proof/domains.tsv) preserve the earlier arithmetic at the same physical addresses. The [driver](../tests/topology_family/a30_proof.sh) authenticates the [archived receipts](A30-B30/d10-proof.sha256), including timings, and checks the published tables. The ledger command reruns both accountants, the damaged-input checks and the literal controls. The deeper check additionally reconstructs new price certificates and replays all integer counts, refusals and branch choices without a numerical solver. The inherited A28 price coefficients are pinned by digest.

To measure again, omit the mode and choose a fresh output directory. This uses the archived multipliers and fit times while recording new query times. To fit new proposals, set A30_REFIT=1 and A30_FIT_PYTHON to an interpreter with the SciPy HiGHS interface. Different proposals or clocks may change the observed results.
