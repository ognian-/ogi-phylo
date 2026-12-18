# R14 · Carrying the numerical basis through bank growth

[Growth register](R14-growth.tsv) · [Run and replay driver](benchmark-r14-growth.sh) · [R13 pricing method](R13-fast.md) · [Research archive](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/growth/)

**The incremental solver saved 2.38% of repricing work across the two
paired trials and returned the same certified bounds.** On identical
enlarged banks, changing how the solver starts also changed which rows
received payments. This matters when using payment history to train a
forecast.

## What did a checked restore save?

On the first enlargement of each bank, the two solvers received the
same ordered batch and returned identical rational payments.
Reusing the inverse eliminated one installation pivot for every incoming
basic decision. Those pivots are cheaper than ordinary optimization
pivots. A roughly 20% reduction in pivot count saved about 5.5% of
pricing work. Figures below count only the first enlarged fit, in
billions of metered work units.

| Bank | Added rows | Initial keys absent from payments | Pivots rebuilding | Pivots reusing | Work rebuilding | Work reusing |
|---|---:|---:|---:|---:|---:|---:|
| d3 | 668 | 2,074 of 2,587 | 13,270 | 10,683 | 69.863 | 66.063 |
| d4 | 628 | 1,331 of 1,693 | 8,102 | 6,409 | 22.639 | 21.377 |

Both second batches also matched in full, including row order. Searches
can diverge after a restart. On d3, the second enlarged fit **cost more**
with reuse, 68.578 versus 67.213 billion work units. On d4, reuse cost
24.835 versus 25.549 billion. The table combines both enlarged fits.
Total work also includes opening, initial pricing, generation and history.

| Bank | Mode | Added | Repricing, billions | Total, billions | Final payments | Checked charge | Verified LB |
|---|---|---:|---:|---:|---:|---:|---:|
| d3 | Rebuild | 1,515 | 137.075 | 148.087 | 535 | 7,952.75033066 | 7,953 |
| d3 | Reuse | 1,515 | 134.641 | 145.652 | 531 | 7,952.75033023 | 7,953 |
| d4 | Rebuild | 1,499 | 48.187 | 75.432 | 359 | 11,044.63541466 | 11,045 |
| d4 | Reuse | 1,499 | 46.211 | 73.457 | 364 | 11,044.63541460 | 11,045 |

All four restore attempts succeeded. On d3, 5,241 incoming slots
contained 5,188 decision basics, including 4,164 reconstructed at
zero. The corresponding d4 counts were 3,429, 3,399 and 2,679.
Translation, inverse checks and basis bookkeeping took 0.141 and 0.070
billion units, included above. The combined saving in total producer
work was 1.97%. Wall time is inconclusive given host contention. The
option remains experimental.

## How stable is a payment label?

On d3 the two final slates agreed on 487 of the 579 distinct rows paid
in at least one path. On d4 they agreed on 333 of 390. That leaves
**92 and 57 rows** with different payment labels even though the checked
charges differed by less than one millionth. The first enlarged fits
had identical payments on 511 and 358 rows respectively.

The disagreement concentrates in exactly the outcome a temporal forecast
would like to predict. Among rows available after the first extension
with no observed payment through that fit, **31 of 92 on d3 and 17 of
49 on d4** received a first payment in both paths, conditional on being
paid in at least one. This includes rows added in the first batch. For
rows paid one fit earlier, the corresponding counts were 439 of 459 and
302 of 314. These are overlaps of positive labels. Rows absent from both
final slates are outside each denominator.

| Frame 2 payments by prior history | d3 both | d3 rebuild only | d3 reuse only | d4 both | d4 rebuild only | d4 reuse only |
|---|---:|---:|---:|---:|---:|---:|
| Paid at frame 1 | 439 | 12 | 8 | 302 | 5 | 7 |
| Paid at 0, unpaid at 1 | 9 | 5 | 2 | 5 | 2 | 5 |
| Inherited, unpaid at 0 and 1 | 26 | 27 | 29 | 17 | 14 | 15 |
| Added at 1, unpaid at 1 | 5 | 2 | 3 | 0 | 1 | 2 |
| Added at 2 | 8 | 2 | 2 | 9 | 4 | 2 |

For temporal prediction, score rows paid in both fits separately from
rows paid in just one. Report the resulting range of forecast accuracy
before comparing representations. A positive payment can be sensitive
to the solver's path. Establishing necessity requires a separate fit
with the proposed rows withheld.

## Continuing the control lineages

The four-round follow-ups began at the two **rebuild** endpoints. They
are additional discovery runs outside the comparison. The d3 packing
advanced from 7,952.75033066 to 7,953.06524094, 7,953.37605559,
7,955.36717765 and 7,958.00803280. The last step crossed three integer
thresholds, the highest by only 0.00803280. R13 replay confirmed 7,959.
The four rounds paid 67 additions immediately and 19 for the first time
after a delay. The last fit alone accounted for 13 delayed first payments.

