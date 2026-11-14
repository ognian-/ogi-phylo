# Exact contracted-scaffold NNI and owned domain handoff

The scaffold route searches attachment topologies of at least two frozen complete
subtrees inside one proper current envelope, under an explicit caller atom
ceiling. The native default is 64 atoms; it is not a representation limit.
An atom is an exact owned subtree,
including every logical member and its internal costs. Local atom indexes never
replace biological leaf ranks. All global weighted patterns, original masks,
names and reference states remain in scope.

The native numerical interface in `<ogi_phylo/rs_local_scaffold.hpp>` is
`rs_scaffold_nni`: `initialize` receives one current fixed `rs_fold`, a
`rs_scaffold_nni_spec`, three explicit distinct memory budgets and
`rs_scaffold_nni_limits`; `endpoint` returns a borrowed expanded local key/member
view, and `inspect` reports actual costs and finite search scope. The budgets
and source backing providers outlive the owner and every returned view. No
borrowed caller coordinate span survives initialization.

`rs_local_domain::initialize_scaffold_experiment`, declared with
`<ogi_phylo/rs_local_scaffold_domain.hpp>`, integrates this numerical operation
with a fresh owned conditional language. It accepts explicit PLAN, PRIMARY,
seed, acquisition policy, cumulative allowances, role budgets and output
configuration. `rs_local_scaffold_metrics` contains the new domain report,
numerical scaffold observations, fresh winner/round/final whole checks and
actual work/copy/context/publication observations.

The workspace operation is `begin_rs_local_scaffold_experiment`, returning
`resident_rs_local_scaffold_report { common, scaffold }`. It reuses the owning
carrier handoff's eight staged role providers, full overlap reservation and
transitive source-provider leases. The old local owner stays live through every
fallible step; only successful installation replaces it and expires its handle.
Every failed attempted prefix remains reported against the supplied new-domain
allowances. The source's named fold remains independently usable and may retire
after the new owner has acquired its actual pins and provider leases.

## Explicit source coordinates and genuine protection

The request's envelope, atom roots, required roots, PLAN rows and PRIMARY are
actual node IDs in the named fixed source fold. None is a preorder, a prior
domain port or an atom index. The envelope must be proper, atom subtrees must
be pairwise disjoint complete clades, and their union must equal its complete
logical member set. The explicit `max_atoms` ceiling is at least two; the actual
count must not exceed it or the envelope's logical leaf count. Checked `2*A-1`
scaffold-node and `A*C` atom-by-class extents, provider capacities, WORK and
objective limits constrain each actual request. No fixed 64-bit cover mask or
127-node representation ceiling limits a larger request. See
[scalable scaffold storage and retention](RS-SCALABLE-SCAFFOLD.md).

Required clades are validated against every lifted candidate. PRIMARY and
required new-domain structure must remain representable after adoption. The
old experiment's convenience primary, marks, retained language, query/pruning,
trials, RNG and prepared numerical state are not inferred by the new request.
Changing an old boundary is therefore an explicit domain choice, never a hidden
unprotect operation on an old owner. Retain the previous checkpoint and complete
physical costs separately before installing the new domain.

## Numerical scope and retention

Frozen atom responses include their internal baseline, four conditional states
and a declared unit-edge attachment convention. A scalar chosen nucleotide or
unweighted allowed-mask is not an atom response. Exact unit-edge minimum/argmin
compression is valid only with its retained baseline and exact edge closure.
The outer fixed-reference and free-root closures keep TOTAL and UA separate and
count the reference edge once.

Each NNI candidate is one coherent contracted skeleton across every pattern.
Deterministic edge/alternative order and strict ties select the first equal
candidate. The finite neighborhood and candidate limits bound complete exact
evaluation; interruption is not plateau. Retention keeps bounded exact
topology-distinct structures, including neutral alternatives and strict best,
as ordinary expanded local keys/members rather than a whole-carrier copy per
donor. These structures feed the new conditional language, where the existing
coherent query, materialization, strict adoption, context refresh and normal
checkpoint/restore APIs apply.

