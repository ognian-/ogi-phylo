# When the same observed genotype must split two ways

Eleven new projection inequalities exclude **all 60** d10 assignments left by
the previous study. Across four menus, the 78 replayed inequalities also
exclude every assignment in the larger 823-point envelope. The improvement
is much smaller on assignments close to the known tree. Only two of 19
one-transfer alternatives are excluded. None of these panels is a global
proof of 629.

## Coherence inside one genotype

Let A, B and C denote previously checked unconditional unit projection
premises. Let a, b and c denote integer costs above their respective
floors. Charge every site in every support containing it. In the bipartite
incidence graph AB, the vertices are observed genotypes and the edges are
distinct co-observations, including the fixed reference. Write p and q for
the cycle ranks of AB and AC. The pair constraints give

$$
a+b\ge p,\qquad a+c\ge q.
$$

Suppose both are tight and a is one. On an underlying realization, replace
each observed genotype by separate copies for its connected regions that
contain observations. Before identifying equal genotypes, each pair's
intersection graph is a forest. Each repeated observed region consumes at
least one unit of excess above the independent projection floor. This is
the [region argument](repairs_triple.md) from the earlier pair study.

There is an extra consequence of tightness. Let E, V, k be the simple
edge count, vertex count and component count of AB. Before identifying
equal genotypes, E can only be larger, k can only be larger, and V can
increase by at most a+b. Since the lifted graph is acyclic and
E−V+k = a+b, **all three inequalities are equalities**. In particular
the extra copy of A is necessary and every observed AB pair lifts to
exactly one pair of copies. The same holds for AC.

Fix a candidate repeated A genotype x. Among the observations having
A = x, connect two whenever they agree at B or at C. All members of one
connected component must belong to the same copy of x. This equality
relation is where the two projection tests communicate. The verifier
implements it as the connected components of a bipartite B–C graph on
just this fiber of observations.

Splitting x must reduce the cycle rank on each arm. Otherwise the remaining
copy identifications could not account for all the cycles. In particular x
must be in both 2-cores. The B vertices adjacent to x inside the AB core
must occur in at least two of the equality components. If all those edges
were incident to one copy of x, all cycles in the core would remain after
splitting x. The identical necessary condition holds on the C side.
Reject the proposed bound whenever any candidate x passes both tests.
Passing is only a necessary condition for a coherent split.

This works even when the two cores overlap. The first example in
`stitches_triple_test.py` has ordinary triple nullity zero, gives no
disjoint-center bonus, and rules out the single split by equality
propagation.

## Exposing the impossible integer case

One arm must have rank one. Relabel the partners so that p = 1 and
q = r ≥ 1. The native v5/v6 primitive is
`kind=f index=1+r n=N d=D terms=A:B,A:C`, with the actual numerical
rank sum in index, three distinct ordinals and B < C. The ordinal sort
is independent of the order of the ranks. The BANK1 primitive is P11.

* For r = 1, use a + b + c ≥ 2. Under the pair inequalities the only
  cheaper integral vector would be (1, 0, 0).
* For r ≥ 2, use 3a + 2b + 2c ≥ 2(1 + r). At a = 0 the pair inequalities
  already give the claimed bound. For a ≥ 2 they give at least a + 2r.
  This leaves a single cheaper vector (1, 0, r−1), precisely the
  incompatible split case.

Expanding the excesses adds the premise floors with these same
multiplicities. Shared sites must pay the sum of all applicable
coefficients. The native verifier rebuilds the two rank calculations,
the four core memberships and the component tests from source. It meters
the graph and equality operations, checks coefficient and debit arithmetic
and applies the same checks to both paid and unpriced rows.

## Experiments

The initial scan used 52,353 operands from the earlier cross bank.
For a surviving assignment, look for a center one unit above its floor,
with neighbors on which both pair bounds are tight. Intersect the core
labels and propagate equalities over the candidate arms. Minimize each
failed test by deleting neighbors. Every submitted obstruction had just
two remaining arms. A second discovery pass sampled previously unpaired
partners using the [archived compressed pair table](repairs_triple.md).
All emitted recipes were recomputed by Python and replayed natively.

| Panel | Assignments | First 44 | Hold 22 | Table 1 | Still 11 | Union |
|---|---:|---:|---:|---:|---:|---:|
| Previous last | 60 | 56 | 0 | 0 | 60 | 60 |
| Extent | 823 | 532 | 28 | 0 | 765 | 823 |
| Hold | 223 | 0 | 12 | 0 | 223 | 223 |
| Still | 161 | 0 | 0 | 2 | 141 | 143 |
| One transfer | 19 | 0 | 0 | 2 | 0 | 2 |
| Left | 31 | 0 | 0 | 0 | 0 | 0 |

The point files come from the branch study. Panels overlap, and later
panels condition on other constraints. The last pooled row count is the
number of candidates submitted across the four menus. Hits are exact
integer comparisons, mostly in-sample, with no inference about uniform
coverage of other topologies. Distant, nearest629 and fixed each survive.
The nearest629 assignment resisted another 5,765,119 sampled comparisons
using up to 26 eligible neighbors per arm category. The first six
left-panel points also survived a separate bounded scan. This speaks to
which partner sets to expand next. On the separate six-member edge
panel, one more row from 16,255,075 sampled combinations excluded two
members. The branch study independently excluded all six using its
other menus. A separate attempt at a complete join of existing
neighbors with new partners was stopped before yielding a result and
receives no credit.

