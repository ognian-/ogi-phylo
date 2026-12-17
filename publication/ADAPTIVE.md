# R8 · Pricing compatible splits and reusing verified exclusions

17 December 2026 · [R7](BANKS.md) · [Native commands](../README.production.md) · [Matched experiment](benchmark-adaptive.md) · [Archive](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/)

**The native certifier recovered the historical optimum of 4,247
on d7.** A search for compatible binary splits around two other
sites found a previously missing inequality. The verified proof
closes a two-point gap from an R7 checkpoint. A separate fresh run
from the tree alone reached 4,219.

| Case | Verified tree | Historical LB | R7 | Best R8 trial | Retained native LB | Shortfall to history | Tree gap |
|---|---:|---:|---:|---:|---:|---:|---:|
| d1 | 11,870 | 11,015 | 10,996 | 10,996 | 10,996 | 19 | 874 |
| d3 | 9,364 | 7,938 | 7,913 | 7,913 | 7,913 | 25 | 1,451 |
| d4 | 14,227 | 11,044 | 11,025 | 11,020 | 11,025 | 19 | 3,202 |
| d7 | 4,247 | 4,247 | 4,245 | **4,247** | **4,247** | **0** | **0** |
| d10 | 629 | 628 | 613 | 613 | 613 | 15 | 16 |

The [owner register](ADAPTIVE.tsv) retains the R7 proof on d4.
The [strict comparison](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/strict.code)
still fails on four cases. No case improved on its historical best.
Of the [96 replayed directories](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/verified.tsv),
82 were new trials including one attribution diagnostic. The rest were
nine R7 openings and five R7 maxima. Several share a proof digest.
All checks used the tree and proof alone and agreed on the source,
observation, reference and proof hashes, both endpoints and the UA.

## What is being measured

These are lower bounds over all topologies for fixed observations, free
internal states and a fixed reference UA. We reused the founder-derived
literal trees from [R5](RECONSTRUCTION.md). No optimizer was run. No
historical proof, support list or diagnostic script supplied a search
input. Historical receipts were used offline to design experiments and
define the comparison. The five cases with outstanding native
reconstruction gaps are development cases, so the results say little
about performance on unseen data.

The [native implementation](../src/topology_certify_wide.cpp) is in
`0e83236a`. The [paired harness](benchmark-adaptive.sh) is in `dd282411`.
All new policies are opt-in. The default certificate format is unchanged.
We report integer bounds only after separate native replay. The best
verified endpoint across budgets is a reconstruction statistic. To
attribute a gain to a particular policy we compare the same parent,
input identity, work cap and other search choices.

## d7 · Why combining larger groups was insufficient

The [offline diagnosis](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/diagnosis/README.md)
looked at the R7 compact restart. Its integer assignment at 4,245
differed from the 4,247 tree's site costs at just ten sites. Six were
one unit cheaper, four one unit dearer. Six projections in a historical
proof excluded this assignment. At width six, every partition into
two triples had at least one triple with a deficit of two units or
more. One partition had deficits of two on both sides. The joined
support gained one unit.

The [composition generator](../src/topology_certify_compose.cpp)
retains some unprofitable groups. It tries 3+3 and 3+6 unions and
one-site exchanges. It recomputes distinct joint words including the
UA for each candidate. The single-anchor control uses the same
candidate check budget. Both use a private work cap and offer at most
128 rows per round.

Starting from [control7b](../../ogi-phylo-results/larch3-banks.eLMNkfgH/control7b/run/),
we first disabled branching and allowed 96 billion production units
per policy. Both new searches made three rounds of 120,000 checks.
Counts include 180,000 exchanges per policy. The number of negative
margins includes proposals at all stages of generation.

| Policy | Negative margins | Additional projections | Generator work | Verified LB |
|---|---:|---:|---:|---:|
| [R7 control](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/plain7/producer.json) | — | — | — | 4,245 |
| [Single anchor](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/anchor7/producer.json) | 243,147 | 256 | 116,872,659 | 4,245 |
| [Group unions](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/unions7/producer.json) | 223,099 | 128 | 131,009,620 | 4,245 |

