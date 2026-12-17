# R7 · Choosing structural partitions and resuming integer proofs

17 December 2026 · [R6 controls](PARTITIONS.md) · [Paired harness](benchmark-banks.md) · [Archive](../../ogi-phylo-results/larch3-banks.eLMNkfgH/)

**The largest native improvement was d3, from 7,872 to 7,913.**
The [owner register](BANKS.tsv) identifies the proof for each endpoint.
All five cases still fall short of their historical lower bounds. The
[strict comparison](../../ogi-phylo-results/larch3-banks.eLMNkfgH/strict.code)
therefore failed. Keep the new controls in research until a fixed-cost
comparison supports changing the publication defaults.

| Case | Verified tree | Historical LB | R6 native | R7 native | Change | Shortfall to history | Tree gap |
|---|---:|---:|---:|---:|---:|---:|---:|
| d1 | 11,870 | 11,015 | 10,996 | 10,996 | 0 | 19 | 874 |
| d3 | 9,364 | 7,938 | 7,872 | 7,913 | +41 | 25 | 1,451 |
| d4 | 14,227 | 11,044 | 11,024 | 11,025 | +1 | 19 | 3,202 |
| d7 | 4,247 | 4,247 | 4,243 | 4,245 | +2 | 2 | 2 |
| d10 | 629 | 628 | 612 | 613 | +1 | 15 | 16 |

These are maxima across budgets. The d7 improvement came from extra
work with the previous executable. The last four points on d3 and the
one point on d4 came from additional continuations. Only the d10 gain
was isolated in a matched comparison with the previous native maximum
as the parent.

## Experiment

We used the five R5 founder-derived literal trees with unfinished native
proofs, the R6 native results and the [historical register](../docs/atg/horizons_intervals.tsv).
The supplied tree fixes an upper bound and can guide discovery. The proof
covers all topologies for the same observations and fixed reference with
free internal states. The optimizer did not run in this experiment.

The [native changes](../README.production.md) are in `5d32ad2d`. The paired
harness is in `4c6698dd`. Only a separately replayed proof earns a lower
bound. The highest verified endpoint across different budgets is useful
for tracking reconstruction. Compare matched arms to attribute an effect
to a policy.

## Which partition is worth continuing?

The [worker schedule](../../ogi-phylo-results/larch3-banks.eLMNkfgH/banks/order.tsv)
rotated opening order across cases, pinned each case to one CPU and
reversed the continuation order on d3. Each opening received 30 billion
production units, including a 6 billion starter allocation. Selection
used the verified bound after the opening, with ties broken by the last
packing charge, gain per discovery unit and a fixed policy order. All
three winners were strict. Two independent 32 billion unit continuations
received the same winning directory. One also had a donor. The R6 binary
ran one opening and continued its own state.

| Case | Classic | Early | Challenger | Selected | Donor | Alone | With donor | R6 opening → continuation |
|---|---:|---:|---:|---|---|---:|---:|---:|
| d1 | 10,963 | 10,992 | 10,996 | Challenger | Early | 10,996 | 10,996 | 10,992 → 10,992 |
| d3 | 7,810 | 7,854 | 7,887 | Challenger | Early | 7,908 | 7,909 | 7,854 → 7,860 |
| d4 | 10,970 | 11,003 | 10,956 | Early | Classic | 11,013 | 11,014 | 11,003 → 11,013 |

On d3 the challenger already led early by 49 points at the initial
structural check, 7,835 against 7,786. It led by 33 after spending the
rest of the opening budget. A fresh challenger alone beat the previous
native best of 7,872. On d4 its opening lost 47 to early. A single
replacement default would sacrifice that case.

The [donor reader](../src/topology_certify_transfer.cpp) checks the frame,
dimensions, observations and reference. It extracts original site sets
and shared tip panels, recomputes their debits from the observations and
compares them to current prices. This procedure never credits a donor's
claimed score, old cut indices or search state. A malformed donor can be
discarded while the recipient keeps its checked proof. The first round
spends at most one eighth of its remaining work, capped at two billion
units for transfer, and proposes at most 512 candidates.

