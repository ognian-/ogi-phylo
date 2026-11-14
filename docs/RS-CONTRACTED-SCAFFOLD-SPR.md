# Exact rooted SPR of frozen atoms

`<ogi_phylo/rs_local_scaffold_spr.hpp>` supplies `rs_scaffold_spr`, a distinct
rooted subtree-prune-and-regraft family over the same complete frozen atom
cover as the NNI route. `rs_scaffold_spr_spec`, budgets and endpoint views reuse
the exact source-coordinate/provider/global-key contracts. Atom IDs remain
private local coordinates; all biological names, original observations,
weighted patterns and the reference-UA objective remain in scope.

The public owner has synchronous `initialize`, const `endpoint` and `inspect`,
and `reset`. Limits are explicit: caller max_atoms>=2 (default64, not a
representation cap), neighborhoods1..64, complete objectives1..1000000,
retain1..8, class tile1..64 and positive operation WORK<=600000000000.
The actual cover fits its proper envelope, checked storage and distinct
owner/response/scratch providers. Source backing providers outlive their pins.
No warm advance, paused cursor, numerical archive or larger allowance follows.

## Rooted moves and genuine protection

Each eligible pair prunes one proper subtree, suppresses its binary parent,
then subdivides a residual edge to attach the pruned subtree. Pruning the root,
grafting into the cut/self/descendants, using the suppressed parent, or grafting
back above the sibling (the identity no-op) is excluded. Pruning a root child
can change the residual root. Grafting above the residual root is included
when it is a nonidentity legal move. The final candidate is canonically
reindexed with root0; this is local topology geometry, not a biological rank.

NNI's stable central-node tags are not SPR authority. Their exact source-bound
initial clades are captured as owned complete atom groups. Before each SPR
neighborhood and after an accepted change, those exact groups are rebound to
current clades. All listed group atoms must lie in a least enclosing clade
containing exactly that many leaves; size alone or hash equality cannot bind
the group. Current Euler intervals and nearest proper protected ancestors then
filter every cut/target pair through the mature protected-clade rule. Moving
an entire protected subtree is allowed when the other constraints permit it.
Selected endpoint expansion rechecks the complete groups independently of
the previous node numbering. Frozen-atom interiors and outside-envelope
structure retain their exact clades.

## Four-state scoring and finite stops

Each pattern uses raw normalized four-state inside costs and the retained
scalar baseline of every frozen atom. A complete cut prepares residual inside
and fixed/free outside rows once, then scores every legal target by combining
the pruned response, residual target response and that target's incoming F/G
rows. The incoming edge belongs to the new graft parent and is counted once,
including at a residual-root target. All atom baselines are added once to
TOTAL; F minus G supplies UA once; the global pattern weight applies once.

Numerical work is O(A*C) per complete cut and O(A²*C) for a full neighborhood,
where A is atoms and C is patterns. Mutable numerical rows are O(A), plus
O(A) target scalar totals; no all-pair pattern plane or whole-skeleton rescore
per pair is introduced. Exact descriptor canonicalization, protection and
retention have separately charged geometry/copy costs. All retained biological
keys use the existing complete expansion and shared whole graft.

Cuts and targets follow the current canonical topology's deterministic DFS
order. Strict comparisons retain the first equal best. A full neighborhood
chooses its strict best descent; a complete nonimproving neighborhood proves
only this declared protected frozen-atom rooted-SPR plateau. It proves neither
unrestricted biological SPR convergence nor global optimality.

J counts the initial preparation identity, one identity check in the first
nonempty cut of each neighborhood, every completed pair objective and a fresh
accepted-identity check. Complete-cut admission first checks remaining J for
all that cut's legal targets plus its pending identity. No partial target list
is silently substituted to fit J. A later W/cancellation/store stop still
reports every actually completed objective prefix. Partial numerical cuts are
terminal and contribute no new retained endpoints. Only a completely reduced
cut reaches descriptor selection and staged endpoint publication. A
noncancelled resource stop can expose an earlier complete retained bank without
claiming plateau; cancellation or invalidity withdraws all endpoints.

`rs_scaffold_spr_metrics::search` holds the shared actual work/response/copy,
objective, accepted-step, retained-key and completion observations. Its `spr`
counters are cumulative: nonempty cuts entered, cuts crossing the complete
numerical stop gate, legal pairs encountered while preparing target lists and
fully completed pair objectives. Pairs do not include identities; do not add
these diagnostics to J again. `expanded_keys` can count completed constructions
that a later staged-publication failure did not expose. `endpoint` allocates
nothing and debits nothing; views expire on reset/destruction.

## Owned native, workspace and authored route

`rs_local_domain::initialize_scaffold_spr_experiment` uses the existing staged
owned-language transaction, with `rs_scaffold_spr_limits` and
`rs_local_scaffold_metrics`. `rooted_spr` identifies this acquisition and `spr`
adds cut/pair counters; `scaffold` carries the shared numerical observations.
The workspace operation is `begin_rs_local_scaffold_spr_experiment`, using the
same resident report/provider leases/currentness/old-owner rollback contract.

