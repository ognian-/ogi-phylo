# Paying for different repetitions of one projection

The archived d10 assignment at 628 need only pay once for a repeated
central genotype in each pair comparison. Which genotype must repeat
can depend on the comparison. Two disjoint sets of possible repeated
genotypes force two units of excess. A three-way tuple can lose this
information when the third projection refines a cycle into a forest.

## Native rule

Use three distinct, verified unconditional unit projection ordinals A, B,
C. Form the bipartite graph AB on their observed words, with one edge for
each distinct co-observation, including the fixed reference. Peel vertices
of degree at most one. Call the remaining A vertices U. Compute

$$
r_1=|E_{AB}|-|V_{AB}|+c_{AB},\qquad
r_2=|E_{AC'}|-|V_{AC'}|+c_{AC'},
$$

where c counts components and the second graph removes every A vertex
in U and incident edges from AC. Both ranks must be positive. Try the
reverse order as well. The verifier accepts a bonus of at least two and
at most the best valid sum. The v5/v6 wire format uses
`kind=u index=bonus n=N d=D terms=A:B,A:C` with B < C. A may be anywhere
in ordinal order. BANK1 uses P10. All repeated coordinates pay with their
full multiplicity. Leaf peeling, distinct-edge processing, union-find
walks and storage are charged. Failed checks or budget exhaustion convey
no credit.

**Proof.** Split each projected label on the true tree into connected
regions. Before identifying duplicate labels, any two such families have
an acyclic intersection graph. Root the tree and observe that every newly
encountered nonempty intersection introduces a new region. This is also
true after selecting one intersection per distinct observed pair and
discarding any subset of the observations. Merging copies of one
vertex can raise cycle rank by at most one per identification. Removing
leaves preserves cycle rank. Consequently the first rank is bounded by the
number of extra observed region copies in the first core, and the second
by the number in the second restricted graph. Their A labels are disjoint.
B and C are separate accounts even if they contain shared sites.

For each projection contract constant regions, merge repeated observed
labels, and choose a spanning tree of the resulting multigraph. Each
identification saves one or more units above its verified projection
floor because every discarded original edge had positive integral cost.
The three verified floors plus both ranks therefore fit within the sum
of the three projected costs. Equivalently, on site excess variables,
the right hand side is the sum of the three premise excesses plus the bonus.

## Evidence

All evidence here lives in `atg-repairs.F9LZ0XcE/triples`. The
unpriced receipts use the prior 627 payment so they measure **row validity**
separately from aggregate progress toward 629. The previous branch
certificate at 628 remains stronger than either standalone receipt.

| Inputs | Test | Rows | Assignments excluded |
|---|---|---:|---:|
| 1,226 historical repairs | Three-way incidence, 12,949,782 tight wedges | 9,006 | 7 |
| Same | Three-way incidence, 23,721,665 overlap probes | 9,006 | 7 |
| Same | Disjoint core, existing one-unit pairs | 3,279 | 601 |
| 285 pair survivors and one fresh | Disjoint core, existing pairs | 656 | 92 |
| 164 second survivors and one fresh | Expanded pair prefix | 1 | 1 |
| Same | Sampled disjoint cores | 8 | 51 |
| 113 revisit survivors | Mixed rank centers | 70 | 87 |
| 62 beam survivors | Mixed rank centers | 37 | 50 |
| 12 cross survivors | Mixed rank centers | 0 | 0 |
| Same | All pairs in the 30,720-signature prefix | 0 | 0 |

All 3,279 initial core rows have ordinary triple nullity zero (1,875)
or one (1,404). Their two-unit bonuses are independently replayed in
`issued` with 625 added premises, work 3,507,765,670. The 70 mixed
claims have bonuses 2, 3, 4 and 5 in counts 13, 44, 11 and 2, respectively.
They replay in `issued-mixed` with 93 added premises, work 2,130,914,028.
These are in-sample selections, including related repairs. Later panels
condition on earlier exclusions and other agents' menus.

The expanded pass collapses equivalent partitions across 43,056 supports
into 37,208 signatures, retaining the original supports for pricing.
To stay within the shared thermal budget I stopped the dense table at a
completed prefix of 30,720 signatures. This prefix contains 471,843,840
unordered pairs, 130,229,158 with positive rank, and 264 previous claims
can charge one additional unit. Packed incidence elimination checked the
recomputed ranks for the retained prior edges. The partial scan uses the
first 26,624 signatures, the mixed scan the first 28,672. For mixed
pricing sample up to 18 partner supports per rank per center, keep unique
core and residual combinations, and test disjoint cores. This covers a
subset of the valid restricted second-arm charges.

Subsequent tests use all 30,720 signatures. On the beam survivors the
sample comprised 1,151,759 arms and produced 37 distinct hit patterns.
On the 12 remaining cross assignments 969,402 sampled arms found no
further exclusions. Repricing all pairs in the same prefix also found
none. This only rules out this particular pair menu for those assignments.
Neither the remaining signatures nor all valid combinations of arms
have been exhausted. Ranking the arms by the diversity of the partner
vertices remaining after deleting a first core could reduce repeated work.

Independent MST and hidden-word enumeration in `repairs_triple_check.py`
tested 262,140 observed subsets on four small products. No bound exceeded
the exact joint cost. Of 15,904 positive charges 3,280 were tight. Paying
overlapping sites only once would overstate 7,072 positive cases. The CLI
tests check duplicate observations, real overlap, restricted second arms,
swapped arm order, v6, invalid charges and resource exhaustion.

## Reproduction

Run at repository root in the existing analysis environment with single
BLAS threads. Use a fresh sibling Q. Menus ending in `core.json`,
`partial.json` or `mixed.json` and the beam and cross frontier menus represent ordered center rows. Carry the
`u` tag explicitly when merging them. `tight.json` and `overlap.json`
represent ordinary triples.

~~~bash
D=../ogi-phylo-results/atg-turns.jvVVmx1v
R=../ogi-phylo-results/atg-repairs.F9LZ0XcE
Q="$R/triples-repeat"
B="$R/release/center/bin/larch3"
mkdir "$Q"
python -B tests/topology_certify/center_cli.py "$B"
python -B docs/atg/repairs_triple_test.py
python -B docs/atg/repairs_triple_check.py
for k in rank cycle expand; do
  f=docs/atg/repairs_triple_$k.cpp
  if [ "$k" = rank ]; then f=docs/atg/turns_triple_rank.cpp; fi
  g++ -std=c++20 -O3 -march=native -fPIC -shared "$f" -o "$Q/$k.so"
done
python -B docs/atg/repairs_triple_data.py "$D" "$Q/base"
python -B docs/atg/repairs_triple_data.py "$D" "$Q/pair" --bank "$R/branch/pair" --points "$R/branch/initial.point" "$R"/branch/pair*.points
python -B docs/atg/repairs_triple_scan.py "$Q/base" "$Q/rank.so" "$Q/tight"
python -B docs/atg/repairs_triple_scan.py "$Q/base" "$Q/rank.so" "$Q/overlap" --mode overlap --pool 50000
for k in base pair; do
  python -B docs/atg/repairs_triple_core.py "$Q/$k" "$Q/cycle.so" "$Q/rank.so" "$Q/$k-core"
done
python -B docs/atg/repairs_triple_expand.py "$Q/pair" "$Q/expand.so" "$Q/pair.bin" --check "$Q/rank.so"
python -B docs/atg/repairs_triple_frontier.py "$Q/pair" "$Q/pair.bin" "$Q/cycle.so" "$Q/partial" "$R/branch/alt.point" "$R"/branch/second*.points --prefix 26624
python -B docs/atg/repairs_triple_frontier.py "$Q/pair" "$Q/pair.bin" "$Q/cycle.so" "$Q/mixed" "$R"/branch/revisit*.points --prefix 28672 --arms 18 --mixed
python -B docs/atg/repairs_triple_frontier.py "$Q/pair" "$Q/pair.bin" "$Q/cycle.so" "$Q/beam" "$R/branch/beam.points" --prefix 30720 --arms 23 --seed 1731 --mixed
python -B docs/atg/repairs_triple_frontier.py "$Q/pair" "$Q/pair.bin" "$Q/cycle.so" "$Q/cross" "$R/branch/cross.points" --prefix 30720 --arms 48 --seed 1801 --mixed
python -B docs/atg/repairs_triple_frontier.py "$Q/pair" "$Q/pair.bin" "$Q/cycle.so" "$Q/direct" "$R/branch/cross.points" --prefix 30720 --arms 0
python -B docs/atg/repairs_triple_replay.py "$D/triples/pass3" "$B" "$Q/base-core.json" "$Q/issued"
python -B docs/atg/repairs_triple_replay.py "$D/triples/pass3" "$B" "$Q/mixed.json" "$Q/issued-mixed"
~~~