Only a freshly verified complete whole witness can authorize a strict TOTAL
adoption. A complete nonimproving result proves only the declared scaffold NNI
neighborhood under its frozen atoms and genuine constraints. It does not prove
an unrestricted SPR plateau, global optimum or a biological improvement.
An admitted noncancelled resource stop can retain complete evaluated structures
without claiming plateau. Cancellation and invalidity expose no numerical
endpoint; the old workspace owner remains live if installation fails.

## Authored command

```text
rs_local_domain_scaffold(NAME,SOURCE,"SPEC",PRIMARY,SEED,LOCI,W_LIMIT,P_LIMIT,W_SPENT,P_SPENT)
```

SPEC contains each of these nine semicolon-separated ASCII fields exactly once:

```text
envelope=NODE;atoms=NODE,NODE;required=NODE;plan=M:NODE,O:NODE;atomcap=64;neighborhoods=64;candidates=1000000;retain=2;work=600000000000
```

`required=` may be empty. PLAN uses `M:` for mandatory and `O:` for optional
native-node rows; it must include the scaffold envelope so retained attachment
alternatives enter the declared language. The explicit domain band is 2 through
one less than the source's full logical leaf count. The named scaffold profile
permits that expanded PLAN; ordinary moderate/large acquisition leaf policies
remain held. `PRIMARY` is still a proper current node, separately declared from
the envelope. Its genuine protection must be compatible with the scaffold.

`atomcap` is a decimal uint64 ceiling of at least two; `neighborhoods` is 1..64;
`candidates` is 1..1000000;
`retain` is 1..8 and `work` is 1..600000000000. All fields are explicit, decimal
unsigned integers with no escape sequences. The seven outer numeric arguments
retain the existing large experiment representation: explicit PRIMARY, seed,
LOCI 1..16, W/P limits at most 2T and already-spent W/P no greater than their
limits. Seed initializes only the fresh acquisition history; numerical scaffold
NNI is deterministic and grants no RNG refill. The atom list uses checked
`size_t` counting and ordinary input/provider bounds, then must fit `atomcap`;
there is no separate hard 64-atom list limit. Class tile width 64 and the
64-neighborhood maximum are independent of the atom ceiling.

WORK is shared by source-provider inventory, numerical preparation/search,
retention, expansion, conditional-language construction and fresh whole gates,
and is narrowed by workspace/owner policy and remaining cumulative W. P is
unchanged by this in-memory operation. No source handle, archive restore or
profile ceiling grants a new budget, seed or execution window. Root must
declare any real new experiment and preserve old paid costs once.

Actual owner J is publicly observable without inspecting a wire format:
`rs_local_domain::inspect_trials(rs_local_trial_accounting&, error&) const`
and workspace `inspect_rs_local_domain_trials(handle, report, error)` return
`acquisition_trials`, `refinement_candidates`, `refinement_seed_evaluations`,
their checked sum `joint_trials`, and the saved held acquisition/prepared
`joint_ceiling` (including an explicit continued ceiling). Scaffold and
prepared evaluations are already included in `acquisition_trials`; adding
their operation diagnostics again would double count them. Coherent-language
query counters are separate and do not change this numerical J definition.
Historical one-shot refinement retains its existing hard-cap policy, so a
separately narrowed acquisition ceiling is not a new validity bound on J.
The observation allocates nothing, changes no state, and debits no W/P/J.
It remains usable after query and checkpoint/restore when actual history is
known. An unavailable native owner or stale workspace handle fails ordinarily;
an old imported owner without actual trial history returns `unsupported`.
Every failure leaves the caller's accounting output unchanged.

Invocation reports distinguish real logical leaves from atoms, full class
count, complete objectives and attempted neighborhoods, accepted steps, retained structures,
response bytes/work, search work, native work/copies, new contexts, adoption and
publication. The numerical TOTAL/UA and each winner/round/final fresh whole
gate's completion, TOTAL/UA and work are separate fields. The `candidates`
counter includes complete identity objectives and
identity rechecks as well as NNI alternatives. The common domain response carries
the complete workspace debit, including the source inventory and publication
control prefix. These are actual costs, not a promise that an arbitrary large
envelope fits a requested budget. Dynamic response storage is atom-by-pattern;
numerical scratch evaluates one pattern at a time over the contracted skeleton;
context capture uses the declared class tile width. No node-by-all-pattern plane
or numerical cross-process resumption is introduced. Only closed owned language,
history and ordinary output archives persist.
