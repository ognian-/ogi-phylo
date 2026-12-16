# d10 from 610 to 621 through projection contacts and complementary banks

The [ordinary v5 receipt](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/retest-follow/union-extend-621/proof.txt)
raises the [previously verified 610](memory_results.md) to **621**. The unchanged
tree costs **629**, leaving eight points open. [Replay](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/retest-follow/union-extend-621/verify.log)
accepted the exact charge 6,203,466,280,749 / 10,000,000,000 with 149 primitives
and one rounded row. The 126 added ordinary weighted projections are included
among those primitives. The original seed receipt alone proves 604.

This branch used offline selection and standard native verification on the
previous release. It establishes a stronger global bound. Its timing cannot
serve as a native-only or equal-compute policy comparison.

## What changed

| Stage | Fractional value | Verified endpoint |
|---|---:|---:|
| Initial paid bank, numerical LP | 609.08149 | 610 historical |
| Restore old violations, numerical LP | 609.93045 | No new publication |
| Compact and run the shorter native trial | 609.98279 | 610 |
| Wider native trial | 610.10433 | 611 |
| Merge restored and native proposals, numerical LP | 610.13806 | No new publication |
| [Reprice contacts](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/contact/verify.log) | 613.00175 | 614 |
| [First insertion and deletion sweep](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/enrich-616/verify.log) | 615.01417 | 616 |
| [Seven sweeps](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/enrich-618/verify.log) | 617.00658 | 618 |
| [Thirteen sweeps including swaps](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/enrich-619/verify.log) | 618.04959 | 619 |
| [Additional exchanges and network probes](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/network2-620/verify.log) | 619.06568 | 620 |
| [Combine with native connector offers](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/retest-follow/union-extend-621/verify.log) | 620.34663 | 621 |

**Dormant rows.** Merge six historical banks while retaining occurrence
columns and remapping cut ingredients. The first 3,122-row LP violates 24,211
of the merged 99,900 constraints. Refit after adding up to 256 largest positive
residuals, breaking ties in bank order. After twelve batches, 5,939 loaded rows
suffice for numerical agreement at tolerance 10⁻⁶. Only 156 receive positive
price above 10⁻⁹. Keep the original required prefix plus paid rows and all
cut dependencies, giving 2,026 rows. The two native trials start independently
from that reduction. Repeating the merge with those trials gives 117,560 rows.
A separate further native control on the next compact bank also verifies 611.

**Integer controls.** Exact evaluation of two assignments at cost 610, each
feasible in its own historical bank, found 2,293 and 17,307 violations in the
merged archive. Their worst deficits were two and eight. The [first](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/actual-610.point)
and [second](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/compact-610.point)
vectors include all 774 auxiliary coordinates after 667 site coordinates.
The 5,939-row MILP at 610 timed out after 28 seconds. No infeasibility claim
follows. A finite-bank assignment is a challenge to those inequalities and
need not correspond to a tree.

**Missing vertices.** Project the 297 tips and reference onto each of 112,326
stored P5 supports. Of these, 2,564 gain distinct observed words relative to
the stored debit. Independently, 25,147 supports have disconnected unit-distance
graphs. A connected tree with D distinct observed words must pay at least
D − 1 changes. After decomposing changes into unit steps, each additional
distinct unobserved word raises that floor by one. Every separated component
needs an adjacent new word.

The [advisory census](active_parity.cpp) enumerates multiple-component contact
masks through pairs at Hamming distance two. The two possible intermediates
suffice since an unseen word adjacent to different components witnesses such a
pair. Singleton masks complete a small minimum-cover DP through 16 components.
For two components, nearest separation minus one is a stronger direct debit.
Above 16 we conservatively add one. Coordinates cost their singleton floors
plus their current site excesses. The LP reuses older cut right sides, then
recomputes every selected cut from its updated ingredients on publication.

