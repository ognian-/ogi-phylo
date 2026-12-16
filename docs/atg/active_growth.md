# Cold native generation on d7

**Cold discovery reached 4,245, two short of the historical optimum.**
One exact 4,246 assignment satisfies every inequality from all eleven
completed native banks, even taken together. Closing this last gap
requires evidence beyond their existing linear constraints.

**The order reversed when we evaluated the whole bank.** Connector
probes generated a stronger complete LP than direct exchanges. On the
retained LP, direct exchanges were stronger. This distinction matters
when judging whether a generator is finding useful constraints.

The target is the already [verified 4,247 optimum](reach_bridge.md).
This study checks whether the native generators can reach that endpoint
from an earlier bank. The [archive study](memory_archive.md) recovered a
decisive projection using an old integer point. Here the generator gets
neither of those inputs.

## Starting information

Each root command receives the old d7 source, 4,208 premise and 19,984-row
`d7fromstar` bank. That bank had previously verified 4,217. It predates the
large-terminal projections. Cold refers to the later discoveries and to
their prices and packing, with earlier d7 evidence retained. The CLI
placeholder is an all-zero site-only `POINTS1` vector. No `POINTS2`,
`WARM1`, external row list, precomputed basis, or batch of known winners
enters the experiment. A continuation uses the preceding full bank and
active index and refits at startup. The numerical inverse lives only
within an invocation. Width six and width nine came from prior research,
so schedule selection is informed by that history.

Every command has a 240 billion work allowance, 4 GiB tracked memory
and 440 seconds. The experiments share a host. Timeouts reflect the
host load as well as the algorithm, and a stopped command earns no
proof credit. Native work covers intake, discovery, refitting, witness
verification and publication. Replays and the following diagnostic LPs
are additional work outside each command.

## What the smaller bank retains

The [runner and independent checks](active_growth.py) pin the initial
files, trace each restart's exact bytes, check the hash and ordering
of active ordinals, verify primitive closure of each retained cut and
recompute joint word counts directly on all 106 terminals including
the reference. A fresh public verifier checks each credited receipt
and a separate Python audit recomputes its weighted arithmetic.
The [covering diagnostic](active_growth_caps.py) solves each finite
row system afterwards, reconstructs nonnegative rational prices and
checks every inequality with integer arithmetic. These are upper limits
on the unrounded packing objective over that row set. They do not bound
what another cut, another search or a modular correction could prove.
No diagnostic output feeds generation.

The pilot used the earlier compact build with five width-six scans,
280 starts, 64 dormant restorations per round and 2,600 pivots per fit.
It admitted 1,371 projections, retained 873 of 21,355 rows, and spent
10.263 billion work units. Eight carries restored and two fell back.
Its verified 4,213 comprises 2,308,535 / 548 plus 3 / 548 rounded up.
The retained matrix admits a covering point exactly at that raw charge.
The full matrix admits one at approximately 4,216.367615. Restricting
the first fit to 2,600 pivots left the pilot short of even the old
4,217. A converged retained fit alone cannot tell us whether the larger
system has more to offer.

## Main experiments

| Branch | Growth passes × width × starts, seed | Restorations allowed per pass | Converged fits | Work in billions | Verified |
|---|---|---:|---:|---:|---:|
| Full six | 20 × 6 × 867, 0 | All remain | 11 | 176.637 | Deadline |
| Compact six | 20 × 6 × 867, 0 | 0 | 21 | 29.523 | 4,217 |
| Full nine | 12 × 9 × 867, 19 | All remain | 8 | 211.422 | Deadline |
| Compact nine | 12 × 9 × 360, 19 | 192 | 25 | 45.064 | 4,218 |

Both compact runs pinned columns used by the carried basis. All 20
width-six carries and all 24 width-nine carries restored successfully.
Within each run the first solve uses every initial row. Width nine
additionally restores up to 192 positively violated dormant rows after
the first fit of each batch, followed by another solve when needed. It
reactivated 2,304 rows over twelve scans. Width six is matched on search
and pivot caps. The width-nine compact schedule reduces both starts and
the per-fit pivot limit. It tests a different operating point.

