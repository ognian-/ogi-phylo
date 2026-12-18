# Independent projection menus on d1

## Hypothesis

The R12 retained d1 portfolio paid no newly generated triples and did
not recover even the site set of a directly paid historical triple.
A [retrospective check](../../ogi-phylo-results/larch3-r12.SDetaCcP/portfolio/hints.tsv)
found that the mean of eight saved site vectors violated 85 of the 143
historically paid triple inequalities. This suggested a prospective
question. Can those prices guide discovery without access to the old
recipes, and do the new shapes earn payment in the receiving bank?

## Intervention

The native opt-in command is `refit --resume RUN --rounds 2 --projections
--out NEW`. It keeps the ordinary incidence, live dual and previous
dual menus. The [extra generator](../src/topology_certify_portfolios.cpp)
caches only the original site coordinates of the opening checkpoint
before the first rebuild invalidates its saved points. It uses their
mean on the first pass. On later passes it averages that mean with the
next individual, cycling in stored order. With no saved points it uses
the live site dual, then the midpoint of the current and previous site
duals. These inputs are heuristic. They include no proof of feasibility
in the larger bank.

Each extra [sweep](../src/topology_certify_bridge.cpp) has its own lease
of at most 1.6 billion work units and one eighth of the remaining budget.
It searches strictly violated pair and binary triple inequalities.
The fixed reference and one alternate per site determine a contrast.
Incompatibility with a central contrast gives an ordered neighbor list.
For high degree centers the search samples one neighbor from each of
192 contiguous strata after rotating the order. The occupancy of each
candidate three-dimensional cube determines a possible facet. Separate
winners preserve doubled coordinates, seven-tip facets and shorter
panels. Four-site guards remain in the ordinary sweep.

A bank index filters site inequalities already present with at least
the proposed debit. First preference goes to large deficits with
at least one new site for a pair or two for a triple. Repeated passes
double the site use threshold until the menu fills or the candidates
run out. At the d1 work budget each extra menu can offer 2,048 rows.
The solver materializes each retained panel on its actual named tips,
rebuilds the inequalities, prices the entire enlarged bank and checks
the packing. Only standalone receipt verification establishes the
reported bound.

The extra counters in `RESULT.json` report scans, truncations, offers
before merging and nested work. A truncation can reflect the neighbor
limit. `hint_novel` counts distinct site and factor vectors in the
extra menu absent from the ordinary menus on that pass. Different
panels can realize different debits on the same vector. `hint_paid`
counts distinct newly admitted primitives on those supports that
ever earn direct payment or supply a paid cut. The final `new_paid`
counter instead counts direct payment of additions from all menus on
the last refit.

## Experiment design

Both arms start at the [retained R12 portfolio](../../ogi-phylo-results/larch3-r12.SDetaCcP/portfolio/trials/d1/retained/portfolios/run/)
with 24,821 inequalities, 21,377 columns and the same 10,999–11,870
interval. The [R12 control](../../ogi-phylo-results/larch3-r12.SDetaCcP/d1feedback/)
used ordinary full pricing and two feedback rounds. It had a 240
billion production cap and spent 47.48 billion. The intervention uses
the same initial bank and ordinary pricing with two extra menus, a
200 billion production cap and a diagnostic history trace. Both have
120 billion verification units, 4 GiB and 1,200 seconds. The initial
fit matched exactly at 2,782 pivots and 9,456,068,742 pricing units.
This is a historical comparison under different production caps. It
does not measure throughput under identical hardware conditions.

The [partial-pricing pilot](../../ogi-phylo-results/larch3-r13.0nYf7N7K/d1/trials/projections/)
used the same intervention with `--fast`. Its first feedback round
alone took 20,174 pivots and 94.93 billion pricing units. It reached
a total of 111.01 billion production units and still packed to 10,999.
After 868 seconds the command reported a limit during the second round.
It issued no certificate. The preserved partial history supports
diagnostics only. No fast control ran after this failure. All comparisons
below use ordinary full pricing.

## Results

The [native runs](../../ogi-phylo-results/larch3-r13.0nYf7N7K/d1/full/results.tsv)
converged to the same exact charge, 21,998/2. Replaying each proof from
source and proof alone with the R12 checker confirmed **10,999–11,870**.
The historical 11,015 lower bound remains 16 points higher. Neither run
paid a newly added primitive at the endpoint.

