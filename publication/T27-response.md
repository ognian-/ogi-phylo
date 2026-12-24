# T27.2 · What changes after a likely grant?

In **20 new d10 histories**, pricing each bundle after virtually granting
the known source tree chose a best bundle in 18 histories at both horizons.
Direct pricing chose 16 and the full spectral predictor chose 19.
That last gain rests on two better choices and one worse choice at +2,
all in the first ten histories. Every score tied. The difference was the
number of additional optimal topologies within each recipient grammar.
This experiment changes no tree record, global bound or unrestricted count.

A second question proved more informative. Which offers are likely to
change value *even after accounting for the source*? Of 18 such changes
after two physical donations, 17 occurred without any of that offer's four
permissions in the known source or either incoming tree. A retrospective
test located most changes by asking how much the value depends on particular
source splits. We gave this test its own prospective check.

## Design and units

The [protocol](../tests/topology_family/t27_response_protocol.txt) fixes two
panels, seeds 49101–49140 and 50101–50140. Each has ten separate histories
of four founders and 79 receivers, including all ten admitted packets.
Primary group 8 and repeat group 4 had seven offers each. Others had eight.
All group identifiers repeat at opening and both horizons. The first ten
groups are shared with T27 scheduling and B27 blockers. Histories use
one alignment and generator. Offers, pair comparisons and horizons inside
a history are dependent.

At wave one, remove the selected packet from the admitted menu to obtain
the common background $B$. Each receiver reinstates its own packet $P$.
Current pricing uses $B$. The source forecast uses $B$ plus every
production of the already chosen canonical winner. This adds exactly its
used paid permissions. We froze [forecasts](A27-B27/t27-response-locks.tsv)
before seeing either incoming tree, once per panel. The repeat froze
the same fit and features without tuning on the primary labels.

Actual comparison grants all rules of the next one or two trees to every
background. They come from the real, admitted physical path. A different
purchase might generate a different trajectory. The source forecast
requires knowing the current canonical winner, so its decision concerns
future value under the given path.

For each packet, minimize parsimony then maximize the count of winners that
use a packet permission outside the background. Let $n$ be the optimal
count with the packet and $b$ the count among those winners available
without it. The **extra fraction** $p=(n-b)/n$ is invariant under common
multiplicative changes in volume. If the packet improves the score, all
its winners are additional. In these data every quote ties the respective
background in score, so ranking by fraction agrees with ranking by count.
We measure changes in $p$ exactly by cross-multiplication. A receiver can
change rank even at constant $p$.

## Locked comparisons

The earlier T26 primary and confirmation supplied 20 training histories
and 158 receivers. The signed target is price savings plus $p$. Ridge
fits use current and virtual-source quantities, including score,
multiplicities, packet usage moments and exact overlap. The temporal
representation adds contact with the observed historical trees and their
parent clades, recency, changes in those contacts and in the two quotes.
Historical order includes several founders.

After training-only scaling, width normalization and clipping, a ridge fit
predicts each target from direct features. A second fit predicts its errors
from temporal features after subtracting their direct ridge projection.
We compare all residual coordinates, the first eight training right
singular vectors, and within-history shuffled inputs. The penalty is
0.1 times training size. Rank eight retains 89.8% of temporal residual
energy. We separately fit the complete target, the correction to the
source quote, and the binary event of changing $p$ relative to the source.
The first two produce rankings. The last measures risk.

As direct controls, reweight each winning derivation $D$ by
$2^{|D\cap S|}$, where $S$ comprises either all source rules or those
also present in at least half the earlier observations. A second product
on the winning chart gives the exact integer partition and hence a
reweighted fraction. We also try these features inside the residual fit.

[Ranking results](A27-B27/t27-response-ranking.tsv) count maximum hits
among ten histories per panel. Tied forecasts take the earlier slot.
Uniform tie expectations and paired wins against source are retained.
Concordance compares unequal outcomes within each history and credits
forecast ties by half. Macro scores weight informative histories equally.

