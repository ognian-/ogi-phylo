# Induced grammar restriction

For a conditional grammar `G` and a sorted set of canonical global leaf ranks
`S`, restriction denotes exactly `{T|S : T in G}`. Prune terminals outside `S`
from each coherent source display and suppress free unary nodes, including a
unary display root. An empty selection denotes one empty display. The fixed
reference boundary is separate from these free nodes.

The owned representation keeps binary products and explicit alternatives.
Restriction may turn a product into a unary alternative; that alternative
remains a zero-edge choice. Two correlated product rows remain alternatives
even when their projected child memberships coincide. Combining their left and
right marginals independently could add trees that the source never displayed.
Distinct derivations may project to the same tree; representation counts are
not counts of distinct topologies.

Leaf ranks stay in the original canonical namespace. They are not physical node
IDs, observation-array ordinals, compact subset positions or bit positions in a
64-bit mask. The original masks, reference, weighted classes and names remain
authoritative. Source wrappers may retire after construction; any externally
supplied backing providers must outlive the restricted owner.
During construction, OWNER and SCRATCH must also differ from the source chart
provider and every source backing provider. Copying the grammar permits the
chart wrapper/provider to retire afterwards; the retained observation backing
providers still outlive the new owner. Member cursors belong to the owner that
created them; interpret their contents as sets unless ordering is promised by
the relevant interface.

For each original pattern, an inside row gives the minimum induced-tree cost
for each fixed state at the induced root. A message row adds one unit edge to a
tentative parent state. Choices take componentwise minima without adding an
edge; a binary product joins both children at one free parent. Pattern weights
enter aggregate totals, not the unweighted row cells. Different patterns may
choose different displays, so their aggregate is a lower bound over the stated
induced language. It is not a coherent multi-pattern optimum or a whole-tree
upper bound. Comparing the induced root with the original reference does not
reconstruct the original frozen exterior.

Restriction of a nonclade leaf set does not define a unique graft seam. An
induced selected language and an independently induced exterior language cannot
authorize their Cartesian product as an old whole-tree language. Adoption still
needs a coherent whole derivation and fresh full-observation TOTAL/UA checks.

Work and byte limits bound construction and evaluation. A cancelled or exhausted
operation supplies no complete row certificate. The synchronous domain adapter
charges actual work to the existing cumulative allowance, including failed
prefixes; it does not acquire a new history epoch or refill an allowance.

The native owner is `rs_induced_grammar` in
`<ogi_phylo/rs_induced_grammar.hpp>`. Its pure node/edge/member observers expose
the complete projected DAG. `envelopes` returns every original class row;
`first_display` returns one canonical coherent induced display and its fresh
full-pattern score. That display is not necessarily optimal. Infinite row
cells use `UINT64_MAX`. The empty display has zero inside/message rows and
no attachment or reference charge.

For an existing local domain, include `<ogi_phylo/rs_local_induced.hpp>` and use
`induced_response` or `induced_response_csv`. A synchronous read-only observer
can inspect the already-built grammar and complete rows. Those borrows expire
on return; observer inspection/output lies outside the kernel work counter.
Observer rejection withdraws the response certificate. Provider reservations
are reused, and temporary structure, rows and parser storage retire before
return. A retained session's original remaining WORK bounds the diagnostic too;
paid work/copy observations update without restarting or changing its schedule.

The workspace adapter in `<ogi_phylo/larch3_rs_induced.hpp>` also backs the
normal authored command:

```text
rs_local_domain_induced(run, revision, "0,3,65,128", work_limit);
```

The quoted payload is a strictly increasing list of decimal global ranks.
`""` selects the empty set. Signs, whitespace, escapes, duplicate or descending
ranks and trailing separators refuse; REV and WORK use normal numeric
expressions. The command prints compact structural and classwise-bound
summaries; native observers supply individual rows when needed. An unsuccessful
response never publishes aggregate bound totals as available.

The three output prefixes are `rs_local_domain_induced NAME`,
`rs_local_domain_induced_grammar NAME` and
`rs_local_domain_induced_response NAME`. The operation advertises
`language=exact_induced bound=classwise_relaxation class_rows=not_requested`
and `full_witness=0 full_UB=0 adoption=0 pruning=0`. Its `completed` and
`lower_bound_available` flags state whether the response is available. The
response row's `values_available` matches that availability;
`inside_relaxation` and `reference_relaxation` appear only when available.
`rows_retained=0` describes the synchronous adapter's return boundary.

An admitted native operation reports the actual phase closure
`work = parse_work + restriction_work + response_work + observer_work`.
`work_limit` and `effective.work.max_work` are its initially admitted cap after
intersecting requested, held-owner and retained-session limits. They are not
fresh allowances. Empty selection still evaluates every original class: its
complete response contains one zero inside/message row per original class.
For this operation, the returned domain's `work` mirrors cumulative acquisition
WORK spent. Its older `copy_bytes` field is not a cumulative diagnostic-copy
ledger and stays unchanged by restriction. Use the operation's `copy_bytes` and
the retained session's cumulative `copy_bytes` delta for this diagnostic.
Fresh native/workspace domain inspection reports
`domain.work == domain.allowances.work_spent` before the first diagnostic and
after checkpoint/cold restore too. Do not generalize this to every operation's
event-return work field. Unadmitted reports have no effective-cap authority;
the phase sum and no-charge checks still apply.

The dispatcher counts consumed commands. An admitted induced request counts
once even when parsing, a budget stop or an observer later refuses completion.
Syntax rejection or stale revision refusal before admission does not count an
induced operation. Inspect actual WORK separately: an indivisible admission or
pre-cancellation may consume an attempt with zero kernel work. A second dispatch
of the same frontend submission repeats neither output nor debit, including
after sticky failure. A new machine request is another operation, subject to
the transport's request-ID rules.
When an operation row is emitted, its `attempted=1` identifies native admission;
`attempted=0` identifies a refusal before admission. Syntax/name/type rejection
can occur before any operation row is emitted. Availability, error, consumed
count and paid-prefix fields therefore answer distinct questions.
