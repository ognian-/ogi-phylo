# Repricing d10 after each replacement

**The verified global interval remains 625–629.** We started from
[pair0](preserve_growth.md), with 599,916 inequalities and a direct
charge of 624.087715 before ceiling. Replaying a larger certificate
raised that charge to 624.324503. We verified **61 distinct score-625
assignments** against all 821,415 inequalities of the final bank.
A price vector gives site excesses and shared occurrence counts. It need not encode a tree.

The [largest exact charge](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/growth/complete-625/verify-release.log)
is 1560811256613 / 2500000000. Its 900 primitive inputs and 42
rounded cuts consume 1,880,523,017 verifier units and 19,990,289 peak
bytes. The [last refit](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/growth/final-625/verify-release.log)
uses 899 primitive inputs and 42 cuts for charge
1248649005289 / 2000000000. Its numerical objective matches to twelve
significant digits. Conversion to exact clipped prices lost another
0.0000000007. Both receipts verified under the discovery binary and
the current release. All 17 generated receipts passed replay under
the discovery binary. The previous compact 126-primitive receipt remains
available when the integer endpoint alone matters. The discovery code here is
offline. Only native replay on the original d10 source establishes
a lower bound.

## How to change two sites at once

For a fixed core of at most 30 sites, partition the tips by their
projected words. For one such cell let a and b count the states of
two sites and c count the distinct state pairs in that cell. Single
extensions contribute a−1 and b−1. The additional interaction is
**c−a−b+1**. It is positive for a full binary checkerboard and negative
for a repeated nonconstant split. Summing this correction gives the
exact diversity after adding the two sites jointly. No intermediate
single addition has to rank well.

The [C++ screen](alternatives_growth.cpp) stores each state as a bit
mask within the cell. It computes the interaction only for sites which
both vary there. Prices and seeded jitter select a shortlist per core.
The [driver](alternatives_growth.py) removes zero, one or two sites
from a positively priced projection and nominates pairs of additions.
It evaluates the contact and metric bounds on the resulting words and
uses a bounded packed network solver on promising cases. The LP and
each integer point are priced separately. A stopped probe confers no
credit beyond its already justified floor. The eligible candidates
are proposals until the proof verifier reconstructs them.

The ranking shortcut has limited predictive power here.

* Duos0 tried 4,064 cores and 180 informative representatives. Of
  145,777 previously unseen shortlisted entries, 677 violated the LP
  and none violated either starting assignment. Duos1 tried 7,818
  cores, scored 388,793 new supports and found six rows excluding two
  of 16 assignments. None improved the LP. The network probes on
  these runs hit a limit 141 and 719 times out of 700 and 2,500.
* A [crossover](alternatives_growth_cross.py) kept the shared sites
  of two successful supports and enumerated subsets of their symmetric
  difference, with width bounded by 32. It evaluated 36,755 new
  supports. Of 2,000 probes, 122 stopped early. None improved the
  active LP or excluded a supplied assignment.
* All four later `live` assignments survived the union of **553,710**
  positive-debit supports across both pair runs and this crossover.
  See [the menu check](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/growth/cover.log).
  The cardinality reflects deduplication. Support count alone was
  a poor guide to the difficulty of replacement.

## Combining complementary evidence

The [merge](alternatives_growth_merge.py) takes the largest submitted
debit for a given support and checks it against the current rows. If
an existing support appears in an added parity recipe the merge
conservatively skips its upgrade, because changing the right hand side
could change the rounding step. For each snapshot, the NPZ array
`B` holds the authoritative integer right hand sides. The JSON list
keeps original support order and may contain older prices after a lift.
All LPs include a scan of dormant rows. Numerical values below are
rounded for display.

| Bank | Rows | Estimated LP | Observation |
|---|---:|---:|---|
| pair0 | 599,916 | 624.087715 | Two starting points and 14 replacements |
| duos0 | 600,593 | 624.093640 | Both starting points survive |
| duos1 | 600,599 | 624.093640 | 14 of 16 survive |
| portal | 600,599 | 624.154216 | One stronger attachment row excludes all 16 |
| latch | 600,601 | 624.242867 | Two new rows, portal assignment survives |
| arc | 600,602 | 624.253576 | Nine further lifts and one new row |
| signal | 600,603 | 624.253576 | One row excludes the later portal and latch points |
| walk7 | 601,268 | 624.258269 | Paired regrowth over eight passes |
| wide | 790,160 | 624.261901 | 188,892 further proposals from all ranking arms |
| focus5 | 793,888 | 624.262805 | Three of four live points excluded |
| chase7 | 809,254 | 624.264409 | All four plus the signal point excluded |
| signed5 | 796,316 | 624.315203 | Separate parity route from wide and focus5 |
| joint | 810,780 | 624.315203 | Combined rows exclude signal and pfocus5 |
| sink | 811,831 | 624.315203 | Joint with the remaining chase and contraction proposals |
| branch7 | 819,354 | 624.317083 | Separate focus on a larger panel from joint |
| complete | 819,811 | 624.317088 | Merge through branch5 |
| complete5 | 820,689 | 624.324504 | Six further parity passes |
| final | 821,415 | 624.324504 | Remaining 726 proposals from branch6 and branch7 |

