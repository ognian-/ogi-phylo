# R17 · Closing gaps after the first command

These diagnostics start from the first [cold panel](R17-cold-runs.tsv).
Only the new solver's state, the original inputs and the native search
controls enter the continuations. The [matched gate](R17-gate.md)
continues to count the original invocations. The trial choices here
were made after inspecting earlier results.

## What to do when the rounded bound stops increasing

We had two signals for a plateau. The controller monitors the rounded
bound and change in the fractional packing. This follow-up branches
earlier, from the first saved post-opening stage with zero integer
gain. It replaces the rest of the run with one ordinary portfolio call.
That call combines incidence and shape discovery. It has at most the
production work actually spent after that point in the original run.
Verification has a separate allowance. The experiment budgets work,
with a fresh 1,200-second deadline. It does not demonstrate a wall
time saving.

| Case | Stage | Starting LB | Original LB | After switch | Original work, billions | Replacement path, billions |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 2 | 10,995 | 10,995 | 10,995 | 141.339 | 127.838 |
| d3 | 5 | 7,941 | 7,941 | 7,941 | 335.972 | 313.686 |
| d4 | 3 | 11,047 | 11,047 | **11,049** | 279.977 | 271.552 |

Both totals include the common prefix. [The ledger](R17-switch.tsv)
records independent readback, setup and internal verification separately.
The original runs were executed in full, so actual research cost
includes their discarded tails. On d1 the replacement paid no new
shape row, on d3 three and on d4 eight. The number of payees alone
cannot establish that any particular row was necessary for the gain.

On d3 the original 103,441-row bank at stage 8 gave way to a
9,230-row bank at stage 9, with no better bound. On d4 a late
continuation similarly dropped from 64,867 rows to 5,956.
A small remaining allowance can be enough to save a new bank after
restoration fails. Keeping the last saved bank at an equal score
does not by itself protect the better restart. Retain the last
productive state alongside the smallest replayable receipt.

## Returning to the incidence separator on d4

We followed the switch with [one fit of four sweeps](R17-depth-tail.tsv).
D3 stayed at 7,941. D4 gained one point at a cost of 34.615 billion
production units. The d4 basis was reused. [Three more fits](R17-depth-more.tsv)
then gave **11,051** at an additional 19.858 billion units. The
checked fractional charge was 1,082,921 / 98. Three further fits
consumed 14.779 billion units and returned the same proof.
The tree costs 14,227. The strongest imported bound remains 11,055.

The first route through the crossing used 326.026 billion producer
units, including the shared prefix once. Only the initial replacement
fits the original producer budget. For the other launch, the same
stage-3 checkpoint had identical literal and discovery bytes. We
[repeated the whole follow-up](R17-d4-recovery.tsv) from that run.
This tests reproducibility on the same search state. It supplies
no evidence yet about transfer to different d4 openings.

## Fresh d10 projections

The automatic policy harvested operands at 601, advanced to 613,
615 and 616 and reached 617 after repricing. The promoted bank had
514 rows. Two growth calls then crossed 618. The saved terminal
bank from the first invocation held 19,098 rows at a charge of
617.63461244. A later unsuccessful attempt was charged to the run.

We [continued the saved bank](R17-extend.tsv) in batches of 16
mutation rounds, with staggered widths, the ordinary parent policy
and no branching. The first call kept 618 and raised the charge to
617.88708171. The second crossed **619** at 618.16355208. The two
calls used 53.200 billion more producer units, taking the full path
to 232.911 billion including the unsuccessful attempt. The original
cap was 232 billion. This comparison does not imply that changing
the cap by one billion would recover 619. Time and batching matter.
The [payment analysis](R17-forecast.md) explains why the charge in
an emitted proof can differ from the final numerical checkpoint.

A separate [default invocation](benchmark-r17-defaults.sh) from the
original founder reached 619 without an external checkpoint. The
[path comparison](R17-d10-path.tsv) matches stages 0 through 8 to
the first cold run and 9 and 10 to the two extensions by exact
discovery file digest. At stage 10 the default run had 28,519 rows
and had spent 226.443 billion producer units. It finished at 619
after 345.855 billion units and 1,798 seconds. The paired launches
had shorter wall limits. The repeat matched the first extension
before it ran out of time. Neither paired run reached the second
extension's crossing.

We then varied only the parent reserve on the 619 bank. After
three more calls [ordinary ranking](R17-fork-ordinary.tsv) reached
618.70134074 and [participation](R17-fork-participation.tsv)
reached 618.41970024. Both retained a verified 619. We allowed
a second series of up to three calls on [ordinary](R17-next-ordinary.tsv)
and [participation](R17-next-participation.tsv), stopping each
series on the next verified gain, loss of a checkpoint or a small
remaining budget. Neither arm reached 620.

### A repeated state can look like new work

The third call in **both** second series lost the discovery state
during startup. Each produced exactly the same discovery bytes as
its first call in the first series. The 619 receipt was retained.
The old bank was still available on disk. We repeated the last
call from the identical pass-80 parent with the same mutation
settings and a larger work allowance. The [restoration test](R17-restore.tsv)
shows that a 120-billion ceiling restored both parents, ran 16
further passes and consumed only 34.674 and 37.984 billion units.
Those actual charges are below even the smaller, failed grants of
41.232 and 38.633 billion respectively. The ordinary arm reached
618.87972148 and the participation arm 618.71367127. Both verified
at 619.

The [restoration code](../src/topology_certify_wide.cpp#L927)
allocates one third of the remaining production work to loading and
selecting the old state. A larger call raises that local allowance.
The intervention also changed the budget left for subsequent work.
The next controlled comparison should vary only the restoration
allowance within a fixed overall budget. Preserve the last productive
state if a failed restoration recreates an earlier checkpoint.

## Reproduction

The following commands require a full, unmodified R17 results archive
and the research checkout. The default executable is the one used
for the two panels. All branches start in new directories. Running
the standalone native verifier on the [local bundles](R17.md#qualification-and-artifacts)
is sufficient to check the receipts without repeating these searches.

~~~bash
set -euo pipefail
E=$HOME/github/ogi-phylo-results/larch3-r17.beSc2vA4
bin=$E/pinned/larch3
out=$(mktemp -d)
for id in d1 d3; do
    publication/benchmark-r17-switch.sh "$bin" "$E/cold" "$id" "$out/switch-$id"
done
publication/benchmark-r17-depth-tail.sh "$bin" "$out/switch-d3" "$out/tail-d3"
for panel in cold repeat; do
    publication/benchmark-r17-d4.sh "$bin" "$E/$panel" "$out/d4-$panel"
done
publication/benchmark-r17-depth-tail.sh "$bin" "$out/d4-cold/more" "$out/flat" --extend
extend=publication/benchmark-r17-extend.sh
"$extend" "$bin" "$E/cold/d10" "$out/extend"
for policy in ordinary participation; do
    "$extend" "$bin" "$E/cold/d10" "$out/fork-$policy" "$out/extend" "$policy"
    "$extend" "$bin" "$E/cold/d10" "$out/next-$policy" "$out/extend" "$policy" "$out/fork-$policy"
    publication/benchmark-r17-restore.sh "$bin" "$out" "$policy" "$out/restore-$policy"
done
~~~

The [switch driver](benchmark-r17-switch.sh) validates the original
panel run's complete checksum inventory and the executable digest.
The [refit](benchmark-r17-depth-tail.sh) and [growth](benchmark-r17-extend.sh)
drivers preserve the previous directory and replay the new proof
without its discovery state.
