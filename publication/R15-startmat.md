# R15 · Following tied Startmat trees

18 December 2026 · [Native implementation](R15-founder.md) · [Earlier experiment](R14-startmat.md) · [Archive](../../ogi-phylo-results/larch3-r15.yQd8R5mf/founder/)

[Full results](benchmark-r15-startmat-summary.tsv) · [Protected rounds](benchmark-r15-startmat-rounds.tsv) · [Matched continuations](benchmark-r15-startmat-ties.tsv) · [Private partitions](benchmark-r15-startmat-incidence.tsv)

## Two warm starts

**Sequential repair reached 59,475 from the saved 59,522 SPR leader.**
A [fresh R12 certificate replay](../../ogi-phylo-results/larch3-r15.yQd8R5mf/founder/control-single-proof/checked.json)
checked the literal against the original 59,946 input. It includes one
change from the fixed reference and leaves a gap of 6,692 to the
[separately verified 52,783](R12.md#startmat-from-one-founder). Its own
small certificate reaches 48,615.

This tree scores eight below the earlier 59,483 cold run. All arms here
start after SPR and exclude the cost of obtaining their leaders. The
warm result still trails the 59,422 historical search by 53 and the
59,406 prepared donors by 69.

The [R12 experiments](R12-startmat.tsv) saved two leaders on these
observations. The 59,531 leader came from eight complete SPR passes.
The 59,522 leader came from a separate control run with nine. They
are distinct searches sharing the 59,946 input and initial worker seed
2718. Neither reached a completed drift pulse. Treat these as related
warm starts. The 59,522 tree received no offline treatment or donor
before entering this comparison.

| SPR leader | Repair arm | Verified tree | Gain | Gap | Search work, B | Audit, M | Wall s | CPU s |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 59,531 | Single, R14 | 59,487 | 44 | 6,704 | 13.507 | 173.8 | 187.65 | 187.64 |
| 59,531 | Live, R14 | 59,489 | 42 | 6,706 | 23.380 | 297.0 | 916.93 | 908.65 |
| 59,531 | Protected | 59,487 | 44 | 6,704 | 22.018 | 279.2 | 909.87 | 728.55 |
| 59,522 | Single | 59,475 | 47 | 6,692 | 15.095 | 191.9 | 410.17 | 397.81 |
| 59,522 | Protected | 59,475 | 47 | 6,692 | 22.193 | 279.5 | 897.68 | 704.06 |

Both protected witnesses match their sequential controls byte for byte.
The reserve recovered the two points Live had lost on the first leader.
Sequential repair still spent substantially less to reach the same
endpoints. Only the first leader has a matched R14 Live control.

## Reserving work and pruning redundant inputs

The [protected controller](R15-founder.md) keeps the largest completed
direct cycle's work and wall time available to the direct trajectory
while spending the balance on frozen siblings. It releases that reserve
after a flat direct cycle or on the last allowed round. Each selected
input with no private partition can be removed, one at a time, while
protecting the cheapest tree.

On the 59,531 leader, the first exchange dropped event 1. Its grammar
retained every production. Its tree was byte-identical to the four-input
R14 exchange. The exchange cost fell from 1,434,199,564 to 1,417,642,858
units of work before selection. Selection cost 342,804 more, giving
a net saving of 16,213,902.

The consequential decision came one round later. At the end of the
second direct cycle, 17,432,219,525 units had been spent. Holding
5,995,182,927 in reserve left 572,597,548 available for the side path.
The controller deferred the next exchange and reached 59,487 at
18,873,554,262 units, before returning to the frozen path. Single reached
the same score at 13,134,937,674. Their difference of 5,738,616,588 is
the entire cost of the first frozen path and exchange. An earlier
verified tree always retained its score when a later attempt stopped.

On the 59,522 leader, protected reached 59,475 at 20,464,984,049 units.
The same step took 14,724,721,944 on the sequential path. Here too,
the difference exactly equals the first frozen path and exchange. Both
protected runs stopped during verification of a final side repair after
a flat direct cycle. The later build changes how interrupted jobs may
be retried. Neither pilot had any subsequent job after its interruption.
The [32 matched calls](../../ogi-phylo-results/larch3-r15.yQd8R5mf/founder/full/shared.tsv)
on the direct paths gave identical inputs, outputs or stops, and work
across policies. Each protected arm also reused three completed flat
calls when the direct parent was unchanged.

## Which differences survived repair?

From [R14's first exchange](R14-startmat.md#removing-one-input-from-the-first-live-exchange)
we have four distinct named topologies tied at 59,506, each with UA 1.
The full exchange and both omission trees use some of the private
partitions contributed by the two frozen siblings. The continuing
direct tree uses none. The reassigned leader contributed no private
rules and deleting it produced the same bytes as the full exchange,
so there is no fifth continuation.

| Reassigned input | Indexed | Pairs | Current | Wide | Next indexed | Final | Search work, B |
|---|---:|---:|---:|---:|---:|---:|---:|
| Direct 5 | 59,498 | 59,497 | 59,490 | 59,490 | 59,487 | 59,487 | 7.520 |
| Exchange 9 | 59,498 | 59,497 | 59,489 | 59,489 | 59,487 | 59,487 | 7.522 |
| Omit current 7 | 59,498 | 59,497 | 59,489 | 59,489 | 59,487 | 59,487 | 7.522 |
| Omit wide 8 | 59,498 | 59,497 | 59,489 | 59,489 | 59,487 | 59,487 | 7.521 |

The initial advantage of one point appeared after three producers.
It persisted through a flat wide pass and vanished on the fifth call.
Each trajectory then completed a full flat cycle. All four final
topology digests differ. The second exchange yielded two additional
distinct starting topologies tied at 59,489. Both reached 59,487 on
the first indexed call and stayed there through a flat cycle.

### The restart reverses the ranking

The one-tree exchange at startup can change the stored ancestral
assignment and node order at equal cost. We repeated the first pair
using `--literal-start`, still paying the full price of the assignment
check. Both modes face the same remaining work cap. They differ in which
of the two checked, equally scoring representations supplies the first
repair. The independent topology digest stays fixed for each starting
tree. The literal digest changes on reassignment.

| First-round pair | Direct after three calls | Exchange after three calls | Better by one | Both after five |
|---|---:|---:|---|---:|
| Reassigned | 59,490 | 59,489 | Exchange | 59,487 |
| Original literal | 59,489 | 59,490 | Direct | 59,487 |

The direct literal restart reproduced R14's uninterrupted indexed, pair
and current witnesses byte for byte. All three reassigned counterparts
differed. Preserving the physical representation reversed the ranking
at a fixed horizon while leaving the starting topologies and partition
features unchanged. This test varies labels and enumeration order
together. It cannot isolate either mechanism. The two modes used
different optimizer builds, with the same one-tree assignment and
repair operators.

### Persistent rules

A partition is private when exactly one selected input supplies that
child partition at that named parent set. The offline census fixes the
original family. It intersects each private rule's incidence with every
checked descendant, retaining its original owner. It never uses a
descendant to decide privacy. Shared sets appear in another selected
parent, including the complete root set. A counterfactual omission
keeps the original definition of privacy.

| Exchange family | Continuation | Private sibling rules at start | Of those at shared sets | Retained at end | Newly acquired from those siblings |
|---|---|---:|---:|---:|---:|
| First | Direct | 0 | 0 | 0 | 0 |
| First | Exchange | 21 | 3 | 21 | 0 |
| First | Omit current | 9 | 2 | 9 | 0 |
| First | Omit wide | 12 | 1 | 12 | 0 |
| Second | Direct | 0 | 0 | 0 | 0 |
| Second | Exchange | 15 | 5 | 15 | 0 |

All sibling rules present in those initial trees survived to the final
witnesses. The full first exchange began with 83 of 118 rules private
to the direct parent. It kept 82 and acquired three others. The two
omission trajectories also acquired three direct rules each. Counts
alone cannot tell us whether this convergence arose through the same
subsequent moves. No individual private sibling rule explains the
one-point lead at step three. The two single omissions have disjoint
private sibling sets and the same score.

Pruning illustrates why counts need a fixed reference family. Before
removing the redundant leader, the two selected siblings supplied 12
and 11 private rules. After removal, their counts rose to 36 and 34.
The entire grammar and even the winning bytes stayed unchanged. Use a
fixed pre-pruning family to interpret historical observations, or record
the owners of each rule explicitly when transferring across time.

### A second SPR leader

The protected run from the 59,522 control also produced a distinct first
exchange tied with its direct parent. We restarted both exact literals
from 59,496 and UA 1 for one matched cycle. They both went through
59,488, 59,487, 59,479 and 59,479. Work including assignment was
5.706 and 5.708 billion respectively. The pre-pruning sibling set
contributed 42 private rules to the exchange, including five at shared
sets. All 42 remained at the end. The direct path acquired none.
This second test provides another instance of a structural difference
persisting without a measurable difference in score.

### A separate scout pair

We also tested the [polished middle and wide scouts](../../ogi-phylo-results/startmat-radius-band-comparison/REPORT.md#deferred-chart-scout-follow-up)
from a different Startmat search. Both began at 59,558 with UA 2.
Before launching either trajectory we [recorded the prediction](../../ogi-phylo-results/larch3-r15.yQd8R5mf/founder/scout-inputs/forecast.txt)
that the tree carrying more private partitions in this pair would fare
better. The parent sets shared by two trees cannot break a tie in this
test. Wherever their partitions differ on a shared set, each tree
contributes exactly one private rule. Both had four.

| Scout | Private rules | Retained | Indexed | Pairs | Current | Wide | Search work, B |
|---|---:|---:|---:|---:|---:|---:|---:|
| Middle | 41 | 36 | 59,550 | 59,549 | 59,541 | 59,534 | 7.638 |
| Wide | 39 | 34 | 59,550 | 59,549 | 59,542 | 59,535 | 7.395 |

The count correctly ranked the two scouts after the third and fourth
repairs. Both stopped during the next indexed attempt. The last checked
trees include one UA change. Each tree kept all four private alternatives
at shared sets. This is one additional pair from the same observation
matrix. The timing of the earlier crossover makes broader claims about a
one-point advantage premature.

## What to test next

Keep the sequential incumbent and reserve its next full cycle. The first
exchange delayed both direct winners by about 5.74 billion units and
never improved their endpoint in these runs. A useful next test would
compare an exchange launched after the first flat cycle with a matched
direct restart. Cross internal assignment and node order separately on
each tied topology. Block evaluation by independent upstream search and
predict the score difference after a fixed sequence and a fixed work
budget. A forecast that changes sign under cost-neutral relabeling needs
to include that choice or average over it. Credit only strict gains
after charging both the forecast and the construction of alternatives.

## Measurement and reproduction

Each command uses one thread, one logical CPU, 8 GiB and 3,600 seconds.
Commands overlapped on a shared machine and in some cases shared a CPU.
The two literal restarts moved to newly available CPUs for their final
steps, still with one logical CPU each.
Frequency varied down to roughly 399 MHz. Compare metered work and
completed events. The [checkpoint table](benchmark-r15-startmat-checkpoints.tsv)
carries the last checked minimum forward through the common budget.
An unsuccessful attempt still consumes work. A checkpoint does not
simulate a new controller invocation with a different cap.

Each primary trajectory receives 30 billion units over six rounds.
One fifth is reserved for its final census, leaving 24 billion for
assignment, repair, publication, selection and exchange. Each tied
continuation receives 12 billion, leaving 9.6 billion for search. The
59,496 pair has a one-round limit. All other tied runs allow three rounds.
Intake, independent checks and research analyses have
separate meters. The R14 Live comparison includes its own post-search
diagnostics in elapsed and CPU times. They cannot influence its scores.

The [profile replay](benchmark-r15-startmat-replay.sh) links back to a
[frozen R12 checker](benchmark-r14-startmat-check.cpp). It reopens every
credited event and winner against the raw source, matches 33,039 named
observations and the reference, and sums the 29,903 column totals.
All 122 profiles across 15 new trajectories passed. This includes
repeated source and winner checks.
The [certificate driver](benchmark-r15-startmat-pin.sh) independently
pins and replays each new primary winner. The
[private-rule census](benchmark-r15-startmat-private.cpp) reads the
frozen R14 exact named partition dictionary. It checks full covers and
child lists after lookup. These analyses run outside the optimizer.

The [suite](benchmark-r15-startmat-suite.sh) uses the installed R14
executable for the new sequential controls, tied restarts and historical
scouts. It uses two pinned R15 development builds for protected and
literal starts. R14's Single and Live trajectories on the 59,531 leader
are reused from their checked archive. The suite can run serially.
Use a fresh destination and an available CPU.

~~~bash
A=$HOME/github/ogi-phylo-results
E=$A/larch3-r15.yQd8R5mf/founder
D=$(mktemp -d)
publication/benchmark-r15-startmat-suite.sh "$A" "$E" "$D/runs" 0
~~~

To audit the archived comparisons without rerunning the searches,
use the [report checker](benchmark-r15-startmat-report.pl) with core
Perl modules.

~~~bash
publication/benchmark-r15-startmat-report.pl \
    "$A/larch3-r14.Gf6cTdtK" "$E" "$D/checked" full
for table in summary ties rounds checkpoints incidence shared; do
    cmp "$D/checked/$table.tsv" "$E/full/$table.tsv"
done
~~~
