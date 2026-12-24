# A31 · Finish the five largest d10 partitions

[U30 starting ledger](U30-d10.md) · [Exact stages](A31-B31/d10-stages.tsv) · [Parent results](A31-B31/d10-targets.tsv) · [Remaining priorities](A31-B31/d10-priorities.tsv)

**All five planned parents closed.** At score 628, this removed 44.9438917% of the incoming upper bound without fitting prices on any of their 2,833 positive regions. Further searches covered fifteen more parents. With the exploratory extension, the effective upper fell from $5.5412781\times10^{504}$ to $1.3299647\times10^{504}$, a **75.9989545%** reduction. Ten parents closed altogether and six others improved. There are 1,451 parents with positive bounds, so d10 remains open at 628–629.

| Cumulative stage | Upper at 628 | Parents closed here | Reduction from U30 |
|---|---:|---:|---:|
| U30 | 5.5412781 × 10⁵⁰⁴ | 0 | 0% |
| Planned integer work | 3.0508121 × 10⁵⁰⁴ | 5 | 44.9438917% |
| Integer extension | 2.6869762 × 10⁵⁰⁴ | 4 | 51.5098106% |
| Common scalar | 2.5056442 × 10⁵⁰⁴ | 0 | 54.7821980% |
| Common joint | 2.2869459 × 10⁵⁰⁴ | 0 | 58.7289101% |
| Region screen | 2.2869459 × 10⁵⁰⁴ | 0 | 58.7289101% |
| Adaptive prices | 1.6622662 × 10⁵⁰⁴ | 0 | 70.0021160% |
| Integer moments | 1.3871681 × 10⁵⁰⁴ | 0 | 74.9666390% |
| Rank 41 follow-up | 1.3299647 × 10⁵⁰⁴ | 1 | 75.9989545% |

A candidate is an unordered rooted binary topology on 297 named observations with a charged reference edge. We retain separate identities for observations with the same sequence. All bounds below concern the number of candidates at score at most 628. The construction at 629 still provides the score ceiling. A positive residual upper permits an empty family.

## Returning to the integer partitions

[Continue the frontier](../tests/topology_family/a31_frontier.py) by rechecking U30's 255 node prices on each unfinished seed. The two restored stacks contain eight and two boxes. Carry all past exclusions. A fresh seed starts at the whole signed parent. Give each first visit 255 prices. Follow unfinished main searches with up to three more visits of 1,023 prices each. A surviving terminal can trigger further visits for new cuts, within thirteen total visits. Each visit uses a fresh solver.

The model asks for integer site excesses over their single-column minima, weighted by replicated pattern multiplicities. The other coordinates represent clades and the shared choices of projected event alternatives. Splits on any of these integer coordinates partition a box at a recorded threshold. To audit a price, evaluate its integer dual against the current rows, then minimize each residual linear term over its interval. Only a value strictly above 628 at scale $10^{10}$ excludes a box. A terminal must satisfy every bound, row and score constraint. Such an allocation can fail to correspond to a tree.

| Rank | Incoming cap | Old open boxes | New node prices | Returned rows |
|---:|---:|---:|---:|---:|
| 1,241 | 8.2244 × 10⁵⁰³ | 8 | 61 + 70 | 1 |
| 163 | 4.8533 × 10⁵⁰³ | 2 | 62 | 0 |
| 1,632 | 4.2642 × 10⁵⁰³ | fresh | 7 | 0 |
| 159 | 4.0944 × 10⁵⁰³ | fresh | 7 | 0 |
| 1,095 | 3.4684 × 10⁵⁰³ | fresh | 255 + 146 + 159 | 1 |

At 1,241 the required alternatives of three tight events cannot coexist. Their total slack must therefore be at least one unit. At 1,095, conditioning site 156 on tight events and their alternatives gives $e_{142}+e_{156}+e_{439}+2e_{644}\ge4$, where $e_i$ denotes excess. [The two cuts](../../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/proof/front/support.tsv) invalidate both proposed allocations. An old dual has coefficient zero on an appended row. The terminal box reopens after invalidation. The [partition auditor](../tests/topology_family/a31_audit.py) also tracks branch names and checks every price, point and returned inequality against its addressed visit. Only exhausting a cover changes its parent cap.

The five complete covers reduce the total from $5.5412781\times10^{504}$ to $3.0508121\times10^{504}$. The 767 new node prices took 158,424 pivots. The 510 old prices are replayed separately.

