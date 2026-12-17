# d10 · discovering and refitting projection bundles

**The directly verified d10 lower bound rises by two to 624.** Five steps
remain to the verified tree at 629. The [first direct 624 receipt](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/connect/direct-624/verify.log)
has 142 primitives and zero rounded rows. Its total charge is
1246096337671 / 2000000000. Earlier parity cuts did guide discovery,
including the first improvement to 623.

The [earlier d10 search](foundry_parity.md) verified 622 with an exact
charge of 621.7262259583 and an upper tree of 629 with UA 0. This study
keeps the original source and the same 667 site and 774 occurrence
coordinates. All proof endpoints below use the ordinary v5 verifier.
Discovery is offline. See [the experiment archive](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/connect/)
and the separate branch proof study for integer search.

## What changed

We now evaluate the component metric **while choosing which partial
support to grow**. Waiting until after contact-based selection can discard
the most promising extensions. The [batch helper](bundles_connect_metric.cpp)
measures Hamming distance between connected components of observed projected
words. For three components it also considers the cost of a median joining
a triple of representatives. For larger sets it packs disjoint metric
balls in several orders, charging missing words inside the occupied radii.
The helper uses conservative fallbacks outside the small cases and treats
a disconnected minimum contact cover as a reason to run an exact probe.

Write D for distinct words including the reference, c for the contact
floor and m for the additional metric cost. The estimated excess is
D − 1 + max(c,m) minus the singleton floors. For each partial support
the [growth driver](bundles_connect_grow.py) compares extensions by one
cheapest informative representative per canonical pattern. Its ranking
combines violation against the fractional point and a fixed integer
challenge, plus 0.8 for a connectivity flag and bounded random jitter.
The flag is advisory only. The bounded branch calls the packed solver on
each retained candidate. The broad branch keeps metric estimates and
also probes up to 150 flagged supports per round. Publication recalculates
every paid inequality from source observations.

## Initial fixed-price experiment

The first pool starts at the 251,741-row `join-round` snapshot. Its
score-623 assignment satisfies all rows. Repricing 246,257 existing unit
projections offered 2,017 increases after the sampled checks. None
violated the initial LP or integer assignment. This is a limited scan,
including 1,501 packed checks and 173 local work stops. It suggests
changing the supports.

* [One-site edits](bundles_connect_moves.py) tested 562,652 new supports
  across five batches. Rechecking selected candidates left 1,636 violating
  rows, all against the LP. None excluded the 623 assignment.
* Each growth pass starts from the paid projections and 30 sampled
  projections tight at the integer point. With generator seed 361, the
  first two passes retained 78% and 60% of the sites before regrowth.
  The integer weights were 0.85 and 0.30. The jitter bounds were 0.45
  and 0.70. Each pass checked up to 1,800 promising supports. The first
  kept 1,795 and the second 1,786. **1,108 exclusions** came from the
  second pass. These counts measure a joint intervention.
* Restoring omitted violated rows after each refit gave 621.984601 on
  256,958 rows. Adding 360 parity cuts raised this to 622.024039.
  [The first v5 replay](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/connect/a-623/verify.log)
  verified 623 with the exact charge 3110120191769 / 5000000000.
  It uses 270 primitives, 11 cuts, 1,688,931,381 replay work and
  17,144,695 peak bytes. Search costs are additional.

The [matched refits](bundles_connect_control.py) use exactly the same old
rows and 250 old parity recipes. Each line below changes only the new
constraints. The first two vary the menu. The last three hold the full
5,217-support menu fixed and vary its prices. These measure sensitivity
of the final LP after discovery. A comparison of search policies would
also have to regenerate supports under each rule.

| New supports and pricing | LP | Exclusions of initial 623 point |
|---|---:|---:|
| Edits alone | 621.916594 | 0 |
| First two growth passes alone | 621.825520 | 1108 |
| Both, contact pricing | 621.744899 | 763 |
| Both, contact plus metric | 621.973297 | 1104 |
| Both, packed solver | 621.984601 | 1108 |

The edit pool wins on the LP and loses on integer exclusions. The metric
recovers most of the additional fractional price in this menu. Direct
packed checks add another 0.011305 and four exclusions. The separate
integer and fractional objectives made it worthwhile to retain both
proposal streams.

## Adaptive continuation

Each new assignment is checked against the current rows, then frozen as
a training signal. It can remain useful after becoming infeasible.
[Two independent continuations](bundles_connect_follow.py) refit after
every 1,800-offer batch. F uses fractional prices for growth. H mixes
in the freshly regenerated 623 vector on alternate passes.
[W and Z](bundles_connect_renew.py) also retain broad batches and
occasionally recombine overlapping paid projections. Offsets in each
snapshot are canonical within its own bank. For example, `w4.json` holds
added supports and `w4.npz` holds the corresponding full right sides.
`w4-round.json` identifies rounding ingredients by zero-based row
ordinal. `w4-round.npz` holds the assembled right sides, fractional
assignment, active row ordinals and prices on those ordinals. The
`resume` function reconstructs the signed matrix and checks the right
sides. Use the NPZ values for projections tightened in place.

| Bank | Rows | Numerical LP | Challenge used for the reported exclusion count | Exclusions |
|---|---:|---:|---|---:|
| a-r0 | 257318 | 622.024039 | Foundry join | 1108 |
| f4 | 265628 | 622.504683 | Foundry join | 1701 |
| h4 | 265314 | 622.557079 | a-r0 | 3505 |
| w4 | 308180 | 622.833077 | a-r0 | 22117 |
| z | 319925 | 623.048169 | w0 | 4602 |