We gave each resulting checkpoint another 40 billion units for
compact integer search with revalidation. The [control](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/check-plain7/producer.json)
processed 37 new nodes and one leaf. The [anchor](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/check-anchor7/producer.json)
processed 39 and one. The [unions](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/check-unions7/producer.json)
processed 59 and 27. Each required one repair. All stayed at 4,245.
The branch banks had different sizes, so the node counts alone do
not rank the quality of the projections.

The [frozen-price comparison](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/attr7/producer.json)
allocated 128 billion units. Each composition policy contributed 128
distinct violated rows. Neither received positive weight in the
joint refit. The base, all-generator and both leave-one-out charges
were identical at 4,244.99999126. The comparison reactivates the
strongest available dormant copies before assigning incremental
credit. There were no such copies in this run. This is a useful
counterexample to ranking a search by the number of violated rows.

### A tree of compatible splits

We added a [second search](../src/topology_certify_guards.cpp) to
price the full surviving assignment. When no such point exists, it
uses the current fractional site prices. We call the zero-excess
binary splits *guards*. Orient each split away from the reference.
Nested or disjoint sides form an inclusion tree. A crossing pair
already yields a candidate two-site inequality. The search chooses
a compatible subfamily and uses its edges to partition the leaves.

For one or two other sites, the *core*, let $M_C$ be the set of core
words observed in component $C$ after cutting guard edges. Include
the reference in the root. All observations in a component have the
same selected guard word. Distinct nonempty components have distinct
guard words. The number of observed joint words is therefore
$\sum_C |M_C|$. Subtract one and subtract one singleton unit per cut.
The remaining quantity is

$$\sum_C (|M_C|-1).$$

An empty component contributes $-1$. Subtracting the singleton
floors of the core gives the diversity inequality's excess debit.
The dynamic program stores the open component's core-word mask and
the best sum over closed components. Merging a child either unions
masks or closes its component. Ties favor fewer cuts.

The recurrence is exact within the chosen family before truncation.
The production search caps the family at 256 guards, the table at
64 masks per node and a support at 32 sites. It can shrink an
oversized winner by dropping guards and recomputing the debit.
This heuristic can miss the best width-limited support. Each scan
can spend at most a tenth of the remaining work, capped at 128
million units. A private work stop can retain completed proposals.
All proposals go through ordinary checked row construction.

If the checked incumbent is a literal tree, its site costs guide
pair ordering. A violated inequality must touch a site whose price
is below a feasible assignment's charge. We prioritize up to eight
such core sites. A successful single core can give rise to numerous
redundant pair extensions. The final implementation first tries
pairs where neither single succeeded. No incumbent charge enters
the lower-bound proof.

The [offline single-core sweep](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/diagnosis/laminar.log)
found 84 compatible informative binary splits and four violations
among 734 positively priced cores. The other two underpriced sites
each had a single profitable partner in the
[separate pair diagnostic](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/diagnosis/extra.log).
These are diagnostic counts. The native search receives only the
ordinary certificate, source tree and optional search checkpoint.

Starting from [compact7](../../ogi-phylo-results/larch3-banks.eLMNkfgH/compact7/run/),
both policies had 96 billion units with branching disabled.
The [control](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/noguards7/producer.json)
stayed at 4,245. The [first guard implementation](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/guards7/producer.json)
reached **4,246**. It used the full point once, selected six suspect
cores and admitted 500 projections over the run. The two searches
spent 70.89 and 90.01 billion production units respectively. This is
a matched cap, with different actual consumption.

The first new proof paid three new ordinary projections violated by
the stored point, at widths 9, 13 and 5. The width-five row alone
has payment 0.10331214. Lowering its debit by one with every payment
held fixed would reduce the raw charge from 4,245.09668759 to
4,244.99337545. The rounded bound would fall by one. A reoptimized
packing could redistribute that payment.