### Exploratory extension

The next fifteen U30 priorities received up to four visits of 255 prices each. Continue only on a fresh cut. At a limit, preserve the complete remaining stack. Ranks 29, 726, 477 and 1,201 closed. The others retained their caps pending the signed study below. The extension used 3,971 prices, 772,165 pivots and 51 returns. Its endpoint was $2.6869762\times10^{504}$.

[One follow-up](../tests/topology_family/a31_follow.py) selects the smallest remaining fraction among the fresh seeds that spent the whole allowance without reaching a terminal. Assign one half of a parent's weight to each branch, regardless of split location. For rank 41, the six pending paths have total weight $1/4$. This estimates remaining work only. Restore those six boxes. Allow up to four visits of 511 prices each, continuing on a new return. Eight prices reached an allocation. Three rows removed it. A further 63 prices closed the partition. The signed study used the earlier endpoint, so credit this exclusion only at the final join.

The [integer ledger](A31-B31/d10-integer.tsv) gives work and balances for every parent. Across all visits the searches used 4,809 new prices and 949,670 pivots. They reached 23 terminals and generated 56 distinct conditional rows across the addressed parents, including three in the follow-up. The last terminals at 1,303 and 499 remain open at the visit limit. [Site appearances](A31-B31/d10-pressures.tsv) count each site once per returned row, with the coefficient sum separate. Sites 30, 628, 336 and 462 each appear at ten distinct parents. This identifies candidates for physical proposals. A mismatch alone cannot exclude a branch.

## Price the common requirements before expanding

Reconstruct the original signed children and filters from the [pinned population](../tests/topology_family/a31_data.py). Retain A29's group caps at 1,632. The 11 surviving extension parents have 57 groups with 13,054 positive regions. Each group consists of signed terms with identical required clades and an intersection of common bans. A valid predicate fitted on that domain applies to every group member.

[Price each group](../tests/topology_family/a31_price.py) once with the shared display model, the conditional single-site floors and all returned rows of its original parent. Downward rounding losses at scale eight are debited over compatible sets of marks. Count the resulting hits using only the required hierarchy. This is safe because it enlarges the set satisfying the necessary predicate. Retry a nonzero result or a refusal with both A28 prices and the new local price together. Each query has 750,000 products, four million scans and 400,000 slots. Keep every stronger previous bound. Never use an incomplete signed sum.

The 57 common fits used 89.79 observed CPU seconds. A returned row had positive weight in 15 fits. The 73 queries took 20.31 CPU seconds separately. Forty-one groups closed. Three scalar queries exhausted their product budgets. Among 16 joint queries, 14 exhausted products and one exhausted slots. The one completion, at 368, lowered its bound from $3.175384\times10^{503}$ to $9.884014\times10^{502}$. The scalar gains were at 41 and 435.

### Share the maximum-fee calculations

Expand only the remaining 16 groups into their 3,837 positive regions. The [screen](../tests/topology_family/a31_screen.py) uses one conflict graph for all regions of a group. For every nonempty subset of its price axes, compute a maximum sum of fees over mutually compatible marks. Store the maxima by remaining mark set. Each coordinate can use a different best set. This relaxation suffices to prove a shortfall.

Remove bans and marks crossing a requirement. A required priced mark can stay in the graph because it is now isolated and has nonnegative weight. To test omission, delete the mark. To test inclusion, delete its crossing neighbors. Reject a choice if any maximum misses the corresponding threshold. Iterate. A region can spend 20,000 newly computed subsets. On refusal keep the original required hierarchy. Otherwise count all refinements of the strengthened hierarchy, still ignoring the bans.

The screen eliminated 968 regions and imposed extra requirements in 1,113 others. It took 16.36 CPU seconds and had no refusals. Summing those volumes alone made no further change to the parent bounds.

### Refit only the expensive survivors

[The adaptive pass](../tests/topology_family/a31_refine.py) orders pending work by residual upper, limited by each earlier cap on the path back to the whole parent. Strengthen a region set by every requirement and ban shared across its surviving members. When no further common restriction is available, split the list in two in the original decision order. The two lists have disjoint true supports even if the relaxed counting domains overlap. On a singleton split by presence of its largest priced display, with the smaller clade mask first in a tie.

