# Completing rare incident pairs on d1

## Question

[R13](R13-projections.md) recovered seven historical pairs on d1 and
none of the 143 paid triples, even by site set. Only one of the 143 had
two of its three edges represented in new triples. Is that loss caused
by the choice of neighbors, the deficit ranking or the final menu cap?
Do better contacts survive refitting?

## Native intervention

`refit --rounds 2 --projections --contacts` replaces the independent
pair and triple sweep with a triple-only sweep. It keeps the original
incidence and projection menus, the same extra offer cap and the same
work lease. It uses no list of historical supports. The site forecast
is the mean of eight inherited site vectors on this parent. In the
second round the first vector gets half the weight and the mean gets
the other half. The live prices come from the preceding full fit.
Occurrence coordinates never transfer between partitions.

Each vertex represents one site and a repeated alternate against its
repeated reference. An edge requires all four binary profiles including
the fixed reference. A cheap screening test uses the smaller nonnegative
price at each site across the two assignments. The separator counts
degrees on this graph without storing every edge. For each center
with at least two neighbors it then chooses up to ten directed contacts
without replacement. Rarity means low degree under this round's price
screen. The experiment keeps no count of past appearances of an edge.

* Four slots favor neighbors with few possible partners.
* Three favor pairs whose unit inequality is nearly tight in both price
  vectors. The cost is the sum of absolute deviations from tightness.
* Three rotate through remaining candidates, preferring alternates
  beyond the first. Ties in each group follow the rotated order.

For every retained contact the search considers the full neighborhood of
its center as potential third vertices. All three sites must be distinct.
The ordinary R13 sample of 192 neighbors does not apply to this sweep.
Each valid occupancy mask determines a uniform or doubled three-site
facet. Named tips witnessing the occupied cells travel with the recipe.

For a proposed facet let \(g\) be its deficit at one assignment.
Let \(e_{ij}=\max(0,1-x_i-x_j)\) on conflicting pairs witnessed in
that same cube, and zero otherwise. On three sites the largest
fractional packing of these deficits under unit site capacities is
\(p=\max(\max e_{ij},\sum e_{ij}/2)\). With one doubled capacity
replace the half sum by the sum of the two incident deficits at the
doubled site. These are the extreme possibilities of the three-edge
packing. Subtracting \(p\) discounts violations already explained
by pair conflicts. This local calculation makes no assertion about
which inequalities the global bank contains.

Let \(h,d\) be the positive parts of \(g-p\) at the inherited and
live vectors, respectively. A slot keeps the strongest available
completion by \(\min(h,d)+(h+d)/4\), quantized to \(10^{-7}\).
The inherited vectors can be infeasible, and the two scores can be
correlated. They provide a ranking only. The bank index excludes rows
with the same coefficients and at least the candidate debit. The
existing site coverage rule then spreads offers before raising reuse
thresholds. Exact reconstruction, full refitting and standalone receipt
verification determine any bound.

Counters accumulate over rounds. `contact_edges` counts directed edges,
`contact_anchors` counts eligible centers processed, `contact_rare`
counts filled low-degree slots and `contact_alternate` counts slots
with a nonfirst alternate at either endpoint. `contact_wedges` counts
priced, distinct-site wedges reaching the cube scan. `contact_facets`
counts valid masks. `contact_consensus` counts masks with positive
residuals on both assignments. `contact_finalists` counts occupied
slots before deduplication and `contact_emitted` counts offered rows.
Orientations can repeat the same support. A capped neighborhood sets
`hint_limited` even if the full work lease is not consumed.
`contact_work` is included in `hint_work`, generation and total work.

## Comparison

The control reran `--projections` using the R13 installed binary.
The treatment added `--contacts` using the integrated R14 binary.
Both used full pricing on the [same retained parent](../../ogi-phylo-results/larch3-r12.SDetaCcP/portfolio/trials/d1/retained/portfolios/run/),
two feedback rounds, 200 billion producer units, 120 billion verifier
units, 4 GiB and 1,800 seconds. The command paths, input checksums
and histories are in the [paired archive](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/contact/).
The fresh control reproduced the archived R13 history byte for byte.
Both opening fits used 2,782 pivots and 9,456,068,742 pricing units,
with identical payments and site prices. The opening bound was 10,999
against the 11,870 tree and the stronger assisted bound of 11,015.
Processor throttling makes wall time unsuitable for comparing these
runs. The two arms have equal ceilings on offers and total work.
They spend different amounts and use different mixtures of row widths.

