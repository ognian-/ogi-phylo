# R16 · How long should the separator keep its opening prices?

Four incidence sweeps from the **same checked opening** raised the
verified d3 lower bound from 7,966 to **7,969**. Repricing after every
sweep reached 7,967 and cost 117.94 billion units of producer work,
compared with 68.68 billion for the single batch. On d4 one four-sweep
batch reached **11,050**, one point above its native parent. The earlier
11,055 assisted proof remains the stronger d4 certificate.

## Prospective test

The [R15 probe](R15-lead.md) located a late d4 improvement using the
original opening prices. It also chose the four-sweep horizon after
seeing that outcome. For R16 we froze the [arms, caps and starting
points](benchmark-r16-depth-plan.md) before the new continuations.
Every arm on a dataset starts from identical R15 tail bytes. No d4
historical projection or later price enters its input.

The three unfiltered arms spend four calls on incidence generation. A
batch contains one, two or four successive calls, followed by one
complete-bank fit if the batch added rows. Two additional arms restrict
the four-call batch to its first 64 unique new rows or the top 64 ranked
by direct deficit. Each run has an independent limit of 180 billion work
units on d3 or 90 billion on d4, 120 billion verification units, 4 GiB
and 1,800 seconds. These are matched horizons and limits. Actual costs
depend strongly on the subsequent pivots.

## Native path

[Refit](../src/larch3_certificate_refit.cpp) opens the bank once,
reconstructs the saved prices by a checked fit and supplies the same
prices, payment slate and cut ingredients to each call in the batch.
[The separator](../src/topology_certify_wide.cpp) carries the per-parent
positions for one-block extensions, high-degree block pairs and
overlapping parents. The queue survives the next fit in the same
command. It starts afresh on a new command. Every call can use up to
900 million units for generation. The private allowance can truncate a
call, retaining only complete recipes. The batch deduplicates by debit
and ordered occurrence labels against both the existing bank and
earlier offers. Empty batches advance the queue without another fit.

The [direct control](../src/topology_certify_portfolios.cpp) reconstructs
the proposed incidence rows, rounds the old prices to a grid with
100 billion ticks per unit, repairs occurrence-only inequalities first
and site-bearing inequalities second, and checks every old inequality.
It ranks the fresh rows by signed deficit on that cover. Ties favor
earlier offers. All modes preserve generation order on admission, shift
the old cut ordinals and check every inserted row. The fit tries to
reuse the numerical basis. Only the replayed proof earns a global
bound.

Use one of these commands with an R15 tail as `PARENT` and a fresh
destination per command. Use `--rounds 2 --sweeps 2` for two batches.
The autonomous `certify --depth-sweeps 1|2|4` option also uses the
unfiltered batch generator inside its ordinary search loop. It has
different stopping and pricing policies.

~~~bash
larch3 refit --resume "$PARENT" --out frozen --fast --history --rounds 1 --sweeps 4
larch3 refit --resume "$PARENT" --out adaptive --fast --history --rounds 4 --sweeps 1
larch3 refit --resume "$PARENT" --out direct --fast --history --rounds 1 --sweeps 4 --nominate direct
larch3 refit --resume "$PARENT" --out first --fast --history --rounds 1 --sweeps 4 --nominate first
~~~

## Evidence

The [endpoint ledger](R16-depth.tsv) counts all production work from
the common starting checkpoint through proof writing and charges
verification separately. The table combines both costs, in billions.
The old installed R15 binary also replayed each result in a fresh
directory containing only the source and proof. This independent audit
is listed separately as `replay_work`. Parent acquisition and offline
analysis are outside the measured commands. Peak memory is the native
accounted peak in decimal MB. No wall-time comparison is intended.

| Case | Batch | New rows | New rows paid | Charge | Verified LB | Work incl. check, B | Peak, MB |
|---|---|---:|---:|---:|---:|---:|---:|
| d3 | 1-all | 368 | 32 | 7966.811338 | 7967 | 118.654 | 171.5 |
| d3 | 2-all | 432 | 36 | 7968.029654 | 7969 | 87.571 | 171.8 |
| d3 | 4-all | 364 | 34 | 7968.481416 | 7969 | 69.395 | 171.7 |
| d3 | 4-first | 64 | 4 | 7965.785621 | 7966 | 33.940 | 168.1 |
| d3 | 4-direct | 64 | 22 | 7967.885769 | 7968 | 65.892 | 171.3 |
| d4 | 1-all | 301 | 24 | 11048.860524 | 11049 | 31.731 | 153.3 |
| d4 | 2-all | 389 | 16 | 11049.087592 | 11050 | 32.662 | 153.4 |
| d4 | 4-all | 512 | 21 | 11049.522900 | 11050 | 24.890 | 153.6 |
| d4 | 4-first | 64 | 1 | 11048.450707 | 11049 | 16.746 | 153.0 |
| d4 | 4-direct | 64 | 7 | 11049.244119 | 11050 | 24.468 | 153.0 |

