# V4 affected-resource correction

Only resources.cpp changes. Numerical, fixture, integration/authored and CMake
bytes remain identical to v3. V1/v2/v3 and Root's preserved artifacts stay
immutable; no producer/private/raw/native access occurred.

The successful full J need not be reachable before incomplete publication.
The public contract counts accepted rechecks but does not order the last one
relative to publication. The resource helper independently validates the first
bank against its manual NNI table and derives:

- initial seed1 + first table173 + accepted recheck1 = oneJ175;
- oneJ175 + second table173 = paid-count floor348;
- successful final recheck1 gives fullJ349.

These are computed from independent table sizes, not producer observations.
The failed-prefix witness permits J in [floor,full]. Final descriptor/duplicate
matches are diagnostics rather than private-phase gates. Within-report duplicate
counts remain bounded by considered descriptors.

The exact old-bank/DP/protected-clade/J/debit/drain/cancellation assertions remain.
A witness requires resource_limit, noncancellation, two neighborhoods, a usable
bank, the independent paid-count interval, and one.expanded_keys <= observed <
full.expanded_keys. Every old ordered key, TOTAL/UA and best score must match.
The nonempty positive paid-prefix aggregate remains mandatory. These counters
do not identify a private allocation/publication subphase.

Fixed last96 sampling becomes a finite reverse search over the successful
control's D malloc ordinals, stopping on a witness. If none, all D positions
are tried. First/middle and cancellation probes remain; midpoint arithmetic
avoids overflow. Coverage/control/range/J/W diagnostics are flushed before the
aggregate; progress reports every128 searched positions. D and runtime are
unknown to the author.

Worst case: D+2 fault probes and D+31 rs_scaffold_nni::initialize calls across
the resource parent, with policy-WORK bound4e9*(D+31). Fixed fixture/fold/DP work
is additional, including two independent manual-neighborhood enumerations
outside the probe loop. The unchanged CMake recipe has serial CTest TIMEOUT900.
Large D may expose test implementation friction; no timing promise or hidden
unbounded loop is introduced.

Root clean-reviews the frozen delta and retries only resources. Unchanged
numerical v3 and earlier integration/authored evidence retain their attribution.
No v4 runtime/SAN pass, eighth completion, ninth scope or scientific grant is
claimed.