| Case | Donor supports | Proposed | Strictly violated | Added | Transfer work | Verified difference |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 6,378 | 512 | 512 | 512 | 1,371,221,681 | 0 |
| d3 | 5,897 | 260 | 238 | 260 | 75,677,401 | +1 |
| d4 | 3,922 | 81 | 14 | 81 | 89,746,307 | +1 |

On d1 the transfer search reached its limit before completing a priced
round. The additions counter measures proposals merged during search,
including work that may be lost at an interruption. On d3 the independent
continuation earned 7,908 with a packing. Transfer earned 7,909 with a
single integer leaf. On d4 the extra point came from the packing.
Counting violated constraints alone would have predicted the wrong order.

Each portfolio policy pays for all three openings and one continuation,
a cap of 122 billion production units. The single R6 policy has 62 billion.
The [cost table](../../ogi-phylo-results/larch3-banks.eLMNkfgH/banks/comparison.tsv)
charges 115.01, 102.42 and 112.61 billion actual units for the portfolio
with transfer, against 56.53, 57.94 and 57.15 for R6. Only the two
continuations from each common parent isolate the effect of enabling
transfer on that parent. The [stage records](../../ogi-phylo-results/larch3-banks.eLMNkfgH/banks/stages.tsv)
include separate verification charges. The 1,200-second watchdog allowed
work-based comparisons on a shared host with substantial CPU throttling.
These runs offer no estimate of idle-host speed or variance across seeds.

### Additional continuations

We gave each of three lineages another 72 billion units. These calls
used the final native executable and had no matched no-donor control.

* [d1](../../ogi-phylo-results/larch3-banks.eLMNkfgH/continue-d1/producer.json)
  resumed the R6 best with the new challenger as donor. It priced 512
  violations but finished no new round. A [separate restart](../../ogi-phylo-results/larch3-banks.eLMNkfgH/sparse1b/producer.json)
  from the challenger proof alone with the early donor finished three
  rounds, reached an exact packing charge of 10,996 and tried 67 integer
  nodes. Both kept 10,996. They differ in parent as well as history.
* [d3](../../ogi-phylo-results/larch3-banks.eLMNkfgH/continue-d3/producer.json)
  continued the 7,909 transfer result with the classic donor. It added
  44 rows, achieved a charge of 7,911.89556736 and excluded the next
  integer score with a single leaf. The verified endpoint was 7,913.
* [d4](../../ogi-phylo-results/larch3-banks.eLMNkfgH/continue-d4/producer.json)
  resumed the 11,024 R6 proof with the early donor. It added 54 rows
  and completed three rounds for a checked packing of 11,025. The paired
  fresh portfolio alone fell ten short of the prior native result.

## d7 · Separating useful proposals from search outcomes

The [targeted generator](../src/topology_certify_growth.cpp) follows paid
supports through equivalent site patterns, examines one or two incidence
steps and tests network connectivity at widths four, six and nine.
[Panel search](../src/topology_certify_shape_search.cpp) additionally
prices triples on five to seven tips and screens for information beyond
their pairs. The controller leaves both searches opt-in.

Both branches of each comparison had 120 billion units, a 1,200-second
watchdog and `--branch-percent 0`. Each row starts from exactly the
same proof and discovery file as its control. The second parent was the
R6 executable's result on the first row.

| Start | R6 binary | Targeted | Extra projections | Extra panel rows | Last charge with targeting |
|---|---:|---:|---:|---:|---:|
| 4,243 | [4,245](../../ogi-phylo-results/larch3-banks.eLMNkfgH/control7/producer.json) | [4,244](../../ogi-phylo-results/larch3-banks.eLMNkfgH/targeted7/producer.json) | 95 | 292 | 4,243.56330493 |
| 4,245 | [4,245](../../ogi-phylo-results/larch3-banks.eLMNkfgH/control7b/producer.json) | [4,245](../../ogi-phylo-results/larch3-banks.eLMNkfgH/targeted7b/producer.json) | 29 | 19 | 4,244.99999061 |

