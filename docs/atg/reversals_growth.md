# Verifiable alternatives on d10

**Every possible tree of cost 628 needs at least four units of positive
site-cost change from the 629 anchor.** Our independent path check on the
three E3 assignments agrees with the [path verifier](reversals_dual_verify.py).
On the exhaustive 58-vector E4 list from the [new linear receipt](reversals_branch.py),
adaptive path packs exclude 44 vectors. The 14 remaining vectors have no
established realizing topology. This result leaves the global interval at
628–629. Larger distances remain possible.

## A disjunction with no single separating price

[Earlier work](futures_growth.md) exposed local site caps that cannot arise
from a single spanning tree even though they are convex averages of feasible
local profiles. The new [generator](reversals_growth.py) accepts support
and cost hints. The standalone [checker](reversals_growth_check.py) never
reads the fitted LP, generator, previous mixing witnesses or support prices.
It uses the independent protobuf reader in the test tree to recover the
reference and all terminal sequences. A SHA-256 digest binds the complete
source. Site numbers in the files and in the following formula are zero-based.

Fix a support P. Let m be its number of distinct observed words including
the reference, and c the absolute site cost vector. Expand every multiple
change into one-coordinate steps, project to P and contract the zero steps.
Identifying equal words produces a connected graph of at most the original
projected cost in edges. With a disconnected one-change graph on observed
words alone, this requires at least one hidden word and thus at least m
steps. At exactly m steps there is one hidden word and the resulting graph
is a tree. The hidden word must be a one-coordinate neighbor of at least
one member of **every** observed component.

The checker establishes disconnection from the observations and intersects
all component neighborhoods over the full four-letter alphabet. It requires
an exact partition of the resulting hidden-word set. For each case, Prim's
algorithm recomputes the minimum weighted cost over every complete
one-coordinate graph in that case, permitting zero-cost edge colors.
The generator uses the different method of counting connected components
after deleting nested color sets. The verified statement is the following
disjunction for each of the six supports.

* The cost on P is at least m+1.
* The cost on P is m and c[359] + c[624] ≥ 6.
* The cost on P is m and c[359] + 2 c[497] + c[624] ≥ 16.

All six supports have six possible hidden words, three assigned to each
weighted alternative. The two local profiles have the same caps (1,5,4)
on the three indicated sites. Neither charge is paid and there is no slack.
The 12 original support and cap combinations reduce to six unique
[certificates](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/growth/cases.json).
They exclude exactly the 18 predicted assignments on the earlier 309-vector
E4 panel. On the enlarged 124-vector E4 list, 106 survive. The later
58-vector linear roster already misses all these exclusions. Counting the 18
again would overstate the improvement.

The checker rejects incorrect bounds, altered or duplicated cases, omitted
words, charges outside the support, altered source dependencies and malformed
fields. Tests compare neighborhood intersection against direct trial of all
DNA words for every disconnected two- and three-word subset on two sites.
A separate control checks the repeated-coordinate charge and the slack case.

## Why a path witness can be checked

Consider any independently certified positive unit projection bound attained
by a proposed cost vector. In a tree realizing that vector, two occurrences
of one projected word are connected by a constant path on those sites.
Otherwise, contracting zero steps and identifying equal projected words
creates a cycle with positive cost. A spanning tree deletes at least one
paid edge. This smaller projected tree retains every observed word.
Attach duplicate tips to their representative by zero projection cost
edges, keep the reference as the fixed starting terminal, and assign the
other observed coordinates independently at the tips. Resolving multifurcations
with copies or suppressing degree-two vertices cannot increase projection
cost. That gives a full tree contradicting the lower bound. This argument
requires a universal site projection premise. Equality on an arbitrary
restricted grammar would not suffice.

For a fixed site, take the transitive closure of those terminal equalities
over all applicable tight supports containing the site. Connected constant
paths meeting at a terminal stay constant under concatenation. For a test
path between terminals a and b, find all sites on which it is forced
constant. At such a site, every class of a different observed color spans
paths avoiding the entire a–b path. Combine these avoiding classes across
sites by transitive closure. If u and v are joined, their unique u–v path
avoids a–b. This test is valid in either orientation. It does not infer a
change from a missing equality. If a family of pairwise disjoint paths each
connects different states at one target site, that site must pay at least as
many changes as there are paths.

We implemented this argument separately in [C++](reversals_growth_paths.cpp).
The E3 replay uses only 4,524 distinct unit projection bounds from the
previous verified receipts and singleton floors. Each of the three nominated
sets has 12 paths with different endpoint states at site 543 (one-based).
All 66 pairwise checks succeed for each corresponding assignment, contradicting
the proposed cap of 11. No recursive alternation of inferred disjointness
is necessary. With only projection rows whose certified cost equals the
observed word count minus one, the same witnesses miss 19, 12 and 15 pair
checks respectively. Allowing one more step still misses 17, 10 and 12.
The stronger projection premises matter.

