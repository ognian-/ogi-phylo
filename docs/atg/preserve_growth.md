# d10 projected networks priced across several challengers

**d10 reached 625 by two proof methods.**
A [split certificate on U6](preserve_branch.md) raised the verified
lower bound from 624 to 625. Later growth also yielded a
[direct v5 proof](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/growth/plain-625/verify-release.log)
using **126 primitives and no cuts**. The two results have the same
integer ceiling and count as a single one-unit improvement.
The upper bound remains 629 at UA 0. The four-unit gap is open. The
[U6 split receipt](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/branch/u6/replay.json)
verifies 79 leaves with a minimum exact pre-ceiling bound
62400056650073 / 100000000000. The separate
[U6 direct receipt](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/growth/u-624/verify.log)
has charge 49887733229 / 80000000 and rounds to 624. The proof of the
extra unit on U6 comes from splitting. The direct 625 proof drew
on later generations of projected rows.

## What carried over

We resumed the [previous d10 study](bundles_connect.md) at cap-r0.
This includes Q1 and another 360 rounded rows. The relaxation charges
375 plus the sum of 667 site excesses and has 774 additional coordinates.
The 378,573 inequalities gave 623.522513 before rounding. Six score-624
assignments satisfied them all. These vectors express feasible prices in
a finite relaxation. They do not reconstruct trees.

For a proposed projection, we price a deficit on the LP and separately
on each challenger. We cap each challenger deficit above at one, then
blend their maximum and their weighted mean equally. The mix between
this statistic and the LP deficit varies by pass. A challenger already
excluded by m rows receives weight proportional to 1 / sqrt(1 + m).
Some passes pick one challenger using those weights. All source
assignments are checked at import and may deliberately be stale.

The [frontier](preserve_growth_frontier.py) regrows supports of
positively charged primitive rows. It retains a random 52–90% of a
support, then tries one-site additions from the cheapest informative
representative of each canonical pattern under the mixed prices. At
most 32 sites enter a row. Deficit uses the number of distinct projected
genotypes minus one, plus the stronger of contact and metric corrections,
minus the sum of singleton floors. A disconnected minimum contact cover
gets a 0.8 ranking bonus, and selected flagged supports get a bounded
network probe. Only the resulting valid price enters the bank. Limits
in a probe do not prove an optimal projected network. The
[sparse helper](preserve_growth_metric.cpp) caches only visited cover
subproblems. It is an offline proposal accelerator. Native proof replay
checks every priced primitive used in a certificate.

U6 used one older score-624 assignment from Z, which **already failed
four cap-r0 rows**. This branch used seed 344 and seven passes cycling
challenger weights 0, 0.42, 0.82 and 0.22, with independent jitter.
A separate retrospective evaluation on the six fresh cap-r0 assignments
shows why this was useful. The first two passes excluded none. Pass 2
(zero based) excluded three. Passes 3, 4 and 5 each excluded all six.
Pass 6 excluded none but raised the LP further. In total the 13,059
new projections excluded the six vectors by 2,133, 1,415, 2,104, 1,395,
2,104 and 1,395 rows respectively. See [the cross-check](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/growth/u-profile.log).
Only the exhaustive disjunction establishes that *every* score-624
vector failed. Fifteen verified 625 assignments in the cover study
survive U6, so additional splits on that bank alone cannot get to 626.

## Wider pricing and transfer

The following values describe full restored LPs. Each v5 ceiling was
verified on its own selected primitives and rounded recipes. Row counts
include dormant rows and cuts, which do not all enter a certificate.

| Pool | Rows | Estimated LP | v5 ceiling |
|---|---:|---:|---:|
| cap-r0 | 378,573 | 623.522513 | 624 |
| paid one-edit control | 385,587 | 623.560878 | — |
| U6 | 391,632 | 623.596666 | 624 |
| branchesA4 | 435,278 | 623.619423 | 624 |
| mult2 | 476,723 | 623.669713 | — |
| mult4 | 513,317 | 623.672866 | 624 |
| join | 526,409 | 623.695572 | — |
| soft8 from join | 529,865 | 623.782359 | 624 |
| join3 | 529,140 | 623.827732 | 624 |
| exchange1 from join3 | 545,322 | 623.876489 | 624 |
| target5 | 579,709 | 623.975499 | 624 |
| close5 | 588,832 | 623.977963 | 624 |
| direct | 594,910 | 624.014753 | 625 |
| meta | 597,957 | 624.018311 | 625 |
| thin from meta | 593,350 | 624.005719 | 625 |
| push0 | 599,364 | 624.072040 | 625 |
| lean from push0 | 594,756 | 624.058489 | 625 |
| plain from push0 | 590,421 | 624.058489 | 625 |
| pair0 | 599,916 | 624.087715 | 625 |

