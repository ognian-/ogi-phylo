# R17 · Remembering unpaid operands on d10

**An offline reserve of 384 supports preserved the checked 617 receipt in
all five eight-round continuations when direct prices were combined with
either residual leverage or participation history.** Direct alone and
history alone preserved none. Each score made a single decision at the
same parent. Two continuations reproduced an R16 receipt byte for byte.
The same preservation result holds on the three new proofs. This is
evidence of complementary information within one lineage. The forecast
itself produced no new global bound. None of the eight forecast policies kept
the harder R16 crossing to 618. Historical 628 operands were withheld.

The [native experiment](R17-projections.md) changes which parents generate
edits. This study asks which projections in an existing bank deserve a
persistent record. All native producers ran with their own full banks.
The altered proofs below test a specific consequence of forgetting an
operand after the fact. They cannot establish which rows a restricted
producer would have generated or what a fresh solve would have paid.

## Forecast protocol

The [design](benchmark-r17-forecast-plan.md) and
[scores](benchmark-r17-forecast-rules.md) were frozen at 16:23 and 16:26
UTC on December 18. The R16 histories are retrospective. The R17 pass 16
decisions were sealed at 16:26:47 UTC before the new continuations.
No parameters were fit. The report separates the shared pass 20 restart
and its two children from the five eight-round continuations. The
negative leverage sign was added after examining an R16 example. The
minimum-size analysis below is entirely post hoc.

* One record holds up to 32 ordered physical site IDs, the strongest
  integral unit debit for that support and three counters. Repeated
  representations of a support share a record. Every current payment,
  including dependencies of selected cuts and interactions, has priority.
  The paid-only control leaves the remaining slots idle. The other
  policies fill them. Only retained records carry counters forward.
* The limits of 256 and 384 records cost 20 and 30 KiB of payload at
  80 bytes each. The full checked bank, earlier interactions, advisory
  price vectors and temporary scoring arrays remain available. This
  controls persistent advisory memory only. The pass 80 snapshot ended
  with 283 paid supports, so its closure would exceed a subsequent
  256-slot decision. The last evaluated decision was at pass 64.
* For each dormant support and each saved price, compute the largest
  signed deficit of the operand or an existing pair or triple containing
  it. Include the bonus and count overlapping site loads with multiplicity.
  The latest raw price supplies the direct score D. H uses remembered
  payments, participation snapshots and interaction degree.
* For L, use up to three recent raw and perturbed price pairs. Clip
  margins to ±1, subtract each support's mean, and project out a
  constant, width, debit, log degree and two clipped versions of D.
  The [R15 decomposition](benchmark-r15-forecast.cpp) uses the small
  column Gram matrix to compute leverage in up to three leading modes
  with ties. Bound the leverage by dividing by itself plus mean
  leverage. At pass 16 the common parent had six columns and two retained
  modes. The prices guide ranking only.
* Read the next checkpoint to label payments. First means absent from
  all observed prior paid closures. Returns have appeared in at least
  one of those closures. Missed observations between checkpoints can
  change this distinction. Previously unseen supports are separate.
  A payment at a checkpoint may differ from the earlier proof that
  first raised the integer.

## Which signal predicted future utility?

[Detailed scores](../docs/atg/origins/r17-forecast-scores.tsv) and the
[group totals](../docs/atg/origins/r17-forecast-summary.tsv) count
support appearances, including repeats across related paths. The table
uses 384 slots. R16 covers the ten transitions with available prices.
R17 covers the five pass 16→24 siblings. Columns headed “kept” count
strict integer crossings preserved under the direct-bonus test below.

| Ranking | R16 first /403 | R16 returns /144 | R16 kept /4 | R17 first /160 | R17 returns /41 | R17 kept /5 |
|---|---:|---:|---:|---:|---:|---:|
| Paid only | 0 | 0 | 0 | 0 | 0 | 0 |
| Physical order | 5 | 7 | 0 | 3 | 0 | 0 |
| History H | 30 | 129 | 0 | 27 | 41 | 0 |
| Direct D | 36 | 42 | 0 | 13 | 8 | 0 |
| Spectral D+L/4 | 48 | 21 | 1 | 32 | 13 | 5 |
| Combined D+H/4 | 67 | 115 | 1 | 31 | 26 | 5 |
| Joint D+(H+L)/4 | 64 | 109 | 1 | 30 | 26 | 5 |
| Exploratory D+(H−L)/4 | 62 | 112 | 0 | 35 | 24 | 0 |

At 256 slots every method lost all nine crossings in these columns.
Restricting the 384-slot R17 comparison to the three reserve producers
with new proofs, D captured 10/99 first payments, D+L/4 captured 20/99
and D+H/4 captured 22/99. Their return counts were 4, 5 and 11 of 13.
Four earlier R16 openings had no prices and only seven old dormant
supports subsequently paid. Every method missed the seven. The sole
crossing there survived even under paid only. The segmented R17
20→24 children added no new integer. H captured 32/32 returns and
3/51 first payments there, versus 2/32 and 9/51 with D.