Issue a new price only if the domain changed. Count its common tail within 75,000 products, 400,000 scans and 40,000 slots. On refusal retain the earlier cap and the volume of the required hierarchy. Sum all children and take the minimum with their parent's earlier result at every level. Stop at 96 decisions or depth 18. The 96 decisions used 160 new fits. At 1,107, 32 decisions lowered the upper from $3.128536\times10^{503}$ to $4.051231\times10^{494}$. At 1,194, 16 decisions lowered it from $3.118286\times10^{503}$ to $2.455957\times10^{498}$. The other 48 decisions left the incumbent at 391 unchanged.

### Salvage scalar refusals

The [integer moment pass](../tests/topology_family/a31_moment.py) revisited the three refused common scalar reads and the 81 refused adaptive reads. Recompute the compatible rounding at scales two, four and eight. For each scaled threshold $h$ and nonnegative fee sum $w(T)$, evaluate the integer
$$Z=\sum_{T}2^{w(T)}$$
over all refinements of the required hierarchy, relaxing the bans. [Evaluate each local polynomial](../tests/topology_family/a27_partition.py) in two expansion orders and require identical integers. Each hit contributes at least $2^h$. Take the minimum of the hierarchy volume and $\lfloor Z/2^h\rfloor$ at all three scales. Apply each result at its own address and rejoin from the leaves. There is no additional fitting. These measurements came after the adaptive run, so they cannot affect which addresses were visited.

Rank 391 fell from $2.658631\times10^{503}$ to $1.692071\times10^{492}$. There were smaller gains at 1,303 and 1,107. This suggests testing these moments before buying more exact tail products. Measure the effect on both the bound and the order in which the queue is served.

[Work by action](A31-B31/d10-work.tsv) separates fitting from subsequent use of a price. The 160 adaptive fits took 186.72 observed CPU seconds, and their scalar queries took 5.42. All 252 moment readings took 1.22 seconds together. The moment row has no tail counters because it uses a different polynomial evaluation. The [integer searches](A31-B31/d10-integer.tsv) spent 22.38 seconds on setup and restoration, 1,058.73 on node pricing and 15.54 on separation. The counters cover the named operations only. Data loading, the final joins and independent replay are extra.

## A small charged projection test

Treat each distinct pair of observed letters, including the reference, as an edge between its row and its column. With $m$ distinct cells in $c$ components, the minimum pair score is $m+c-2$. Subdivide simultaneous changes one coordinate at a time. One missing cell can connect at most two components. At least $c-1$ extra cells are necessary, and one connector per join suffices.

On a connected projection, equality at $m-1$ changes leaves no room for repeated disconnected occurrences or unobserved states. Contract the zero-change edges. A spanning tree of the observed Hamming graph remains. Each of its edges gives a clade on the side away from the reference. The same test applies to a triple whose proposed total equals its number of observed cells minus one. Keep only the trees that charge exactly the proposed number of changes on **each** column, and respect all signs on this parent.

[Test the 23 new integer allocations](A31-B31/d10-grid.tsv) and the historical controls at 502 and 1,451. At every allocation only two tight pairs have positive excess in both columns, 367/496 and 367/575. [Each pair](A31-B31/d10-supports.tsv) has six observed cells and 75 spanning trees. Of these, 36 have the required excess split $(1,1)$. Their union triple retains five of 11 trees at $(1,1,1)$ before signs. The pair floor alone does not separate any of these allocations.

For triples, require at least one pair with a positive grid excess over its separate column minima and a triple floor excess of at least three. Of 7,346 candidate triples, test those tight at the observed cell floor with all three excesses positive. There are 1,521 such allocation and triple combinations. Omit two instances with more than 5,000 spanning trees. [Intersect the clades](../tests/topology_family/a31_grid.py) of the surviving options in each family, then drop every option that crosses a forced clade. Iterate to stability. A failure is verified by deleting unnecessary families and checking the full product of the remaining supports. For each obstruction and control reconstruct all clades independently by cutting each edge in turn.

The [conflict records](A31-B31/d10-cores.tsv) contain two distinct obstructions. At 41 and the U30 control 1,451, triples (306, 489, 624) and (489, 600, 624) each have six sign-compatible trees at the proposed excesses. All 36 pairs cross. At the first allocation for 1,303, none of the 64 × 176 pairs for (372, 432, 619) and (372, 452, 619) coexist. In each case the proposed excess is one on each column.

