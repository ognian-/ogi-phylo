# R16.4 · Can a larger projection survive repricing?

**The d1 control raised the native bound from 10,999 to 11,000.**
One new pair sufficed when combined with a redistribution of old
payments. The extended d1 refit exhausted its allowance. The d4 arms
retained the same 11,049 proof. The stronger historical bounds remain
11,015 and 11,055 respectively.

[R15](R15-contacts.md) established a packing optimum of 10,999 for
each of two d1 banks. Changing how the contact triples were ranked
did not change that optimum. On d4, [four exchanges](R15-selective.md)
offered 406 projections to the original partition. None supplied
a paid improvement or a paid tight alternative.

## Construction

Both new searches use the [same sparse operation](../src/topology_certify_rotate_growth.hpp).
A support partitions all named terminals and the fixed reference by
their joint observed words. For a candidate site, count how many new
classes it would create. In each existing class, count the distinct
nonreference states. Subtract one if every member differs from the
reference. Sum the results across classes. Computing this increment
needs only the site's sparse deviations. After choosing a site,
recompute the owners of the refined classes. A unit test compares every
additional site on all 32 subsets of five four-state columns against
an independent census.

Subtract the single-site baseline from each increment. The d1 search
also subtracts the site's repaired opening price. Maximize this score
at each step, using the candidate order for ties. A weak individual step
can expose profitable splits later in the chain, so a nonpositive
increment does not terminate growth.

The only portable recipes in this trial have unit coefficients on
original sites. For every proposed support, recount its projected
terminals and take the higher of the connector and metric floors.
A strictly positive excess over the sum of singleton costs produces a
connector row. Reconstruct the recipe in the ordinary hybrid checker.
Private occurrence columns stay with their own partition.

### d1 contact search

Add `--portable` to `refit --projections --mixed --complements --rounds 1`.
Preserve every inherited pair, every ranked contact triple and both
ordinary menus. The [additional search](../src/topology_certify_portfolios.cpp)
has an explicit exploratory allowance of **32 complementary pairs**
per generation round and at most one eighth of remaining work capped at
1.6 billion units. If the optional lease runs out, keep the direct menu
and charge the failed search. A malformed input aborts the transaction.

1. Take at most 128 evenly spaced triples from the selected contact
   order. Begin with the three sites, then add coordinates from their
   original blocks in lane order, stopping at 32 distinct sites. If the
   pool has fewer than 12 sites, try up to eight subsequent triples.
   Skip pools of fewer than eight sites.
2. Grow the anchor on this pool. Require both the anchor and its
   complement to have at least four sites. Retain the prefix with the
   highest minimum signed diversity deficit across the R15 cover panel.
   This uses the distinct-word count minus one, singleton costs and
   the sum of site prices. Every cover passes the opening-bank checks
   at the same rational cost.
3. Compute actual connector debits for both pieces. Rank local
   partitions by their worst combined signed deficit, then by the sum
   over covers. Select up to 32 pairs and emit only positive debits.
   The two halves of one pair are disjoint. Different pairs can overlap.
   The final fit prices each half independently and can use arbitrary
   checked nonnegative masses. No new structural partition is opened.

The finite-bank audit checks every signed capacity and rational charge,
the identity of both openings, and inclusion of the entire control bank
in the expanded bank, with primitive insertions accounted for before
cuts. It rounds and repairs the three price vectors on a grid of
\(10^{-11}\), then verifies every inequality. A cover gives an upper
bound on that finite packing optimum. A cover earns no tree lower bound.
The audit reports violations under the opening and repriced control
covers separately. The generator never sees the control's future prices.

### d4 exchange search

Add `--portable` to `refit --rotate 1 --selective --directional`.
The [selector](../src/topology_certify_rotate.cpp) keeps the R15 panel,
single-exchange screen, per-block floor test, debit accounting and
direct menu. Seed two chains with the incoming sites on both changed
blocks. Each block gets first priority once on a tie. Seed another two
chains with one additional retained site from each block when possible,
using the next or previous lane. Offer widths 4, 8, 12, 16, 24 and 32
as available. Sort and deduplicate by support before the cold return fit.