The paid control tested 627,806 edits in six batches. A bounded
probe selected up to 2,500 supports per batch. It kept 7,014 projected
rows. The [side probes](preserve_growth_probes.py) then solved both
sides of twelve fractional site splits on this bank. BranchesA used
these 24 LP vectors, their charged supports and an integer assignment.
The [panel driver](preserve_growth_panel.py) also occasionally seeds
large near-tight rows. Mult started on cap-r0 with two distinct integer
assignments and a frozen prefix of 55 LP vectors from the independent
branch search. It imported paid and U6 offers before growing new ones.
This keeps pricing history after those vectors become infeasible.

Join starts from mult2 and imports another 49,686 supports from
branchesA. Four further passes, using an older mult0 score-625
assignment, yielded join3. Its direct receipt uses 134 primitives
and zero rounded cuts. The [exchange variant](preserve_growth_mutate.py)
prices one-site changes on the new support and reaches exact charge
1559691220981 / 2500000000 with the same counts. One fresh join
assignment and six join1 assignments still survived exchange1.
Of 64 checked join assignments at 625, 51 survived the union of
join0–3 and mult3–4. This illustrates the difference between LP gain
and coverage of an integer face. The runs are adaptive paths with
different costs, so the table is descriptive.

[Soft parity](preserve_growth_cuts.py) uses 18 sampled elimination
orders each round. The eligible primitives are paid, tight or have
slack below one. GF(2) elimination cancels coefficients on coordinates
priced above a varying threshold. When the RHS sum is odd, the
predicted violation after rounding by two is half of one minus total
input slack minus the price of all remaining odd coordinates, with
the half applied to the entire difference. The code checks this price
against the full signed rounded inequality. It admits up to 384 cuts
per pass with half of a full batch reserved for the strongest.
Replaying soft8 required 790 primitive inputs and 40 cuts. Its gain
on join largely saturated by the third pass.

## Which growth led to a direct certificate

Two paths arrived just below 624 before ceiling.

* **Target** added the join0–3 and mult3–4 menus to soft5, then used
  22 distinct assignments assembled from four sources at 625. The
  opening pool contained both feasible and stale examples. The largest
  jump came at target3, from 623.859443 to 623.971948. Target4 excluded
  both independent 64-point panels from the
  [transfer study](preserve_cover.md). A fresh 625 assignment from
  branch search still satisfied it.
* **Close** added the two exchange passes to target1 and repeated
  soft parity. Its first three rounds contributed 1,152 cuts, giving
  close2. All six rounds together gave close5.

Importing target2–4 into close2 crossed 624. The direct v5 receipt
uses 367 primitives and ten cuts. Extending both ingredients to the
fifth indexed pass gave meta. Its [v5 receipt](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/growth/meta-625/verify.log)
has charge 249607324343 / 400000000. The exchange rows excluded the
fresh target4 assignment by three rows, but a fresh direct assignment
and a second meta assignment remained feasible.

[Thinning](preserve_growth_thin.py) refit meta with all parity rows
from this study removed. The pre-ceiling LP fell to 623.988741.
Readmitting just one paid cut, at full row index 595871 zero based,
restored a verified 625. Selection maximizes the product of the
original dual multiplier and the current violation among the retained
candidates. This is a fixed-pool ablation. It establishes sufficiency
of one added cut in this setting, with no minimality claim.

A further one-site exchange on meta priced against the direct survivor
kept 1,407 projections, creating push0. This excluded the direct
assignment by two new inequalities. Now removal of **all** rounded
rows, including inherited cuts, left 624.058489. The resulting plain
receipt carries exact charge **3120292446477 / 5000000000**, with 115
new weighted projections in 126 priced terms. Native replay used
1,671,599,734 work units and 16,951,338 peak bytes. The proof file has
2,314,009 bytes, compared with 3,914,867 for the 79-leaf U6 replay.
Both routes rely on the same d10 input. The simpler final proof
benefited from projections found while cuts affected the active LP.