The first control completed five rounds, the targeted arm four.
The second control ended at 4,244.99998975. A [one-hop pilot](../../ogi-phylo-results/larch3-banks.eLMNkfgH/f7/producer.json)
with different sampling reached 4,245 on the earlier parent. These
observations justify keeping the policies separate. A further
[compact integer search](../../ogi-phylo-results/larch3-banks.eLMNkfgH/compact7/producer.json)
from the second control found four full-bank surviving assignments and
added no proof point. Survivors are feasible relaxation points. Their
existence alone establishes nothing about realizable trees.

### What did the generators contribute at the same prices?

The [diagnostic](../../ogi-phylo-results/larch3-banks.eLMNkfgH/attr7b/producer.json)
took the 4,245 parent, fit its existing constraints and compared new
projections at those prices. The [attribution code](../src/topology_certify_attribution.cpp)
groups equal site supports, identifies the strongest debit, retains
joint credit on ties and allows the remaining families to supply a
weaker version in a deletion experiment. Every fit keeps the original
active constraints. New shared-tip rows and new cuts are excluded.
The base fit, union and five refits all converged. The diagnostic
spent 18.73 billion units on attribution within a total discovery cost
of 38.02 billion. The base charge was 4,244.55272390. The union reached
4,244.73635243, paying 115 of 3,173 distinct new projections.

| Omitted family | Distinct strongest offers | Paid in union | Union charge minus refit |
|---|---:|---:|---:|
| Network repricing | 24 | 5 | 0.01161618 |
| Wedges | 224 | 25 | 0.00941371 |
| Exchange | 2,048 | 27 | 0.02919695 |
| Growth | 848 | 49 | 0.06698903 |
| Targeted | 29 | 9 | 0.01810236 |

No offers tied across families in this sample. The effects need not add.
Targeting has a high fraction of paid offers, while ordinary growth has
the largest effect on this charge. The diagnostic produces no new proof.
An [earlier pilot](../../ogi-phylo-results/larch3-banks.eLMNkfgH/attr7/producer.json)
on the 4,243 parent used the previous sampler and paid only one of
eleven targeted offers. The two samples also differ in parent state.

### Which d7 constraints are still missing?

The [offline historical comparison](../../ogi-phylo-results/larch3-banks.eLMNkfgH/diagnosis/README.md)
checked which directly paid historical supports the 4,243 bank could
match, including equivalent copies of patterns. None of the 212 six-site
and 144 nine-site projections matched at equal or higher debit, even
though the bank contained 19,756 and 15,105 diversity rows at those
widths. Other combinations of constraints may imply similar bounds.

A diagnostic linear program on previously paid rows gave one price per
equivalent pattern class. Of 107 historical six-site projections with
positive margin at those prices, only 27 admitted any growth order from
one free anchor under an optimistic model of greedy selection. At least
52 required a strictly negative intermediate margin. These are counts at
one set of prices on a restricted bank. The analysis used Python and
SciPy offline. No historical supports or prices entered the native
generator or replay. The order analysis for nine sites was left open.

## d10 · Separating bank size from proof strength

The earlier sparse search stalled at 612. Repeating the R6 executable
with 40 billion units and `--branch-percent 100` produced the same
[discovery file](../../ogi-phylo-results/larch3-banks.eLMNkfgH/control10/run/discovery.bin)
byte for byte. The [compressed log](../src/topology_certify_branch.cpp)
encodes row gaps and exact multipliers with variable-length integers,
accepts the older fixed-width format and keeps a prefix of complete
records. It still checks the bank fingerprint and recomputes leaf
payments. The 8 MiB limit is unchanged.

