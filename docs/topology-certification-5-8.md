# Reviewing the four certification improvements

All four run inside the native producer. The focused regression suite needs
the production build with `BUILD_TESTING=ON`. The [command guide](../README.production.md#projected-bounds-and-integer-proofs)
shows how to nominate projected blocks.

~~~sh
ctest --test-dir build --output-on-failure \
  -R 'TopologyCertify_(three_site|dicut|joint_conflicts|complement_search)|Production_(kernel_branch|certificate)'
~~~

## 5 · Integer fixing

Let `K` be the score being excluded. In a one-point lift this is the current
lower bound. It can be far below the incumbent minus one. For a checked
root packing with objective `N / D`, use the exact remainder `D K − N`.
For an internal node, charge each signed residual at its minimizing box
endpoint first. A positive residual limits how far a variable can move up
from its lower endpoint. A negative residual limits movement down from
its upper endpoint. A selected integer row with slack price exceeding the
remainder must be tight.

[Propagation](../src/topology_certify_fixing.cpp) starts with all rows and
revisits incident rows after each bound change. For `a·z ≥ b` the distance
from a maximizing endpoint is at most `floor((max(a·z) − b) / |a_j|)`.
The reverse direction is available only for a forced equality. A backward
pass extracts a short explanation for an excluded box or a bound that cuts
off the fitted point. Longer searches can sample internal nodes and skip
expensive explanations.

[Branching](../src/topology_certify_branch.cpp) checks each discarded
child with the existing integer box test. A forward row uses a single
payment worth `budget + 1` in the common checkpoint scale. For a reverse
implication the producer removes that row's payment from the dual. This
adds the row's priced excess to the residual expression on the excluded
side. Rounding and the simplex basis can only suggest payments. Every
accepted exclusion is rechecked in its actual child box and serialized
as an ordinary version 6 leaf.

A shorter proof can remove the last leaf that used a pair or triple.
When saving a compact branch checkpoint, the writer keeps the tested
interactions' projections in the weighted catalog for the next pricing
pass. Each projection goes through ordinary weighted replay. Keeping it
in the catalog adds no payment to the bound.

A forced binary split is conditional on `K`. If a surviving integer
assignment sets both sides of an incompatible pair to zero, the
[separator](../src/topology_certify_conflicts.cpp) can add a four-tip
witness to the next fit. That inequality holds at every score. No
conditional split constrains the unrestricted tree search.

## 6 · Sparse directed cuts

The [producer](../src/topology_certify_dicut_search.cpp) starts with the
projected terminals, including the fixed reference. It grows Hamming
balls and retains boundary constraints even on an incomplete product.
On complete products, [contractions, degree reductions and articulation
blocks](../src/topology_certify_dicut_reduce.cpp) can give a smaller
weighted Steiner problem. Its attainable score helps stop the search.
Only a checked dual contributes a lower bound.

Integer partial steps, alternate roots and pruned trees guide discovery.
Small charts can additionally separate directed cuts by flow and fit
nonnegative balance potentials. A version 7 block records increasing
one-based sites, a common denominator, positive cut masses and sorted
support words. Each word stores up to four 64-bit membership masks and
one potential. Position `j` in the zero-based block order uses bits
`2j` and `2j + 1` of the word. The reference is reconstructed.

The [sparse verifier](../src/topology_certify_dicut.cpp) checks every
arc entering a cut member or leaving a positive potential. For `u → v`
the sum of entering cut weights plus `π(u)` must fit in `D + π(v)`.
All other arcs satisfy this automatically. When `observed=1`, map each
unobserved letter at a position to the reference letter. This fixes all
terminals and sends each original edge to a checked edge or a point.
Pulling the dual back along this map covers the full DNA product.

Orient a minimal tree away from the reference. Each cut excludes the
reference and contains a terminal, so the tree enters it. Each nonterminal
has at least one child and one incoming edge. Summing the arc inequalities
therefore proves `ceil(sum(masses) / D)`. Blocks have disjoint sites and
replace just their own single-site credits. The receipt keeps the prior
cutoff target for replay and must strictly improve it.

## 7 · Joint incompatibility

[Discovery](../src/topology_certify_joint_conflicts.cpp) looks for small
sums of fitted **primal** site excesses. The reduced costs used in issue 5
answer a different question. An elimination search on the colored
partition intersection graph checks whether fill edges can avoid joining
two states of the same character. Triples may include one binary site.
Four-character proposals must also pass every proper triple check.

The producer tries to reduce the offending observations to four through
seven named tips plus the fixed reference. Only a positive minimum excess
over all shared shapes becomes a conventional `kind=q` row. Search limits
on large menus and on witness size can miss rows. An empty search cannot
establish compatibility. [Tests](../tests/topology_certify/joint_conflicts.cpp)
include the four three-character examples, the four-state Fitch–Meacham
example and all 2,300 triples of distinct informative partitions on five
observations.

## 8 · Three-site connectivity

For three DNA sites, representatives of different unit-distance components
have distinct projections onto **any** two positions. This caps their
number at 16. The [linear calculation](../src/topology_certify_block_count.cpp)
therefore runs for every triple. Twelve letter masks join unit components
into distance-two groups. For `n` words in `r` groups, with `k_i` unit
components in each group, the bound is

~~~text
n − 1 + 2(r − 1) + sum_i floor(k_i / 2)
~~~

Each join between groups costs exactly three. Within a group, contracting
the observed components
leaves at most three useful edges per hidden word. With `h` hidden
words, connectivity requires `k_i + h − 1 ≤ 3h`. The resulting bound
competes with the contact cover. The cover cost and its exactness flag
retain their original meaning, including when replaying older chart or
network evidence.

For all-binary informative sites the producer can partition by connected
components of the four-gamete conflict graph. On mixed alphabets it only
uses disjoint projections. Replay relies on disjointness and independently
prices the remaining sites.