| Predictor | Primary hits +1 / +2 | Repeat hits +1 / +2 | Primary concordance +2 | Repeat concordance +2 |
|---|---:|---:|---:|---:|
| Current | 8 / 8 | 8 / 8 | .827 | .900 |
| Virtual source | 8 / 8 | 10 / 10 | .903 | .961 |
| Direct ridge | 8 / 8 | 10 / 10 | .901 | .952 |
| Full temporal | 9 / 8 | 10 / 10 | .887 | .945 |
| Full spectral | 9 / 9 | 10 / 10 | .901 | .945 |
| Spectral correction to source | 9 / 8 | 10 / 10 | .901 | .959 |

The +2 full spectral predictor improved primary group 1 from zero to
131,072 additional winners and group 4 from 4,718,592 to 14,155,776.
It lost group 8, falling from 2,359,296 to 1,572,864. On repeat, all
ten choices tied source in realized value. Excluding the admitted packet
at +2, direct, source and spectral hit 18, 18 and 19 of 20 respectively.
The full source tilt hit 8 and 9 of ten at +2. Using only historically
common source splits reduced those figures to 5 and 3.

The spectral correction reduced +2 root mean squared error from .132 to
.120 on primary and .111 to .106 on repeat. Mean absolute error rose from
.039 to .063 and .038 to .071. It traded many small errors for some
protection against large misses. The [order changes](A27-B27/t27-response-order.tsv)
show the limitation. Among comparisons where source order changed and the
final outcomes differed, the full spectral score achieved only .250 on
26 primary pairs in five groups and .400 on ten repeat pairs in three
groups. These are post-selected comparisons, so the usual random-ranking
interpretation does not apply to a method correlated with source.

## Isolating background effects

[Every group](A27-B27/t27-response-groups.tsv) and the [changed offers](A27-B27/t27-response-shifts.tsv)
remain available. The first donation supplied 30 of 34 anticipated source
rights in primary and 14 of 14 in repeat. At +2 the same four were still
missing and one different offered right was supplied. The following
figures count receiver rows at each horizon.

| Event | Primary +1 | Primary +2 | Repeat +1 | Repeat +2 |
|---|---:|---:|---:|---:|
| Fraction differs from direct | 23 | 25 | 15 | 16 |
| Fraction differs from source | 6 | 8 | 9 | 10 |
| Histories with a source residual | 5 | 6 | 3 | 4 |
| Residual without any overlap with packet rights | 6 | 7 | 9 | 10 |
| Volume changes at fixed source fraction | 39 | 38 | 53 | 52 |

Every residual occurred in an unselected offer. At +2, 136 of 158 offers
had zero overlap and contained 17 of the 18 changes. This subset uses
observed grants and is retrospective. The [locked event scores](A27-B27/t27-response-risk.tsv)
give the more useful comparison.

| Risk predictor | Primary +1 | Primary +2 | Repeat +1 | Repeat +2 |
|---|---:|---:|---:|---:|
| Direct ridge | .588 | .606 | .551 | .554 |
| Temporal | .650 | .683 | .718 | .717 |
| Spectral | .650 | .683 | .667 | .717 |
| Shuffled temporal | .600 | .558 | .667 | .609 |

Temporal information helps rank changes on both panels. Truncation does
not establish a separate advantage over full temporal regression. The
absolute shift induced by the exact source tilt reached .692 on primary
at +2 and .554 on repeat.

For attribution, let $A$ be anticipated source rights, $R$ the offered
rights a future donor actually supplies, and $E$ the other new rules.
Reprice with $A$, $R$, $A\cup E$, $R\cup E$ in the background. The shift
ledger records the effect of replacing $A$ by $R$, adding $E$ to $A$,
and the remaining interaction. In primary group 6, the missing source
rights would restore the admitted packet's fraction from zero to one
half. The new background cancels that change exactly. Four missing
grants therefore produce no change in realized packet value.

## A split derivative that localizes changes

The following analysis was developed **after** observing the two panels.
For one recipient, tilt the weight of each winner using a named coordinate
$r$ by $\exp(t)$. Let $u_r$ be the number of such winners and $k_r$ the
number among the $b$ background winners. Differentiating the normalized
extra fraction gives

\[
 D_r=\left.\frac{dp}{dt}\right|_{t=0}
     =\frac{b u_r-n k_r}{n^2}.
\]