Batching four sweeps reduced work through verification by 41.5% on
d3 and 21.6% on d4 compared with repricing every sweep. Two sweeps
per fit reached both ceilings with less fractional charge and more
work than four. All ten arms made all four calls. Generation reached
its private limit on each call and every fit finished pricing.

On d3 the one-sweep schedule admitted 368 unique rows, four more than
the four-sweep schedule. Just 148 rows were common to both schedules,
including 13 of the four-sweep schedule's 34 new payees. On d4 they
shared 123 rows including 10 of 21 payees. Refreshing prices increased
the number of distinct parents in the queue from 212 to 352 on d3
and from 170 to 237 on d4. A fixed allowance may
therefore leave less room to follow a promising parent's extensions.
These trials change the prices and parent choices together.

[Frame records](R16-depth-frames.tsv) give every cumulative packing
and fit through the same command. [Overlap records](R16-depth-overlap.tsv)
give the first frame with a packing ceiling above its parent's native
bound. A crossing of −1 means none. Intermediate frames are diagnostics.
The first independently verified crossing for each arm is the published
endpoint when it improves. The unfiltered four-call d3 arm has a
packing of 7,968.48141614 and a checked finite-bank cover of
7,968.48141847262. On d4 its packing and cover are 11,049.52289988 and
11,049.52290177525. A finite-bank cover bounds the best fractional
packing using those rows. It gives no upper bound on the parsimony
score.

The direct d3 arm paid 22 new rows and admitted 21 of the full arm's
34 new payees. Its finite-bank cover costs 7,967.88577178329.
The full packing therefore exceeds the best possible packing of this
shortlist by **at least 0.59564435671**. On d4, direct admitted 8 of 21
and still certified the same ceiling as the full batch. Its cap
11,049.24412149402 leaves at least 0.27877838598 on the table.
Admission recall and objective gain answer different questions.

## Can repricing identify what the shortlist missed?

After the fits, the [slack audit](R16-depth-slack.tsv) compared the
omitted rows to the same full-batch payees. Direct omitted 13 such
rows on each dataset. On d3 only 26 of 300 omitted inequalities were
violated at the repaired direct cover, including 9 of those 13 payees.
Taking the next 32 rows by repriced deficit recovers 9, versus 2 at
the opening prices. On d4 the corresponding pool is diffuse. Of 448
omissions, 158 remain violated, including 11 payees. Repricing the
next 32 recovers 2, compared with 3 at opening. These are retrospective
support counts. We priced all 26 violations on d3 separately below.
The exact 32-row supplements remain untested.

For a second, exact diagnostic, write the restricted covering LP as
`A x >= b`. For every private column `j`, the audit checks that a site
`s(j)` exists such that `A[r,j] + A[r,s(j)] >= 0` for every restricted
row. Each omitted incidence charges its private columns with coefficient
one. Raising one of its private prices and the associated site price by
its positive deficit repairs it, keeps every old inequality valid and
costs that deficit in the cover objective. These changes can be summed
because all new rows have nonnegative coefficients. Consequently the
old cap plus the sum of the largest k positive deficits bounds **every**
k-row supplement from the omitted menu.

On d3 the first-64 bank has cap 7,965.78562298716. Its largest omitted
deficit is 1.55741387776. Even the best one-row supplement thus has
cap at most 7,967.34303686492. **At least two additional rows** from
this pool are necessary for the 7,969 ceiling. On d4 at least two
additions to the first-64 arm are necessary to match the *fractional*
full packing. A smaller charge can suffice for the integer ceiling.

### A convex test for a necessary group of rows

The full and restricted covers share the same coordinates. Both satisfy
all the restricted inequalities, as does every point on their line
segment. Let T be the full ceiling minus one. When the restricted cover
costs at most T, interpolate to the point costing exactly T and check
the omitted rows there. The audit evaluates the sign of the weighted
deficits by integer cross-multiplication. Any subset that misses all
violated rows leaves this point feasible and **cannot recover the full
ceiling** by packing alone.