The full runs exhausted the wall allowance after 86,377 and 88,459
pivots. Their last numerical charges were 4,231.19220570 and
4,237.39266753 respectively, with **no receipts**. The compact runs
used 14,991 and 20,163 pivots. A shorter solve does not establish a
better generator.

| Branch | Active / full rows | Native raw charge | Retained LP cap | Complete LP cap |
|---|---:|---:|---:|---:|
| Compact six | 1,002 / 37,176 | 4,216.374412 | 4,216.374414 | 4,219.688042 |
| Compact nine | 979 / 32,239 | 4,217.909312 | 4,217.909318 | 4,221.330853 |
| Connector refit of nine | 956 / 32,239 | 4,217.917563 | 4,217.917569 | 4,221.571564 |
| Nine → bridge | 1,061 / 41,401 | 4,235.198864 | 4,235.214382 | 4,237.032883 |
| Nine → probe | 1,052 / 41,359 | 4,234.669964 | 4,234.696751 | 4,237.282319 |
| Nine → bridge → deepen | 1,040 / 51,501 | 4,242.883464 | 4,242.901154 | 4,244.211880 |
| Deepen → finish | 1,045 / 59,308 | 4,243.524578 | 4,243.536370 | 4,244.250000 |
| Deepen → wider | 1,038 / 71,086 | 4,244.865050 | 4,244.867482 | 4,245.000000 |

The caps are feasible rational covers rounded upward for display.
The tiny gap to the retained ceiling identifies one limitation. Even
perfect LP arithmetic on the retained rows could not materially change
their charges. The full ceilings identify a second limitation. Restoring
every row at the end could not bring either cold projection family close
to 4,247 with the same unrounded packing. Pricing on the small working
set changes which rows get generated. A useful next test would vary
when to reprice the full pool, triggered by repeated dormant violations
and stalled progress. Keeping a diverse set of tight dormant constraints
could change the price vector even if their current packing weight is
zero. The independently reconstructed retained-system cover missed 8,202
dormant rows for six, including 5,836 all-terminal inequalities. The
corresponding counts for nine were 3,190 and 1,738. These are counts
against one feasible rational cover per checkpoint. The native solver
can choose different prices on tied faces.

## Connector checks

The `pure` refit imports the width-nine result and runs one fit without
further discovery. Native strengthening lifted 377 of the 12,255
generated rows. Of those, 356 gained one unit, 20 gained two and one
gained three. Their combined debit increase of 399 raised the retained
raw charge by only 0.00825162. The stage spent 7.308 billion units and
verified 4,218. Positive debit improvements on individual rows can share
the same capacity bottleneck or sit outside the active set.

[Independent connector checker](active_growth_words.py) rebuilds the
named joint words, enumerates binary Fitch splits for up to five distinct
words and otherwise constructs the unit Hamming components. Every
disconnected component needs a neighboring unseen word. A covering
recursion on at most sixteen components gives a lower bound on how many
such words must occur. Larger cases use the largest contact size.
Additional distance bounds use the nearest pair, three-component
branch costs and disjoint Hamming shells. The checker verifies that
the recomputed bound supports each enhanced debit and that the matrix
charged exactly the indicated columns.

## Broader reactivation plus exchange

The `bridge` continuation of nine increased the number of dormant
reactivations allowed per batch from 192 to 3,200. It added six
growth passes at width nine with 460 starts, seed 99, plus up to
256 local exchanges per pass. It also enabled connector repricing
and capped each fit at 3,900 pivots. The stage restored 20,634 rows
among 22,017 violations reported during the run, including repeated
opportunities to restore the same row. All 13 carries succeeded.
Eight of 14 numerical fits converged.