The portal lift came from the [attachment chart](alternatives_cover.md). Latch added the two
historical support renewals identified by the [ranking study](alternatives_dual.md).
Arc and signal used the same two independent sources. The early lifted
supports overlap in 22 sites. This motivated the explicit crossover
control above. Walk and wide then resumed from signal. The change
from duos1 to portal was much larger than the gain from adding the
188,892 supports. Those two figures are path dependent. The adaptive
history and costs differ.

## Conditioning on replacement

The [paired walk](alternatives_growth_walk.py) keeps random fragments of
paid supports and broad rows tight on a challenger, then grows by two
sites at a time. In the [replacement search](alternatives_growth_focus.py)
the comparison is between a stale assignment and its replacement.
The preferred seeds are tight rows whose total price fell when cost
moved elsewhere. They preserve sites whose payment decreased, remove
sites whose payment increased and sample the rest. Pair extensions
alternate with single-site extensions on this conditional menu.

On the four wide survivors, pass focus3 excluded one.
Pass focus5 excluded two more. Another contrast against a different
stale point knocked out the remaining assignment by 866 inequalities.
All five target vectors were excluded after chase7. The corresponding
LP gain over wide was only about 0.0025. A fresh, larger panel from
the branch study changed the conclusion about coverage. Of 195
verified score-625 assignments on wide, 124 survived focus5 and 96
survived chase3. The joint bank still admitted 72. Its route combines
the first four chase passes, the shifted ranking arms and the eight
attachment upgrades with seven parity passes on the wide and focus
menus. It excludes the first five and a later replacement, while
a fresh 18-node branch found another 625 point. These are exploratory
and overlapping panels. The successive exclusions do not add to a
global score.

## Which replacements remain

The [complete substitution audit](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/growth/audit.json)
retains 57 of the 195 [transfer challengers](alternatives_branch.md).
Four additional distinct full assignments survived. These came from
the searches called psignal, joint, pjoint and pcomplete. All four
`live` assignments and the 16 original assignments now fail. The
[61 surviving points](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/growth/audit.points)
each have 1,441 nonnegative integer coordinates. The cost is a base
of 375 plus 250 site units. An independent [branch reconstruction](alternatives_branch.md) found the same 61
full vectors. They remain distinct after dropping occurrence columns.
The final bank still supports a verified lower
bound of 625. Its integer optimum is therefore exactly 625. Further
branching without a stronger relaxation cannot prove 626.

The conditional trials that removed all five early targets did so at
the single-addition stages of the mixed policy. Even the much wider
pair menus did little to separate replacements. These results favor
testing which site to preserve across regrowth and which attachment
to reprice. A future paired ranking could include predicted changes in
component connectivity at nomination time. The present diversity screen
evaluates connectivity after selecting its shortlist, so it can miss
a disruptive pair with only a modest gain in distinct words. This study
does not measure the effect of replacing one policy by another at equal
work. The solver caps and the evolving menus make that a separate trial.

## Reproduction

