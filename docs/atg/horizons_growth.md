# Packing mutation edges across terminal classes

**Every fixed-reference d10 tree of score 628 must have E ≥ 5 relative to
the verified 629 anchor.** For site cost vector c and anchor a, let
E = ∑ max(cᵢ − aᵢ, 0). Such a tree would need at least five additional
units at some sites and at least six fewer at others. The verified global
interval remains **628–629**. Higher layers are open.

The [replay](horizons_growth_verify.py) first verifies the native version 6
bound, reconstructs the physical anchor, repeats the full E ≤ 4 enumeration
and checks the [previous path witnesses](reversals_growth.md).
The previous stage left 14 of 58 E4 vectors. The new
[class proofs](horizons_growth_witness.json) reject all 14. They use 87
new constant-path inferences and 14 terminal contradictions, with 2,324
pairwise separations checked from 2,396 individual links. No discovery
graph, fitted prices or optimization history is trusted at this stage.

## What changes when the endpoints are classes

At site j, start with the relation that a terminal pair's entire tree
path is known to have one constant letter. Use the fixed reference as
terminal zero. For any universal unit projection bound attained exactly by
the proposed site costs, equal projected terminal words force constant
paths on every one of those sites. To see this, contract zero projection
edges and identify repeated projected words. If two disconnected occurrences
of one word remained, identification would create a positive-cost cycle.
Taking a spanning tree, attaching the terminals at matching words and
resolving or suppressing vertices would give a cheaper projection. The
other observations can still be assigned at the tips. This contradicts
the universal lower bound. Include tight singleton projections as well.
Take transitive closure separately at each coordinate.

For any pair of paths, suppose a–b is forced constant on a site. Every
path forced constant at a **different letter** of that site avoids a–b.
A chain u to v of such avoiding paths also avoids a–b, even if different
sites justify successive links. The unique u–v path lies inside that chain.

Now fix a target coordinate j and two of its constant-path classes A and B.
The set of changing edges at j between A and B is invariant under choosing
other terminal representatives in those two classes. Indeed, each changing
edge separates the tree into two parts. No established constant class can
straddle that edge. Which changing edges separate the endpoint classes is
therefore independent of the chosen tips.

This allows a different choice of both pairs of representatives for
**each comparison**. Disjoint representatives certify disjoint sets of
changing edges even when the displayed paths share vertices. Two useful
consequences follow for site budget cⱼ.

* **Reject.** A packing of cⱼ + 1 pairs of contrasting classes needs at
  least that many distinct changes.
* **Merge.** Pack cⱼ − 1 contrasting pairs and one pair of distinct
  classes of the same letter. The last path has room for at most one
  change. Leaving and returning to the same letter costs at least two,
  so this path must be constant. Union its endpoint classes.

Apply each merge only after verifying all comparisons under previously
established equalities. Its new facts can justify later merges on the same
site or separations on different sites. The verifier rejects a missing
link, an unsupported representative change or a dependency on a future
step. Repeated demands between the same two contrasting classes cannot
pass a genuine disjointness test on any realizable tree.

## Discovery and checks

The [C++ kernel](horizons_growth.cpp) stores one avoiding relation for
each of 44,253 terminal pairs. It finds example representatives for
class-pair separations. [Clique search](horizons_growth_close.py) tries
sites 543 and 612 first, then 39, 57 and the remaining eligible sites.
For large partitions, [a second search](horizons_growth_seed.py) uses six
nearest contrasting terminals per endpoint to bootstrap the merges.
The [reduction](horizons_growth_reduce.py) traces equality dependencies
backwards and reconstructs explicit avoiding chains. Failure of either
bounded search is inconclusive.

| E4 assignment IDs in previous enumeration | Final site, one-based | Steps per proof |
|---|---:|---|
| 1, 39, 41, 49 | 162 | 1 each |
| 12, 13, 34, 48, 52, 53 | 543 | 12, 11, 18, 15, 15, 7 |
| 18 | 42 | 16 |
| 24 | 372 | 1 |
| 54 | 588 | 1 |
| 57 | 393 | 1 |

The first search excluded 13. Assignment 57 had 298 initial classes at
site 543. Enlarging the search yielded a nine-path contradiction at **393**,
a site unchanged from the anchor. Of 891 discovery steps, only this last
step was needed. Restricting targets to decreased coordinates had missed
it. In contrast, assignments 52 and 53 use new equalities at 612 to help
close 543. The order of deductions matters.