A [compact continuation](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/extend7/producer.json)
allowed 112 billion more units. It processed 36 new nodes and
repaired 1,509 omitted violations in one iteration. Its last charge
of 4,245.978630 fell 0.021370 short of 4,246. To round up to 4,247
the charge must strictly exceed 4,246. The proof stayed at 4,246.

### Why changing the pair order closed d7

The [confirmation](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/confirm7/producer.json)
returned directly to compact7 at 4,245. It had the same cap of
96 billion units. The final implementation spent 70,369,939,705
production units, including 5,267,358 in guard generation. It
certified **4,247** without branching. The old
[R7 verifier](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/r7-d7.json)
also accepted the version 5 receipt with no search checkpoint.

The [exact payment audit](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/diagnosis/paid8.md)
recreated both 128-proposal lists from the parent, including debits.
The first implementation filled its list after 947 pair checks. The
new ordering found only two profitable pairs in 1,555 tests of cores
that remained unresolved individually. It found the decisive pair
on test 1,395, then filled the list at 1,721. Four compatible splits
plus that pair form a six-site inequality. The new excess debit is
seven. A different six-site inequality in the historical optimum
had debit eleven.

We used the historical 4,246 assignment as an offline test of the
**finished** certificate. Its site excesses sum to six on the new
support. Only this one of the 990 positively paid inequalities cuts
that assignment. This gives an exact decomposition of the final charge.

| Term | Amount |
|---|---:|
| Assignment value | 4,246 |
| Weight times the one-unit violation | +0.34336850 |
| Weighted slack of other inequalities | −0.05235935 |
| Loss on unused capacity | −0.00000801 |
| **Raw lower bound** | **4,246.29100114** |
| **Integer lower bound** | **4,247** |

The assignment satisfies every one of the other 989 inequalities.
Summing those inequalities at any nonnegative weights respecting
unit capacities gives a value at most 4,246 on that assignment.
Thus this particular support is necessary within the paid set.
Other rows outside that set can still give different proofs. The
historical vector need not be attainable by a tree for this argument.

The [two-file certificate](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/larch3-d7-proof.tar.gz)
contains the source and proof alone. The [12-stage lineage](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/lineage.tsv)
checks each parent proof hash back to the R5 founder-derived tree
and checks the source bytes across every stage. Those certification
calls used 745,689,398,131 production units in total. The count excludes
optimization, verification and alternative experiments. The earlier
stages used several generations of the native executable. Their work
accounts for 675,319,458,426 units before the final call.

These commands reproduce the
last discovery step or independently verify the archived result.

~~~sh
archive=$HOME/github/ogi-phylo-results
prior=$archive/larch3-banks.eLMNkfgH/compact7/run
experiment=$archive/larch3-adaptive.cu6rMwqZ
"$experiment/final" certify --resume "$prior" --out rebuilt7 --guards \
  --branch-percent 0 --work 96000000000 --verify-work 120000000000 \
  --memory-mib 4096 --seconds 1200
tar xzf "$experiment/larch3-d7-proof.tar.gz"
"$experiment/final" verify --certificate optimal-d7 --verify-work 120000000000 \
  --memory-mib 4096 --seconds 600
~~~

The [fresh guard search](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/cold7/producer.json)
used only the same 4,247 tree. It allowed 180 billion units and
disabled branching. It reached 4,206 after the starter and 4,219
after eight rounds. It accepted 1,016 guard proposals without
ever pricing a full surviving point. The successful continuation
had such a point at the start and added 379 guard proposals in three
rounds. The different starting banks and budgets prevent attributing
the whole difference to the point. A useful next test would create
a point earlier and preserve a separate control at the same cost.

## d10 · What a larger prefix proves

At 612 the [R7 full-bank run](../../ogi-phylo-results/larch3-banks.eLMNkfgH/full10/producer.json)
processed 17 new nodes on 43,966 constraints. We immediately resumed
that directory with `--branch-percent 100 --branch-bank compact --revalidate`
and a cap of 64 billion. The [compact continuation](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/flip10/producer.json)
used 491 rows, 62 fresh nodes, 32 leaves and 10.09 billion production
units to prove 613 again. One saved leaf was discarded. R7 already
obtained 613 by going directly to compact search on the earlier parent.
The full-bank work is extra cost.