[Starting from the old prefix](../../ogi-phylo-results/larch3-banks.eLMNkfgH/long/progress.tsv),
the first call rechecked 3,439 splits and 3,422 leaves and added 441
nodes. The new 7,302 records used 2,901,788 bytes. Nineteen further
calls reached 15,536 records. On the next call a surviving assignment
triggered a pre-existing error when branching preceded the first
pricing round. The search had no growth width. We excluded that failed
discovery. With the width initialized, the [same restart](../../ogi-phylo-results/larch3-banks.eLMNkfgH/repaired10/producer.json)
generated 381 growth proposals and saved 15,771 records. The proof
remained at 612. The [CLI regression](../tests/topology_certify/production_branch.cmake)
reproduces this failure on an 18-tip input.

### Compact versus full

A different test kept all 43,966 constraints of the [R5 parent](../../ogi-phylo-results/larch3-reconstruction.NDxMK0g2/growth/s0-d10/pass-2/run/)
available and varied the inequalities used by integer search.
Both arms began at 612, obtained a first fit of 611.92060554 and
had 64 billion production units with `--branch-percent 100`.

| Branch policy | Rows | New nodes | Leaves | Branch work | Total work | Verified LB |
|---|---:|---:|---:|---:|---:|---:|
| [Full](../../ogi-phylo-results/larch3-banks.eLMNkfgH/full10/producer.json) | 43,966 | 17 | 7 | 44,048,028,152 | 53,769,287,876 | 612 |
| [Compact](../../ogi-phylo-results/larch3-banks.eLMNkfgH/compact10/producer.json) | 505 | 111 | 56 | 1,020,859,725 | 10,743,430,136 | 613 |

The [compact bank](../src/topology_certify_branch_bank.cpp) keeps paid
rows, basis rows, nearby constraints and the transitive dependencies
of retained cuts and virtual operands. It remaps indices before search.
Excluding all assignments in this relaxation also excludes every
assignment in the full bank. Conversely a survivor must pass every
omitted inequality to count as a full-bank survivor. Violations cause
a repair. The final candidate requires independent replay of the
ordinary version 6 proof. The smaller bank paid for restoring the large
parent too. The full search stopped before it could settle the same
question. A [second compact run](../../ogi-phylo-results/larch3-banks.eLMNkfgH/confirmed10/producer.json)
with the final executable reproduced the identical proof bytes.

### Repeated restarts at 613

A fresh continuation from the 613 proof alone uncovered a [two-step cycle](../../ogi-phylo-results/larch3-banks.eLMNkfgH/deeper/progress.tsv).
One pass recorded 954 nodes with 385 rows. The next rechecked those
records, repaired the bank and saved 145 nodes with 446 rows. Rebuilding
the repaired set from scratch required more nodes than a single call
had left. The two discovery files then alternated byte for byte. We
stopped the pilot after observing repeated cycles.

A compact log now carries a bit mask of retained row ordinals and the
two original bank dimensions when there is room. On matching dimensions
it restores optional rows alongside the mandatory rows. Dependencies
are rebuilt, numerical hints can be discarded and every leaf still
requires exact replay. The mask has no authority over a certificate.

[Thirty restarts](../../ogi-phylo-results/larch3-banks.eLMNkfgH/repeat/progress.tsv)
from the same 954-node prefix used 40 billion units per call as an
upper limit. The second restart recalled 286 additional rows. The
third kept all 499 rows and passed the earlier cycle. Across the 30
calls the solver processed 20,218 fresh nodes, rechecked 16,046 leaves,
and made 11 repairs covering 450 omitted violations. These counts
include work on successive relaxations. The prefix can shrink when
the matrix changes. At pass 16 a full-bank survivor triggered fresh
generation. The bound stayed at 613.

