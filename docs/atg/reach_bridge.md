# d7 closes at 4,247 with one recovered six-site projection

The last register had a verified floor of 4,217 and a verified tree of
4,247. The new receipt reaches **4,247**, proving global optimality. The proof
source itself scores 4,291. The upper endpoint comes from the independently
verified 4,247 tree on identical observations. Both use a fixed reference
and freely reassigned internal states.

## What closed the last point

The near-final nine-site receipt reached 4,246. Further all-terminal
pricing at width 13, 578 targeted pair and triple proposals, 42 additional
all-terminal proposals and two parity cuts exposed a 4,246 integer point
satisfying all 21,203 retained rows. The targeted proposals included
guard splits taken from compatible zero-price columns, reducing them
while preserving mixed cells of an underpriced target character.

This point disagreed with the old tree's excess at only five sites.
It added one each at identical sites 14 and 17 and removed one each
at 4975, 6392 and 8684. We checked it against 24,364 archived proposals
from the four-, six-, nine- and thirteen-site discovery runs. The pools
contained 5,646, 9,302, 6,348 and 3,068 proposals respectively. **Exactly
one discarded row** ruled it out, at zero-based index 5,967 in the
six-site pool. Its one-based sites were 3760, 5834, 6392, 7046, 10955
and 11660. The 105 tips and reference yielded 19 distinct genotypes
on these sites. Their compulsory single-site floors summed to seven,
leaving a joint debit of 19 − 1 − 7 = 11. The assignment paid ten.
This is the sole violation in the final 21,204-row bank.
Restoring this row and refitting gave the exact clipped packing
21230083386061/5000000000, strictly above 4,246. Integer rounding
and independent public replay gave 4,247.

The final proof is `bridge/done/d7/proof.txt` with SHA-256
`5ca88785a9331a1c449fd7f6edfe3717ce98be2170b88337e02ae8f7645ba22e`.
Run the following checks after setting Q as below. The intermediate
bank in `bridge/win/d7` is the input to the final one-row refit.

~~~sh
python -B docs/atg/reach_bridge_check.py "$Q"
python -B docs/atg/reach_bridge_issue.py "$Q" replay-done "$Q/bridge/done/proposal.json" --bank win/d7
cmp "$Q/bridge/done/d7/proof.txt" "$Q/bridge/replay-done/d7/proof.txt"
~~~

## Native small panels

`joint --widen-counter` now accepts `--separate-projections PASSES LIMIT`
after any `--modular` option and before `--converge --points FILE`. Request
1 through 16 passes and 1 through 4,096 proposals per pass with
`--bank-out FILE`. These passes run independently of the ordinary
widening count, including with zero ordinary rounds. On the first and
alternating passes a surviving full POINTS2 assignment is preferred when
available. Otherwise pricing uses the current numerical LP assignment.
When both options are given, modular and projected proposals see the same
prices. Cuts are appended first. New primitive rows move the cut ordinals
in the current and best selections. New rows are rebuilt from scratch and
all current points are rechecked before refitting.

`src/topology_certify_bridge.cpp` uses charged storage for packed DNA
columns. The pair scan maximizes bipartite cycle rank on at most eight
observations including the reference. The three-site scan uses conflicts
between reference-polarized binary splits, including individual alternates
on multistate sites. It selects a strictly positive supporting normal
from the [35 binary cube facets](resume_bridge.md), including permutations
of (2,1,1). A four-site proposal requires four guard patterns each seen
in both target states. The bounded search tries up to 32 neighboring
splits per target with a rotating start. It retains a highest deficit
for each incident site and family, sorts, deduplicates and truncates.
The report counts proposed rows by family before merging. Weighted
triples form a subset of triples. The verified bank uses real named
tip ranks for every row. No estimated debit enters proof arithmetic.
The C++ test covers all 128 polarized cube masks, a complete 2 × 4
multistate pair, a four-site obstruction, malformed columns and limits.

