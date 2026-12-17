# A second structural partition raises d10 to 627

**The unrestricted interval improved from 625–629 to 627–629.** A verified version 5 mixture first raised the lower endpoint to 626. Branching on the new common site variables then proved 627. Further repricing produced a shorter [version 5 proof](cursors_growth.md) of 627 as well. The tree owning 629 is unchanged. An [exact integer challenger](../../../ogi-phylo-results/atg-cursors.dIplKHsI/branch/s627.point) at 627 still satisfies all 993,396 rows in the later Deeper bank.

[Standalone version 6 proof](../../../ogi-phylo-results/atg-cursors.dIplKHsI/branch/issued/proof.txt) · [Native replay](../../../ogi-phylo-results/atg-cursors.dIplKHsI/branch/issued/replay.json) · [Independent arithmetic](../../../ogi-phylo-results/atg-cursors.dIplKHsI/branch/issued/audit.json) · [Observed cycles](../../../ogi-phylo-results/atg-cursors.dIplKHsI/branch/cycles.json)

## Why it works

The [earlier elimination proof](alternatives_branch.md) reduces the full one-hot incidence family on one fixed partition to two rectangles. It licenses a different search. Use two new supports whose individual costs the challengers already spend almost exactly. If disjoint, these supports and the remaining singleton sites form a new partition. More generally, take two partitions, one containing each support plus its singleton complement. Tie both to the same site costs and allow separate occurrence counts. These new occurrence variables can be eliminated analytically for each pair.

Let $B,C$ be the two supports, $c_B$ the projected cost of an arbitrary tree with states assigned, and $L_B$ a verified unconditional lower bound over unrestricted trees on that projection. Let $e_B$ count the extra connected occurrences of observed projected genotypes beyond one per label.

* Contract every connected region of constant $B$ genotype on the tree. Identify vertices representing repeated observed genotypes. The resulting connected multigraph has $e_B$ fewer vertices. A spanning tree discards exactly $e_B$ edges of positive integral cost. Reattach named observations and the fixed reference at matching states for zero cost. Pruning surplus leaves, suppressing degree-two vertices and refining high-degree vertices need not increase the cost. Consequently $c_B\ge L_B+e_B$. This step remains valid when $L_B$ already charges unseen connector genotypes. It requires an unconditional projection floor.
* Build the bipartite graph of the two projected genotype labels. Give each **distinct** observed tuple one edge, including the reference. Before identifying repeated labels, the two families of connected regions on the original tree have a forest as their intersection graph. One direct proof roots the tree and visits vertices parent first. The first occurrence of every new pair of regions introduces at least one new region, since each region is connected. Keep one representative edge per observed tuple. Identifying equal observed labels creates at most one independent cycle per identification. Thus the cycle rank $r=|E|-|V|+\#\text{components}$ satisfies $r\le e_B+e_C$.
* Add the two inequalities and subtract the singleton floors. For excess variables $x_j$ and verified projected debits $d_B,d_C$, the result is

$$
\sum_{j\in B}x_j+\sum_{j\in C}x_j\ \ge\ d_B+d_C+r.
$$

A shared coordinate has coefficient **two**. With multiple selected pairs, the final packing charges every appearance against the same global site column. No occurrence variables from different partitions are identified. The count on the right follows from a single common topology, even when the supports overlap. See [the exhaustive product-metric controls](cursors_cover_overlap.py).

[Native verification](../../src/topology_certify_cycle.cpp) takes `kind=r index=BONUS n=N d=D terms=LEFT:RIGHT` in the hybrid section. The owners are two increasing zero-based weighted row IDs. Both must be checked unit projections, with integral positive debits. They cannot refer to other cycle rows. The checker projects the concrete original observations with the reference, rejecting ambiguous masks. It contracts each left star and counts cycles by merging distinct right neighbors. The work meter covers traversal and union-find paths. Repeated observations of one tuple contribute only one edge. The positive requested bonus may be smaller than the rank. The widening checkpoint form is `P 8 BONUS 1 LEFT RIGHT`. The usual rational and split checks apply after the two coefficient lists are merged. The separate Python replay uses one-hot elimination over GF(2). A third check reconstructs fundamental cycles by paths in an explicit spanning forest.

## Discovery

Use the previous final bank and its 61 exact 625 assignments. Select positive unit site-only candidate supports up to 64 coordinates, plus singleton controls. This stage is advisory. Exported cycle premises must each fit the 32-site native projection verifier and prove their full claimed debits independently. Candidate masks use zero-based sites. Observations in the following examples are numbered with reference first, then sorted named leaves.