The opening diagnostic replays the extra sweep using the native separator,
the inherited vectors and the common first fit. It checks every emitted
named panel against the actual first feedback additions and saves both
menus with checksums before examining the historical supports. Of the
2,048 extra offers under each policy, R13 allocated 1,360 to pairs and
688 to triples. R14 allocated all 2,048 to triples. Opening separation
work rose from 302,910,769 to 674,846,020. There were 26,667,761
directed wedge scans and 21,827 occupied slots in the treatment.

The first feedback fit kept the exact charge at 21,998/2 in both arms.
The control used 5,910 pivots and 41.48 billion pricing units. The
contact fit needed 9,245 pivots and 91.47 billion pricing units.
It consumed 104.50 billion producer units through that frame, already
more than the complete two-round control at 103.26 billion.

The [two-round contact attempt](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/contact/contacts/)
reported a refit or verification limit after 908 seconds, while the
second fit was pending. It published no certificate and gave no final
work count. The 200-billion limit is a ceiling. The 104.50-billion
frame is a partial cost, inappropriate as a total. A captured trace
includes the first feedback frame through all site prices and part of
the occurrence prices. A fresh [single-round contact run](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/contact/one/run/)
on the original parent reproduced all 6,324,224 captured bytes. It
spent 104,540,347,343 production units and 360,642,125 verifier units.
The R13 checker replayed both published proofs from source and proof
alone. The single-round contact run and two-round control produced
identical proofs of **10,999–11,870**. The [terminal ledger](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/contact/results.tsv)
therefore compares different horizons. The analyses below use the first
feedback frame from each arm.

The [checked contact run](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/contact/contacts.tsv)
processed 3,392 centers on a graph with 2,890,214 directed edges.
It filled 13,544 low-degree slots and chose a nonfirst alternate on
16,005 contacts. These groups can overlap. Of 21,190,495 facet hits,
1,930,657 had positive residuals on both assignments. The sweep
offered 2,048 supports absent from the ordinary menus, including
378 doubled normals.

## Historical recovery

The [opening replay](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/contact/stages/summary.tsv)
tracks the 143 distinct historical triples with direct positive mass.
Each stage credits at most one hit per historical target across
orientations and alternate choices. This table tests site sets only.
The [rerun on the published histories](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/contact/stages-verified/summary.tsv)
checks the same stages using the two complete receipts.

| Stage | R13 | Contacts |
|---|---:|---:|
| All three sites have a repeated reference and a repeated alternate | 143 | 143 |
| All sites have an eligible contrast after the price screen | 123 | 132 |
| Two incident edges exist before sampling | 117 | 131 |
| A priced wedge has a valid facet | 103 | 130 |
| Some facet scores positively before sampling | 85 | 99 |
| Some positively scored facet is sampled | 37 | 32 |
| Some completion survives banking and slot competition | 0 | 4 |
| Admitted by the extra sweep | 0 | 2 |

The intervention exposed more potentially competitive combinations,
yet it sampled fewer of them. The visible improvement arose at the
per-contact winner stage. Changing the score and the slots together
prevents assigning the gain to either change alone. The survivor
counts also include bank filtering. For the four retained site sets,
the final spread and cap kept two.

The [control](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/contact/stages/control.support.tsv)
and [contact](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/contact/stages/contacts.support.tsv)
admissions include both ordinary and extra menus. Across new triples,
the number of historical targets with all three sites represented rose
from 14 to 77. The number with at least one pair represented rose from
3 to 18. The two recovered site sets also matched every historical
factor and every named tip. The mixed control recovered two historical
pairs exactly, while the triple-only sweep left that work to the
ordinary menus and recovered none. No new shape was paid in either fit.