The adaptive controller switches bank policy after the byte cap
prevents another complete record. These real runs encountered survivors
or changed relaxations before a natural second saturation. A separate
[scheduler fixture](../../ogi-phylo-results/larch3-banks.eLMNkfgH/switch-fixture.sh)
set the saturation flag on private copies, refreshed the discovery
checksums and checked both switch directions. That test earns no
experimental credit. The [native codec test](../tests/topology_certify/production_branch.cpp)
also forces a genuine overflow with a small byte allowance.

## Qualification and reproduction

The [replay register](../../ogi-phylo-results/larch3-banks.eLMNkfgH/verified.tsv)
covers 102 run records and 27 distinct proof digests, including old
controls and diagnostic runs. Each record matches its source, reference,
observations, tree value, UA contribution and proof digest. Replays
used just the source and proof with an empty executable search path.
[Archive notes](../../ogi-phylo-results/larch3-banks.eLMNkfgH/notes.md)
identify the intermediate producer binaries, excluded runs, helper
scripts and the final verifier. The matched opening campaign predates
the compact repair mask. We did not rerun every producer after adding
that mask. The historical comparison is a separate check on the verified
endpoints.

The [435-file export](../../ogi-phylo-results/larch3-banks.eLMNkfgH/source-test.log)
agreed with a temporary synchronization of the reviewed public main.
We built the standalone export with Python discovery disabled, GCC 17,
libogi `35fb1a5` and Ckit `1719a57`. After the repair-mask change we
updated the isolated tree from a fresh clean export and repeated
[qualification](../../ogi-phylo-results/larch3-banks.eLMNkfgH/requalify.log).
All 57 production tests passed, including the small branch-only
survivor, legacy checkpoint, repaired compact restart, donor, panel
and attribution regressions. The installed ELF imports only `libc.so`.
The installed executable matched the in-tree build, with SHA-256
`cab14732e4c3ef51f775042715e74ad3bfcddb68c469b4cb0d04c0ccb7d9c572`.
The [research build](../../ogi-phylo-results/larch3-banks.eLMNkfgH/research-tests.log)
passed 110 targeted tests. The complete research suite was outside
this run. The [paired harness tests](../../ogi-phylo-results/larch3-banks.eLMNkfgH/banks-test.log)
and [d5 and d10 fixed-input tests](../../ogi-phylo-results/larch3-banks.eLMNkfgH/bench-final.log)
also passed.

The [source archive](../../ogi-phylo-results/larch3-banks.eLMNkfgH/larch3-native-source.tar.gz)
and [Linux x86-64 musl package](../../ogi-phylo-results/larch3-banks.eLMNkfgH/larch3-native-linux-musl.tar.gz)
are local research artifacts. Both extracted trees match their originals.
The [package checksums](../../ogi-phylo-results/larch3-banks.eLMNkfgH/packages.sha256)
and [run checksums](../../ogi-phylo-results/larch3-banks.eLMNkfgH/SHA256SUMS)
are available for verification. Both public worktrees remain unchanged.

## Next experiments

1. On d7, reserve a fixed fraction of projection checks for unions of
   two three-site groups or a three-site and a six-site group. Allow a
   negative intermediate margin. Score the actual joined pattern cells,
   then exchange one site. Compare to the same number of single-anchor
   checks, followed by identical packing and integer budgets. Include
   the new generator in the frozen-price comparison. Withhold historical
   supports from every search.
2. On d1, d3 and d4, give a single starter the entire portfolio budget
   as a control. Compare shorter trials with transfer batches of 32,
   128 and 512 rows. Measure the first completed refit, bound after the
   next full round and cumulative cost per point. Compare checkpointed
   and proof-only runs from the very same parent. The d1 experiments
   show why counting proposals is inadequate.
3. On d10, test compact search immediately after a costly full-bank
   root fit. When a repair adds constraints, preserve reusable leaves
   by mapping their operands into the enlarged bank and rechecking the
   exact payment. Measure how many exclusions survive that operation.
   Retain the full-bank survivor check and independent proof verifier.