* Of 5,430 supports tight at the old LP point, 9,990,867 disjoint pairs yielded 12 positive ranks and 4,748,868 intersecting pairs yielded 108. Every rank was one. Eight disjoint pairs and 49 intersecting pairs each excluded all 61 old witnesses.
* In particular, old full row IDs 594830 and 807034 give disjoint blocks of 31 and 28 sites with debits 78 and 39. Their 102 and 67 projected labels have 151 distinct joint edges. Observations 260, 89, 86 and 5 give a rectangle. Its unit charge raises the required site sum to 118. Rows 583458 and 592501 give another rectangle on 28, 0, 5 and 18, excluding 49 witnesses.
* In a seeded sample of 9,000 supports tight at **some** old integer witness, 18,436 disjoint and 1,280,906 overlapping pairs violated at least one old assignment. Counts cover all 40,495,500 pairs, with only the first 100,000 useful proposals retained in scan order. The initial exported set takes up to 20,000 distinct sums from the two scans, prioritizing the first scan, then LP violation within each scan. This is a bounded discovery run with order bias.
* An accelerated scan avoids the largest star. Any cycle must visit an edge between repeated nonmajority labels. A five-word tip bitset tests this necessary condition. Vertices adjacent to the largest left class are joined lazily on the right. The simple scan and accelerated scan returned identical counts and ordered hits on the two panels. The measured timings include host throttling and do not establish an overall speed ranking.

## Exact outcomes and controls

| System | Rows | Outcome |
|---|---:|---|
| Previous final | 821,415 | Exact 625, 61 historical assignments |
| Anchor without cycles | 828,235 | All 61 fail, new 625 in 53 fitted nodes |
| Anchor and first 20,000 cycle proposals | 848,235 | Verified charge 625.2834812869, integer floor 626 |
| Next0 | 850,735 | Exact 626 assignment in 28 fitted nodes |
| Paid7 | 859,243 | Exact 626 assignment in 16 fitted nodes |
| Current | 889,437 | LP about 625.50634, exact exclusion of 626 |
| Search | 946,234 | LP about 626.03477, verified 627, new 627 assignment in 41 fitted nodes |
| Deeper | 993,396 | LP about 626.21458, same exact 627 assignment survives all rows |

The Current proof uses a projected branch search as in [the earlier study](alternatives_branch.md). The working set peaked at 502 rows. There were 436 fitted nodes, 5,720 LP solves, 532,527 simplex pivots and 1,218 full scans. Early trial solves supplied 265 certified children without another fit. The final tree has 701 nodes, 351 leaves and depth 15. Its narrowest exact leaf bound is $31300001947917/50000000000>626$. The receipt uses 2,213 primitives and nine rounded rows. Among 658 cycle primitives, 43 use disjoint and 615 use overlapping supports. Three earn two units each. For instance, row 1816 charges two shared sites twice and uses two independent rectangles on observation indices (72, 6, 53, 2) and (86, 6, 53, 27). Counting all rectangles without checking independence would be unsafe. All 661 basis cycles in this proof had length four.

The [emitter](cursors_branch_proof.py) expands site-only leaf combinations, maps their prerequisites and requests ten extra independently verified projections for dependencies without a directly reusable projection ID. The native verifier accepted SHA-256 `aaab84a6afc87e7cf3b63839776585f1a0370f789d9325b4ab914c8c73daa364` at 2,908,734,359 work and 25,485,990 peak bytes. The arithmetic audit agreed. Subsequent 627 replacements concern the relaxation. They do not supply a tree of score 627.

## After two more quartet obstructions

Two later rank-one probes pair zero-based Deeper support 152083 with 859454 and 842349. Their [native replay](../../../ogi-phylo-results/atg-cursors.dIplKHsI/growth/quartet/verify.log) checks the rows at zero price. They remove the previous 627 assignment. The new bank has 993,398 rows. Searching the exact site neighborhoods of that assignment gives [17 site-distinct replacements at 627](../../../ogi-phylo-results/atg-cursors.dIplKHsI/branch/transfers.points).

| Units removed and reassigned | Original occurrences fixed | Occurrences reoptimized |
|---|---:|---:|
| 0 | 0 | 0 |
| 1 | 1 | 2 |
| 2 | 8 | 15 |

