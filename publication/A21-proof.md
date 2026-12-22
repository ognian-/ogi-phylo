# A21 · Which signed partitions rule out different trees?

**The upper bound on the number of named rooted binary trees scoring at most 628 on d10 fell from $3.05916723\times10^{554}$ to $2.85174228\times10^{550}$.** All 19 unresolved boxes remain. We have no tree at 628 and no proof that every tree costs at least 629. The score interval stays at [628, 629]. The [exact ledger](A21-B21/d10-frontier.tsv) counts all trees allowed by the remaining signs. A surviving domain need not contain a tree at the target price.

## Comparable stages

| Stage | Domains | Largest estimated chart in cells | Candidate upper |
|---|---:|---:|---:|
| [A20](A20-proof.md) | 1,015 | 8.31208e65 | 3.059167232e554 |
| Wave ten, 96 parents | 1,095 | 2.42436e65 | 5.044503239e552 |
| Frozen forecast pool and later reranking | 1,044 | 2.42436e65 | 5.044450083e552 |
| Adaptive prices | 1,016 | 2.07802e65 | 3.187866697e552 |
| Integer branching | 1,010 | 2.07802e65 | 2.793585053e552 |
| Direct continuation | 1,087 | 6.92674e64 | 2.851754179e550 |
| Smaller of two partitions per shared parent | 1,080 | 6.92674e64 | 2.851750860e550 |
| Intersect the two partitions when useful | 1,126 | 6.92674e64 | **2.851742282e550** |

The best comparison for the combined result is [the same two signed branching waves alone](A21-B21/d10-margins.tsv). They leave $2.853440861\times10^{550}$ candidates and the same peak chart estimate. All the additional work removes about **0.0595%** of that count. Large intermediate reductions in mass and new strict decisions can overlap with later branching. The final count improved 10,727-fold over A20, the peak estimate only twelvefold. These measures predict different costs.

## Split first, then measure the forecast

[Freeze](../tests/topology_family/a21_inputs.py) the 96 heaviest A20 domains and a feasible point for each in the A19 relaxation. [Seal the forecast](A21-modes.md) on the unsplit parents. Only then run [wave ten](../tests/topology_family/a21_wave.py), which checks the forecast hash before generating children. As in A19, find a set of candidate clades whose simultaneous absence is impossible at 628. Shrink that set only on a strict receipt. Partition by the first displayed member, including the bans on all earlier members. Propagate signed consequences, record every paid branch and count each surviving piece. The [queue](A21-B21/d10-wave.tsv) made 1,807 trials with 843 strict results and 120,787 simplex pivots.

The [prospective evaluation](A21-forecast.md) uses the heaviest surviving child of each parent. All 96 representatives changed. The complete pair relaxation excludes 16. The pooled frozen menus exclude 34 more. Child reranking excludes one further representative. The next stages are exploratory. [Overlap accounting](A21-B21/d10-exclusions.tsv) credits each exclusion once.

## What makes a higher-order row valid?

Use the [A20 projection library](A20-proof.md) of 2,578 events. A tree has a nonnegative integer slack $s_j$ above event $j$'s joint floor. Equality implies at least one of its possible sets of named clades. Relaxing to bridge requirements where the option family is too large preserves that implication. First filter out options that violate an explicit ban or cross a required clade.

Fix a central event $h$ and distinct neighbors $J$ excluding $h$. For each surviving central option, count neighbors for which **every** option conflicts with it. If the minimum count is $d>0$, then

$$
d s_h+\sum_{j\in J}s_j\ge d.
$$

If the center is loose, its first term suffices. Otherwise its realized option forces at least $d$ neighbors to be loose. An event overlap can give a site coefficient greater than one. The final dual must still pay that coefficient. [Discovery](../tests/topology_family/a21_support.py) uses bit masks. The proof reconstructs each positive-weight row by checking actual named clades. No floating-point forecast or approximate singular vector is used as a proof.

A pair needs one neighbor rejecting every central option. A triple can use two live neighbor support masks with empty intersection. For three to eight neighbors we try a bounded greedy search, including multiple debits. A [small control](../tests/topology_family/a21_guards.py) has feasible triples and an impossible four-way equality. Another needs a debit of two. Testing the four-way control exposed a skipped final neighbor in the prototype. The entire adaptive experiment was restarted after the fix.

The [adaptive panel](../tests/topology_family/a21_reprice.py) is the union of the 48 heaviest and 16 widest domains after wave ten, before removing any forecast decisions. It contains 58 distinct domains.

| [Stage](A21-B21/d10-stages.tsv) | Entered | Rows added | Strict | Round limits reached |
|---|---:|---:|---:|---:|
| A19 rows | 58 | 0 | 0 | 0 |
| Pair separation | 58 | 9,006 | 8 | 0 |
| Also triples | 50 | 14,509 | 21 | 1 |
| Also wider sets | 29 | 89 | 0 | 2 |

Later passes may also add lower-order rows. Each of the 50 pair survivors has an exact rational point checked against every indexed pair, even those never generated. Thus all 21 subsequent decisions need information beyond that pair relaxation. Six [positive prices](A21-B21/d10-paid.tsv) used wider rows. The greedy search does not certify their absence when it stops. One of the 29 exclusions overlaps an earlier decision.