**Changing the supports.** Take projections with positive LP price. Propose
all single deletions and each legal insertion of the cheapest named copy of
each nonconstant column pattern. If fewer than 20 new violations appear, also
try single swaps. Reprice the actual joint projection, including the contact
cover. Preserve every violated row above 10⁻⁶ for future scans, exposing at
most 256 per LP update. The first pass finds 1,179 violations among 31,382
offers. The first 13 passes add 5,383 rows and the first 15 add 6,556.
The longer exploratory branch reached 618.60933 after 20 passes and was
stopped there.

**Closing a local network gap.** Touching each component is necessary.
All selected contacts must also form a connected network with the terminals.
The [packed helper](active_parity_network.cpp) tries the existing native metric
floor and decision procedure on sorted unique words. It advances the floor
only after completed exclusions. It starts with paid rows, then scans at most
700 unseen rows at a time with slack under 0.9, prioritizing lower slack.
Only supports with at least three components and an estimated connector
debit of at most ten are probed. A first pass series with two million work
units per probe starts from sweep 13. A second with six million units
transfers its improved debits to sweep 15. The second series crosses 619
at iteration 27, counting from zero. The [verification plan](../../src/topology_certify_weighted_plan.cpp)
rebuilds observations from the original source for every purchased projection.
Packed helper labels, LP prices and probe caps supply no authority to that check.

## What still admits a cost of 620?

[The exact challenger](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/floor-620.point)
has 245 site excess above the singleton charge of 375. It satisfies all
**124,116** inequalities in this branch's final network snapshot, including
all 3,365 cuts. An unrestricted eight-second feasibility attempt at each of
620, 621, 624 and 629 timed out on the 1,463 loaded rows. Keeping each
coordinate between the floor and ceiling of its final LP value leaves only
91 free coordinates. This smaller search yielded a feasible vector on its
first attempt. Exact signed integer rescans checked the entire archive and
the smaller bank used for publication.

[The checker](active_parity_survivor.py) reconstructs all 774 auxiliary
columns in structural block order and first tip occurrence order with the
reference last. It independently rebuilds each of the 189 signed bridge
constraints and 373 incidence constraints. A single occurrence entry is one,
at zero-based block 2, representative rank 4. All others are zero. Every
cut coefficient and original right side is rebuilt from its cleared primitive
ingredients, rounding even negative coefficients upward. Replacing the
right sides by their improved projection debits strengthens 1,633 cuts.
The same assignment satisfies every strengthened inequality.

This determines the integer minimum of this particular finite relaxation.
The receipt supplies a 620 lower bound from a subset of its rows, and the
assignment supplies a matching feasible point. It gives no tree at 620.
Any new certificate reaching 621 must use additional information beyond
valid consequences of this fixed integer system.

**Price the survivor.** Single insertions and deletions at this point found
one violated row among 24,737 candidates. Including swaps found 172 among
526,369, each with a one-unit deficit. Taking the union with all fractional
LP violations retained 19,031 new rows. Refitting moved the numerical charge
to 619.21167. A first integer assignment missed 310 rows. Restoring 256 and
solving again gave [another assignment](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/retest-follow/follow-0-620.point)
at 620 satisfying all 143,147 rows. The next 587,477 candidates violated
the LP vector in 2,499 cases, yet none excluded the new integer assignment.
The last 595,830 offers produced 57 further LP violations and again no
integer exclusion. The [continued scan](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/retest-follow/log)
ended at 619.23575. The [replacement vector](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/retest-follow/follow-2-620.point)
differs from the first at 12 sites. Its sole positive occurrence moves
from (2, 4) to (2, 25). It [passes all 145,703 rows](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/retest-follow/check.log),
including the strengthened cuts. A valid 621 proof needs a way to
exclude that assignment as well. This
distinction is useful for steering. Near-zero LP slack on a candidate does
not measure how many distinct integer assignments its improvement removes.

## How another bank excludes both assignments