These are complete multisets of moves at each distance, with no bound on which site can receive a unit. The enumerator uses the [two-rectangle contraction](alternatives_branch.md) of the original partition. Each proposed site vector is lifted back to all 1,441 coordinates, then checked against the entire integer matrix. Only 17 distinct site vectors passed, below the cap of 64 at each distance. The fixed control checks the original auxiliary values on exactly the same site vectors. Any full solution must satisfy the projected rows, so this control also covers all fixed-occurrence replacements at these distances.

Both one-transfer solutions increase site column 410 from 3 to 4. Reducing site 620 from 5 to 4 keeps the original occurrence vector. Reducing site 470 from 3 to 2 requires reassignment. The latter solution moves auxiliary charge away from column 910 to columns 685 and 806, each increasing from 0 to 1. This is a concrete case where freezing the original occurrence choices hides a cheapest replacement. The number of affected historical points alone does not capture this difference. The two new rows leave the integer relaxation at 627.

Two concurrent branch controls remained unresolved at 259 and 238 fitted nodes under 115 and 65 second caps. The first preferred the seed side and the second used four trial coordinates with two separation rounds. These controls illustrate why checking small exact transfer neighborhoods is useful before a longer exclusion search. Host throttling prevents a clean comparison of elapsed time.

## Replay

The previous [growth](alternatives_growth.md) and [branch](alternatives_branch.md) archives provide the starting system. The companion growth and dual studies materialize the updated banks. The commands below consume their frozen files. Use Bash at the repository root and the research environment. A clock budget is provided only for exploration. A saved tree can be rechecked without relying on reproducing simplex pivots.

~~~bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=$(realpath ../ogi-phylo-results)
K=$A/atg-alternatives.IorJGfXi
W=$A/atg-cursors.dIplKHsI
D=$W/reproduce-branch
G=$W/growth
U=$W/dual
B=$W/release/cycle/bin/larch3
mkdir -p "$D"
python -B -m unittest discover -s docs/atg -p 'cursors_branch*test*.py'
python -B tests/topology_certify/cycle_cli.py "$B"
python -B docs/atg/cursors_branch.py "$D" "$K/growth/final" "$K/branch/pfinal.points"
g++ -std=c++20 -O3 -fPIC -shared docs/atg/cursors_branch.cpp -o "$D/cycle.so"
python -B docs/atg/cursors_branch_price.py "$D" lp lp --overlap
python -B docs/atg/cursors_branch_price.py "$D" cross random --n 9000 --overlap
python -B docs/atg/cursors_branch_emit.py "$D" rows lp cross --overlap
cmp "$D/rows.json" "$W/branch/rows.json"
python -B docs/atg/alternatives_branch.py "$D" "$G/anchor" panchor "$K/branch/pfinal.points" --near --binary "$K/release/final/bin/larch3"
S=docs/atg/cursors_branch_search.py
python -B "$S" "$D" "$U/next0" "$D/panchor.point" s0 --start "$U/joined" --near
python -B "$S" "$D" "$U/paid3" "$D/s0.point" paid3 --start "$U/joined" --near
python -B "$S" "$D" "$U/paid7" "$D/paid3.point" paid7 --start "$U/joined" --near
python -B "$S" "$D" "$G/current" "$D/paid7.point" current --near --seconds 600
python -B docs/atg/cursors_branch_proof.py "$D" "$G/blend" "$G/current" "$W/branch/current.tree" issued "$B"
python -B docs/atg/cursors_branch_audit.py "$D"
python -B "$S" "$D" "$G/search" "$D/paid7.point" s627 --near --target 627
python -B "$S" "$D" "$G/deeper" "$D/s627.point" deeper --check --target 627
cmp "$G/added.extra" "$G/quartet/pairs.extra"
mkdir -p "$D/local"
g++ -std=c++20 -O3 -fPIC -shared docs/atg/preserve_cover.cpp -o "$D/local/fast.so"
python -B "$S" "$D/local" "$G/added" "$D/s627.point" transfers --transfers --target 627 --start "$G/deeper"
cmp "$D/local/transfers.points" "$W/branch/transfers.points"
~~~

For a smaller audit, run `python -B docs/atg/bundles_integer_audit.py "$W/branch/issued" --binary "$B"`. Compile the scan with `-DDIRECT_SCAN` for direct traversal or `-DDIFFERENTIAL_SCAN` to check both ranks at every pair. The CLI controls include duplicates, a repeated reference, overlaps, unaffordable mass, forged ranks, wrong owners, capacity interruption and a version 6 leaf mutation.