At 613, a larger row bank can invalidate the saved indices of paid
constraints. The [compact controller](../src/topology_certify_branch_bank.cpp)
maps retained rows and their dependencies into the new matrix. The
[branch solver](../src/topology_certify_branch.cpp) checks the ordered
submatrix digest, reconstructs the integer box from its path and
recomputes the exact exclusion. A failed, well-delimited leaf can
reopen its box while later siblings remain available. Survivors still
face every omitted inequality. No search log is a proof premise.

The [R7 control](../../ogi-phylo-results/larch3-banks.eLMNkfgH/repeat/progress.tsv)
and [R8 revalidation](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/repeat/progress.tsv)
started at the same 954-node prefix. Each allowed 30 restarts,
40 billion units per call and 100% branching after the first fit.

| Metric across 30 calls | R7 | R8 |
|---|---:|---:|
| New nodes processed | 20,218 | 15,736 |
| Saved leaf visits accepted | 16,046 | 164,397 |
| Repairs | 11 | 5 |
| Omitted violations detected | 450 | 148 |
| Branch work in billions | 117.20 | 119.06 |
| Nodes in last saved prefix | 1,303 | 16,684 |
| Verified LB | 613 | 613 |

Of the accepted visits, 163,937 went through the remapped path.
On the five calls with a repair, that counter summed to 31,636.
These are visits including repeated checks of the same leaves.
No remapped leaf failed in this sequence. The R8 schedule retained
a much deeper prefix and spent more work rechecking it. It solved
fewer new nodes. The paths diverged early, so fewer repairs cannot
by itself establish a better relaxation. Neither method closed 614.

## d1, d3 and d4 · Where to restart

The [native portfolio](../src/larch3_certificate_portfolio.cpp) tries
classic, early and challenger sequentially, with one fifth of the
production work, verification work and wall allowance for each. The
recipient has the highest verified lower bound. On a tie the final
implementation prefers a closed interval and a tighter upper endpoint,
then higher gain per work and the last fractional charge. It prefers a
different proof digest as donor. Its continuation can use the unused
allowances. The output is a single ordinary verified directory. A failed
continuation leaves the best checked opening available.

[Transfer](../src/topology_certify_transfer.cpp) validates the donor
frame, observations and reference. It recomputes proposed floors on
the target, screens existing equal or stronger rows, caches the
remaining candidates and reprices them after each refit. Each donor
round has its own fit. The adaptive policy starts with a limit of 32.
A higher integer bound, sustained gain per work and enough newly paid
rows justify a larger batch. A fractional gain can justify another
small batch. The fixed limits 32, 128 and 512 each run at most once.
The CLI reports the first donor fit and the next completed ordinary
round separately.

We ran two experiments. Both kept the R5 source trees fixed. The
first measured three cold openings plus a continuation against one
early starter with the whole 150 billion production allowance. Each
policy had up to 120 billion verification units and 4 GiB. The
second varied only the state and donor settings on identical opening
proofs. Each continuation in that comparison had a 32 billion cap.
All three opening costs count against each policy. The cap per policy
therefore totals 122 billion. Every trial also receives independent
verification. Verification work is reported separately.

### Cold portfolio

The first campaign shared a 1,200-second watchdog among all stages.
Processor throttling shortened several openings. For example, on
d4, early obtained just 10,958 and lost the selection to classic
at 10,970. On the same input a complete R7 early opening reached
11,003. We retained those trials and repeated the portfolios with a
6,000-second watchdog and the original work limits. The R7 single
controls remained below their original watchdog. The comparison is
by work allowance only. This machine was running other searches and
compilations. Times are not performance estimates.