`workspace::inspect_rs_local_domain_language_view(handle,context,callback,err)`
invokes a nonnull `void(void*,const rs_conditional_chart_builder&) noexcept`
callback once with the actual current owned language, after the same handle,
availability and currentness checks as the language-metrics getter. Its const
member/partition/context/node inspectors expose exact retained choices rather
than inferring them from counts. Use only its `inspect*` observers, with no
query/search/persistence. The builder and all derived views borrow only the
callback; retain no pointers, reenter no workspace operation, and perform
no concurrent mutation or owner/source/provider control. The workspace creates
no allocation, debit or resident builder alias. Refusal never invokes callback;
success means observation ran, not semantic acceptance. Callback-owned outputs
and their staging remain the consumer's responsibility.

The authored command is:

```text
rs_local_domain_scaffold_spr(NAME,SOURCE,"SPEC",PRIMARY,SEED,LOCI,W_LIMIT,P_LIMIT,W_SPENT,P_SPENT)
```

SPEC is exactly the existing explicit nine-field scaffold descriptor:

```text
envelope=NODE;atoms=NODE,NODE;required=NODE;plan=M:NODE,O:NODE;atomcap=90;neighborhoods=1;candidates=1000000;retain=8;work=600000000000
```

These example ceilings are syntax examples, not execution grants. Required may
be empty; PLAN must include the whole envelope; PRIMARY and genuine required
clades remain explicit. The same compact two-name/one-string/seven-number
authored roles and2T W/P/spent consistency guards apply. The numerical response
verb is `rs_local_domain_scaffold_spr_search`; the ordinary scaffold counters
are followed by `cuts_attempted`, `cuts_completed`, `pairs_available` and
`pairs_completed`. Common bootstrap/owner diagnostics retain actual debits.

## Optional completed-pair observations

Direct native engine consumers may pass a `rs_scaffold_spr_observer` as the
last `initialize` argument. The default is empty/disabled, and every owned
native/workspace/authored call leaves it disabled. An enabled observer supplies
a no-return `noexcept` callback, an invocation-borrowed context and positive
`max_records` no greater than the requested complete-objective ceiling. It is
observation only: no scoring, replay, query, retry, search control or allowance
is granted. Callback code must not reenter, cancel, mutate the owner/source/
providers, or retain the supplied pointers. Its own bounded storage/copy/work
is the consumer's responsibility.

Each `rs_scaffold_spr_pair_observation` contains a neighborhood ordinal,
compact BFS cut/target indices, already-completed weighted TOTAL/UA and a
borrowed exact canonical basis key. That key is preorder `(0,input atom
ordinal)` for an atom or `(1,0)` for an internal node. Reconstruct its binary
tree, then assign BFS node indices from root0 using the encoded child order to
interpret cut and target. Atom ordinals refer to the supplied atom-list order;
they are not biological ranks or native form IDs. The same immutable compact
basis is shared throughout a neighborhood and changes after an accepted move.
Its view borrows only the callback; a consumer can copy it once per neighborhood
within its own declared storage. No expanded biological tree is copied per pair.

Producer basis construction, small observation records and callback/control
steps are charged to actual WORK and copy observations. `observation_work` is
an included subset, never another debit; `observations_emitted` counts delivered
records. After `max_records`, delivery becomes a no-op and
`observation_saturated` records that further completed pairs existed. Numerical
order, comparisons, selection and J are unchanged by the callback. A real
observer-W refusal is terminal like any other paid resource stop; the numerical
objective was already completed/J-charged before that observer debit, so its
emitted prefix may be shorter than `pairs_completed`. Default-disabled calls
construct no observation basis/records and perform no observer debit. Nothing
about callbacks, views or observation counters becomes archive authority.

Neutral distinct endpoints can enrich the owned conditional language even
without immediate adoption. Strict TOTAL adoption requires a complete expanded
whole witness and fresh winner/round/final checks, followed by normal context
refresh. On successful no-adoption publication, winner remains default while
fresh round/final receipts complete. Subsequent coherent query, materialization
and normal fresh checkpoint/restore use the closed owned language as before.

The existing scaffold profile remains kind4/tag4/epoch5, with cumulative W/P
at most2T, operation WORK at most600B and its existing active joint-trial ceiling.
Numerical bounds are additionally narrowed by caller/workspace/provider limits
and remaining allowances. Actual SPR J persists once in acquisition_trials and
is visible through the public trial-accounting getter. No numerical family,
cursor or response field is added to the archive. A new experiment/domain,
seed or finite budget needs an explicit Root declaration with old paid costs
retained; a continuing owner never refills W/P/J/RNG. No gain or59699 outcome
is required or promised.