## Transfer beyond the three fixed packs

The table uses the 58 assignments surviving the issued linear receipt.
Results depend on the indicated search budget. Every successful packing is
rechecked independently of discovery using the new receipt alone.

| Path menu | Cumulative assignments excluded |
|---|---:|
| Test each of the three prior sets intact | 21 |
| Recombine their 36 paths by clique search | 30 |
| Add contrast-preserving substitutions among the four nearest terminals per endpoint | 37 |
| At every decreased site, try each terminal against two nearest contrasting terminals | 39 |
| Repeat on the remainder with six nearest contrasts | 44 |

Distances count distinct observed sequence mismatches. Endpoint ties use
terminal order with the reference first. The 284-path menu after substitution
includes the original paths. The two-site extension beyond its 37 exclusions
uses sites 162 and 305. The final five exclusions use site 543. A standalone
recheck of all three E3 and 44 E4 witnesses appears in
[post.json](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/growth/post.json).
The exact layer claim depends on verifying the issued bound and its complete
enumeration before checking paths. The larger discovery files alone do not
establish layer exhaustiveness.

Search exhaustion differs from impossibility. For example, 9 of 58
four-neighbor searches reached the node budget. Adding nine nearby endpoint
substitutions without changing the target found no further witness on the
21-vector remainder. Screening 54,810 additional word-count or disconnected
supports against that target found none on the 19-vector intermediate
remainder. The final 14 were also tested at sites 543 and 612 using nearest
contrast paths and deletion of dominated vertices. A path whose open
neighborhood is contained in another's can be replaced in any clique.
Exhaustive four-vertex graph tests validate that reduction.

## Refining the partition in the other direction

The path proof above forces terminals to be together. We also pursued
necessary separations. Delete all changes at a site j from the true tree.
Its terminal partition must refine the one obtained by deleting color j
from any tight one-change support graph containing it. In the one-hidden
case, take the union of possible within-component connections across hidden
completions. This weakens the required separation safely. Intersect the
resulting partitions over all available supports. If the number of blocks
equals c[j]+1, then every block is fixed. Each extra split would require
an additional mutation.

The initial pass used 48,773 supports tight on one or more E3 assignments.
[Source replay](reversals_growth_partition.py) reproduces the initial labels
without using C++ graph state. We then used those refined labels as an
expanded alphabet, re-priced the 155,115 original supports and added greedy
growth on refined labels for two sweeps. Every connected constant component
maps to a refined state. Components without terminals can be assigned a
refined label of their original state. A parsimony optimum has no
terminal-free component of a state absent from the observations, since
relabelling that component to an adjacent state would reduce cost. Transitions
between different refined labels of the same original state are impossible
on a single edge. The incremental audit reconstructs the graphs, checking
each capacity decision via an explicit spanning tree or a violated
edge-deletion bound. The 41 accepted refinements all replayed.

| E3 ID | Initially fixed variable sites | After two sweeps | Sites still ambiguous | Component count still unassigned |
|---:|---:|---:|---:|---:|
| 52 | 254 | 255 | 57 | 148 |
| 223 | 263 | 275 | 37 | 100 |
| 229 | 263 | 264 | 48 | 127 |

These are conditional deductions for assignments subsequently excluded by
the separate path proof. Pair incidence, greedy chordal completion, forced
opposite colors in single-split cycles and four fresh growth passes gave no
additional contradiction here. A second control screened 139,529 tight
contacts by filtering projected edges through exterior sites that spent all
their changes inside the observed word fibers. Allowing one extra change
on connected supports also found no new exclusion. For continuation, try
feeding the forced separations back into the path proof. Two disjoint forced
classes of the same nucleotide suffice to separate paths when the component
budget proves those classes cannot belong to one connected component.

## Reproduction

From the repository root, activate the project Python environment with
NumPy, SciPy and HiGHS. These commands create independent outputs. The
first checker invocation needs only the supplied source and proof,
plus the repository's Python observation reader.

~~~bash
export PATH=/tmp/larch-atg/env/bin:$PATH
A=$(realpath ../ogi-phylo-results)
F=$A/atg-futures.nXwQj86H
N=$A/atg-reversals.kWiz1OWq
python -B docs/atg/reversals_growth_check.py "$F/split/final/source.pb" "$N/growth/cases.json" "$F/branch/d4.points" "$F/branch"/d4.*.points
bash docs/atg/reversals_growth.sh "$F" "$(mktemp -d)" full
bash docs/atg/reversals_growth_paths.sh "$N" "$(mktemp -d)" full
~~~

Omitting `full` skips the supplemental controls. The paths script runs the
independent path checker against the archived enumeration. For full premise
and enumeration verification follow the [branch script](reversals_branch.sh).
The discovery tools and both checks operate offline. No production verifier
extension or all-distance optimum is claimed.