| Native unpriced replay | Added ingredients | Rows | Work | Peak bytes |
|---|---:|---:|---:|---:|
| issued | 34 | 44 | 2,136,544,584 | 17,108,352 |
| issued-hold | 16 | 22 | 2,002,586,518 | 17,065,112 |
| issued-later | 22 | 12 | 2,005,045,678 | 17,081,277 |
| issued-edge | 3 | 1 | 1,945,474,045 | 17,032,391 |

These replays use a frozen 627 payment to isolate row validity, retaining
the earlier 628 certificate separately. `stitches_triple_check.py`
enumerates 200,700 observation sets over four products, minimizing
weighted network costs over possible hidden vertices. No positive
charge exceeded that exact optimum. Of 40,899 positive charges, 19,300
were tight, 14,860 used the weighted rule, and 33,395 had no earlier
disjoint-core bonus. The native CLI tests include repeated observations,
a feasible shared split, both coefficient cases, rank sums up to four,
malformed claims, a v6 leaf, and exact work exhaustion.

## Reproduction

Run at repository root in the analysis environment with single BLAS
threads. Use a fresh sibling of the recorded `triples` directory as Q.

~~~bash
D=../ogi-phylo-results/atg-turns.jvVVmx1v
R=../ogi-phylo-results/atg-repairs.F9LZ0XcE
S=../ogi-phylo-results/atg-stitches.OhN7cZKH
Q="$S/triples-repeat"
B="$S/release/rules/bin/larch3"
mkdir "$Q"
python -B tests/topology_certify/fiber_cli.py "$B"
python -B docs/atg/stitches_triple_test.py
python -B docs/atg/stitches_triple_check.py
g++ -std=c++20 -O3 -march=native -fPIC -shared docs/atg/repairs_triple_cycle.cpp -o "$Q/cycle.so"
g++ -std=c++20 -O3 -march=native -fPIC -shared docs/atg/stitches_triple_table.cpp -o "$Q/table.so"
python -B docs/atg/stitches_triple_data.py "$R/branch/cross" "$Q/base" "$R/branch/last.points"
python -B docs/atg/stitches_triple_fan.py "$Q/base" "$Q/cycle.so" "$Q/fan" "$R/branch/last.points" "$S/branch/distant.point" "$S"/branch/grow*.points
python -B docs/atg/stitches_triple_fiber.py "$Q/base" "$Q/fan.npz" "$Q/fiber.json"
python -B docs/atg/stitches_triple_label.py "$Q/base" "$Q/fiber.json" "$Q/first.json"
python -B docs/atg/stitches_triple_fan.py "$Q/base" "$Q/cycle.so" "$Q/hold" "$S"/branch/hold*.points
python -B docs/atg/stitches_triple_fiber.py "$Q/base" "$Q/hold.npz" "$Q/hold-compact.json"
python -B docs/atg/stitches_triple_label.py "$Q/base" "$Q/hold-compact.json" "$Q/hold.json"
python -B docs/atg/stitches_triple_table.py "$R/triples/pair" "$R/triples/pair.bin" "$Q/table.so" "$Q/table.json" "$S/branch/nearest629.point" "$S/branch/one.points" "$S"/branch/hold*.points
python -B docs/atg/stitches_triple_table.py "$R/triples/pair" "$R/triples/pair.bin" "$Q/table.so" "$Q/still.json" "$S"/branch/still*.points "$S/branch/one.points" --count 20 --arms 12 --limit 80 --budget 1800000 --seed 42091
python -B docs/atg/stitches_triple_table.py "$R/triples/pair" "$R/triples/pair.bin" "$Q/table.so" "$Q/wide.json" "$S/branch/nearest629.point" --count 1 --arms 26 --budget 9500000 --seed 8443
python -B docs/atg/stitches_triple_table.py "$R/triples/pair" "$R/triples/pair.bin" "$Q/table.so" "$Q/left.json" "$S/branch/left.points" --count 6 --arms 16 --limit 160 --budget 2400000 --seed 547
python -B docs/atg/stitches_triple_table.py "$R/triples/pair" "$R/triples/pair.bin" "$Q/table.so" "$Q/edge.json" "$S/branch/edge.points" --count 6 --arms 25 --limit 40 --budget 4000000 --seed 138053
python -B docs/atg/stitches_triple_grade.py "$S" "$Q"
python -B -c 'import json,sys,pathlib as p; q=p.Path(sys.argv[1]); (q/"later.json").write_text(json.dumps(json.loads((q/"table.json").read_text())+json.loads((q/"still.json").read_text())))' "$Q"
python -B docs/atg/stitches_triple_receipt.py "$D/triples/pass3" "$B" "$Q/first.json" "$Q/issued"
python -B docs/atg/stitches_triple_receipt.py "$D/triples/pass3" "$B" "$Q/hold.json" "$Q/issued-hold"
python -B docs/atg/stitches_triple_receipt.py "$D/triples/pass3" "$B" "$Q/later.json" "$Q/issued-later"
python -B docs/atg/stitches_triple_receipt.py "$D/triples/pass3" "$B" "$Q/edge.json" "$Q/issued-edge"
~~~