[Tests](horizons_growth_test.py) check 125 labeled five-vertex trees with
all 243 three-state assignments per tree, a cross-site dependency, invalid
proof edits, cached versus uncached partitions and shared hidden-word
propagation. [Mutation replay](horizons_growth_mutate.py) also damages the
actual E4 witnesses one step at a time. All 202 edits were rejected.

## A separate test of shared hidden words

Expand all multi-mutation edges into one-coordinate steps, once on the same
tree. For m observed words, if cost is m − 1 and the observed Hamming-one
graph is connected, every projected vertex word is observed. If the graph
is disconnected and cost is m, exactly one further word must connect all
components. Enumerate these words by intersecting the components' exterior
one-step neighborhoods. Projecting the resulting vertex word sets further
onto the overlap of two supports must give identical sets. At most one word
can be new on that overlap. [The overlap test](horizons_growth_hidden.py)
repeatedly removes choices without a matching choice at the other support,
tracking activation separately for each proposed assignment.

Among the receipt's 1,174 supports meeting either condition on at least
one E4 vector, 416 needed one hidden word. Across 5,470 such instances,
4,217 informative support-pair comparisons removed 4,118 choices on the
first pass and one more on the next. 14,708 of 18,827 remained and every
instance still had a candidate. No qualifying simple count projection
contained 543 or 612. These domain reductions supply a potential filter,
with no contribution to the E4 proof. Pairwise consistency alone does
not establish a common tree.

## Generalization outside E4

[Fixed proof transfer](horizons_growth_transfer.py) recomputes the initial
classes on the receiving vector before replaying a proof unchanged. It
caches partitions by exact activation masks. It reports ordinary unit
projection underpayments separately. The prior 3,576 empirical vectors
are a search sample and give no layer-exhaustiveness guarantee.

| Frozen proof menu | Cumulative hits on 3,576 | Hits on last 128 |
|---|---:|---:|
| Fourteen E4 witnesses | 383 | 3 |
| Also 64 individually generated witnesses on the separate test panel | 1,736 | 112 |

Nineteen matches of the E4 menu first used assignment 57's proof.
The 64 examples used for discovery are included in the 3,576 and disjoint
from the last 128. Of eight ordinary unit-projection underpayments, four
overlap the second menu, for 1,740 distinct exclusions. All 64 individual
proofs replay, including example 24 with such an underpayment. We then spent new search work on each remaining case in three panels.

| Panel | Fixed hits | Additional individually verified witnesses |
|---|---:|---:|
| First 64 primary E5 (411 up, 543 and 612 down) | 31 | 33 |
| Other 15 selected E5 (543 unchanged or increased) | 11 | 4 |
| Last 128 | 112 | 16 |

These are panel-specific measurements. Individual search coverage does
not estimate out-of-sample transfer. The [roster](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/branch/roster.json)
gives the exact indices. An E5 assignment near 57 and the first fresh unrestricted E9 assignment
were rejected at sites 393 and 305 respectively. Those two additional
programs did not increase fixed-menu coverage. See the [transfer
log](../../../ogi-phylo-results/atg-horizons.MyeWrJQf/growth/all.log).

## Reproduce

From the repository root use a C++20 compiler and the project Python
environment. The archive's SHA-256 is
`49d7b36cd7050d81583af560ff6121bbe65c6294874c9a8fdd7117861381ea3d`.
The kit script builds the archive from the previous study and the
checked-in witness. Given the archive, the full proof replay needs only
this repository, its Python dependencies and an installed Larch3 binary.

~~~bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
P=docs/atg
A=$(realpath ../ogi-phylo-results)
R=$A/atg-reversals.kWiz1OWq
H=$A/atg-horizons.MyeWrJQf
out=$(mktemp -d)
bash "$P/horizons_growth_kit.sh" "$R" >"$out/larch3-d10-e5.tar.gz"
tar xzf "$out/larch3-d10-e5.tar.gz" -C "$out"
(cd "$out/d10-e5" && sha256sum --quiet -c SHA256SUMS)
python -B "$P/horizons_growth_verify.py" "$out/d10-e5" "$R/release/final/bin/larch3"
python -B "$P/horizons_growth_test.py"
python -B "$P/horizons_growth_mutate.py" "$out/d10-e5" "$R"
bash "$P/horizons_growth.sh" "$R" "$H" "$out/fresh" transfer
~~~

Omit the last argument to reproduce only E4 discovery, compression and
hidden-word comparisons. The full study replay uses the archived challenger
panels, including snapshots of the first unrestricted search row and the
near-57 assignment. The discovery script checks byte identity of the
regenerated E4 programs. Timing depends strongly on host load.
