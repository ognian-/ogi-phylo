# R14 · Following a sequential repair path alongside frozen siblings

18 December 2026 · [Native implementation](R14-founder.md) · [Earlier comparison](R13-startmat.md) · [Donor acquisition](R13-donors.md) · [Archive](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/founder/)

## What the extra alternatives bought

**Single won on the pinned 59,531 leader at 59,487.** Both live exchanges
found a different topology at exactly the direct score. The extra search
left too little work to verify the next indexed repair, which saved two
points for Single on the same input. Single reproduced its R13 witness
byte for byte. It remains four points above the R12 cold result of 59,483,
65 above the earlier 59,422 search and 81 above the 59,406 prepared-donor
record. All three final witnesses include one UA change.

| Arm | Verified tree | Gain | Gap to 52,783 | Search work, B | Audit, M | Intake, M | Omission work, B | Wall s | CPU s |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Single | 59,487 | 44 | 6,704 | 13.507 | 173.8 | 193.4 | 0 | 187.65 | 187.64 |
| Diverse | 59,490 | 41 | 6,707 | 22.405 | 278.6 | 187.4 | 0 | 608.20 | 599.65 |
| Live | 59,489 | 42 | 6,706 | 23.380 | 297.0 | 193.3 | 5.666 | 916.93 | 908.65 |

Elapsed and process CPU times include diagnostics and exclude independent
replay. Throughput varied substantially. Single stopped after a full
flat cycle. Diverse gained three points beyond its previous time-limited
59,493, then reached the verification cap on a round-three side repair.
Live reached that cap on its round-three direct repair. Neither incomplete
attempt receives score credit.

The [complete checkpoint table](benchmark-r14-startmat-checkpoints.tsv)
includes each successful exchange and the grid below.

| Search budget, billions | Single | Diverse | Live |
|---:|---:|---:|---:|
| 4 | 59,522 | 59,522 | 59,522 |
| 8 | 59,506 | 59,522 | 59,506 |
| 12 | 59,489 | 59,500 | 59,506 |
| 14 | 59,487 | 59,500 | 59,506 |
| 18 | 59,487 | 59,500 | 59,489 |
| 22 | 59,487 | 59,491 | 59,489 |
| 24 | 59,487 | 59,490 | 59,489 |

## What the work budget displaced

The [event history](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/founder/comparison/lineage.tsv)
separates the sequential path from the effects of adding a second path.
Single and Live both reached 59,506 at 7,369,885,753 units. The first
frozen menu and exchange took Live to 13,124,716,243 without a further
gain. At 13,134,937,674 units Single had already reached 59,487.

| Live round | Direct score | Exchange score | Selected / available | Added partitions | At shared sets | Cumulative work, B |
|---|---:|---:|---:|---:|---:|---:|
| 1 | 59,506 | 59,506 | 4 / 6 | 94 | 49 | 13.125 |
| 2 | 59,489 | 59,489 | 4 / 5 | 137 | 53 | 23.301 |

The live branch spent 8,539,531,111 units on frozen siblings and
3,067,446,405 on selection and exchange, including 193,061,664 on
selection. These 11,606,977,516 units account for the difference between
the second live exchange and Single's completed second round. Live then
had 699,419,547 units left. Single spent 1,441,334,737 to complete the
next indexed repair. Deferring the second exchange alone would have
left enough work at the observed price.

The [independent profiles](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/founder/live-replay/profiles.tsv)
give different topology digests for the direct and exchange witnesses
in both rounds (events 5 and 9, then 12 and 18). The first tie had a
matched continuation test. Indexed repair reached 59,498 on both paths
(events 10 and 14), again with different topology digests. The remaining
menu had different parents, since the direct path took the gain
immediately. A longer matched continuation could still distinguish those
ties.

## Removing one input from the first live exchange

The [first exchange](benchmark-r14-startmat-omissions.tsv) cost 59,506.
Each diagnostic repeated it with one selected tree removed and the other
three fixed. Private rules are complete child partitions available only
through that parent within these four inputs. “Used” counts the private
rules actually present in the full exchange witness.

| Removed parent | Own score | Private rules | Used | Private at shared sets | Used at shared sets | Reduced score | Loss |
|---|---:|---:|---:|---:|---:|---:|---:|
| Direct after wide, event 5 | 59,506 | 118 | 83 | 19 | 13 | 59,514 | 8 |
| Reassigned leader, event 1 | 59,531 | 0 | 0 | 0 | 0 | 59,506 | 0 |
| Frozen current, event 7 | 59,523 | 12 | 12 | 1 | 1 | 59,506 | 0 |
| Frozen wide, event 8 | 59,522 | 11 | 9 | 3 | 2 | 59,506 | 0 |

Without the direct tree, exchange saved eight over the best remaining
input, 59,522. That benefit still fell eight short of the direct tree
alone. Removing the reassigned leader gave a byte-identical result.
Removing either frozen sibling changed the topology at equal score.
The full witness used 21 of the 23 private rules of these two siblings,
including three at shared sets. Such use tells us which equally good
tree the exchange returned. It does not imply a lower score. Since the
direct input already attains the full exchange score, a zero score loss
on removing any other parent follows from retaining that input.

The reassigned leader suggests a cheap test before sending a family to
exchange. Recompute final rule multiplicities and remove one redundant
parent at a time while preserving every rule and the direct witness.
An input that added rules when selected can become redundant later.
If selection can refill its place, measure both extra work and the
change in available alternatives. Preserve a budget for one more
verified direct repair before choosing any new exchange. A separate
paired test should continue both tied topologies with identical repair
sequences over several leaders and measure delayed gains per unit of
work. This distinguishes useful alternatives from neutral tie breaking.

