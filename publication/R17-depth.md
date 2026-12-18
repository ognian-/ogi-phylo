# R17 · Repricing omitted incidence rows on the live basis

One scan at the smaller fit recovered the native bounds of **7,969
on d3** and **11,050 on d4** using 90 of 364 and 222 of 512 new
incidences, respectively. Both proofs replayed with the R16 release.
The R16 full batches needed fewer pivots and less work. Keep full
admission as the default on these menus. The scan is useful for
testing whether a small subset explains the gain. The stronger
assisted d4 bound remains 11,055.

## One extra scan per batch

The [R16 d3 follow-up](R16-depth.md#retrospective-d3-confirmation)
reopened the direct-64 bank, imported 26 violated inequalities and
recovered the integer floor of the complete menu. That route needed
two producer invocations. Its selector extracted the omitted recipes
from an independently evaluated sibling.

The native [refit command](../src/larch3_certificate_refit.cpp) now
keeps those recipes in memory for one more decision. With
`--nominate direct`, each batch first admits at most 64 rows in their
original order, ranked by deficit at the opening prices. After pricing
this smaller bank it carries out the following steps.

1. Reconstruct the omitted incidence rows from their block and tip
   labels. Repair the new cover on the grid of 100 billion ticks per
   unit and check it against every row of the smaller bank.
2. Scan all deferred rows once. Retain every strict violation of that
   cover, preserving order. Ties at zero stay out.
3. If anything qualifies, insert those recipes and reprice from the
   current basis. Shift cut payments and basis references by the
   exact insertion count. Check that the retained inverse is valid
   before using it. Charge a failed reuse attempt and the fallback
   solve if one is needed.
4. Discard the deferred list. A further batch starts with the latest
   payments and prices and the same parent cursors.

The flag also accepts `--nominate first` to test an unranked initial
subset. An empty list skips the scan, and an empty admission skips
the additional solve. The `--rounds` argument counts requested
generation batches. The JSON `rounds` field counts actual feedback
fits. A scan adds no generation passes. The command publishes a
single independently verifiable proof. Intermediate prices and
payments appear in the optional history.

~~~bash
larch3 refit --resume "$PARENT" --out "$NEW" --fast --history \
    --rounds 1 --sweeps 4 --nominate direct --rescan
~~~

## Comparison with fixed menus

These are controlled follow-ups on the two known R15 growth tails.
The [protocol](benchmark-r17-depth-plan.md) preceded the new fits.
Each command starts from the same R15 parent bytes as the
[R16 controls](R16-depth.tsv). Neither sibling histories nor extracted
rows enter the R17 commands. The work limits remain 180 billion on d3
and 90 billion on d4. Both have 120 billion verification units, 4 GiB
and 1,800 seconds. Wall time is sensitive to host load.

| Case | Route | Admitted | Packing | Verified LB | Work incl. check, B | Peak, MB |
|---|---|---:|---:|---:|---:|---:|
| d3 | R16 direct | 64 | 7,967.88576937 | 7,968 | 65.892 | 171.3 |
| d3 | R17 direct + scan | 90 | 7,968.48141526 | 7,969 | 95.829 | 171.6 |
| d3 | R16 all | 364 | 7,968.48141614 | 7,969 | 69.395 | 171.7 |
| d4 | R16 direct | 64 | 11,049.24411917 | 11,050 | 24.468 | 153.0 |
| d4 | R17 direct + scan | 222 | 11,049.52289987 | 11,050 | 32.869 | 153.5 |
| d4 | R16 all | 512 | 11,049.52289988 | 11,050 | 24.890 | 153.6 |

[Production records](R17-depth.tsv) include the initial restoration,
all attempts at carrying the basis, row reconstruction, both pricing
stages and proof emission. The comparison above includes the native
verification cost. `rescan_work` is a subset of production work, starting
at the second admission step after the smaller fit. It includes the
reconstruction and checked scan, second pricing and history emission.
Keeping the omitted recipes during the first selection is charged
earlier. Parent acquisition and offline checks are outside these
commands. The independent R16 verification cost is recorded as
`replay_work`.

On d3 the two fits reused the live basis without fallback. The full
native route saved **4.1%** versus the 99.925 billion units of
direct plus a separate [reopened supplement](R16-depth-supplement.tsv).
It took **38.1% more** work than pricing all 364 rows in one fit.
The R16 reopened figure includes both production verifications. Its
historical recipe extraction and the sibling fit that supplied the
recipes are separate expenses documented in R16. The live route
requires neither expense.

The reported d3 supplement pivot count fell from 6,853 to 4,253.
The [basis installer](../src/topology_certify_repack.cpp) charges
one pivot for each named row. The [older run](../../ogi-phylo-results/larch3-r16.ukqoVen2/depth/supplement/run/RESULT.json)
installed 2,642 keys, leaving 4,211 pivots after setup. Thus most
of the apparent saving comes from how the basis is installed.
Pricing the supplement fell just **1.27%**, from 30,308,418,759 to
29,924,646,590 work units. On d4 both fits also reused the basis
without fallback. The route cost **32.1% more** than the full batch.
The computed memory peaks in decimal MB were nearly unchanged.

## What the extra rows changed

[The audit](R17-depth-overlap.tsv) compares each fitted bank and all
its signed capacities with the recorded payments. For both inputs it
compares the opening and direct frames with R16, including named
recipes, prices and masses. It checks the ordering of the first 64 by
reconstructing the opening ranking. Then it tests each omission against
the repaired direct cover. It requires the appended rows to match
the violations exactly and in order. D3 also has the earlier reopened
fit for comparison on the same supplemented bank.

| Case | Violated after direct | Paid among these | Direct rows paid before → retained | Direct rows newly paid | Still violated after scan |
|---|---:|---:|---:|---:|---:|
| d3 | 26 of 300 | 10 | 22 → 20 | 3 | 3 |
| d4 | 158 of 448 | 8 | 7 → 5 | 2 | 56 |

Across the two cases, five initially unpaid direct nominations
received positive payment after supplementation. The final d3
selection paid 29 of the full batch's 34 new payees. D4 paid just
11 of 21. Yet the fractional packings differ from full by only
0.00000088 and 0.00000001. Exact payee recall misses the value of
substitutions.

The full bank's independently checked cover bounds the best possible
fractional packing on **any** subset of its rows. Subtracting the
live packing from that cover limits the gain still available in the
menu to 0.00000321262 on d3 and 0.00000190525 on d4. These are
finite-bank statements. They do not bound further progress using new
inequalities or other proof methods.

The largest d3 deficit at the final repaired cover was 0.01072319358,
over **3,337 times** the upper bound on the combined gain from all
omitted rows. On d4 the largest was just 0.00000000219. Many tiny violations
can reflect price repair or rounding. Even a substantial violation
can disappear after changing the cover. A useful next test would
maintain several checked covers on the current bank and search their
convex hull. If an exactly checked mixture satisfies every proposed
row at a cost no greater than the current integer bound, this menu
cannot improve that bound through fractional packing alone.
This would provide a stopping test without needing the full sibling
fit used for this retrospective calculation.

## When to move to a different producer

The [stage ledger](R17-depth-stages.tsv) reads three separate R16
continuations from their own cold checkpoints. It uses their logged
first, second and last fractional packings. A zero denominator marks
missing information. These are discovery diagnostics. Published proof
hashes are checked against the [R16 restart ledger](R16-resume.tsv).

| Cold continuation | Integer bound | Last reported packing across successive stages |
|---|---:|---|
| d1, stages 0–7 | 10,994 throughout | Exactly 10,994 at all eight stages |
| d3, stages 3–7 | 7,935 throughout | 7,934.1302 → .1702 → .2322 → .5218 → .5349 |
| d4, stages 2–5 | 11,049 → 11,050 | 11,048.1429 → .1875 → .2000 → 11,049.0348 |

D4 would have stopped one stage before its last integer improvement
under a two-stage stop based only on the integer bound. Both intervening
stages still raised the reported fractional charge, even though together
they added only 0.0572. The next stage's first fit reached 11,048.9. D3 also made
continued fractional progress. Reopening its 67,491-row bank improved
the reported charge in stage 7 despite zero additional passes.

D1 gained 6,431 rows with no fractional movement visible at these
checkpoints. Its last six stages spent 60.065 billion units including
their verification. The evidence supports testing a change of producer
when both the ceiling and the best checked fractional charge stay
unchanged across two attempts, preserving the existing bank and cursor.
Use exact rational comparisons and defer the decision if either stage
lacks a complete fit. The potential reuse of d1's remaining work is
an opportunity. This retrospective comparison cannot establish that
a different producer would have improved its score.

## Reproduction

The [trial archive](../../ogi-phylo-results/larch3-r17.beSc2vA4/depth/)
records the driver and plan digests, exact commands, histories,
proofs, price checks and independent replays. The R17 pilot SHA-256 is
`91ffd2cde2fcc70d7a9a6657e7ddf856e636d04f20387efc52ed9df0a6b20332`.
The older R16 release verifies fresh copies containing only
`source.pb` and `proof.txt`. The offline collector uses Bash, GNU
awk and C++20.

~~~bash
A=$HOME/github/ogi-phylo-results
P=$A/larch3-r15.yQd8R5mf
R=$A/larch3-r16.ukqoVen2
E=$A/larch3-r17.beSc2vA4
W=$(mktemp -d)
D=$W/depth
for id in d3 d4; do
    publication/benchmark-r17-depth.sh "$E/pilot/larch3" "$P" "$D" "$id"
done
publication/benchmark-r17-depth-collect.sh "$E/pilot/larch3" "$P" "$R" "$D" "$W/report"
publication/benchmark-r17-depth-stages.sh "$R" > "$W/stages.tsv"
cmp "$W/report/results.tsv" publication/R17-depth.tsv
cmp "$W/report/overlap.tsv" publication/R17-depth-overlap.tsv
cmp "$W/stages.tsv" publication/R17-depth-stages.tsv
~~~

To check the archived runs without refitting, skip the loop and use
`D=$E/depth`.