| Metric | R12 control | R13 projections |
|---|---:|---:|
| Admitted rows | 1,448 | 5,538 |
| New pair panels | 233 | 2,907 |
| New triple panels | 800 | 2,216 |
| New four-site panels | 240 | 240 |
| New incidence rows | 175 | 175 |
| Historical paid pairs recovered exactly | 0 | 7 |
| Historical paid triples recovered by site set | 0 | 0 |
| Generation work, billions | 3.837 | 4.632 |
| Feedback pricing work, billions | 33.062 | 88.006 |
| Total work, billions | 47.481 | 103.264 |
| Verification work, billions | 0.361 | 0.361 |
| Peak bytes | 125,667,440 | 133,568,556 |

The [extra sweeps](../../ogi-phylo-results/larch3-r13.0nYf7N7K/d1/full/projections.tsv)
spent 606,587,950 units across two truncated scans of the eight inherited
vectors. They offered 2,679 pairs and 1,417 triples including 431
doubled normals. The sum of within-round novel support counts was 4,084.
No hint-only primitive earned payment in either round. Of the 55.78
billion extra work units in this comparison, 54.94 billion went to
pricing the enlarged banks.

### Where recovery failed

The [post-run audit](../../ogi-phylo-results/larch3-r13.0nYf7N7K/d1/full/support.tsv)
compares distinct historical shapes with direct mass. Exact matches
use all named ranks and weighted site labels. The weaker comparisons
drop the panel or both the panel and factors. Seven of the 295 historical
pairs reappeared exactly. Three of these seven violated the opening
live dual. All seven stayed unpaid. Neither the 143 historical triples
nor the 19 four-site shapes yielded a single matching site set.

The [three price snapshots](../../ogi-phylo-results/larch3-r13.0nYf7N7K/d1/audit-full/results.tsv)
show where the triple search lost coverage. Of the 143 historical triples,
87 violated the opening live dual, 85 violated the first updated dual
and 82 violated the last one. Only 38 had all three sites represented
somewhere among the newly admitted triples. Just 17 had even one pair
appearing together in a new triple. One had two of its three pairs
represented. These counts concern the emitted triples. They cannot
determine which opportunities were lost by sampling, by contrast
ranking or by the final quota.

Meanwhile 629 of the 1,008 new first-round triples violated the opening
dual, and 584 of the 1,208 second-round triples violated the next dual.
Every apparent violation disappeared after refitting, at unchanged
charge. Violation here uses the actual reconstructed debit and a
`1e-7` tolerance on the floating site prices. It is a forecast feature.
The checker uses the final rational packing.

The next experiment should separate candidate coverage from willingness
to pay. Before taking a per-contrast maximum, keep a small sample of
distinct low-frequency incident pairs per site. Form triples by closing
these pairs through a second contrast, then track the losses at
enumeration, ranking and emission with the same post-run protocol.
Reserve a separate budget for shapes that challenge several alternative
dual solutions at the same objective. A single high deficit can be
absorbed by moving the prices, as these refits demonstrate.

## Reproduction

The first driver reruns discovery, independently verifies source and
proof with the earlier native checker, and verifies the archived control.
Only after both endpoints are available does it compare new rows against
the historical paid shape list. The second driver examines the dual
prices in the three completed history frames. Both post-run audits use
a system C++17 compiler. Neither audit supplies inputs to discovery.

~~~bash
A=$HOME/github/ogi-phylo-results
R=$A/larch3-r12.SDetaCcP
H=$A/atg-resume.GAZBbePV
S=$A/larch3-r13.0nYf7N7K
L=$S/core/larch3
D=$(mktemp -d)
publication/benchmark-r13-projections.sh "$L" "$R" "$D/full"
publication/benchmark-r13-projections-audit.sh "$R" "$H" "$D/full" "$D/audit"
~~~

The optional final argument `fast` to the first driver attempts a fresh
pair under partial pricing and stops on producer failure. Use a new
directory. To inspect the archived artifacts without rerunning the
solver, verify the checksums in `$S/d1/full` and `$S/d1/audit-full`.