Gross-loss vetoes get up to four donor recovery probes, allowing every
shortlisted veto a measurement. The control retains its two slots and
reserves the second for a paid return. Consequently this is a joint test
of wider projections and broader recovery. Both arms still require
a checked strict improvement or a paid tight substitute at equal charge
on the restricted parent support. A veto also requires a checked donor
packing that fully recovers the original objective. Only a selected
exchange can trigger full donor acquisition. No growth rounds follow
the d4 selector, isolating the immediate result.

## Measurement

The [frozen protocol](../../ogi-phylo-results/larch3-r16.ukqoVen2/complement/design.txt)
uses the R15 native continuations `contact/complements/run` for d1 and
`growth/d4-tail` for d4. No historical operands, cover files or hand
selected sites enter either producer. Each comparison differs only in
`--portable` with 200 billion producer units, 120 billion verification
units, 4 GiB and 1,800 seconds per arm. Both use fast pricing and
record full history. The d1 feedback fit reuses the initial basis.
Only replay by the earlier R15 checker on a copy without the checkpoint
or history can count toward the tree interval.

The [source snapshot](../../ogi-phylo-results/larch3-r16.ukqoVen2/complement/private/measured/src/)
preserves the measured implementation. After launch we folded new class
initialization into its terminal census with the same ordering and
meter. The two jobs for a dataset started close together. The d4 jobs
shared processors with d1 later, so elapsed times are confounded.

`portable_tested` counts supports sent to the floor computation, including
duplicates. `portable_offered` counts positive proposals before the final
bank merge. `portable_width` is the maximum offered width. On d1,
`portable_violations` counts offers violating every sampled cover and
`portable_paid` counts distinct admitted connectors paid by the fit.
On d4 these counters concern novel rows violating the numerical parent
point and payments across the restricted return fits. The d4 work field
covers construction only. It is included in return work. The d1 field
also includes independent cover preparation and ranking. Both fields
exclude the final fit.

The [tests](../tests/topology_certify/rotate.cpp) exercise a case in
which the union of two independent pairs attains a tree charge of
18, compared with 9 from the two pairs. The
[portfolio tests](../tests/topology_certify/production_portfolios.cpp)
check the preserved contact prefix, support order, independent rebuild,
idempotent extension and attribution of a checked payment.

## What earned the unit?

The [d1 control](../../ogi-phylo-results/larch3-r16.ukqoVen2/complement/d1-control/run/)
started with 27,432 rows, 317 payments and 2,445 basis entries.
The R15 continuation retained no challenger vectors. The contact sweep
therefore used the live site prices. It offered 1,300 pairs and 688
triples. Rebuilding the entire batch admitted 22 incidences and 2,492
shared shapes. Feedback took 27,230 pivots. Production used
190,447,286,035 units and [R15 replay](../../ogi-phylo-results/larch3-r16.ukqoVen2/complement/replays/d1-control/replay.json)
used 360,642,941 more. The tree remains at 11,870.

Of the new recipes, only `p26361` earned payment. A four-tip shape
on named ranks 0, 28, 29 and 225 establishes \(z_{432}+z_{560}\ge1\).
It takes unit mass. Both sites began at price zero with capacity
fully spent. The final solution uses only this addition and old rows.
The [independent exact covers](R16-forecast.md) put the opening and
the entire expanded control at 10,999 and 11,000. By inclusion, adding
this pair alone to the opening also gives a finite optimum of 11,000.
That proves sufficiency. Other additions could offer substitutes.