The stronger packing reached **4,236**. Its 69.904 billion units of
incremental work bring the total with nine to 114.968 billion. There
were 7,626 new growth rows, 1,536 newly admitted exchanges and 416
strengthened projections. The latter include the 377 upgrades of the
input checkpoint. Twelve strengthened rows survived in the final
working set. One independent retained-system cover still misses
2,404 dormant rows. This run changes several controls together.
It supports giving dormant constraints more opportunities to shape
future prices. It does not isolate a marginal effect of the restoration
limit.

The `probe` branch reopens nine with the same schedule and adds
`--probe-connectors 12000`. Probing consumed all 1,536 exchange slots
after 21,690 neighborhood tests. No ordinary substitution scan ran in
that lane. The bank contains 1,373 strengthened rows, compared with
416 for bridge. The retained counts are 23 and 12 respectively.
The branch spent 70.627 billion new work units, 115.691 billion
including nine, and verified **4,235**. This experiment measures the
result of replacing the direct substitutions with early probes at these
caps. A useful follow-up would reserve a fraction of each batch for
direct substitutions and independently price both lists before merging.

### What the comparison would have missed

We also tested the two banks with an independent LP solver. For each
saved rational cover, keep the rows with slack at most one millionth in
integer-scaled coordinates. Solve this smaller packing, round positive
weights down and clip to the column budgets. Verify all loads exactly
on the original matrix, including the signed occurrence capacities.
The reduced solve only proposes the lower endpoint. The checked
cover on every row supplies the other endpoint. The intervals below
round outward.

| Unrounded LP objective | Direct exchange | Connector probes |
|---|---:|---:|
| Retained rows | [4,235.21438153, 4,235.21438182] | [4,234.69675013, 4,234.69675039] |
| All generated rows | [4,237.03288260, 4,237.03288289] | [4,237.28231840, 4,237.28231869] |

Probes lost about 0.518 on the retained rows yet gained about 0.249
on the complete rows. The separation of the intervals makes this a
pair of strict comparisons. The two complete LPs round to the same
integer, so the discovery advantage is fractional here. No fresh
native receipt was generated from these outside solutions. Evaluating
only the paid supports would reverse the ranking of the two discovery
strategies. These comparisons concern one adaptive trajectory on d7,
where changing a discovery mode also changes future prices.

The `deepen` branch continues bridge with six seed-139 passes, 520
starts each, 4,096 restorations and 2,700 pivots per fit. It enables
probes and admits 8,564 growth rows plus 1,536 exchanges.
The verified charge of 424288346434/100000000 reaches **4,243** at
177.615 billion cumulative work. All 13 carries succeeded and seven
of 14 fits converged. The terminal retained cover misses 5,191 dormant
rows. At the end of this stage even the complete bank's unrounded
packing cannot reach the existing optimum through integer rounding.

## What survives all the generated constraints

Two continuations of deepen tested a larger restoration allowance
and longer projections. The first, `finish`, allowed 8,192 restorations
and reached 4,244. Its complete LP lies in [4,244.24999973, 4,244.25].
Rounding only the 20 fractional coordinates of its cover produced an
integer assignment of 4,245, checked against every row. Together these
certify the integer minimum of this finite model. A separate continuation
`parity` added 192 cuts and 768 exchanges, reaching a native 4,245
in 267.063 billion cumulative work.

The other continuation, `wider`, used eight width-13 passes, reaching
4,245 in 256.301 billion cumulative work. All 17 basis transfers
succeeded. The `polish` refit including 24 further parity cuts published
only 4,244 against the unchanged 4,208 premise. Retain the earlier
4,245. Rounding the 29 fractional coordinates of the wider full cover
yielded an assignment of 4,246.

The [cross-check](active_growth_cross.py) found exactly one deficit of
one unit in either direction. The finish assignment missed row 64,862
in wider, a thirteen-site projection. The wider assignment missed row
58,202 in finish, a nine-site projection. Their only common site is
7,409 in one-based coordinates. Increasing that site by one in the
cheaper assignment yields [a joint 4,246 cover](../../../ogi-phylo-results/atg-active.yHXtlBEJ/growth/joint.txt).
Exact substitution against all eleven published banks succeeds.
Valid integer rounding of just these inequalities must also preserve
this assignment. It need not describe a tree. Use it next to separate
fresh supports, with a specific test for rows excluding every equivalent
redistribution of a surviving assignment.