The spectral adjustment to direct alone improved first-payment counts
on both panels. Adding it to the combined score reduced both first and
return counts. Joint did lose less aggregate bonus on R16 than combined
(0.403 vs 0.559), with the opposite ordering on R17 (0.064 vs 0.047).
Ranking by total payment recall alone would favor H on R17 despite
losing every crossing. A useful next test would reserve separate slots
for returning supports and for combinations of previously unpaid
supports, with the latter scored by how often they jointly protect a
small objective margin. Test that split on a different parent before
using it to change generation.

## Exact receipt test and its limitations

For each strict crossing, remove a directly paid interaction's bonus
once if any old dormant operand was forgotten. Leave the row available
at zero direct weight for cut dependencies and pay its component
inequalities independently at the original weight. This preserves
every site load. Newly generated supports, indirect payments and
individual debits are untouched. Compute the lost charge in integer
units of 10⁻⁸ and keep the stronger of the prior and rewritten bounds.
The [ablation ledger](../docs/atg/origins/r17-forecast-ablations.tsv)
contains 352 cases across 11 crossings, two budgets, eight policies and
two treatments. The R16 native verifier replayed all 73 distinct proof
digests. A sensitivity case charges only forgotten operands with a
previous interaction. This lets H retain two R17 crossings at 384,
both from the same proof. The three successful scores still
keep all five.

In the R17 history producer, the charge was 616.03094175. Direct alone
lost 0.03527522, enough to lose 617. D+L/4 lost 0.00957970 and D+H/4
lost 0.00121372. In R16 repeat staggered 32→48, the available margin
was only 0.00915428. D+H/4 lost 0.25799601. Even exempting a previously
unpaired operand still lost 0.21675657.

### How many records could have sufficed?

Exhaustive search over the [involved dormant supports](../docs/atg/origins/r17-forecast-ingredients.tsv)
minimized the number needed under this exact substitution. An omitted
support is [individually decisive](../docs/atg/origins/r17-forecast-compulsory.tsv)
when the union of incident direct bonuses alone erases the entire
margin. The search counts each lost row once and prunes a branch as
soon as its loss reaches the margin. Every [minimizing slate](../docs/atg/origins/r17-forecast-minimum.tsv)
has a verified rewritten proof.

* At 618, 11 of 16 dormant supports were individually decisive,
  including one with no previous interaction. Keeping 12 plus the 198
  current payments sufficed at 617.00261170. The best 384-slot scores
  kept only six of the eleven. A reserve restricted to prior
  participants cannot preserve this particular crossing.
* Each R17 sibling needed just two extra records in hindsight. Across
  the siblings two different supports were individually decisive.
  Keeping both still left the paid-parent producer at 615.98805138.
  [One common set of three](../docs/atg/origins/r17-forecast-shared.tsv)
  plus the 192 active records retained 617 for every producer. That
  proves the minimum common size of 195 for this receipt test.
* The three had 2, 20 and 44 prior interactions and no observed
  payments. [Their ranks](../docs/atg/origins/r17-forecast-ranks.tsv)
  among dormant supports were 55/121/154 for D+L/4, 90/87/79 for
  D+H/4 and 65/81/95 for joint. Direct alone placed only the first
  inside its 192 nominations. H alone missed the first. The smaller
  budget allowed only 64 dormant nominations.

### A different cold route to 618

The later d10 cold step 7 receipt records 617.04733479. Its 5,062
stored supports include **none of the 93** used in directly paid R16
pairs or triples. That excludes all 16 dormant contributors, the 11
decisive ones and the six [staggered-width triggers](R16-projections-timeline.tsv),
including weight 1804. Conversely, none of the 98 operands directly
paid in cold interactions occurred in the R16 pass 32 bank. The two
banks [share 327 supports](../docs/atg/origins/r17-forecast-cold-overlap.tsv)
when all rows count. Matching used exact site sets after checking
observation and reference digests, irrespective of weight ordinals.

The [payment mechanism recurred](../docs/atg/origins/r17-forecast-cold-metrics.tsv).
All 19 cold operands that were dormant at step 6 and later contributed
to direct bonuses already had interaction partners. Their 21 paid
rows carry 0.92397350 in direct bonuses counted once per row.
For five operands, the individual sum of incident bonuses exceeds
the 0.04733479 margin. This is post hoc file arithmetic, independent
of the solver's release check. No rewritten cold proof was tested.

### New native continuation to 619

Two later 16-pass extensions started from the fresh cold certificate
at pass 48. The first kept 618. The second reached **619** at pass 80
with charge 618.01461577. Independent replay confirmed it. The historical
d10 bound remains 628. This continuation used the native producer,
without an offline reserve. At pass 64 the mandatory paid closure
already occupied 270 slots, exceeding the smaller forecast budget.