An [equal-size check](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/contact/prefix/results.tsv)
takes the R13 extra sweep's 688 triples and the first 688 emitted
contact triples. Both historical hits already occur at positions
323 and 342. The contact prefix covers all three sites of 22 targets
and a pair of 11. The control covers 11 and 3, respectively.
The remaining 1,360 slots increased coverage to 74 and 18 without
recovering another historical triple. This is a retrospective count.
The shorter prefix has no separately verified fit.

## Testing the opposing prices

In a [cross-pricing check](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/contact/crossover/summary.tsv)
each admitted first-round triple was evaluated on the opening site
prices and both updated price vectors. A violation requires a deficit
over \(10^{-7}\). The new triples challenge many feasible directions
even though neither objective moved.

| Newly admitted triple | R13 | Contacts |
|---|---:|---:|
| Total | 1,008 | 2,368 |
| Violates opening prices | 629 | 2,043 |
| Violates the other fit's next prices | 248 | 1,343 |
| Violates both | 208 | 1,321 |
| Violates own updated prices | 0 | 0 |

The two [recovered historical panels](../../ogi-phylo-results/larch3-r14.Gf6cTdtK/contact/crossover/hits.tsv)
have unit factors and debit three. Their one-based site IDs and
deficits show the problem.

| Sites | Opening | R13 update | Contact update |
|---|---:|---:|---:|
| 201, 2002, 9698 | 2.5833 | 2.4062 | ≈0 |
| 3479, 5054, 9248 | 2.8182 | 3.0000 | −0.0223 |

The LP absorbed both large deficits by moving to another price vector
at the same charge. This explains why historical recovery is useful
for diagnosis but insufficient for selecting a profitable batch.

## Next experiment

Preserve the R13 pair allowance and compare three triple menus at its
original quota. Use the existing contrast winners, the contact prefix
and the contact winners with the following selection rule. Collect
several near-optimal prices from the same parent using independent
tie breaks. For a small screened pool choose nonnegative mixture
weights with unit sum to maximize the minimum total **signed** deficit
across those prices. Keeping negative margins is important. A convex
combination of adversarial prices can cancel large violations on
different assignments. Test the proposal on a fresh reprice, add each
surviving price vector and repeat within the same charged budget.
A sample of prices is only a forecast. A strictly positive minimum
over those samples can still disappear on an unseen assignment.
The exact bank refit and receipt checker remain decisive. Report
acquisition and fit costs as well as late payment over several rounds.

## Reproduction

The first driver reruns both policies. A resource limit on the contact
attempt triggers a separate single-round fit on the unchanged parent.
The driver preserves the failed log, verifies each completed receipt
using source and proof alone with the R13 checker, then compares the
sealed banks with archived paid panels. Use `collect` as a final argument
only when the producers have already run in a fresh destination.
The stages driver requires a matching native CMake Ninja build and
reads its existing libraries. The last two commands evaluate the
frozen prefix and cross-price the first-round additions.

~~~bash
A=$HOME/github/ogi-phylo-results
R=$A/larch3-r12.SDetaCcP
S=$A/larch3-r13.0nYf7N7K
E=$A/larch3-r14.Gf6cTdtK
H=$A/atg-resume.GAZBbePV
B=/tmp/larch3-prod-dev
L=$E/integrated/larch3
D=$(mktemp -d)
publication/benchmark-r14-contacts.sh "$R" "$S" "$H" "$L" "$D/pair"
publication/benchmark-r14-contact-stages.sh "$B" "$R" "$D/pair" "$D/stages"
publication/benchmark-r14-contact-prefix.sh "$R" "$D/stages" "$D/prefix"
g++ -std=c++17 -O2 publication/benchmark-r14-contact-prices.cpp -o "$D/prices"
T=$D/pair/contacts/run/HISTORY.tsv
if [[ ! -s $T ]]; then T=$D/pair/one/run/HISTORY.tsv; fi
"$D/prices" "$D/pair/control/run/HISTORY.tsv" "$T" "$D/offered.tsv"
~~~