## Reproduction

[Archived commands, inputs, logs and receipts](../../../ogi-phylo-results/atg-active.yHXtlBEJ/growth)
live alongside the native installations. To regenerate, choose a fresh
destination under the same archive root. The root must remain a sibling
of `atg-reach.AOhb4FEy`.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
A=$(realpath ../ogi-phylo-results/atg-active.yHXtlBEJ)
M=$(realpath ../ogi-phylo-results/atg-memory.Vqv2L2c4)
D=$A/growth-replay
T=docs/atg/active_growth.py
B=$A/basic/install/bin/larch3
P=$A/pinned/install/bin/larch3
C=$M/release/install/bin/larch3
S=$A/strong/install/bin/larch3
X=$A/probe/install/bin/larch3
python -B "$T" "$D" "$C" control --growth 20 6 867 0
python -B "$T" "$D" "$C" seeded --growth 12 9 867 19
python -B "$T" "$D" "$B" brief --growth 5 6 280 0 --compact --reactivate 64 --pivots 2600
python -B "$T" "$D" "$P" six --growth 20 6 867 0 --compact
python -B "$T" "$D" "$P" nine --growth 12 9 360 19 --compact --reactivate 192 --pivots 8192
python -B "$T" "$D" "$S" pure --base nine --compact --pivots 8192 --connectors
python -B "$T" "$D" "$S" bridge --base nine --growth 6 9 460 99 --exchange-growth 6 256 \
  --compact --reactivate 3200 --pivots 3900 --connectors
python -B "$T" "$D" "$X" probe --base nine --growth 6 9 460 99 --exchange-growth 6 256 \
  --compact --reactivate 3200 --pivots 3900 --connectors --probe-connectors 12000
python -B "$T" "$D" "$X" deepen --base bridge --growth 6 9 520 139 --exchange-growth 6 256 \
  --compact --reactivate 4096 --pivots 2700 --connectors --probe-connectors 12000
python -B "$T" "$D" "$X" finish --base deepen --growth 4 9 620 539 --exchange-growth 4 256 \
  --compact --reactivate 8192 --pivots 2600 --connectors --probe-connectors 12000
python -B "$T" "$D" "$X" wider --base deepen --growth 8 13 760 607 --exchange-growth 8 384 \
  --compact --reactivate 4200 --pivots 2600 --connectors
python -B "$T" "$D" "$X" parity --base finish --modular 3 48 --parity 3 16 --exchange-growth 3 256 \
  --compact --reactivate 8192 --pivots 3800 --connectors
python -B "$T" "$D" "$X" polish --base wider --parity 2 12 --growth 2 9 660 209 --exchange-growth 2 384 \
  --compact --reactivate 4096 --pivots 2550 --connectors --probe-connectors 16000

for t in brief six nine pure bridge probe deepen finish wider; do
  python -B "$T" "$D" "$X" "$t" --check
  python -B docs/atg/active_growth_caps.py "$D" "$t"
done
python -B docs/atg/active_growth_words.py "$D/pure"
python -B "$T" "$D" "$X" parity --check
python -B "$T" "$D" "$X" polish --check
python -B docs/atg/active_growth_caps.py "$D" bridge probe finish --pack
python -B docs/atg/active_growth_caps.py "$D" finish wider --check --round
python -B docs/atg/active_growth_cross.py "$D"
~~~

To recheck saved rational prices directly, use
`python -B docs/atg/active_growth_caps.py "$A/growth" brief six nine pure bridge probe deepen --check`.
The packing bracket check uses
`python -B docs/atg/active_growth_caps.py "$A/growth" bridge probe --pack --check`.