The [exchange audit](benchmark-r16-complement-augment.cpp) fixes every
unchanged payment. For each of the ten changed rows, select its opening
or final mass independently. Recheck the exact signed residuals on all
touched columns. Of 1,024 switches, 144 are feasible, eight keep
10,999 including the initial state, and only the complete switch
improves. A subset dynamic program minimizes the largest simultaneous
move over paths that change each payment once and never lose charge.
The [minimum is five](../../ogi-phylo-results/larch3-r16.ukqoVen2/complement/audit/augment.tsv).

| Remove unit mass | Supply unit mass | Result |
|---|---|---:|
| p251, p2820, p6572 | p2827, p3422 | 10,999 |
| p267, p4440 | p4422, p19161, p26361 | 11,000 |

This restricted minimum says nothing about alternative masses or
intermediate rows. It suggests finding neutral replacements around
zero-priced saturated sites before ranking newly violated pairs.
The first switch frees capacity at site 3,437, needed by old pair
`p19161` on sites 944 and 3,437. The second removes `p267`, freeing
sites 560 and 944, and replaces `p4440`, freeing site 432.

## What remains unresolved?

**d1.** The portable arm returned a [limit error](../../ogi-phylo-results/larch3-r16.ukqoVen2/complement/d1-portable/stderr)
with no proof or checkpoint. An isolated [diagnostic rerun](../../ogi-phylo-results/larch3-r16.ukqoVen2/complement/prefit/)
stops immediately before feedback pricing. Its last frame is explicitly
unpriced and carries the old masses and prices. It reproduced the same
opening and full control menu, then added 64 distinct connectors up to
width 28. Generation used 2,030,457,894 units including 96,361,407 for
the optional search alone. Of 256 supports tested, 17 selected offers
violated every sampled cover. The [cross-check](../../ogi-phylo-results/larch3-r16.ukqoVen2/complement/audit/finite.tsv)
found 31 violations at the repaired opening and 30 remaining under
the repriced control. Thirty also violate one exact control optimum
cover. The optimum of this last 30,010-row bank is open. No fractional
or integer increase follows from those violations.

**d4.** Both arms screened 4,052 proposals, scored 48 and fully
evaluated four. The [portable search](../../ogi-phylo-results/larch3-r16.ukqoVen2/complement/audit/rotation.tsv)
added 83 rows from 96 supports up to width 32, raising novel return
offers from 329 to 412. Twenty-nine new rows violated the parent
point. None earned payment. Neither arm found a paid strict gain
or tight tie. One control rescue and four portable rescues all missed
the original objective. No local probe exhausted its allowance.

The reported exchange of sites 2,034 and 189 risks 25 payments worth
1,969,086/11,082. Its donor probe attained 661,328/60, approximately
26.315 below the parent charge of 122,438,901/11,082. This is a
feasible recovery attempt, without a donor upper certificate.
Neither arm opened a donor. The proofs and checkpoints were identical.
The [paired costs](../../ogi-phylo-results/larch3-r16.ukqoVen2/complement/audit/summary.tsv)
were 11,792,506,029 and 11,974,947,721 producer units, plus
841,550,971 per independent replay. The observed tree remains 14,227.

## Reproduction

~~~bash
A=$HOME/github/ogi-phylo-results
P=$A/larch3-r15.yQd8R5mf
L=$A/larch3-r16.ukqoVen2/complement/larch3
D=$(mktemp -d)
for id in d1 d4; do
    for arm in control portable; do
        publication/benchmark-r16-complement.sh "$L" "$P" "$D/runs" "$arm" "$id" ||
            [[ $id-$arm == d1-portable ]] || exit 1
    done
done
publication/benchmark-r16-complement-collect.sh "$P/final/install/bin/larch3" \
    "$D/runs" "$D/audit" "$A/larch3-r16.ukqoVen2/complement/prefit"
~~~

The collector requires a complete proof and fresh replay for each
success. The optional fourth argument supplies only the diagnostic menu
for a failed d1 portable run with the recorded limit error. The audit
checks the carried prices and all inherited rows before comparing the
unpriced suffix. No diagnostic artifact enters a producer or verifier.