This is an exact covariance between packet dependence and coordinate use.
One inside and outside pass yields all coordinates. For a finite multiplier
$w$ the exact share shift within the same winning set is
$(w-1)D_r/(1+(w-1)u_r/n)$ whenever the denominator is positive.
We checked the $w=0$ deletion identity by independently repricing nonmandatory
external rules with nonzero response. There were 376 scalar checks across
the four panels.

The norm of the derivative restricted to the known source's named splits
gave +2 change concordance of .712 and .815. The next step was to estimate
how likely each split is to disappear. From the two older T26 panels
alone, let $m_r$ count sources containing $r$ and $\ell_{rh}$ count those
histories where at least one incoming tree through $h$ omitted it.
Use the overall split omission rate $\bar\pi_h$ as one prior observation.

\[
 \widehat\pi_{rh}=\frac{\ell_{rh}+\bar\pi_h}{m_r+1},
 \qquad
 R_h=\sqrt{\sum_{r\in S}\widehat\pi_{rh}D_r^2}.
\]

This calculation needs no future grants at inference. The
[retrospective comparison](A27-B27/t27-response-influence.tsv) ranked
all 79 discordant pairs across eight informative histories correctly
at +1 and reached .923 and 1.000 at +2. Grouping historical hazards by
parent clade size also did well. The data had already informed this
choice of method.

A distinct **post-acquisition witness** intersects the nonzero derivative
coordinates with the actual source splits omitted by at least one incoming
tree. Across the four T26 and T27 panels it located all 27 changes at +1
and 37 of 39 changes at +2, with no false positives. These are 316
receiver rows in 40 histories per horizon. The [contact ledger](A27-B27/t27-response-contacts.tsv)
also recomputes derivatives after the first real grant against the next
source, testing the second increment alone. The same two misses remain.
These results require knowing the incoming trees. No guarantee extends
from fixed-winner reweighting to arbitrary grammar growth.

### The shared six-tip exception

The two misses are T26 group 0 packet 6 and primary group 6 packet 7.
They share a pair of named productions that exchanges subtrees inside
the same six-tip clade. The other two permissions differ. In both histories
the extra fraction goes from 3/4 to 3/4 to 1/2, even though no nonzero
source derivative loses its named rule.

The [boundary check](A27-B27/t27-response-boundary.tsv) reorients the
exterior DP toward those six tips. It computes the cheapest exterior and
exact count for every exterior Fitch profile. The two local resolutions
each cost ten internally. At **alignment site 153** the original inside
mask is {C,T} and the alternate mask is {C}. The exterior mask is {C,T}
until the second donation, then {T}. Only the alternate pays a point.
Every exterior realizing the original optimum has this exact cost change.
The two forced resolutions account for every minimum-cost tree
in each receiver chart. The four usage classes for neither pair, either
pair alone and both have equal counts through +1. At +2 the two classes
using the shared pair disappear. For example, on primary the four classes
had 16,384 winners each at +1. At +2 only the two classes without the
shared exchange survive, still with 16,384 each.

Thus a later donation can change the relative costs at a retained
boundary. Future diagnostics should track changes in exterior state costs
alongside topological displacement. This is a retrospective explanation
for these two cases.

## Fresh prospective confirmation of the derivative forecast

The [separate protocol](../tests/topology_family/t27_response_confirm.txt)
predeclared the named split score as primary, the +1 horizon as primary,
and the lower-risk source tie-break alongside controls. Ten new groups
(51101–51140) supplied 80 offers and ten distinct canonical trees.
None of the ten are among the 20 training sources. The two earlier T26
panels alone supply historical rates. Across 5,920 source-rule occurrences
there were 304 omissions after one grant and 356 through two grants.
The confirmation used no T27 labels or model refit. The receipt
`response/confirmation/temporal/prospective.sha256` records forecast
manifest `c65de71060d55219e7a3d19c30cd4b742d35ba75a94479d6cce2e58dd85b96c3`
before the continuation began.

**The primary risk ranked 59 of 60 changing-versus-stable pairs correctly
at +1 and 72 of 73 at +2.** There were ten changes in six informative
histories and thirteen changes in seven histories respectively. In every
informative history the most at-risk offer changed. The single inversion
at both horizons involved slots 2 and 4 of group 6. This is one shared
mistake. The second horizon reuses the same groups.

