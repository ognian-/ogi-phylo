# B25 · Which permissions must a winner use together?

23 December 2026 · [T24](T24.md) · [T25](T25.md) · [Local archive](../../ogi-phylo-results/larch3-A25-B25.utnRMJaI/packets/)

**Counting required permissions distinguished a durable construction
from a temporary need to pay for it.** In T25, eight of ten delayed
purchases retained their exact usage proportions through the last donor.
Only one retained its original proportions of outstanding requirements.
A single native chart also recovered sixteen frozen menu counts at about
one sixteenth of the instrumented work. The locked NNI forecast failed
to detect any change in the historical panel.

## From a fourth difference to a count

The [Strassen collaboration](../../ogi-phylo-results/larch3-strassen-xxxviii-xli.uNjCte8P/ASSESSMENT.md)
used finite differences to analyze [T24's subset counts](A24-B24/t24-subsets.tsv)
after all the menus had been solved. B25 computes the coefficients directly.
Each permission is a particular unordered binary split of a named clade.
A tree contains a unique set of such splits. The grammar may include
unreachable or incomplete alternatives. Duplicate productions are rejected.
Two physical histories of one named tree would invalidate a simple sum over
histories. The named representation removes this ambiguity before counting.

For a background grammar, a list of new permissions and the optimum $s$ of
their **full** menu, write $n(J)$ for the number of distinct trees at $s$
requiring exactly the subset $J$. Then the number at $s$ with permissions
$S$ available is

$$
 F_s(S)=\sum_{J\subseteq S}n(J).
$$

The [native kernel](../src/topology_family_packets.hpp) computes full
four-state Fitch masks with the fixed reference. For each clade and
conditional profile, it keeps every product at the lowest inside cost.
Once the best roots have been marked, it visits only live products for
the histogram. Each leaf contributes one tree with mask zero. At an
internal product, multiply counts and OR the two child masks with the
split's own permission bit. Sum equal masks across disjoint choices.
Arbitrary-precision integers come from the existing family arithmetic.
There is no array of size $2^k$. Reachable support can still be exponential.

If a subset has zero trees at $s$, the restricted optimum must be recomputed.
Changing the grammar at a later wave always triggers a fresh solve here.
A permission supplied for free by a new physical donor stops consuming its
original bit. All other bit positions stay fixed. These counts are conditional
on the tested grammar and add no unrestricted score or topology certificate.

For two menus at the same winning score, their shared winners have count
$F_s(A\cap B)$. At different scores their winning languages are disjoint.
At the pooled score the number beyond either menu alone is

$$
 F_s(A\cup B)-F_s(A)-F_s(B)+F_s(A\cap B).
$$

It is the sum of nonnegative terms requiring permissions from both sides,
including when the offers overlap. This explains why adding singleton
marginals can miss an entire improvement.

## Twenty frozen menus

The [subset replay](A25-B25/b25-packet-frozen.tsv) reproduces all 320
archived counts, scores and raw profile-pair counts on the ten selected
packets at waves one and two. Independent scalar Python DP and sixteen
untagged native charts per background agree with all sixteen queries of
the tagged chart. Inverting the counts gives exactly its sparse bins.
Of 2,400 unordered pairs of distinct subsets, 556 have strictly positive
joint gain beyond the two individual families. The term requiring all
four permissions accounts for every additional winner in seven groups,
half in fresh-5 and one third in fresh-6 and fresh-8.

| Total over 20 backgrounds | Independent charts | Tagged charts |
|---|---:|---:|
| Charts built | 320 | 20 |
| Child profile pairs | 161,744 | 10,188 |
| Native work including queries | 25,272,617 | 1,591,774 |

This is a **15.88×** reduction in instrumented work against full rebuilds.
The tagged runs spent 1,531,327 units building charts, 58,759 propagating
the sparse counts and 1,688 answering scalar queries.

## Can one chart price several purchases?

On the original T24 once paths we froze 186 offers at wave one. Alongside
the original ten, 25 were complete historical grafts, 71 combined one
and three permissions and 80 combined two and two. Combined pieces had
disjoint roots and could come from distinct physical donors. The
[selection rule](../tests/topology_family/b25_packet_protocol.txt) used
only the opening prefix. It retained offers that contributed nothing.

We also tried an exploratory [batching strategy](A25-B25/b25-packet-pools.tsv).
Group up to eight offers in the original order, tag the distinct rights
in their union and optimize once. For each member, discard terms requiring
an outside permission. Compress the remaining mask back to its original
local positions. A nonempty projection gives the exact individual optimum
and its whole histogram. Fall back to an individual solve for an empty
projection.

All **3,954** member histograms agreed with their separately optimized
charts. Across 618 batches none needed fallback. Work fell from 359,770,108
to **62,771,870** units, a 5.73× reduction including native projection.
Peak job memory increased from 929,056 to 1,903,280 bytes. At most 32
permissions were tagged and at most 1,536 distinct sets reached a root.
Scores stayed unchanged throughout this T24 panel. It is favorable for
batching. The [native tests](../tests/topology_family/b25_packet.cpp)
exercise the empty-projection case on a genuine score change.

[Pairing the selected offer with each unselected one](A25-B25/b25-packet-overlaps.tsv)
created additional winners beyond their language union in **157/176**
opening comparisons and **111/176** terminal comparisons. Seven pairs
shared an actual permission. All pairs shared winning trees. Simply adding
the individual counts would have counted the intersection twice and
missed the new combinations.

## Predicting drift along the once paths

The [locked comparison](A25-B25/b25-packet-forecast.tsv) divides counts by
the background winner count at each wave and grades the entire coefficient
vector. We compared persistence, predicting no extra winners, and a fresh
solve after adding up to one or two of the current canonical winner's best
strict NNI neighbors. Ties use deterministic traversal order. The donor
actually used to advance the path is withheld. This is a retrospective
replay on the same d10 alignment. Overlapping forecast windows and offers
from a common grammar are dependent.

| Unselected forecasts | Windows | Changed | Exact persistence or NNI | Exact no-growth |
|---|---:|---:|---:|---:|
| Opening to next wave | 176 | 8 | 168 | 16 |
| Opening to two waves | 176 | 12 | 164 | 19 |
| All starts to next wave | 3,565 | 63 | 3,502 | 606 |
| All starts to two waves | 3,389 | 116 | 3,273 | 590 |

The NNI proxy predicted **none** of the changes. Only five of 213 current
winners had even one strict NNI. At one wave, the no-growth rule got 27
changes exactly right but raised 2,923 false alarms. At two waves it got
52 right with 2,735 false alarms. The original ten selected packets
retained every normalized coefficient at both early horizons. Later,
fresh-4 lost its all-four term at wave 14 with all four rights still
missing from the background. Its volume multiplier fell from two to one.

### An exploratory warning signal

After inspecting those failures, we asked a narrower question. At the
same current volume, which offers are most likely to change? Suppose each
permission is retained independently with probability $p$. The expected
fraction of current winners retained is

$$
 R(p)=\frac{\sum_J n(J)p^{|J|}}{\sum_J n(J)}.
$$

Its derivative at one is the expected number of required permissions per
winner. Independent retention defines a sensitivity measure. Physical
donors need not obey that model.

[Within each group and wave](A25-B25/b25-packet-exposure.tsv), pair a
changing unselected offer with a stable one. Rank the offer with the higher
derivative as more likely to change. With equal current volume imposed
as well, the one-wave result was **80 wins, 29 losses and 75 ties**
(0.639 concordance with half credit per tie). At two waves it was **149
wins, 48 losses and 131 ties** (0.654). All matched offers still needed
four rights. Across all pairs without the volume match, concordance was
0.663 and 0.662, versus 0.647 and 0.641 using volume alone.

We examined six rankings, including support size, all-four share, donor
composition and diversity. These are exploratory observations. The same
packet can participate in many pairs. This ranking estimates vulnerability.
Forecasting the next coefficient vector remains open. A useful next test
would freeze the derivative as a trigger for exact repricing of individually
valuable packets on independent paths, keeping the complete forecast and
unweighted controls.

## Split usage survives after the grant

On [40 fresh T25 paths](A25-B25/b25-packet-transfer.tsv) from ten groups,
the [transfer protocol](../tests/topology_family/b25_packet_t25.txt) checks
each nonempty opening purchase, local purchase, announcement and packet
purchase. A packet is offered even at the announcement wave. All other
concurrent purchases stay in the background. Each full menu grows along
the observed path. At equal scores all old winners remain, while a strict
score change leaves no winners in common. This determines actual language
intersections. No alternative donor trajectory is simulated.

Here we divide by the **full winner count**, so the vector is defined
even for strict improvements with no surviving background winners. We
added two diagnostics. The grant checkpoint isolates the next incoming
physical donor before any further purchases. The usage histogram marks
each original split even when a donor now supplies it for free. If $G$
is the set of free grants, summing usage terms under $J\mapsto J\setminus G$
must recover the charged histogram. We verified this identity at each
of 630 checkpoints, counting coincident checkpoints separately.

| Combined policy | Events | Same charged proportions | Same usage proportions | Shared winning trees |
|---|---:|---:|---:|---:|
| Announcement to next grant | 10 | 9 | 9 | 0 |
| Announcement to two waves later | 10 | 6 | 9 | 0 |
| Announcement to stop | 10 | 0 | 7 | 0 |
| Actual packet purchase to next grant | 10 | 7 | 10 | 0 |
| Actual packet purchase to stop | 10 | 1 | 8 | 0 |

All nine nonempty opening purchases strictly lowered the menu price.
At the next grant, seven had all their splits supplied. The remaining
two had respectively two and one unused splits still held. In all nine,
some winners used originally purchased splits and no winner required
any still-paid opening split.

Seven of the ten delayed purchases still contributed splits at the stop
with zero outstanding requirement in every winner. In group 0, for
example, half of 8,192 winners used precisely the two purchased splits
that later became free. The other half used neither. In group 4 the
announced packet lost its extra volume **before** its delayed purchase.
The resulting zero usage persisted. The [T25 path comparison](A25-B25/t25-recombine.tsv)
also finds disjoint terminal winners for immediate and delayed purchase
in group 4 despite equal scores and counts.

### Exact release at a fixed menu

OR together all charged masks with positive counts. The resulting bits
are exactly the held permissions needed to preserve **every** current
winner. Unset rights can all be released together. Removing rules cannot
add new trees or lower the score. All existing winners survive by
construction. The audit checks the partition of final held rights
against the physical grant and purchase ledgers.

| Policy | Final held permissions across ten groups | Used by a winner | Removable together |
|---|---:|---:|---:|
| Combined | 17 | 2 | 15 |
| No clock | 30 | 6 | 24 |
| No local | 19 | 2 | 17 |
| Immediate packet | 15 | 2 | 13 |

This is a fixed-menu guarantee. A later donor can activate an unused
production. The next policy experiment should retain the usage history
and a recoverable list of released splits, then compare reissuing those
seats with permanent reservation under equal search budgets.

## Verification and replay

The [native executable](../tests/topology_family/b25_packet.cpp) is a
research test linked against the existing runtime. The CTest covers
strict score changes, overlapping and high-bit projections, duplicate
splits, malformed graphs, budget stops and a synthetic $2^{96}$-tree
family with 256 nonempty bins. [Additional controls](../tests/topology_family/b25_packet_native.py)
compare 48 five- and six-tip menus to literal topology enumeration and
Sankoff scores with ambiguous observations and up to 64 tagged rights.

The work meter covers chart validation, packed Fitch joins, profile
comparisons, winning backpointers, sparse aggregation, bounded integer
operations and queries. Peak bytes count the per-job input grammar and
owned scratch. Shared observations, text I/O, host-side proposal generation,
audit checks and Python memory are outside that comparison. The raw
[ledger](../../ogi-phylo-results/larch3-A25-B25.utnRMJaI/packets/meter.tsv)
includes the NNI discovery counts. No timing advantage is inferred.

Use a 64-bit Release research build with testing enabled. From the
checkout root, with the historical archives and completed T25 paths
available, run the following.

~~~sh
build=/tmp/larch3-a19-build
data=../ogi-phylo-results
campaign=$data/larch3-A25-B25.utnRMJaI
work=$(mktemp -d)
cmake --build "$build" --target test_topology_family_packets --parallel 1
ctest --test-dir "$build" -R 'TopologyFamily_packets$' --output-on-failure
python3 -B tests/topology_family/b25_packet.py "$build/test_topology_family_packets" \
  "$data" "$work/packets" "$work/tables" --t25 "$campaign/temporal"
cmp "$work/packets/packets.sha256" "$campaign/packets/packets.sha256"
python3 -B tests/topology_family/b25_packet.py "$build/test_topology_family_packets" \
  "$data" "$campaign/packets" publication/A25-B25 --t25 "$campaign/temporal" --check
~~~

Omitting the T25 option replays the historical experiment alone and
produces a correspondingly smaller manifest. The quick check revalidates
the sparse identities and named winner intersections and compares the
pinned inputs and tables. Timings are excluded from the pins.
