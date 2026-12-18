# R13 Startmat repair trajectories

## Results on the pinned leader

The [paired replay](../../ogi-phylo-results/larch3-r13.0nYf7N7K/startmat/leader-replay/summary.tsv)
checked both primary witnesses on the original named observations. **The
single trajectory finished six points lower than Diverse.** None of the three runs matched R12's
59,483 cold result, the earlier 59,422 search, or the prepared donor record
of 59,406. All three witnesses have UA charge one. The gap column uses the
[separate R5 lower bound of 52,783](R12.md#startmat-from-one-founder).

| Arm | Verified tree | Gain | Gap | Wall s | CPU s | Search work, billions | Audit work, millions | Novel | Productive | Retained |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Single | 59,487 | 44 | 6,704 | 308.16 | 299.91 | 13.507 | 173.8 | 468 | 468 | 466 |
| Diverse | 59,493 | 38 | 6,710 | 617.64 | 608.93 | 19.449 | 224.7 | 477 | 477 | 419 |
| All | 59,500 | 31 | 6,717 | 628.68 | 628.06 | 15.721 | 190.1 | 474 | 474 | 347 |

The [event lineage](../../ogi-phylo-results/larch3-r13.0nYf7N7K/startmat/leader-replay/lineage.tsv)
shows why the immediate exchange gain alone can be misleading. The first
assignment and first indexed repair were byte-identical across the two
arms. All subsequent controls started from the same 59,531 leader.

| Round | Single after sequential repairs | Diverse best individual | Diverse after exchange | Exchange gain | Parents selected / considered |
|---|---:|---:|---:|---:|---:|
| 1 | 59,506 | 59,522 | 59,508 | 14 | 4 / 5 |
| 2 | 59,489 | 59,500 | 59,493 | 7 | 4 / 6 |
| 3 | 59,487 | Censored | — | — | — |
| 4 | 59,487 | — | — | — | — |

Single repriced after every strict gain. By the end of the second round
it had spent 11.694 billion units including assignment, compared with
18.012 billion for Diverse. The latter uncovered nine more clades on
strictly improved trees, but 47 fewer survived in its final witness.
All novel clades met the broad productive criterion. The retained set
distinguished the two histories more clearly. These are descriptive
counts from one leader, insufficient to establish a forecasting rule.

The [unfiltered replay](../../ogi-phylo-results/larch3-r13.0nYf7N7K/startmat/all-replay/summary.tsv)
finished at 59,500. All and Diverse produced byte-identical verified trees
for every shared stage, including the first exchange at 59,508. Diverse
excluded only the initial parent from that five-input menu. Exchange itself
cost 1,432,624,748 units versus 1,449,181,338 unfiltered. Exact selection
cost another 84,316,726, a net increase of 67,760,136 units. All timed out
verifying the second side repair in round two before that round's
exchange. The seven-point difference between the two final trees cannot
be attributed to selection.

Single stopped after a full flat menu. Diverse exhausted its repair
window during verification of the third round's indexed proposal.
That quote has no score credit. Processor frequency dropped to roughly
399 MHz during parts of the study. The unequal consumption and censoring
limit timing comparisons, though both arms completed the first two
rounds. The upstream leader acquisition cost is excluded throughout.

The archive's `pilot` directory is a preliminary one-round run at
59,497 before mandatory fixed-topology reassignment was added. It is
excluded from this comparison. The miniature tests include a four-change
input with nonminimal labels, where reassignment alone gives three.

The appended `All` switch was built after the primary pair. Editing the
driver to add this third arm while the first script was running caused a
shell parse error after both primary solvers had returned and written their
statuses. The input checksum check was rerun successfully. The archived
verification directories contain the three independent witness replays.

## Design

The [R12 search](R12.md#startmat-from-one-founder) showed that combining
siblings can beat the best individual input. Its two leaders had different
scores. Here the primary arms start from the **same checked R12 SPR
leader**, with tree score 59,531 and UA charge 2. This is a warm comparison.
No arm receives an archived repaired sibling or a lower-bound proof.

The input is `startmat/founders/search/spr-leader.pb` in the
[R12 archive](../../ogi-phylo-results/larch3-r12.SDetaCcP/startmat/).
Every trajectory first pays for reassignment on this one topology.
This handles physically stored ancestral labels which need not minimize
the tree's score. Each repair runs the native checked producer and preserves
the strongest feasible literal even when a later job runs out of budget.

* **Single** immediately takes the cheapest checked tree as the next
  parent. It cycles through indexed releases, paid pairs, current repairs
  and wide repairs until a flat cycle or the cap.
* **Diverse** freezes the parent and prices the same menu on independent
  siblings. Later rounds can also continue two side branches by indexed
  repair. Before exchanging, it keeps the best tree and greedily adds up
  to three trees that cover the most as yet unrepresented proper internal
  clades. Lower score breaks coverage ties. An input adding zero clades is
  skipped. This is a heuristic. An alternative with no new clades can
  still provide a distinct partition of its children.
* **All** uses the same frozen-parent schedule as Diverse and exchanges
  the complete byte-distinct family. Independently evolving lineages
  after the first selection can affect all subsequent results.

The comparison uses one pinned CPU per arm. Siblings are evaluated serially
within each arm, so parallelism cannot buy more repair attempts. Each arm
has 720 wall seconds, a 720-second process CPU ceiling, 8 GiB, six rounds
and 30 billion units. Repair search and publication, selection, and compact
exchange share 24 billion units. Six billion are reserved for a final
clade census. Intake and independent rescoring have separate meters.
The native controller reserves publication time, and search can stop early.
Equal ceilings do not imply equal consumption.

### How clades are counted

The [native exchange dictionary](../src/larch3_plateau_exchange.cpp)
matches leaf names, aliases and observations, interns exact sorted sets
of leaf ranks and checks equality after hash lookup. The comparison
ignores singletons, the full leaf set, sibling order and internal labels.
It includes clades separated by zero-change edges. The final audit rereads
every checked candidate including rejected siblings.

* **Novel** counts distinct clades absent from the pinned input.
* **Productive** counts the novel clades that occur on any literal with
  a strictly lower score than that input.
* **Retained** counts productive clades present in the published winner.
  These counts describe co-occurrence with gain. They do not assign
  individual causal effects to clades.

The upstream R12 SPR ledger records zero completed drift pulses.
`--refine` bypasses SPR, so no arm offers a fresh drift observation.
The same native controls also accept `--founders` in place of `--refine`
for future founder searches. The trajectory report distinguishes eligible
SPR runs and records completed leader drift pulses.

### Next comparison

Keep the sequentially repriced branch alive alongside siblings. At each
budget checkpoint measure the best score the next direct pass obtains
and compare that outcome with the exchange. A candidate clade matters
when it enables a useful alternative partition of a named leaf set.
Counting novelty alone does not capture those partition rights. A small
leave-one-parent-out exchange on the frozen siblings would measure which
inputs actually change the attained score. Such measurements can inform a
later schedule without treating every clade that survived a gain as its
cause.

## Reproduction

Use an R13 production binary in `L`, the result archive root ending in
`larch3-r12.SDetaCcP` in `R12` and an existing empty directory in `D`.
Choose distinct available CPUs. The commands below run the paired arms
and the additional unfiltered control in separate directories.

~~~bash
publication/benchmark-r13-startmat.sh "$L" "$R12" "$D/pair" leader 1 3
publication/benchmark-r13-startmat.sh "$L" "$R12" "$D/unfiltered" leader - - 5
publication/benchmark-r13-startmat-replay.sh "$R12" "$D/pair" "$D/pair-replay"
publication/benchmark-r13-startmat-replay.sh "$R12" "$D/unfiltered" "$D/unfiltered-replay"
publication/benchmark-r13-startmat.test.sh "$L" "$D/test"
~~~

The driver also accepts `pilot` for one round at the 59,497 exchange
winner and `owner` for the six-round comparison at the 59,520 parent.
The replay driver checks ancestry and charges, pins each new witness on
the original 59,946 input with the archived R12 executable, and independently
replays the resulting receipt. It writes `lineage.tsv` and `summary.tsv`.
The historical 52,783 lower comes from a separately checked R5 source.
The two endpoints can be paired only after matching the named observations
and fixed reference. Prepared donors, including the two 59,408 trees behind
the 59,406 record, remain outside these runs.
