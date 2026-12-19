# R21 · Checking fresh d10 projections with the attachment chart

Trying the attachment chart first saved **14.9% of producer work** over
twelve passes of the ordinary d10 search. The
[control](../../ogi-phylo-results/larch3-r21.e5SIe8JE/projection/base-9-12/outputs.sha256)
and [new run](../../ogi-phylo-results/larch3-r21.e5SIe8JE/projection/fastbase-9-12/outputs.sha256)
produced byte-identical proof files and discovery checkpoints.

Two searches that favored disconnected projections originally finished
seven and four passes under a grant of 32 billion work units. Checking
the attachment bound before enumerating networks let both finish all
twelve. Each independently verified lower bound rose from 619 to **620**.
The ordinary R20 search also reached 620 at this checkpoint. These warm
experiments measure work and search behavior. Only the [public pair](R21-gate.md)
can establish an R21 result from the original input.

## What changed

An edited projection can claim a debit above the sum of its individual
site floors. For an internal network proposal the [row builder](../src/topology_certify_hybrid_rows.cpp)
reconstructs the observed words, checks the coordinates and computes
the contact and metric bounds. When the requested total exceeds both,
the builder now tries the attachment chart for fresh proposals as well
as restored operands. The chart applies to three through eight components
of the graph joining words one mutation apart, with at most 512 distinct
words. It runs under the same memory and work limits.

If the chart proves the requested total, the row receives exactly its
requested debit. A weaker result leaves the previous floor intact for
network enumeration. An unproved target still fails. The
[proof reader](../src/topology_certify_hybrid.cpp) accepts no internal
network tag. The [writer](../src/topology_certify_wide_write.cpp) emits
the projection as an ordinary weighted operand. The proof format and
independent verifier are unchanged.

The [regression](../tests/topology_certify/hybrid_rows.cpp) repeats three
incompatible quartet splits twice and adds two singleton columns.
The [measured work](../../ogi-phylo-results/larch3-r21.e5SIe8JE/projection/regression.log)
for the fresh build fell from 127,363 to 6,217 units. Debit four must
pass within 10,000 units. Reducing the observed cost by one unit must
stop with an empty bank, and claiming five must fail even with ample work.

## Matched continuations

Each early arm resumed [step 9](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/public/cold/d10/solution/step-9/)
after 64 passes at 617.887379. The [driver](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/d10/driver-v3)
requested twelve more passes, 384 bundle slots, a 75% restore allowance,
no branching, 8 GiB and 1,000 seconds. It handed only the resulting
source and proof to the installed R20 checker. Each run directory
records the commands, input hashes, result and replay.

The [ledger](../../ogi-phylo-results/larch3-r21.e5SIe8JE/projection/report.tsv)
reports cumulative producer work. Both work columns below use billions
of units, including restore. The root column gives the fractional value
at the last completed pass. The final column gives the independently
verified integer lower bound.

| Arm | Passes | Work through pass 2 | Total work | Root | Lower |
|---|---:|---:|---:|---:|---:|
| base | 12 | 2.963 | 14.102 | 619.495029 | 620 |
| fastbase | 12 | 2.837 | 12.001 | 619.495029 | 620 |
| strong | 7 | 11.367 | 30.003 | 618.971772 | 619 |
| faststrong | 12 | 2.876 | 12.342 | 619.779411 | 620 |
| cleanpower | 4 | 16.367 | 27.443 | 618.288289 | 619 |
| fastcleanpower | 12 | 2.867 | 12.383 | 619.483461 | 620 |

The `fast` prefix changes only the fresh row check within each pair.
The first two root values matched to eight decimal places in all three
pairs. The `strong` search rewards each extra component by 1.15 units
up to eight. The `cleanpower` variant also removes sites whose number
of observations outside the largest allele class cannot exceed the
singleton floor, then regrows the support. These are experimental
ranking and editing choices. The best fractional gain over the ordinary
control was 0.284382 with `faststrong`.

## Other probes

Reranking up to eight insertions by the full projection bound on
supports of width at least 25 ended at 619.479995. Adding a correction
for the joint partition with the partner ended at 619.320630. Favoring
bonuses above the distinct-word floor and positive individual price
violations in partner selection ended at 618.937939. The old proof
checker verified 620 for all three.

Removing private sites alone reached 619.087629. From the later
[step 12](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/public/cold/d10/solution/step-12/)
at 623.405238, the same filter reached 623.437945 against 623.432359
for the control. Both completed eleven passes under 40 billion units
and verified 624. The small late difference gives little evidence for
using this filter on its own.

The [archive notes](../../ogi-phylo-results/larch3-r21.e5SIe8JE/projection/README.md)
describe the private builds and the reporting script. Run
`python3 report.py` from that directory to regenerate the ledger.
CPU throttling varied between trials, so the comparisons use metered work.