On d4 the first extra round crossed the next threshold. The next three
raised the rational charge to 11,045.87133489 while the replayed lower
bound remained 11,046. The four rounds had 28 immediate and 10 delayed
first payments. Across the two calls on each control lineage, the six
growth rounds cost 420.306 billion producer units on d3 and 194.337
billion on d4. They added 4,809 and 4,641 rows respectively.

Two final rounds on each lineage used the updated R14 executable with
incremental pricing. All four restores passed. Both bounds increased.
These runs have no matched control for the last two rounds, so the
gains belong to the full discovery process. The table charges all eight
rounds in each lineage, from its R13 parent through `base`, `more`
and `tail`. It excludes the separate `reuse` comparison. Work is in
billions of metered units.

| Bank | Added rows | R13 LB | Last charge | Verified native LB | Verified tree | Native gap | Producer work | Verification |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| d3 | 6,384 | 7,951 | 7,960.16958496 | **7,961** | 9,364 | 1,403 | 562.498 | 2.129 |
| d4 | 6,080 | 11,044 | 11,046.12711394 | **11,047** | 14,227 | 3,180 | 252.153 | 2.524 |

The d4 native improvement remains eight below the earlier assisted
proof of 11,055, which included imported research inequalities. The
best-known d4 interval therefore does not change on this evidence.

## Where to look next

Most of the work remains in pivots after installation. A useful next
experiment would measure the support of each normalized pivot row.
The reduced-cost and Devex updates for a decision depend on a dot product
between that pivot row and the decision's coefficients. A zero dot
product leaves both updates unchanged. Use the existing sparse transpose
to mark decisions touching at least one nonzero entry. Recompute the dot
products of marked decisions in the original coefficient order. Compare
the cost of marking plus updating against a full pass and retain the
full pass for dense changes. This test can preserve exhaustive pricing
and final checks while targeting the work incurred on every pivot.

## What changes during growth

Growing the bank adds packing decisions. The budgets on sites and private
occurrences stay fixed. Extending an old packing with zero mass on every
new decision is feasible. A previously valid numerical basis can also
survive the extension, even when many of its decisions have zero mass.
Reinstalling these decisions one pivot at a time costs work before the
first new inequality can earn a payment.

`refit --incremental --rounds N` opts into keeping the inverse in memory
between successive fits in one invocation. The initial fit still has to
construct its basis. The checkpoint format is unchanged. The solver
rebuilds the sparse index, column signatures and pricing state for the
expanded bank. It keeps the old representative when an equivalence
class of capacities splits. Other resulting classes start on their own
slacks. The caller translates the exact slate and ordinary fallback keys.
A separate translation of cached decisions uses one or two insertion
points in the original row order. Two points account for primitives
added before the cuts of each side of a joint bank.

There is a useful way to recover slots in the active inverse. If a
capacity slack has reentered, the corresponding basic variable can
occupy a different slot from that capacity. Order the basic variables
with decisions first and permute the capacities independently with
nonbasic slacks first. This yields

\[
B=\begin{pmatrix}D&0\\E&I\end{pmatrix},\qquad
B^{-1}=\begin{pmatrix}D^{-1}&0\\-ED^{-1}&I\end{pmatrix}.
\]

Keep the inverse rows of basic decisions and the columns of capacities
without basic slacks. Their submatrix is already the required inverse.
The implementation compacts both ordered lists in place, clears vacated
columns and releases unused pages. A genuine zero-valued basic decision
stays in that submatrix. The active limit remains 3,072 slots.

## Checks and fallback

* [The complete refitter](../src/topology_certify_complete.cpp) checks
  the owner, dimensions, insertion extents and cache layout. It validates
  the supplied warm selection on the new bank independently.
* [The simplex solver](../src/topology_certify_repack.cpp) checks the
  product of the current normalized basis with the translated inverse
  against identity with tolerance \(10^{-6}\). It reconstructs quantities
  from the original capacities, rejects nonfinite prices and rejects a
  basic value or remaining slack below \(-10^{-5}\). A successful restore
  starts a fresh Devex reference. `--fast` separately enables screened
  passes between exhaustive pricing passes.
* A failed restore falls back to installing named keys or pricing the
  warm support before the full bank. A failed ratio test or residual
  audit after a nominally converged restored fit allows one retry.
  The final scan checks every row on the original expanded prices.
  A nonbasic inequality allows positive slack. On a restored fit every
  final basic decision must be tight in both directions. The tolerance
  is \(10^{-7}\) after dividing by the largest coefficient magnitude.
* The retry also covers a memory allocation failure during a translated
  solve. Releasing cached pages lets a fresh solver choose a smaller
  stride. Every attempt shares the work and time allowance. Bad inputs,
  arithmetic errors and hard meter stops remain failures. A soft work
  or slot limit can still return a checked partial packing.
* Only the checked rational packing and the replayed receipt confer
  lower-bound credit. The solver keeps the exact incoming payment slate
  if integer conversion loses objective. A numerical stationary point
  on a finite bank cannot certify global tree optimality.