| Case | Single early | Portfolio at 1,200 s | Portfolio at 6,000 s | Difference vs single at longer limit | Single work, billions | Longer portfolio work, billions |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 10,992 | 10,996 | 10,996 | +4 | 140.93 | 145.94 |
| d3 | 7,854 | 7,913 | 7,913 | +59 | 140.93 | 145.44 |
| d4 | 11,016 | 10,984 | 11,018 | +2 | 136.32 | 145.82 |

The [stage accounts](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/openings.tsv)
include both losing openings and internal verification. With the longer
watchdog, d1 reached 10,996 in the challenger opening and made no
further integer progress. Its discovery limit was reached. On d3
the winning opening reached 7,887. The first ordinary round raised
it to 7,908 and the final bound reached 7,913. On d4 early reached
11,003, followed by 11,010 in the first ordinary round and 11,018
at the end. Gains are relative to the single control at equal maximum
work. The comparison cannot isolate the effect of donor scheduling
from the effect of opener selection.

### Same parent, ten continuations

The [harness](benchmark-adaptive.md) used the nine R7 opening proofs
again. It checked the hashes and independently replayed the proofs.
It selected the recipient and donor before any continuation results
were available. With the verified upper endpoint fixed, its tie rules
agree with the native portfolio. It restored the same source and proof
with and without the supplied search checkpoint. The no-transfer arm
is a separate native continuation. Reproduce the comparison with

~~~sh
archive=$HOME/github/ogi-phylo-results
publication/benchmark-adaptive.sh \
  --binary "$archive/larch3-adaptive.cu6rMwqZ/native-bin" \
  --r6 "$archive/larch3-partitions.6pxRvfIZ" \
  --reuse "$archive/larch3-banks.eLMNkfgH/banks" \
  --out repeat-batches --cases d1,d3,d4 --cpus 6,8,10 --no-baseline \
  --work 30000000000 --seconds 1200 --probe-work 0 \
  --resume-work 32000000000 --resume-seconds 1200 \
  --states full,proof --batches none,32,128,512,adaptive
~~~

The [selection record](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/batches/selection.tsv)
picked challenger with early as donor on d1 and d3, starting at
10,996 and 7,887. It chose early with classic as donor at 11,003 on
d4. The control and experimental arms share these opening costs.

| Case and state | No donor | 32 | 128 | 512 | Adaptive |
|---|---:|---:|---:|---:|---:|
| d1 with checkpoint | 10,996 | 10,996 | 10,996 | 10,996 | 10,996 |
| d1 proof only | 10,996 | 10,996 | 10,996 | 10,996 | 10,996 |
| d3 with checkpoint | 7,908 | 7,908 | 7,909 | 7,909 | 7,908 |
| d3 proof only | **7,912** | 7,911 | 7,911 | 7,911 | 7,911 |
| d4 with checkpoint | 11,013 | 11,014 | 11,013 | 11,013 | 11,015 |
| d4 proof only | 11,018 | 11,019 | **11,020** | **11,020** | 11,016 |

The [matched results](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/batches/results.tsv)
show a consistent difference across the five policies on each
responsive case. Omitting the checkpoint gained 2–4 points on d3
and 1–7 on d4. Across all ten matched pairs on these two cases, the
proof-only arm always finished higher. On d1 the arms tied. These
are repeated policy comparisons on three trees. They do not provide
ten independent tests of generalization.

Both no-donor comparisons reversed their early ranking. On d3,
the checkpoint led 7,908 to 7,894 after one ordinary round. The
proof-only search spent 3.74 billion units through that round,
compared with 9.98 billion for the checkpoint. It completed a second
round and finished ahead 7,912 to 7,908. On d4, the checkpoint led
11,010 to 11,008 after one round and lost 11,013 to 11,018 after
three. Measuring the first refit alone would have selected the
weaker continuation both times.

On d1 the first completed donor refit with a checkpoint took 4.57,
10.62 and 16.38 billion cumulative discovery units at limits of 32,
128 and 512. The proof-only variants took 1.80, 1.84 and 2.01 billion.
None of the imported rows had positive payment immediately after
the refit. On d3, no donor was best from the proof alone.