## Separate fractional slack from integer slack

[Branch](../tests/topology_family/a21_integral.py) on the 16 remaining domains whose last price was closest to 628. Let $z_i$ be integer site excesses over singleton floors and $c_i$ the number of copies of pattern $i$. The base is 375. At the target each $z_i$ is at most $\lfloor253/c_i\rfloor$. Apply signed unary floors and forced zeros. Every split covers the integer interval by $z_i\le k$ and $z_i\ge k+1$. Stop after 127 nodes per domain. An unfinished branch gives no exclusion.

For a box $[l,u]$, rows $Az\ge b$ and integer multipliers $y\ge0$ scaled by $D=10^{10}$, the verifier checks the lower numerator

$$
375D+b^Ty+\sum_i \min\{l_i r_i,u_i r_i\},\qquad r=Dc-A^Ty.
$$

Negative reduced costs use the upper endpoint. Replay subtracts the lower bounds first and charges excess load over the remaining interval. Every terminal must strictly exceed $628D$ for a proof. Missing siblings and invalid thresholds fail verification.

| Same 16 roots | Nodes | Pivots | Roots excluded |
|---|---:|---:|---:|
| [A19 only](A21-B21/d10-integer-base.tsv) | 2,008 | 121,077 | 0 |
| [A19 plus generated pairs](A21-B21/d10-integer-pairs.tsv) | 2,032 | 121,276 | 0 |
| [All generated rows](A21-B21/d10-integer.tsv) | 1,368 | 78,681 | **6** |

The solver can choose different branches under each menu. A stronger control holds the successful trees fixed. For **each of the six**, [an exact point in one terminal box](A21-B21/d10-integer-leaves.tsv) passes all 6,007 original rows, all indexed pairs and the box bounds. The [checker](../tests/topology_family/a21_leaf.py) tests all these premises at denominator $10^9$. No pair-only LP can close that leaf on the same proof tree. A different or deeper integer partition could still succeed. All six successful menus used pairs and triples only.

For example, at box 42, piece 10, path `0N/0.1.4`, the full root price was 627.9982564349. Split the excess at site 448 into zero or at least one. The children have lower prices **628.0069824401** and **628.1234514903**. The first child's complete-pair witness costs 627.889802281. One integer split suffices once the three-way conflicts are priced.

## Intersect independent orders

The [direct continuation](A21-B21/d10-direct.tsv) visits the largest 96 and the widest 16 wave-ten domains, 101 distinct in total. The [reuse arm](A21-B21/d10-reuse.tsv) repeats 16 shared roots with the adaptive rows at that ancestor. Stronger descendant signs preserve their validity. Every charged extra row is checked at its origin. This comparison shares the parent set and branch algorithm, with different work. Direct reuses a solver basis across parents. Reuse starts a new model per parent.

On those 16 the direct queue used 454 tests and 31,102 pivots. Reuse used 477 and 34,911. It left fewer candidates in 12, more in three and the same number in one. After the other exclusions, [13 parents remain](A21-B21/d10-selection.tsv). Selecting the smaller whole partition per parent leaves $1.79961\times10^{545}$ on those parents. [Intersecting partitions](A21-B21/d10-overlap.tsv) leaves $9.41800\times10^{544}$, a further **47.67% reduction** on this subset.

The two covers contain every target tree, and each is internally disjoint. A target therefore belongs to exactly one pair of cells. Combine their required sets and their forbidden sets, discard empty intersections, and count the rest. The [assembler](../tests/topology_family/a21_assemble.py) checks every product with two counting routines, keeps the simpler partition on equal mass, and independently recounts all 1,126 final entries. At box 42, piece 10, path `0N/0.1.3`, direct and reuse leave $5.673\times10^{542}$ and $4.826\times10^{542}$ respectively, but their intersection has only $1.479\times10^{534}$. A policy could learn to forecast this overlap before buying a second search.

## Reproduction

The [campaign driver](benchmark-a21-b21.sh) orders acquisition, grading and replay. For the proof alone, use the completed frozen modes and forecast receipts and a fresh directory. This checks every price with integer arithmetic, with no numerical solver.

~~~sh
data=$(realpath ../ogi-phylo-results)
archive=$data/larch3-A21-B21.zMYXFzug
out=$(mktemp -d)
cp -r "$archive/modes" "$archive/forecast" "$out/"
for task in parents wave prices
do
    bash tests/topology_family/a21_proof.sh "$task" "$out/proof" "$data"
done
~~~

This replay matched all [34 pinned tables](A21-B21/d10-proof.sha256). The larger price files and the [signed output](../../ogi-phylo-results/larch3-A21-B21.zMYXFzug/proof/leaves-11.tsv) live in the results archive. Optional LP proposal generation uses `A21_REFIT=1` and `A21_FIT_PYTHON` pointing to an interpreter with SciPy 1.17.1. Exact replay depends only on the proposed witnesses and the signed premises. The fixed numerical environment matters for reproducing the particular discovery order.