One more regrowth pass found no violations. Pricing one-site edits
on the surviving meta assignment and a new push0 assignment together
retained 552 rows, all for the LP. The
[pair0 receipt](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/growth/pair-625/verify-release.log)
has exact charge 3120438575327 / 5000000000 with 225 primitive inputs
and five cuts. The current release binary verified this receipt after
discovery with the prior binary. Both assignments satisfy all
599,916 rows, including
the rounded inequalities. Their full 1,441-coordinate inputs are
`meta.point` and `push0.point` in the archive. Thus pair0 has integer
optimum 625. The [full substitution log](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/growth/verify-panel.log)
checks both witnesses after restoring every rounded row. Another split on this same relaxation cannot certify 626.
The next separation attempt should price both points and consider
simultaneous multi-site changes which need not improve any one
intermediate projection.

## Reproduction

Use the [frozen inputs](../../../ogi-phylo-results/atg-preserve.NpNf9xFy/growth/)
with the sibling archive mounted. The older connector run supplies its
network probe, source and loaded snapshots. Menus are zero-based site
IDs with integer debits and are only discovery inputs. The scripts
need the numerical environment from the connector study. From the
repository root run the following.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
X=$(realpath ../ogi-phylo-results)
R=$X/atg-bundles.I7Sm4FPE
C=$R/connect
L=$R/release/install/bin/larch3
G=$X/atg-preserve.NpNf9xFy/growth
(cd "$G/plain-625" && "$L" --script-mode submission --script verify.l3)
python -B docs/atg/preserve_growth.py "$G" "$X" "$L" pair0 verify "$G/meta.point" "$G/push0.point" --check-panel 625
W=$(mktemp -d)
g++ -std=c++20 -O3 -march=native -fPIC -shared docs/atg/bundles_connect_metric.cpp -o "$W/metric.so"
g++ -std=c++20 -O3 -march=native -fPIC -shared docs/atg/preserve_growth_metric.cpp -o "$W/prices.so"
python -B -m unittest discover -s docs/atg -p 'preserve_growth_test.py'
run_projection() {
    local driver=$1
    shift
    python -B "docs/atg/preserve_growth${driver}.py" "$W" "$X" "$L" "$@"
}
run_projection _frontier cap-r0 u "$C/z-624.point" --rounds 7 --publish
python -B docs/atg/preserve_growth_profile.py "$G/cap-r0.points" "$W/"u?-offers.json
run_projection '' cap-r0 paid "$C/z-624.point"
run_projection _probes paid branches --sites 12
run_projection _panel paid branchesA "$G/cap-r0.point" "$G/q1.point" --branches "$W/branches.npz" --rounds 5 --publish
run_projection _panel cap-r0 mult "$G/cap-r0.point" "$G/prices.point" --branches "$G/prices.npz" --menus "$W/paid-offers.json" "$W/"u?-offers.json --rounds 5 --seed 571 --publish
run_projection _panel mult2 join "$G/mult0.point" --menus "$W/"branchesA?-offers.json --rounds 4 --seed 41 --extra 30 --publish
run_projection _cuts join soft --rounds 9 --publish
run_projection _mutate join3 exchange "$G/join.point" "$G/join1.points" "$G/mult1.points" --rounds 2 --publish
run_projection _panel soft5 target "$G/join.point" "$G/join1.points" "$G/u6.points" "$G/mult1.points" --menus "$W/"join?-offers.json "$W/"mult[34]-offers.json --rounds 6 --seed 881 --extra 30 --publish
run_projection _panel target1 final "$G/join3.points" --menus "$W/"exchange?-offers.json --rounds 0
run_projection _cuts final close --rounds 6 --publish
run_projection _panel close2 direct "$G/join3.points" --menus "$W/"target[234]-offers.json --rounds 0 --publish
run_projection _panel close5 meta --menus "$W/"target[2345]-offers.json --rounds 0
run_projection _thin meta thin --publish
run_projection _mutate meta push "$G/direct.point" --rounds 1
run_projection _thin push0 lean --publish
run_projection _thin push0 plain --plain --publish
run_projection _panel push0 new "$G/meta.point" "$G/direct.point" "$G/target4.point" --rounds 1 --seed 418 --extra 30 --publish
run_projection _mutate push0 pair "$G/meta.point" "$G/push0.point" --rounds 1 --probe 250
(cd "$W/plain-625" && "$L" --script-mode submission --script verify.l3)
```

The growth drivers save snapshots with zero-based pass suffixes.
Read `history` for the supplied challenge vectors, `scan` for their
post-update violation counts and the separate profile for cross-archive
integer checks. The archived branchesA scan preceded an LP tolerance
fix and counts some floating-point noise. Use the integer profile or
`--check-panel` for exact statements. The internal `fit` diagnostic is about a single reference
vector and may use a historical default. Floating-point split prices
are exploratory. The native receipts and complete split audit are
the score evidence.