On the early d7 expanded bank, eight passes at 192 proposals retained
two pairs and 1,534 triples. The resulting 4,205.25 packing left the old
4,208 receipt intact. On the stronger d7star bank a checked 4,217
integer assignment survived the initial fit. Eight passes of 256
projections and four modular passes of 120 cuts eliminated it. The
resulting 2,048 triples included 948 weighted rows. With 480 additional
cuts, the last native charge reached 421636761255/100000000 in
16,740,281,205 work units. Its rounded bound remained 4,217. The
[previous 4,218 ceiling](resume_bridge.md) applies to that family.

## Why shorter site lists helped

Switch the restriction from tips to sites. Keep all 105 observed tips
and the reference. For a set J of original sites, count the distinct
genotypes D(J). A tree connecting them needs at least D(J) − 1 changes.
Subtract the per-site compulsory floors to obtain the excess debit.
This is the existing kind-0 weighted projection primitive. The d8
all-terminal experiment motivated applying it here.

The discovery driver collapses repeated site patterns to the cheapest
current representative. Starting at each of 867 informative patterns,
greedily add a site by the gain in occupied cells less its compulsory
floor and current numerical price, with seeded tie perturbations. Keep
the best violated prefix. A persistent LP receives these rows and
reprices the columns. The first round also searches against the old
4,218 clipped assignment, which the larger panels can violate.

Allowing up to 32 sites left the enriched LP at 4,216.37 through ten
passes. Width four reached 4,220. Width six reached 4,234 at the saved
step 33. Keeping just its 689 additional active rows, then allowing up
to nine sites, yielded 4,245 2/3 with 659 active additions at step 10.
These trajectories have different supports and seeds. A longer greedy
growth can discard a shorter inequality that combines better with other
rows at the same per-site capacities. A useful next test is to retain
the best prefix in each of several width ranges per anchor.

The intermediate publication uses the nine-site snapshot. Its exact clipped
charge is 42456666663799/10000000000. No modular bonus is claimed.
A subsequent 13-site fit reached 4,246 numerically, and a 24-site
extension stayed there. A parity search on tight primitive rows found
no odd right side after eliminating the positive columns of this
assignment. This does not rule out a different cut or assignment.

## Reproduction

The native experiment lives under `atg-reach.AOhb4FEy/bridge` in the
results repository. The copy of the input bank, premise receipt,
POINTS2 assignment and original source for the strongest native run are
in `d7fromstar`. Use a scratch location for output.

~~~sh
Q=$(realpath ../ogi-phylo-results/atg-reach.AOhb4FEy)
F="$Q/bridge/d7fromstar"
D=$(mktemp -d)
"$Q/proof/install/bin/larch3" joint --widen-counter "$F/source.pb" \
  "$F/prior.txt" "$D/proof.txt" 16 24000 0 160000000000 4294967296 440000 \
  --bank-out "$D/bank.txt" --bank-in "$F/base.txt" --modular 4 120 \
  --separate-projections 8 256 --converge --points "$F/points.txt"
cmp "$F/bank.txt" "$D/bank.txt"
~~~

The all-terminal discovery and refit below use research code and SciPy.
A separate public verifier and Python arithmetic audit check the
publication. The pinned proposal snapshot suffices to reissue it even
if LP support choices change.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
g++ -std=c++20 -O3 -march=native -fPIC -shared docs/atg/reach_records.cpp -o "$D/grow.so"
python -B docs/atg/reach_bridge_grow.py "$Q" "$D/grow.so" "$D/six.json" 6 451 33
python -B docs/atg/reach_bridge_grow.py "$Q" "$D/grow.so" "$D/nine.json" 9 360 10 --warm "$D/six.json"
python -B docs/atg/reach_bridge_issue.py "$Q" replay-almost "$Q/bridge/almost/proposal.json"
cmp "$Q/bridge/almost/d7/proof.txt" "$Q/bridge/replay-almost/d7/proof.txt"
~~~

The intermediate receipt is `bridge/almost/d7/proof.txt` with SHA-256
`abbcf6d72665ff594ddbd6eeed83db3a769aa3c89ef0a7febedc5f0faad91770`.
The original native bank has SHA-256
`67aebcc7d7d037319990491e563d514eeaae969a5868513fd8f87d245693f43e`.