The [native continuation](../../../ogi-phylo-results/atg-active.yHXtlBEJ/connect/extend/stdout)
found projections outside the offline pool as well as stronger metric floors
on shared projections. [Cross-checking](active_challenge.py) found violations
on both 620 assignments, [1,369 on the first and 1,661 on the replacement](../../../ogi-phylo-results/atg-active.yHXtlBEJ/connect/challenges.json).
This made a joint refit worthwhile even though the
native continuation alone charged less than the offline branch.

[Combining the banks](active_parity_union.py) kept the full 145,703-row
offline relaxation and imported the 19,153 P6 offers from the native
`extend` run. It raised 2,526 existing debits and added 9,140 previously
absent supports. The refit reached 620.34663, yielding the **621** proof.
Only purchased projections were transferred to ordinary weighted rows.
Neither earlier 620 vector is feasible in this enlarged relaxation.

The subsequent native `finish` run added another 349 supports, taking
the [numerical charge](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/union.log)
to 620.39872. Five adjacent-box integer attempts all missed constraints.
The first trial at 621 missed 46. This does not exclude other 621 vectors.
A separate metric probe of 55,000 low-slack supports and 24 limited network
probe batches yielded no stronger rows. Single insertions and deletions
added 29 violations over two passes and raised the LP to 620.54009.
A [final swap sweep](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/fullunion.log)
found 87 violations among 603,506 offers and reached 620.67023. None of
these follow-ups established 622.

## Reproduction

Run from the repository root with the archived result directories available.
The study used NumPy 2.5.5 and SciPy 1.18.1 with a single HiGHS thread.
LP basis changes may alter the discovery trace. A fresh replay of the archived
proof needs only the matching executable, source and proof.

```bash
R=$(realpath ../ogi-phylo-results)
M=$R/atg-memory.Vqv2L2c4
L=$M/release/install/bin/larch3
P=$R/atg-active.yHXtlBEJ/parity
(cd "$P/retest-follow/union-extend-621" && "$L" --script-mode submission --script verify.l3)
```

For rediscovery set B to an existing public Ninja build of Larch3, containing
liblarch3_core.a. The helper uses the matching compile flags. All outputs go
to a fresh directory W.

```bash
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
W=$(mktemp -d)
B=/tmp/larch-ab/public
g++ -O3 -march=native -std=c++20 -shared -fPIC docs/atg/active_parity.cpp -o "$W/contacts.so"
flags=$(ninja -C "$B" -t commands | awk '/-c .*topology_certify_block_count.cpp$/ && !c {sub(/ -MD.*/,"");print;c=1}')
$flags -Isrc docs/atg/active_parity_network.cpp -o "$W/network" -Wl,--gc-sections -nodefaultlibs \
  "$B"/liblarch3_core.a "$B"/libogi/common/libogi_{io,memory}.a -lgcc -lc
python -B docs/atg/active_parity_test.py
for stage in compact challenge trials merge stir; do
  python -B docs/atg/active_parity.py "$W" "$R" "$L" "$stage" || exit 1
done
for stage in lift expand network network2 challenge; do
  python -B docs/atg/active_parity_project.py "$W" "$R" "$L" "$stage" || exit 1
done
for stage in find price extend final; do
  python -B docs/atg/active_parity_survivor.py "$W" "$R" "$L" "$stage" || exit 1
done
C=$R/atg-active.yHXtlBEJ/connect
python -B docs/atg/active_parity_union.py "$W" "$R" "$L" "$C/extend" "$C/finish"
for step in metric network insert swap; do
  python -B docs/atg/active_parity_union.py "$W" "$R" "$L" --refine "$step" || exit 1
done
```

The intermediate bank next to each offline receipt uses the **augmented**
weighted-row index. Use the paired source and proof for verification.
The SHA-256 of the 620 proof is
`b689d6c1d4235e31d9849d93a34273ec6533d10353f23788a9c07fe5b6518176`.
The SHA-256 of the 621 proof is
`b95f1a52e5c58f558a713df8866113b94c2d749ad0b2525632b489239e0c9025`.