Now release the individual excesses and keep the two triple totals tight. Match the shared columns and reject crossing supports. At 41 and 1,451 the 11 × 20 candidates give 24 joins with one excess profile, always $e_{600}\ge2$. At 1,303 there are 1,486 joins from 208 × 640 candidates with two profiles, always $e_{452}\ge2$. Write $S$ for the sum of both triple excess totals, counting shared sites twice. The cell floors give $S\ge6$. At equality the designated excess is at least two. Otherwise $S\ge7$. Thus the following [conditional inequalities](A31-B31/d10-projected.tsv) hold on the corresponding signed parents.

| Rank | Inequality | Allocation |
|---|---|---:|
| 41 and 1,451 | $2e_{306}+4e_{489}+3e_{600}+4e_{624}\ge14$ | 13 |
| 1,303 | $4e_{372}+2e_{432}+3e_{452}+4e_{619}\ge14$ | 13 |

The allocated points were already excluded by other rows. These tests receive no population credit. To use the inequalities elsewhere, repeat the support join with the receiving signs. This supplies a small control for the synthetic alignment study in which two separately attainable tight projections can fail jointly.

## Verification and replay

[The independent ledger](../tests/topology_family/a31_report.py) recombines the refinement steps in descending path length and checks the signed child totals before crediting a parent. A separate [signed volume check](../tests/topology_family/a31_mass.py) covers all 20 targeted parents, 34 signed child addresses, [89 groups](A31-B31/d10-groups.tsv), 790 signed terms and 19,282 positive regions. Recompute each signed volume by inclusion and exclusion over the bans. Share the required hierarchy among group members and cache the subproblems obtained by contracting a maximal ban. Check that the signed and positive volumes agree, and that distinct positive regions have opposing signs or crossing requirements. The [per-group checks](A31-B31/d10-volume.tsv) cost 76,230,455 products, 36,231,296 slots and 89.82 CPU seconds before the cross-group disjointness test. An earlier pilot with the generic A30 counter exhausted eight million slots at 374. The retained pilot and logs are outside the receipts. No partial volume enters the ledger. Thirteen deliberately corrupted records were rejected.

[Literal controls](../tests/topology_family/a31_literal.py) compare 1,536 two-column alignments on four tips with all 15 rooted topologies. They include 369 disconnected grids. The reference 00 and observations A = D = 11, B = 10 and C = 01 give six optimal trees at score three. Just two contain the AD cherry. Forcing equal observations to be siblings would lose the others. Another 96 signed groups use all 945 six-tip trees to check the forced marks and preservation of eligible names.

From the research checkout with Bash, Python 3.11 or newer, NumPy and the sibling results archives, run the following.

~~~bash
data=$(realpath ../ogi-phylo-results)
out="$data/larch3-A31-B31.hrSfmI5A/proof"
export PYTHON=/tmp/st34/venv/bin/python
bash tests/topology_family/a31_proof.sh --ledger "$out" "$data"
bash tests/topology_family/a31_proof.sh --check "$out" "$data"
~~~

The [driver](../tests/topology_family/a31_proof.sh) authenticates the [receipts](A31-B31/d10-proof.sha256). The ledger uses the recorded dual and tail decisions. The deep check reconstructs the integer rows and branch prices, repeats the separations and verifies every new conditional predicate, count and refusal. The [limits](../../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/proof/limits.tsv) retain incoming and final values for all 2,092 parents. The [domain table](../../ogi-phylo-results/larch3-A31-B31.hrSfmI5A/proof/domains.tsv) retains 1,783 signed addresses for those with positive bounds.

For a new measurement, omit the mode and choose a fresh output directory. By default this reuses the saved proposals and their fitting times. Set `A31_REFIT=1` and `A31_FIT_PYTHON` to an interpreter with highspy, SciPy and NumPy for fresh proposals. Different solver versions can change the search. CPU times reflect a shared host with intermittent clock throttling.

## Next test

Ranks 374, 952, 198, 1,303 and 368 hold 62.3893474% of the remaining upper. Their saved stacks contain 15, 12, 10, 19 and five boxes. Resume them with the earned rows, including the unresolved terminal at 1,303. Test the tight triple joins before adding broader projections. Run the cheap moments during selection and retain a matched branch with the present queue order so the effect on the search can be measured.