The [619 interaction ledger](../docs/atg/origins/r17-forecast-cold-extension.tsv)
shows substantial turnover. Of 95 directly paid pair or triple operands,
79 were active at pass 64, eight dormant and eight new. **All eight
dormant operands already had partners.** Seven directly paid rows
touching them contributed 0.16437738 in bonuses, counted once each.
For five operands, forgetting that operand alone would erase the
0.01461577 crossing margin under the same fixed-payment substitution.
Four of those five supports already existed at cold step 7.

Yet none of the five individually decisive dormant operands for the
earlier cold 618 received direct interaction payments at 619. Only 35
of its 98 direct operands and eight of its 75 groups received such
payments again. All 93 R16 direct operands were absent even from the
expanded bank of 10,116 supports. Repeated participation merits testing
as a source of reserve candidates. Permanently privileging the last
crossing's decisive operands would miss the turnover here.

## Work and replay

[Chronological receipts](../docs/atg/origins/r17-forecast-trials.tsv)
include production and integrated verification beginning at the R16
paid reconstruction, excluding the earlier compact parent and extra
research audits. The first R16 verified 617 endpoints used 12.111
billion units for new staggered, 26.712 for new fixed, 26.320 for
repeat fixed and 25.911 for repeat staggered. The latter reached 618
at 42.661. Each R17 sibling resumed at 11.760 billion cumulative units.
[First-round telemetry](R17-projections.tsv) shows 617 after another
1.875–1.958 billion in discovery. The first independently replayable
outputs in these runs cost 16.127 billion cumulatively for the four-round
split and 18.762–19.201 billion for the eight-round siblings. Plain,
periodic and split produced identical 617 proof bytes. The two
continuations from split kept that proof. These costs belong to the
producer, with no speedup attributed to the offline forecast.

The archive is `larch3-r17.beSc2vA4/forecast` under the sibling results
repository. Recomputing all policies from the start through passes 16,
32 and 64 of repeat staggered took 0.17, 0.34 and 0.76 CPU seconds in
one local timing, including decoding and writing slates. The tests
compare the twelve R16 prefix catalogs with the archived independent
decoder, reject reversed chronology, duplicate records, missing paid
rows and excess records, and cross-check payment arithmetic.

Run from the research checkout with Bash, gawk, a C++20 compiler and
the two original archives. The run writes a fresh temporary directory.

```bash
set -euo pipefail
s=../ogi-phylo-results/larch3-r16.ukqoVen2
t=../ogi-phylo-results/larch3-r17.beSc2vA4
e=$(mktemp -d)
p=publication/benchmark-r17-forecast
checker=$s/final/install/bin/larch3
cpu=1
g++ -std=c++20 -O1 -Wall -Wextra -Wpedantic "$p.cpp" -o "$e/forecast"
"$p-roster.sh" "$e/forecast" "$s" "$cpu" "$e/r16"
"$p-score.sh" "$e/forecast" "$checker" "$cpu" "$e/r16/roster.tsv" "$e/audit16"
"$p-future.sh" "$e/forecast" "$s" "$t/projections/main" "$e/r16" "$cpu" "$e/audit17"
cat "$e"/audit17/*-roster.tsv >"$e/roster17.tsv"
"$p-oracle.sh" "$checker" "$cpu" "$e/audit16/trials.tsv" "$e/r16/roster.tsv" "$e/oracle16"
"$p-oracle.sh" "$checker" "$cpu" "$e/audit17/trials.tsv" "$e/roster17.tsv" "$e/oracle17"
"$p-shared.sh" "$checker" "$cpu" "$e" "$e/shared"
"$p-test.sh" "$e" "$s" "$cpu"
"$p-aggregate.sh" "$e" "$e/results"
(cd docs/atg/origins && sha256sum --quiet -c "$e/results/SHA256SUMS")
```

For the cold comparison and the two later extensions, run the following
after the preceding commands. The extension decoder reads paid closures
without imposing the forecast slot budget.

```bash
c=$t/cold/d10/solution
for step in 6 7; do
  run=$(realpath -e "$c/step-$step")
  mkdir "$e/cold-$step"
  (cd "$e/cold-$step" && "$e/forecast" plan "$run")
done
for i in 1 2; do
  run=$t/extend-d10/$i/run
  od --endian=little -An -v -tu8 -w8 "$run/discovery.bin" |
    gawk -f publication/benchmark-r16-projection-support.awk "$run/proof.txt" - |
    LC_ALL=C sort >"$e/support-$i.tsv"
done
gawk -v metrics="$e/cold-metrics.tsv" -v extension="$e/cold-extension.tsv" \
  -f "$p-cold.awk" \
  publication/R16-projections-timeline.tsv "$e/results/r17-forecast-ingredients.tsv" \
  "$e/r16/repeat-stagger-32/before.tsv" "$e"/cold-{6,7}/before.tsv \
  "$s/projections/compact-repeat-explore/run/proof.txt" "$c/step-7/proof.txt" \
  "$e"/support-{1,2}.tsv "$t/extend-d10/2/run/proof.txt" \
  >"$e/cold-overlap.tsv"
for key in metrics overlap extension; do
  cmp "$e/cold-$key.tsv" "docs/atg/origins/r17-forecast-cold-$key.tsv"
done
```