## What survives

| Arm | Novel proper clades | Retained | Novel partitions | Retained |
|---|---:|---:|---:|---:|
| Single | 468 | 466 | 551 | 546 |
| Diverse | 512 | 447 | 611 | 527 |
| Live | 502 | 437 | 599 | 514 |

All novel entries passed the broad productive criterion below. Both
branching policies saw more partitions than Single and retained fewer.
Single had the highest retention. Ordering the other two by retention
would still misrank them on final score. This single leader supplies no
evidence that maximizing the number of novel or retained partitions
forecasts later savings.

## Experimental design

Every arm starts from the [R12 SPR leader](../../ogi-phylo-results/larch3-r12.SDetaCcP/startmat/founders/search/spr-leader.pb),
59,531 including two changes on the edge from the fixed reference. Every
arm pays for reassignment and subsequent native repair. No arm receives
a repaired sibling, a donor from the historical record or a prior
certificate. SPR is bypassed. The upstream leader had zero completed
drift pulses. Its acquisition cost is outside this warm experiment.

* **Single** immediately follows strict improvements in a fixed sequence
  of indexed, pair, current and wide repairs. A full flat cycle stops it.
* **Diverse** freezes each parent while it explores the same menu.
  Up to two earlier side branches can also receive indexed repair.
  It keeps the strongest tree and chooses up to three further inputs by
  coverage of proper named clades.
* **Live** keeps the sequential trajectory alive across rounds. A second
  path starts from the last exchange, or the reassigned leader initially.
  It evaluates the frozen menu alongside the direct endpoint, paying
  only once for a previously completed call on the same bytes. Selection
  favors alternative child partitions of covered leaf sets, then new
  partitions, then lower score. The best checked tree wins publication.

The two control runs use the installed R13 release. Live uses the archived
R14 optimizer linked with the prior release libraries. The [matched job
audit](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/founder/comparison/matched-jobs.tsv)
checks identity of the input bytes, output or stop, and work for calls
shared across arms.
All 14 completed matched comparisons had identical outcomes and work.
The fifteenth matched input was the capped round-three direct repair.

Each arm has one logical CPU, one thread, 8 GiB, six rounds, 3,600 seconds
of wall time and the same CPU ceiling. The 30-billion-unit work cap sets
aside six billion for the final census. The 24 billion available for search
cover assignment, repair, publication, selection and exchange. The
reported intake meter is separate. The first live exchange also receives
up to eight billion **separate diagnostic units** after primary search.
That work shares the time ceiling. No omission result can enter the search.

The retrospective checkpoints charge every event, including unsuccessful
attempts. At each budget the best checked score through the last affordable
complete event is retained. An arm that stopped early keeps its checked
winner at later checkpoints. The comparison cannot predict how a fresh
run under a shorter cap might reallocate its work.

## Independent checks

The [replay driver](benchmark-r14-startmat-replay.sh) checks parentage,
cumulative work, scores, audit totals and omission order. The
[profile checker](benchmark-r14-startmat-check.cpp) links the pinned
R12 static libraries. It reopens every credited intermediate, the winner
and every checked omission tree against the original 59,946 input.
It compares all 33,039 named observations, the fixed reference and the
sum of 29,903 column scores, including the actual UA once. A separate
R12 CLI process pins the published witness and another replays the
certificate. All 50 profile checks passed across the three histories
(including repeated inputs and published winners). Each new witness
certificate verified with lower bound 48,615. The gap table uses the
[separately verified 52,783](R12.md#startmat-from-one-founder)
on those same observations and reference.

For all three arms a [common offline census](benchmark-r14-startmat-coverage.cpp)
counts exact named leaf sets and complete child partitions using the R14
dictionary. The UA edge contributes no rule. The root partition counts
and the full leaf set is excluded from proper clades. A novel item is
absent from the original leader. It is productive when seen on a strict
improvement over that leader, and retained if it also appears in the
winner. These are associations.

For each selected parent the offline audit subtracts the coverage of the
other inputs from the whole family. A lost proper clade has exactly one
lost partition in that single parent. The difference between lost rules
and lost clades therefore counts unique alternatives at sets still
available to the reduced family. Repeating the subtraction with the full
exchange winner as the fixed anchor gives the private items absent from
that winner. The difference reveals which private items the winner used.
These additional work counters are offline analysis costs.

## Reproduction

The archived R12 build supplies the static libraries and compile flags
for the two offline tools. The checker reads the frozen release headers.
The coverage tool also compiles the R14 partition implementation from
this checkout. Use a new directory and choose available CPU IDs.

```bash
set -euo pipefail
A=$HOME/github/ogi-phylo-results
R=$A/larch3-r12.SDetaCcP
L=$A/larch3-r13.0nYf7N7K/final/install/bin/larch3
E=$A/larch3-r14.Gf6cTdtK/founder
D=$(mktemp -d)
publication/benchmark-r14-startmat-check.sh "$R" "$D/checker"
publication/benchmark-r14-startmat.sh "$L" "$R" "$D/single" single 1
publication/benchmark-r14-startmat.sh "$L" "$R" "$D/diverse" diverse 7
publication/benchmark-r14-startmat.sh "$E/larch3" "$R" "$D/live" live 5
for arm in single diverse live; do
    publication/benchmark-r14-startmat-replay.sh "$R" "$D/checker/check" \
      "$D/$arm" "$D/$arm-replay" 1
done
publication/benchmark-r14-startmat-compare.sh "$D" "$D/checker/coverage" "$D/comparison" 1
```