On d4 the adaptive method completed two donor fits in each state.
With a checkpoint it accepted 51 new rows and paid two across those
fits. It reached 11,015, two above the no-donor continuation. With
the proof alone it accepted 40, also paid two, and ended two points
below its no-donor control. The fixed 128 and 512 limits both reached
11,020 from the proof. Only 50 candidates were offered in each.
The [milestones](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/milestones.tsv)
distinguish the donor fit, first ordinary round and final receipt.
The paired executable measured the donor fit before snapshot. The
final version includes snapshot work in both milestones. The
[archive notes](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/notes.md)
identify the executable used in each trial and explain the accounting.

No donor-only fit raised the integer endpoint. Some donor arms did
improve later rounds. A stopping decision based only on payment in
the first refit can therefore miss the effect of a changed search
path. Nor is it safe to assume that extra imported rows will help.
These results support testing warm and proof-only pricing before
committing a large continuation budget.

## Qualification and distribution

The [native source list](manifest.tsv) contains 444 entries. The
[clean export comparison](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/source-test.log)
agreed with a sync into a temporary copy of the reviewed public main.
We qualified an intermediate snapshot, refreshed the isolated build
from the final clean export and repeated all qualification checks.
The [final standalone build](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/requalify.log)
used GCC 17, libogi `35fb1a5` and Ckit `1719a57` with Python discovery
disabled. All 60 production tests passed. The installed ELF imports
only `libc.so` and matches the final in-tree executable, SHA-256
`b03f5af10790735ce6f679d210e51173d77b0889bc177cab953b24b70cc36c2b`.
Neither public checkout was modified.

All 110 [targeted research tests](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/checked-research-tests.log)
passed. We did not run the entire research suite. The [adaptive harness
fixtures](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/full-harness.log),
[R7 harness fixtures](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/banks-test.log)
and [d5 and d10 fixed-input regressions](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/bench-final.log)
also passed. These fixture scores do not enter the register.

The [source archive](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/larch3-native-source.tar.gz)
and [Linux x86-64 musl archive](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/larch3-native-linux-musl.tar.gz)
are local research artifacts. The unpacked trees matched their inputs
and the extracted [installed verifier](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/verify-d7/installed.json)
confirmed d7. See [package hashes](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/packages.sha256),
[certificate hash](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/receipt.sha256)
and [archive hashes](../../ogi-phylo-results/larch3-adaptive.cu6rMwqZ/SHA256SUMS).

## Next experiments

1. **Obtain an integer challenger earlier on d7.** Hold the opening
   tree, starter, total production work and verification work fixed.
   Compare ordinary separation, fractional guard pricing and a short
   compact branch pass followed by guards. Trigger that branch pass
   when a fractional charge first approaches the current ceiling.
   Record the time to the first full-bank survivor and the work to
   the next checked integer. Include late R7 checkpoints only as
   separate continuation controls. Try the same rule on d10.
2. **Choose how much state to restore.** On d1, d3 and d4 compare
   proof alone, retained rows without numerical state, restored basis
   on a small active set, and full restart. Give each a measured pilot
   through two ordinary rounds or a fixed cap. Use the best checked
   bound, gain per cumulative work and remaining cost to select the
   continuation. Charge every pilot. Keep a single unrestricted
   continuation as a control. The reversals on d3 and d4 argue for
   measuring at least two horizons before pruning a policy.
3. **Reduce repeated checking on d10.** Profile how many distinct
   integer boxes survive each repair and how much work is spent on
   duplicates. Compare a larger lease to multiple short resumes
   under the same total cap. Within one process, consider retaining
   the checked contributions of unchanged operands and recomputing
   the changed ones. Require ordinary independent replay of the
   complete proof, and reject saved payments whose matrix or box
   cannot be reconstructed.

Keep historical coordinates and support lists out of discovery.
A new policy earns a place in the default schedule only after a
matched comparison on additional inputs. The immediate publication
constraint remains native reconstruction of the four open targets.