| Bank | Omissions | Violated at T | Possible single-row candidates after both tests |
|---|---:|---:|---:|
| d3 direct | 300 | 25 | 24 |
| d3 first | 300 | 34 | 0 |
| d4 first | 448 | 67 | 47 |

Thus every successful supplement to d3 direct has to hit a group of
just 25 omitted rows. The last column also excludes omissions for which
the private-price lift stays within T. Survival gives no guarantee of
gain. The d4 direct arm already attained the target. Its interpolation
fields are −1. These statements concern the finite bank at that
opening and ordinary fractional repricing.

The segment test uses the eventual full cover, so it is retrospective.
A prospective variant could interpolate between several checked covers
available before a new fit, evaluate the violation sets at the target
charge, and prioritize small bundles hitting all the sets. Empty sets
would prove that no subset of the proposed menu can raise that ceiling.
This would give a necessary condition even when a spectral ranking
cannot separate a dense group of near-duplicate offers.

### Retrospective d3 confirmation

We reopened the saved direct-64 bank and used its repaired prices to
score all 300 omitted recipes. The [supplement driver](benchmark-r16-depth-supplement.sh)
extracts row descriptions from the unfiltered sibling's history because
the direct arm drops the omitted rows. The selector receives only those
descriptions and the direct history. It takes all strictly positive
deficits in generation order. Neither the full cover, the full payments
nor the convex test enters selection. Native `refit --append` reconstructs
every new row and checks that the original bank is intact. This is a
retrospective trial on a known menu, separate from the ten planned arms.

The [26-row supplement](R16-depth-supplement.tsv) raised **7,968 to
7,969**, matching the full integer bound with 90 of 364 candidates.
R15 independently replayed the proof. Eight supplements received
positive payment. The new charge of 7,968.48141469 is within
0.00000378262 of the **upper bound** on the full bank's fractional
optimum. This follows by comparing the supplement packing with the
earlier full cover. One omitted inequality remains violated at the
supplement's own repaired cover. We cannot claim exact fractional
equality. Only nine of the 13 payees missed by direct were in this
supplement. Alternative supports can recover almost all the charge.

The new fit spent 33,321,353,631 work units and 711,046,366 on
verification. Direct followed by the supplement cost 99,924,860,101
through both production checks. That is **44.0% more** than 4-all.
Counting the sibling fit that supplied the archived recipes brings the
three native commands to 169,320,088,044. Their three independent
replays add 2,132,886,197. Offline extraction and selection are outside
the native meter. A prospective implementation could retain all
omitted recipes without running a sibling fit. This result suggests
testing incremental admission during pricing before paying for two
completed fits, especially under a strict row budget.

## Reproduction

The trial root is [depth](../../ogi-phylo-results/larch3-r16.ukqoVen2/depth/)
in the R16 archive. `plan.sha256` records the frozen plan and trial
driver. The native producer is the archived R16 pilot
`d285d944c0f7c840a7f20392dc711c2ffac7810d741b41537be4afe451509313`.
The later portable-contact experiments use a separate executable.
The R15 verifier and opening hashes are pinned. The offline checks use
Bash, GNU awk and a C++20 compiler, independently reconstruct the
frames, recheck every finite cover and reproduce direct and first
selection from the complete menu.

~~~bash
R=$HOME/github/ogi-phylo-results/larch3-r15.yQd8R5mf
E=$HOME/github/ogi-phylo-results/larch3-r16.ukqoVen2
W=$(mktemp -d)
D=$W/depth
for id in d3 d4; do
  for arm in 4-all 1-all 2-all 4-first 4-direct; do
    publication/benchmark-r16-depth.sh "$E/pilot/larch3" "$R" "$D" "$id" "$arm"
  done
done
publication/benchmark-r16-depth-collect.sh "$E/pilot/larch3" "$R" "$D" "$W/report"
publication/benchmark-r16-depth-slack.sh "$D" "$W/slack"
publication/benchmark-r16-depth-supplement.sh "$E/pilot/larch3" "$R" "$D" "$W/supplement"
cmp "$W/report/results.tsv" publication/R16-depth.tsv
cmp "$W/report/frames.tsv" publication/R16-depth-frames.tsv
cmp "$W/report/overlap.tsv" publication/R16-depth-overlap.tsv
cmp "$W/slack/slack.tsv" publication/R16-depth-slack.tsv
cmp "$W/supplement/result.tsv" publication/R16-depth-supplement.tsv
~~~

To reuse the ten original fits, skip the loop and use `D=$E/depth` with
the original archive paths recorded in each trial's command and input
manifest. The supplement command performs one additional fit.
