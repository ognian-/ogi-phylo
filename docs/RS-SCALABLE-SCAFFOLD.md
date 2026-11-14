# Caller-bounded exact scaffold geometry

`rs_scaffold_nni` accepts a caller-bounded exact atom cover beyond 64 atoms.
`rs_scaffold_nni_limits::max_atoms` still defaults to 64, but any explicit
uint64 ceiling of at least two is permitted. There is no replacement fixed
atom ceiling. The actual `rs_scaffold_nni_spec::atom_count` must be at least
two, fit that ceiling and fit the proper source envelope's logical leaf count.

The request must also fit checked scaffold-node, response and key extents,
the explicit owner/response/scratch providers, remaining WORK and the complete
objective allowance. Permitting a larger caller ceiling does not promise that
an arbitrary request fits those resources. In particular, checked `2*A-1`
scaffold nodes and `A*C` atom responses precede their allocations, where `A`
is the actual atom count and `C` is the full weighted pattern count.

The numerical interface, workspace operation and authored command are unchanged;
see [the complete scaffold contract](RS-CONTRACTED-SCAFFOLD.md). The descriptor's
`atomcap` field is an explicit decimal uint64 ceiling of at least two. Atom-list
counting checks `size_t` overflow and uses the ordinary input/provider bounds;
the final count must fit `atomcap`. The atom list has no hard 64-entry limit.

The separate limits remain unchanged:

- Class tiles contain at most 64 patterns; every admitted objective still covers
  all patterns.
- At most 64 neighborhoods and one million complete objectives are requested.
- At most eight distinct alternatives are retained.
- One operation requests at most 600 billion WORK, and the scaffold profile's
  cumulative W/P limits remain at most two trillion each.

The class tile and neighborhood numbers are independent of the atom ceiling.
No provider, trial ceiling, cumulative allowance, seed or execution window is
enlarged by the new geometry.

## Exact owned binding and protection

Envelope, atom and required-clade coordinates are native node IDs in the
current fixed source fold. Binding owns the validated relationship between
those IDs and local scaffold nodes. Atoms are disjoint complete subtrees whose
exact logical members cover the entire proper envelope. Duplicate roots,
overlap, omission and out-of-envelope roots are errors. Local atom indexes
never become observation ranks, source node IDs or biological leaf names.

Frozen atom subtrees preserve every internal required clade. Outside structure
is unchanged by a local scaffold replacement. A required clade represented in
the contracted skeleton protects its exact central edge. An NNI changes the
clade below its central edge, so that edge is eligible only when it is
unprotected. Other incident subtrees move intact, carrying their protected
edges with them. These tags remain valid across successive accepted NNIs;
neither a scalar atom bit mask nor a hash alone establishes clade identity.

For a central child `v=(A,B)` and parent `p=(v,C)`, swapping `A` with `C`
changes only the descendant set of `v`: `p` still contains `A+B+C`, and the
three incident subtrees retain their complete contents. Node identities are
never reassigned by a swap. Tags bind required source roots to those exact
initial contracted nodes, so excluding every tagged `v` preserves each genuine
required clade through any sequence of accepted swaps. Cover validation still
checks actual source subtrees and each atom's unique reachability.

Required-clade validation, source binding and their owned tables use the same
explicit resources as the numerical owner. The source's backing providers
outlive its pins. Retiring only the caller's source wrapper does not retire
the owner's validated source backing or endpoint views.

## Descriptor-first distinct retention

The search evaluates one coherent skeleton over every weighted pattern.
Frozen-subtree four-state costs and internal baselines, the incoming attachment
convention and fixed/free reference closure keep their existing meanings. The
shared inside/fixed/free neighborhood computation remains `O(A*C)`; increasing
the atom ceiling introduces no biological-node-by-pattern numerical plane.

A bounded canonical skeleton descriptor identifies each retained topology with
local atom coordinates. Exact descriptor comparison determines distinctness
before expensive expanded biological keys are constructed. Hash equality alone
cannot merge different alternatives. Identity, neutral arrivals and strict
improvements keep the existing deterministic traversal, retention and first-tie
policy; the strict best is endpoint zero.

Compact child order uses each frozen atom's minimum real global member. With
fixed disjoint atom interiors and unique biological names, contracting those
atoms recovers exactly one compact topology from an expanded key. Thus exact
compact equality establishes the same distinctness before expansion; private
atom coordinates are never published as biological ranks.

Only the bounded selected descriptors are expanded with their frozen atoms into
the ordinary canonical local keys and exact biological members. This avoids
constructing a full expanded key merely to discover a duplicate or discard an
unretained candidate. It does not remove the real expansion cost of retained
outputs, nor does it authorize publishing an incomplete candidate. Expansion
finishes inside `initialize` before the owner is ready. `endpoint` remains an
allocation-free, debit-free borrowed view valid until reset or destruction.

Selection and expansion are bounded per neighborhood, and diagnostics accumulate
across the initialization call. All selected new endpoints are staged before
the prior complete endpoint bank is replaced. A hard resource failure during
that staging leaves the prior complete bank available under the existing
noncancelled-prefix contract. `expanded_keys` may therefore include completed
key constructions that were not published; `retained` counts usable exposed
endpoints. Cancellation still withdraws every endpoint.

Numerical objectives, response construction, descriptor comparison/storage,
expanded-key construction and owning copies are charged to actual WORK and
provider observations. `candidates` counts complete all-pattern objectives,
including identity checks; it is not a count of expanded keys or accepted moves.
The domain's actual numerical J is debited once. Retention diagnostics must not
be added to it a second time.

The additive public diagnostics distinguish the work:

- `source_bindings`: direct source-map root lookups.
- `descriptor_candidates`: compact candidate keys considered for the bounded
  exact bank.
- `descriptor_duplicates`: exact duplicate compact keys.
- `expanded_keys`: completed expanded biological keys, including identity.

These counters are observations, not extra J. Actual WORK and copy/provider
observations remain authoritative for their costs and failed prefixes.

## Owned language, verification and persistence

`rs_local_domain::initialize_scaffold_experiment` and workspace
`begin_rs_local_scaffold_experiment` carry the larger cover through the same
explicit new-domain request. PLAN must contain the complete envelope, and
PRIMARY plus the genuine required clades remain protected. The old owner's
language, pruning, history and convenience boundary are not inferred by that
request. Failed workspace installation preserves the old owner; successful
installation publishes the new owned conditional language.

Distinct retained structures remain usable by coherent query, materialization
and normal owned-domain checkpoint/restore even when none immediately improves
TOTAL. Strict adoption requires a complete lifted whole witness and fresh whole
TOTAL/UA checks, followed by the existing context refresh. Completion or plateau
applies only to the declared eligible frozen-scaffold NNI neighborhood.

Atom covers, numerical descriptors, responses and protection tags are temporary
numerical state, not checkpoint fields. Persistence retains the ordinary owned
carrier/language, policy, allowances and history. No atom-count field or codec
widening is introduced. Fresh restore reconstructs that closed owned language;
it does not resume a numerical scaffold search or grant further resources.
