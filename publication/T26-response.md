# T26.2 · Forecasting the value of permissions under real tree donations

**On live d10 histories, current extra winner count picked a best bundle in
9 of 10 groups at both horizons.** Spectral regression picked 8 and 9.
A [fresh confirmation](#prospective-check-on-a-second-set-of-d10-histories)
on ten further histories found that virtually granting the current tree
before pricing improved 7 hits to 8. One group supplied the difference.
For finite replacement gaps, temporal features made the right distinctions
in the only two informative groups. Recovery of feasibility turned out to
depend strongly on how much the next donor changes. A local forecast worked
on deliberately perturbed trees and missed every live d10 recovery when
replayed there. This experiment evaluates a restricted grammar. No tree
record, global score bound or unrestricted optimum count changes.

## What was known

The [primary protocol](../tests/topology_family/t26_response_protocol.txt)
uses ten fresh d10 histories, each built from four starts in 46101–46140.
The same group numbers recur at waves 1, 2 and 3. There are ten distinct
starting trees and ten distinct incoming trees at each horizon. These are
the **same ten groups** as the live scheduling and B26 packet experiments.
The largest available replication unit here is a group. Histories share an
alignment and construction algorithm, so statistical independence across
groups is unproven.

We fixed all primary forecasts from wave 1 **before seeing either incoming
tree**. The acquisition receipt in temporal/prospective.sha256 binds the
primary and B26 [forecast locks](A26-B26/t26-response-locks.tsv). We trained
on ten earlier T25 d10 groups with 80 receivers. The live test kept every
admitted packet and up to seven alternates, 78 receivers in all. Group 3
had six. Every receiver replaces the four purchased permissions in the
wave-one menu and keeps the remaining rights. The selected receiver supplies
the real physical path. For each alternative, we add all splits of the
**same** next one or two trees cumulatively. A later grant can supply a
permission omitted at purchase. This is a recipient comparison conditional
on one donor path per group. Which path a different purchase would generate
remains open.

At every horizon we score four questions.

* **Bundle.** Minimize parsimony, then maximize the count of distinct winners
  using at least one permission still missing from the background. We check
  this count against the exact difference in winning counts if scores tie.
  All winners are additional if price improves.
* **Usage.** Has the normalized joint histogram of the four original packet
  bits changed? Keep the original bit even when the background now grants it.
  The exposure control is the derivative at one of the probability generating
  polynomial for the number of used bits, hence the mean number used.
* **Finite gap.** Does banning a named pair everywhere change the excess of
  its cheapest avoiding tree above the current optimum? A zero gap means the
  pair stopped hitting every winner.
* **Recovery.** For an initially infeasible global ban, does any complete
  avoiding tree now exist? We keep infinity separate from all finite costs.

The pair screen intersects winning derivations surviving deletion of one
optional permission. Newly mandatory rules give minimal two-rule bans.
Anchors are all optional packet rules plus two hash-ordered background
rules. For each receiver we keep up to six finite and six infeasible cases,
favoring pairs touching the packet, then deterministic hash order. This is
a targeted sample. B26 covers larger blockers separately.

The direct bundle score is current price savings plus one quarter of
log₂(1 + additional winners) divided by max(1, log₂(1 + winners)).
The direct event controls use the current probability of any packet use,
or reprice after granting the full historical bank and all offered rights.
The independent B26 stress control adds the first one or two other offers.
These grants are sensitivity probes outside the seat budget.

The fitted baseline uses current counts, histogram concentration, exposure
and blocker summaries, with pair shape and replacement price for pair tasks.
Temporal inputs add three types of evidence.

1. Ablate the most recent donor's rules absent from the historical bank and
   measure feature deltas. This prefix can differ from the actual old menu.
2. Count contacts with exact splits and their parent clades in the observed
   order of source trees, including discontinuities and decayed frequency.
   That order can span different founders.
3. For each pair, include prices and multiplicities from the ablated and
   bank-augmented menus.

After training-only scaling, clipping at five standard deviations and width
normalization, ridge regression with penalty 0.1 times sample size predicts
the target from direct features. A second fit predicts residuals from
temporal coordinates after removing their direct ridge predictions.
We compare all residual coordinates, the first eight training right
singular vectors and a within-history permutation control. The first eight
retain 92% of feature energy for bundles and 80% for finite gaps.
Bundle training targets are centered by group. Binary scores are clipped
to the unit interval. The decomposition is on a residual feature matrix.

## Fresh d10 results

[Support](A26-B26/t26-response-support.tsv) separates the selected packet
from alternates. [Scope](A26-B26/t26-response-scope.tsv) counts distinct
named pairs within groups. For instance, 442 initially infeasible rows
represent 197 distinct group–pair cases. Labels agree on every repetition.

| Outcome | After one call | After two calls |
|---|---:|---:|
| Strict price savings | 0/78 | 0/78 |
| Additional winners, selected | 4/10 | 3/10 |
| Additional winners, alternatives | 68/68 | 68/68 |
| Usage changes | 3/78 in 3 groups | 8/78 in 6 groups |
| Finite gap changes | 18/170 in 2 groups | 20/170 in 3 groups |
| Of those, increases / fall to zero | 12 / 6 | 13 / 7 |
| Recoveries | 18/442 in 3 groups | 22/442 in 4 groups |
| Recoveries after deduplication | 8/197 | 12/197 |

[Bundle hits](A26-B26/t26-response-bundle.tsv) count groups where the
top-ranked offer achieved the best score and extra count. Ties in a
forecast favor the earlier candidate. Concordance compares only
different outcomes within a group, with half credit for tied forecasts.
The pooled value weights pairs equally. Macro values in the tables weight
informative groups equally. Horizons and repeated comparisons share cases.

| Locked method | Hits +1 | Hits +2 | Concordance +1 | Concordance +2 |
|---|---:|---:|---:|---:|
| Admitted first | 0 | 0 | .307 | .291 |
| Exposure | 3 | 3 | .670 | .629 |
| Current bundle score | 9 | 9 | .906 | .873 |
| Direct ridge | 8 | 9 | .896 | .843 |
| Temporal residual | 8 | 9 | .870 | .784 |
| Spectral residual | 8 | 9 | .870 | .812 |
| Shuffled temporal | 7 | 9 | .858 | .854 |

For [binary events](A26-B26/t26-response-event.tsv), only **two groups**
had both changing and unchanged finite gaps at either horizon. They yield
192 comparisons each horizon. Direct ridge achieved .911 concordance,
temporal and spectral 1.000, shuffled .896 and bank repricing .599.
The +2 spectral Brier loss of .0964 trailed shuffled .0943. [Exact gap
matches](A26-B26/t26-response-gaps.tsv) at +2 were 150/170 with persistence,
150 with stress and 98 with the full bank. Neither ranking accuracy nor
exact-match rate establishes good calibration.

For +2 usage drift, exposure reached .552, ridge .438 and spectral .458.
Matching on current score and extra fraction left just 12 discordant
comparisons, with .375 for exposure and .417 for spectral. All fitted
recovery predictions were identically zero because the historical training
panel contained **0 recoveries in 441 rows** at either horizon. Granting
the bank predicted 171 recoveries and caught none of the 22 live rows.

## When a local proxy works

We transferred the frozen T25 fits to three new alignments. Each had
16 seeded histories (47101–47116, keyed by alignment), eight offers per
history, and two consecutive native TBR calls from the canonical winner
of slot zero. Each starting tree has several disjoint uphill NNI rotations.
A second equally costly resolution gives a neutral alternative. Four
permissions combine two of these or unrelated neutral moves. Additional
costly fallback trees supply finite replacement prices. The clean ancestor
and the trajectory used to damage it are withheld from forecasting.
There were 96 new physical calls. This is a controlled stress test with
a shared generator and a different source tree in every history.

At +2 the spectral bundle model hit 8/16, 15/16 and 8/16 on d2, d5 and d6.
Current volume tied on every menu. It scored 0/16 on each alignment by
taking the first slot. [Exploratory controls](A26-B26/t26-response-controls.tsv)
explain why this comparison is weak. Uniform tie handling gives expected
direct hits of 8.625, 9.25 and 9.125. The generator favored an unaffected
region in the last slot. Choosing that slot, or minimizing the number of
rights whose parent admits an improving NNI, reached 16/16 on each panel.
The latter control was fully tied on live d10. The temporal features
separate some perturbations, with no case for deploying the spectral
ranking on this evidence.

The three panels did supply recovery labels. At +2 the counts were
100/762, 103/768 and 99/758, in 15, 15 and 14 positive histories.
The [new recovery protocol](../tests/topology_family/t26_response_transfer.txt)
used these 48 histories as training, excluding all fresh live d10 labels.
A prefix feasibility pilot found too little offer diversity on d8 and d9.
We took the first 12 successful perturbed groups on each of d7 and d10
from 47201–47248, then froze both panels before their 48 physical calls.
Ten d7 starts failed construction, nine for variety and one because a
later edit broke a previously neutral tie. Every attempted d10 start
succeeded. The archive retains all failures.

The NNI proxy prices every improving single rotation at the **known**
source, sorting by gain and then move key. It predicts recovery if a
neighbor in the first one or two proposals avoids both rules, falling back
to the source when no move improves it. The two proposals are siblings.
Local ridge also sees source membership, the number of positive neighbors,
the avoiding fraction, first reciprocal rank and best avoiding gain.

| Fresh recovery test at +2 | d7 | d10 |
|---|---:|---:|
| Positive histories | 12/12 | 10/12 |
| Positive rows | 83/572 | 61/574 |
| Unique positive group–pairs | 47/346 | 48/394 |
| Direct ridge concordance | .755 | .621 |
| Temporal residual | .857 | .681 |
| Spectral residual | .853 | .671 |
| Improving NNI proxy | 1.000 | .972 |
| Local ridge | 1.000 | .998 |

[Concordance](A26-B26/t26-response-transfer.tsv) uses all comparable
within-group rows. [Deduplicating](A26-B26/t26-response-omission.tsv),
the NNI rule classified all +1 cases correctly, including 24 and 25
recoveries in 10 and 8 groups. At +2 it caught 47/47 d7 positives with
no false positives and 45/48 d10 positives with two false positives.
The first donor changed one clade in all 24 histories.

On the original live d10 histories the same rule was **retrospective**.
It missed all 12 unique +2 recoveries and generated two false positives.
No improving single NNI at the source could witness any of the twelve.
All twelve had a neutral witness, but so did virtually every negative
case when allowing neutral or better (194/197 reachable overall).
The first real donor changed 134 clades across the ten live groups.
None was a one-clade move. [Reach and displacement](A26-B26/t26-response-distance.tsv)
are relative to the same original source at both horizons.

## A witness after acquisition

Every observed recovery on every panel had a complete **incoming** tree
that avoided both banned splits. Witnessing this requires seeing the
actual future tree. It explains a recovery after acquisition and cannot
be used in a pre-acquisition forecast. The implication is sufficient in
a grammar admitting the entire donated tree. Recovery can also occur through recombination.

The [enumerated five-tip example](A26-B26/t26-response-counterexample.tsv)
starts with (((a,b),(c,d)),e) and (((a,b),c),(d,e)). Globally ban the root
production abcd|e and the production ab|c at abc. The old grammar loses
all trees. Donating ((((a,c),b),d),e) still uses the first banned rule,
yet enables (((a,c),b),(d,e)) by recombination. A character differing only
at a gives every displayed tree cost one. Enumeration checks that the
recombined tree is the unique surviving derivation.

## A cheaper bundle forecast

Reprice each offer after virtually granting the canonical wave-one tree.
This adds exactly the paid rights used by the source to the common
background. It asks which offers would still increase the number of winners
if a later donation supplied those rights. It requires the already selected
canonical tree, available **after** purchase.

This diagnostic was developed after inspecting the first ten live groups.
The [retention ledger](A26-B26/t26-response-retention.tsv) shows that the
first donor supplied all 28 source rights across eight groups. The other
two groups used none. No additional offered rights arrived by +2.
The virtual grant corrected the lone direct miss, group 1, at both
horizons. It reached 10/10 at both, or 10 and 9.25 in expectation under
uniform forecast ties. Concordance was .981 and .948. Simulating the
best positive NNI grants also reached 10/10 with lower concordance and
extra work. Only three of the ten source trees admitted such a move.

### Prospective check on a second set of d10 histories

The [confirmation protocol](../tests/topology_family/t26_response_confirm.txt)
covers 48101–48140 in ten new groups with 80 offers. We froze the two
quotes and tie controls before further donations. The [acquisition pins](A26-B26/t26-confirmation.sha256)
bind forecast manifest
`ed9d28114a54156bd0c266fd248fca65896d3dc7716775b6b4d50de71d862b87`.
There was no fitting on these groups and no further scheduling choice.
The known source is the current canonical winner in the admitted menu.
A virtual grant makes that tree available in all the simulated receivers.

| Forecast | Hits +1 | Hits +2 | Concordance +1 | Concordance +2 |
|---|---:|---:|---:|---:|
| Admitted first | 0 | 0 | .255 | .217 |
| Last slot | 6 | 6 | .745 | .783 |
| Fewest shared source rights | 1 | 1 | .620 | .616 |
| Direct | 7 | 7 | .889 | .844 |
| Virtual source grant | **8** | **8** | **.953** | **.906** |

The [ranking table](A26-B26/t26-response-confirm-rank.tsv) gives 8.63
expected hits with uniform forecast ties for the virtual source and 7.97
for direct. A uniformly random choice gives 3.00. The [work ledger](A26-B26/t26-response-confirm-work.tsv)
counts ten distinct current sources and ten distinct donors at each
horizon. In the same units as the first panel, a complete source quote
cost 14,547,901 against 14,455,707 for direct, each as a standalone
screen on the shared menu.

The [case ledger](A26-B26/t26-response-confirm-cases.tsv) shows that the
first donor supplied all 20 paid source rights across the five groups that
used any, and zero of the other 231 offered rights across all groups.
One other right arrived by +2. **Only one top choice changed.** In group 2
the current menu had six tied maxima at 12,288 additional winners. The
virtual grant predicted slots 6 and 7 at 49,152 each. Both values held
after one and two donations. There was one win, nine ties and no losses
against direct in the same ten histories at both horizons.

Groups 0 and 5 expose the limitation. Neither used a paid right in its
source and neither gained an offered right. In group 0, as the best price
fell from 649 to 648, slot 5 dropped from 196,608 to 32,768 extra winners
while slot 7 went from 131,072 to 65,536. In group 5 a five-way tie at
73,728 broke against the chosen slot. The additional context changed which
combinations survived. The archived per-offer evidence is in
`response/confirmation/{forecast,outcomes}.json`.

For the next test, freeze the **marginal gain of granting the source**
as a control, then predict the deviations from that quote due to
background changes. Oversample groups where direct and virtual rankings
disagree using opening information alone. Always report the full
denominator. A purchase policy would also need a separate physical branch
for each candidate it evaluates, since the current test holds the actual
path fixed.

## Work and replay

[Charged work](A26-B26/t26-response-charges.tsv) on the first ten live
histories comprised 11,580,770 shared proposal-generation units and
14,567,498 direct bundle-pricing units. The virtual source quote alone
cost 14,680,347. The full primary forecast screen cost 208,808,526,
including direct pricing, 53,099,881 for pair discovery and repricing,
98,173,042 for the historical bank and 42,968,105 for temporal inputs.
It used 1,002 inside charts and 2,252 avoidance queries. Profile and TBR
work after one call totaled 5,700,061 and 10,779,736, rising to 11,398,968
and 21,573,880 after two. First and second horizons are cumulative.
Evaluating future labels used a further 48,536,193 and 99,262,960.

The chart proxy charges Fitch joins times varying sites, scans times
64-bit taxon words, and mask products and blocker words. Native work uses
the acquisition counters. [Recovery follow-up](A26-B26/t26-response-followup.tsv)
prices all positive neighbor probes separately. The source-only diagnostic
in the omission table prices just the neighborhood and first two moves.
These ledgers omit fit algebra, verifier reruns, historical acquisition,
failed input construction, I/O and memory. No wall-time comparison follows.

The archived checks below run from the research checkout with standard
Python and access to the campaign and historical alignment receipts.

~~~sh
data=$HOME/github/ogi-phylo-results
campaign=$data/larch3-A26-B26.aSa3Lwr5
tables=publication/A26-B26
f=tests/topology_family
"$f/t26_response.sh" check "$data" "$campaign" "$tables"
python3 -B "$f/t26_response_confirm.py" check "$data" "$campaign" "$tables"
~~~

The main check regenerates the core summary tables, verifies pins on
the diagnostics and checks 1,836 matching B26 gap/count pairs when B26
labels are present. For full numerical replay use audit in both commands.
The main audit also regenerates all diagnostics, freezes each historical
forecast anew in scratch, reprices archived donations, and verifies
17,040 individual prices and counts with a separate scalar DP. It needs
NumPy, as do fresh primary fits. We used Python 3.14 and NumPy 2.5.5 with
single-threaded BLAS. The confirmation uses standard Python only.

For a new campaign, the integrated driver must place the primary freeze
between T26 opening and continuation. Run the primary response stage
after two physical grants and the B26 forecast lock. The fresh confirmation
uses this order in a separate unused folder.

~~~sh
python3 -B "$f/t26_confirmation.py" open "$data" "$campaign/confirmation"
python3 -B "$f/t26_response_confirm.py" freeze "$data" "$campaign" "$tables"
python3 -B "$f/t26_confirmation.py" continue "$data" "$campaign/confirmation" \
    "$campaign/response/confirmation/forecast.sha256"
python3 -B "$f/t26_response_confirm.py" run "$data" "$campaign" "$tables"
~~~

A replay verifies the stored decisions. The original acquisition receipts
establish their order. New runs use the pinned native donor binary and
require a fresh campaign path and separate table destination.