The [native tests](../tests/topology_certify/complete.cpp) exercise both
pricing modes, one and two insertions, a capacity split, zero basics,
compaction across a page boundary and growth into the freed slot.
They damage inverse entries in both directions, substitute a foreign
cache, corrupt extents, force a small memory budget and check malformed
warm payments and hard interruptions.

## Reproduction

The two controls use the R13 installed executable. The paired trials add
`--incremental` under the R14 research build. All start with `--fast
--history` and the same frozen source, proof and discovery state within
each pair. Two growth rounds get 400 billion producer units per arm.
A separate four-round continuation starts at each **control** endpoint
under R13 with 500 billion more units. A final two-round continuation
uses the checked R14 executable with `--incremental` and 400 billion
more units from each four-round endpoint. Each call has 4,096 MiB, 3,600
seconds and 100 billion independent verification units. Costs exclude
construction of the R13 starting points. Verification and audit replay
are separate from producer work. Host load varied across runs.

From the research checkout, replay and collect the eight archived trials
into an unused directory with

~~~bash
A=$HOME/github/ogi-phylo-results
S=$A/larch3-r13.0nYf7N7K
E=$A/larch3-r14.Gf6cTdtK
TAIL_BINARY="$E/checked/larch3" publication/benchmark-r14-growth.sh "$S" "$E/integrated/larch3" \
    "$E/growth-audit-repeat" "$E/growth"
cmp "$E/growth-audit-repeat/results.tsv" publication/R14-growth.tsv
~~~

Omitting the last argument runs the trials afresh. Leaving `TAIL_BINARY`
unset skips both final continuations. Set `CPU` to
choose a processor for the producers. For example, with a new binary
in the current build tree, use

~~~bash
CPU=9 TAIL_BINARY="$PWD/build/larch3" publication/benchmark-r14-growth.sh "$S" "$PWD/build/larch3" \
    "$E/growth-repeat"
~~~

The driver uses Bash, GNU core utilities and AWK. It pins the three
frozen input hashes and the R13 executable. It checks each history hash,
parent proof digest and the full opening row definitions, blocks, weights
and signed slate against the previous endpoint. The starting prices,
opening payments and ordered first additions must match across each pair.
Further overlap compares multisets of complete row definitions after
dropping the local ordinal. `shared_paid` compares payment support only
while the ordered row definitions agree. Each source and proof replays in isolation
without the discovery state or history. Each terminal `tight.tsv`
reports the saved basis size and maximum absolute normalized price
residual, recomputed from its rows and the binary64 history prices.
Across the [eight isolated replays](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/growth-audit-tail/)
the verifier reproduced every endpoint and the largest such residual
was \(7.97\times 10^{-9}\).

Frame zero is the fit before generation in each call. The register
counts immediate payments on arrival, first payments on an earlier
addition, first payments on an inherited row and returns after a gap.
The last three categories are disjoint and use the history from frame
zero within that call. A direct payment records use in that slate.
Measuring a row's marginal effect requires a separate withholding test.

Only terminal frames carry a replayed interval and whole-call costs.
`round_pricing_work` sums enlarged fits and already includes
`reuse_work`. The latter covers translation, restoration checks and
basis bookkeeping, including rejected attempts. `reuse_slots` counts
incoming active slots before compaction and `reuse_basics` counts
recovered decisions across successful restores. `reuse_zero` is the
subset with reconstructed value at most \(10^{-9}\).

To reproduce the paired label counts once identical ordered rows have
been confirmed, run the following against the same archives. The three
counts are shared, rebuild only and reuse only.

~~~bash
for id in d3 d4; do
    awk -F '\t' -v id="$id" '
      $1=="R" {born[$4]=$2}
      $1=="M" && $2>=0 {
          if ($2<2) hist[$4,$2]=1
          else paid[$4]+=(NR==FNR?1:2)
      }
      END {
          for (k in paid) {
              group=hist[k,1]?1:hist[k,0]?2:born[k]==2?5:born[k]==1?4:3
              count[group,paid[k]]++
          }
          for (i=1;i<=5;i++)
              print id,i,count[i,3]+0,count[i,1]+0,count[i,2]+0
      }' "$E"/growth/"$id"-{base,reuse}/HISTORY.tsv
done
~~~

The paired pilot executable has SHA-256
`075162db43029cbd38c34d53e86e5f54deb097cc3b485ce9c8aea0784dfa7322`.
The final implementation adds the two-sided basic residual check and
the constrained-memory retry after this pilot. The follow-on executable
with these checks has SHA-256
`aed2834dc04e3c9ffa15e4d18812205782e4965fb8e8e4c7b9ce4c813d839e72`.
It charges one additional
work unit per final active slot on a restored fit. Terminal keys permit
an independent retrospective check of basic price tightness. Intermediate
zero-valued basis membership was not recorded. New builds can differ
in work totals and wall time.
