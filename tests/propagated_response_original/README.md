# Independent propagated response controls

These tests use public APIs and literal fixtures only. No new production body,
internal implementation, scientific data, raw Native output or executable was
read by the independent test authors. Root owns all builds and Native execution;
source readiness does not claim a runtime PASS.

`oracle.hpp` enumerates complete formal tiny grammar parses, then applies an
explicit four-state Sankoff calculation at every original raw site. It retains
all minimizing root states, sums a single parse's raw-site costs, and only then
collapses equal complete mask vectors by minimum aggregate inside cost. It does
not use Native chart/frontier recurrences, per-site topology minima, hashes,
stored internal labels or Native scores as expected values.

`math.cpp` anchors the numerical oracle to literal A,A,C,C shapes: A/B1,
AC/B2 and AC/B1. It checks new keys, cheaper same keys, dominated cost-only
variants, parent attenuation/propagation, unary inside cost without UA, weighted
and invariant columns,65 original classes, and explicit runtime/group relabeling.

`capture.cpp` checks every delivered primary/extra quotient against its actual
topology, complete original class and raw-site mapping, invariants and aggregate
cost. It covers capture-only/count1, OFF ranking and scalar trajectory identity,
independently owned payload retirement, finite resource and callback refusal,
and public active/full preparation correspondence.

`propagation.cpp` checks actual-port and parent changes, explicit multi-parent
ancestor paths including a real UA terminus, Source/pattern binding and runtime
relabeling, completed-function availability, finite comparison/finish allowances,
cancellation, stale chart refusal and physical-slot validation.

`selection.cpp` checks exact-Source preference loans and a bounded ordinary
exploration reserve using two disjoint literal carriers. Prefix/attempt caps,
explore-first bypass and stale loans must not silently enlarge scope.

`frontend.py` and `fixtureprobe.cpp` provide the fifth end-to-end control. The
probe writes and reloads the weighted literal fixtures, resolves actual runtime
nodes by named-leaf/observation binding, and checks emitted-family semantics by
the independent literal oracle. Its expected input TOTAL6/UA2 is fixed literal
math, not a Native-derived expected value. The frontend reads the public artifact
format, checks complete endpoint topology/quotients, optional no-replace/byte-cap
behavior, old argument forms, parser refusals and feedback flag scoping.

The registration fragment defines five serial tests. The root-owned CMake file
must include this fragment. No production sources, top-level CMake, datasets or
commits are changed by this lane.