| Predeclared risk score | +1 concordance | +2 concordance |
|---|---:|---:|
| Unweighted source derivative | .500 | .514 |
| Rarity alone as derivative weight | .450 | .548 |
| Number of sensitive source rules | .717 | .630 |
| Split loss pooled by parent size | .950 | .849 |
| Highest hazard among sensitive rules | .975 | .979 |
| Named split loss rate | **.983** | **.986** |
| Split loss pooled by parent clade | 1.000 | 1.000 |

Both pooled controls use the same split-omission event. Pooling by parent
assigns the same weight to alternative resolutions of that clade.

The [risk ledger](A27-B27/t27-response-confirm-risk.tsv) also shows
.979 and .983 among the 71 offers with no paid overlap, with nine and
twelve changes. The single highest historical hazard nearly matches the
weighted norm. This suggests comparing simpler rules for locating the
vulnerable part of a derivation. A nonzero score by itself is a weak
alarm. There were 76 positive scores. The binary alternative requiring
any recorded historical loss flagged 12 offers and caught nine changes
at +1, then flagged 17 and caught twelve at +2.

The [case ledger](A27-B27/t27-response-confirm-groups.tsv) also records
the after-acquisition witness. It flagged ten offers correctly at +1.
At +2 it caught all thirteen changes with **three false positives**.
The exterior and contact tests together rule out using observed loss
as a necessary or sufficient test for drift.

The [bundle check](A27-B27/t27-response-confirm-bundle.tsv) isolates
decision value. Direct quotes picked six best offers in ten groups,
source quotes eight, and breaking source ties toward lower named risk
nine, at both horizons. On group 6 this replaced slot 2's 12,288 additional
winners by 49,152 from slot 3. Other realized values tied. Uniform
tie expectations were 6, 8.5 and 9. The source quote had several top offers in
nine groups, so only one extra hit was demonstrated. A high change risk
does not determine the sign of the change. Every physical comparison
remains conditional on one admitted trajectory per group.

## Cost and replay

[Main work](A27-B27/t27-response-work.tsv) gives a direct quote cost of
14.41M and 14.51M and a source quote cost of 14.55M and 14.57M for the
two panels. The extra observed-history and weighted partition pass adds
0.72M on each. [Confirmation work](A27-B27/t27-response-confirm-work.tsv)
was 14.42M direct, 14.50M source, 0.72M for the earlier augmented pass,
and 16.83M for a separate marginal pass. The latter rebuilds the source
chart. Reusing the chart would avoid duplicate inside pricing.
These are charged work counters, including joins times varying sites,
scans times taxon words and selected count products. They exclude fit
algebra, historical collection, independent verification, some dictionary
operations, allocation and I/O. Physical profile and TBR counters are
separate. The two horizons are cumulative.

The price checks matched all 237 B27 receiver prices and counts and checked
341 and 288 distinct scalar prices/counts on the two panels. The fresh
confirmation verified a further 303. Quick checks need only standard
Python and the campaign archives. Full numerical replay of the original
regression uses NumPy. We used Python 3.14 and NumPy 2.5.5 with one BLAS
thread. The confirmation and boundary checks need no NumPy.

~~~sh
data=$HOME/github/ogi-phylo-results
campaign=$data/larch3-A27-B27.vrbzyRru
tables=publication/A27-B27
f=tests/topology_family
"$f/t27_response.sh" check "$data" "$campaign" "$tables"
python3 -B "$f/t27_response_confirm.py" check "$data" "$campaign" "$tables"
python3 -B "$f/t27_response_boundary.py" check "$data" "$campaign" "$tables"
~~~

The main and confirmation commands also accept `audit` for numerical
replay. A fresh integrated campaign freezes the main response immediately
after the temporal opening. It runs the main response stage after the
two physical grants and the B27 lock. That stage acquires the repeat with
one worker, freezes before either of its donations, and writes both panels.
The confirmation command accepts `run` or the sequence `open`, `freeze`,
`continue` on a fresh response directory. The boundary command accepts
`run` after the primary labels. Use separate fresh campaign and table
paths for new acquisitions.

The next decision to test is where to spend a real donor call. Use
historical omission rates and share derivatives to flag unstable offers,
then price the sign of a possible change using the exterior Fitch boundary.
A prospective branch comparison would distinguish protection of current
winners from discovery of a better path.