The [growth archive](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/growth/)
retains the input panels used at each stage. The commands below use the
same directed, frozen handoffs from the other studies. They write new
snapshots to an empty workspace. The numeric suffixes are zero based.
Some passes had no offers, so the last snapshot number of a run can
be smaller than the final pass number. The same compiler and numerical
environment matter when reproducing a particular search trajectory.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
X=$(realpath ../ogi-phylo-results)
A=$X/atg-alternatives.IorJGfXi
G=$A/growth
T=$X/atg-preserve.NpNf9xFy
L=$T/release/install/bin/larch3
W=$(mktemp -d)
(cd "$G/complete-625" && "$L" --script-mode submission --script verify.l3)
(cd "$G/final-625" && "$L" --script-mode submission --script verify.l3)
python -B -m unittest discover -s docs/atg -p 'alternatives_growth_test.py'
g++ -std=c++20 -O3 -march=native -fPIC -shared docs/atg/preserve_growth_metric.cpp -o "$W/prices.so"
g++ -std=c++20 -O3 -march=native -fPIC -shared docs/atg/alternatives_growth.cpp -o "$W/duos.so"
grow_replacements() {
    local driver=$1
    shift
    python -B "docs/atg/alternatives_growth${driver}.py" "$W" "$X" "$L" "$@"
}
grow_replacements '' pair0 duos0 "$G/meta.point" "$G/push0.point" --publish
grow_replacements '' duos0 duos1 "$G/seed.points" --trials 65 --keep 55 --seed 791 --alpha 0.24 --noise 1.75 --probe 2500 --publish
grow_replacements _merge duos1 portal "$G/seed.points" "$G/far0.point" --menus "$A/cover/portal-offers.json" --publish
grow_replacements _merge portal latch "$G/seed.points" "$G/far0.point" --menus "$A/dual/seed-hits.json" --publish
grow_replacements _merge latch arc "$G/seed.points" "$G/far0.point" "$G/portal.point" --menus "$A/dual/more-hits.json" "$A/cover/network-offers.json" --publish
grow_replacements _merge arc signal "$G/seed.points" "$G/far0.point" "$G/portal.point" --menus "$A/dual/portal-hits.json" --publish
grow_replacements _cross signal cross "$G/seed.points" "$G/portal.point" "$G/latch.point" "$G/far0.point" --menus "$A/cover/network-offers.json" "$A/dual/seed-hits.json" --publish
grow_replacements _walk signal walk "$G/portal.point" "$G/latch.point" "$G/far0.point" "$G/meta.point" "$G/push0.point" --rounds 8 --publish
grow_replacements _merge walk7 wide "$G/live.points" "$G/seed.points" "$G/far0.point" "$G/portal.point" "$G/latch.point" --menus "$A/dual/"{direct,spectral,minimax,shuffle}-offers.json --publish
python -B docs/atg/preserve_growth_profile.py "$G/live.points" "$W/"duos?-pool.json "$W/cross-pool.json"
anchors=("$G/meta.point" "$G/push0.point" "$G/portal.point" "$G/far0.point")
grow_replacements _focus wide focus "$G/live.points" "$G/signal.point" --anchors "${anchors[@]}" --rounds 8 --publish
grow_replacements _focus focus5 chase "$G/live.points" "$G/signal.point" --anchors "${anchors[@]}" --rounds 8 --extra 142 --probe 1600 --seed 726 --publish
python -B docs/atg/preserve_growth_cuts.py "$W" "$X" "$L" wide odd --rounds 1 --publish
grow_replacements _extend odd0 signed "$G/live.points" "$G/signal.point" --menus "$W/"focus?-offers.json --rounds 6 --publish
grow_replacements _merge signed5 joint "$G/live.points" "$G/signal.point" "$G/pfocus5.point" "$G/psignal.point" --menus "$G/fixed/"*.json --publish
python -B docs/atg/preserve_growth_profile.py "$G/nchase.points" "$G/fixed/"*.json --output "$W/head.points"
grow_replacements _merge joint sink "$G/pjoint.points" --menus "$G/down.json" "$W/"chase[567]-offers.json --publish
grow_replacements _focus joint branch "$W/head.points" "$G/psignal.point" --anchors "${anchors[@]}" "$G/signal.point" --rounds 8 --extra 106 --probe 680 --seed 7174 --publish
grow_replacements _extend sink complete "$G/pjoint.points" --menus "$G/recheck.json" "$W/"branch[0-5]-offers.json --rounds 6 --seed 10936 --publish
grow_replacements _merge complete5 final "$G/pjoint.points" --menus "$W/"branch[67]-offers.json --publish
grow_replacements _check final audit "$A/branch/"net{.1,.2,.3,}.points "$G/pcomplete.point" "$G/pjoint.point" "$G/joint.point" "$G/signal.point" "$G/pfocus5.point" "$G/psignal.point" "$G/live.points" "$G/seed.points"
```

The `fixed` directory preserves the exact joint proposal handoff.
It contains chase passes 0–4, four shifted ranking menus and eight
strengthened rows. Sink adds the remaining three chase passes and the
first frozen downward-contraction proposals. The branch pass uses
its own subset of 57 surviving historical assignments plus a separate
projected witness. No assertion about a complete bank is inferred
solely from `preserve_growth_profile.py`, which checks only added
projection menus. Complete checks require every original column,
including the 774 occurrence coordinates.