W starts from f1 and imports h0 plus six rounds of the fixed-price
generator. Z starts from w4 and imports f4 and h4. Combining the branches
produced a larger gain than any of those individual snapshots. Counts in
different challenge columns are not comparable as success rates.

The [Z reconstruction](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/connect/repeat.log)
refitted the paid support to a native receipt with 125 added projection
claims. It consumed 1,678,361,736 work and 16,957,061 peak bytes in replay,
reproducing the first proof byte for byte. Across the entire Z matrix the
623 assignments from Foundry, a-r0, w0 and w2 miss respectively 10,319,
24,404, 4,602 and 2,290 inequalities. The
[replacement score-624 assignment](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/connect/z-624.point)
passes all 319,925. Its sole positive occurrence is (2,25) in zero-based
order, with value one. It bounds this integer relaxation from above.
It is not a phylogeny.

Two parity batches after each additional regrowth branch also verified
624. W stopped after w7, yielding 6230484865937 / 10000000000 with
532 primitives and 15 cuts. Z stopped after z0, yielding 194744568587 /
312500000 with 490 primitives and 15 cuts. Work limits and temporary
machine throttling affected turnaround. The F trace was stopped during
its seventh round after f5, once W and Z took priority. No claim relies
on that incomplete round.

## Subsequent feedback

Q added the new unit supports of w7, f5 and h5 to z0. This preserved the
610 rounded rows of the shared start. It did not import the later parity
batches of W or Z. The combined LP reached 623.290546 and excluded the Z
assignment via four unit deficits. Two more regrowth rounds raised the LP
to 623.396940 and 623.500000. Two subsequent rounds offered no improvement.
The [full Q1 reconstruction](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/connect/q-check.log)
confirmed all four deficits across 378,213 rows. Eliminating that assignment
does not exclude other 624 assignments.

[The Q replay](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/connect/q-624/verify.log)
accepted 3117499998867 / 5000000000, again giving 624. It uses 139
primitives and one cut with 1,672,856,508 work and 16,960,472 peak bytes.
The stronger margin, smaller support and new integer violations are useful
separate outcomes. Only the exact verifier changes the global bound.

A final exploratory sweep of 360 parity proposals on Q1 reached
623.522513 numerically on 378,573 rows (`cap-r0`). The second optional
sweep was stopped during sustained host throttling. This last exploratory
snapshot received no direct receipt or global credit here.

## Reproduction

The archived helpers and input snapshots come from [the previous d10
study](foundry_parity.md#reproduction). Start in the repository root.
Replay uses only the source and proof in each owner folder.

~~~bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
R=$(realpath ../ogi-phylo-results)
F=$R/atg-foundry.uqqJNBeF
L=$F/release/install/bin/larch3
C=$R/atg-bundles.I7Sm4FPE/connect
(cd "$C" && sha256sum --quiet -c SHA256SUMS)
for owner in a-623 direct-624 w-624 z-624 q-624; do
  (cd "$C/$owner" && "$L" --script-mode submission --script verify.l3)
done
python -B -m unittest discover -s docs/atg -p 'bundles_connect_test.py'
python -B docs/atg/bundles_connect_verify.py "$C" "$R" "$L" z \
  "$F/parity/join-623.point" "$C/"*.point
~~~

Rebuild from the numerical start using a fresh work directory. For the
first two growth passes alone run with seed 361, count 2 and name
`pilot`. The commands below take that identical prefix from the six-pass
trace. The frozen integer points allow the same feedback experiment
without rerunning branch-and-bound. LP basis order, pseudorandom order
and solver versions can affect the search.

~~~bash
W=$(mktemp -d)
g++ -std=c++20 -O3 -march=native -fPIC -shared docs/atg/bundles_connect_metric.cpp -o "$W/metric.so"
bundle_stage() {
  local driver=$1
  shift
  python -B "docs/atg/bundles_connect${driver}.py" "$W" "$R" "$L" "$@"
}
bundle_stage '' survey
bundle_stage _moves
bundle_stage _grow 361 6 grow
python -B - "$W" <<'PY'
import json, sys
from pathlib import Path
w = Path(sys.argv[1])
(w / "pilot.json").write_text(json.dumps(json.loads((w / "grow.json").read_text())[:3581]))
PY
bundle_stage _control
bundle_stage _fit a moves pilot --rounds 1 --publish
bundle_stage _follow a-r0 f --rounds 6 --parity 0
bundle_stage _follow a-r0 h --point "$C/challenge.point" --weight .45 --seed 717 --rounds 6 --parity 0
bundle_stage _renew f1 w h0 +grow --point "$C/challenge.point" --rounds 9 --parity 2 --publish
bundle_stage _renew w4 z f4 h4 --point "$C/w0.point" --rounds 7 --parity 2 --seed 187 --publish
bundle_stage _verify z "$C/z-624.point" --output direct-624
bundle_stage _renew z0 q w7 f5 h5 --point "$C/z-624.point" --rounds 4 --parity 0 --seed 41 --target 625 --publish
bundle_stage _verify q1 "$C/"*.point
bundle_stage _follow q1 cap --rounds 0 --parity 1
~~~
