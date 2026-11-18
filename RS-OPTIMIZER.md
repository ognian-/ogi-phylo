# Running the RS optimizer

The RS controller operates on an existing owned local domain. It joins
enrichment, applied clade splits, seam placement, diverse optimal-display pools,
part improvement rounds and whole-family verification. It retains the accumulated
grammar when adopting a new carrier. The ordinary sample/SPR/merge optimizer
remains available through its existing commands.

## Start and advance

Enter the commands below in the resident `larch3` stdin session, or put them in a
file and use `larch3 --script run.l3` (per-line execution by default). The framed
`--machine-session` mode requires the transport described at the end of this
guide, rather than bare command lines.

The controller takes an owned local domain, not an arbitrary input tree or PB
file. Create one through the existing builder/domain commands, or restore one.
`help();` lists the initializer contracts, including `rs_local_domain_begin`
and `rs_local_domain_large_experiment_from_fold`; the original observations,
PLAN, protection, profile and cumulative owner limits remain significant.

For an existing domain archive:

```text
rs_local_domain_restore(run,"input.domain",0);
rs_local_domain_status(run);
```

Read its current revision from the status row. In the following example replace
`1` with that revision:

```text
rs_local_domain_session_begin(run,1,600000000000,1000000,4,64,2718,3);
rs_local_domain_session_advance(run,64);
rs_local_domain_session_status(run);
```

Begin arguments after the name are revision, operation WORK, trial ceiling,
improvement rounds, local quanta, seed and tier mask. WORK is 1–600,000,000,000;
trials are positive finite uint64 values; rounds are 1–4; quanta are 1–4096.
The seed accepts every uint64 value. Typed native defaults supply the other
finite local-search and pool limits. Native callers can supply the full
`rs_local_session_limits` value through the workspace API.

Tier bits are 1 for repartition, 2 for seams and 4 for the optional joint chart.
Mask 3 enables splits and seams; mask 7 also enables the joint chart. Enrichment,
part rounds and coherent pool sweeps remain part of the schedule. Disabled tiers
do not acquire terminal certificates.

Advance executes at most the requested number of closed logical attempts;
positive STEPS must be below UINT64_MAX.
Advance with zero steps and status inspect without doing scientific work.
`accepted=1` means the command was accepted, not that optimization completed.
When `active=1` and `stop=step_limit`, issue another positive advance on the same
cursor. When `active=0` and `completed=0`, further advance does not grant another
budget or restart the stopped schedule. A finite budget stop is an incomplete
result, even when the current carrier is useful.

## Budgets and scheduling

Begin captures and narrows a fixed policy against the owner's existing limits.
It does not refill WORK, persistence spend, trials, history or RNG state. Each
operation retains actual failed prefixes. Trial accounting follows the existing
acquisition/local-candidate/seed law; chart work also has its own WORK, prefix and
witness bounds. Native ordinary numerical work is charged to WORK separately.

Check the reported `work_limit`, `trial_limit` and `kernel_work_limit` after
begin: requests can be narrowed by remaining owner allowance and workspace
limits such as `--max-node-site-work`. Class/tile and the existing per-role byte
limits also apply; a larger WORK request does not increase memory ceilings or
remove finite native neighborhood, atom-cover or pool limits.

The schedule covers append-only logical keys, including children added by
splits, rather than the older sixteen-row report window. Its part index is phase
scoped and is not a permanent physical PLAN port ID. Adoption, synthetic root
factoring and optional-port retirement can change physical ports; member/role
identities determine rebinding. An unrelated domain revision change fences the
cursor as stale; use explicit discard and begin to capture a replacement policy.

A new policy requires explicit scheduling discard:

```text
rs_local_domain_session_discard(run);
```

Discard preserves the scientific domain and paid history. It does not undo
already committed improvements or return spent allowance. Read the current
owner revision again before beginning the replacement policy.

For larger domains, native callers should select explicit finite
`ordinary.pair_cap` and `ordinary.cumulative` limits before the first ordinary
attempt. The compact command interface keeps the native defaults, including
the ordinary sixteen-attempt cap; WORK alone does not enlarge those independent
limits. Inspect `rs_local_domain_enrich_status(NAME)` for the paid cumulative
ordinary history. A cycle's resource-stop indicator can persist across later
successful visits; use the cumulative counts and revision to assess progress.

## Save, restore and export

At a closed boundary, save the domain and logical schedule together:

```text
rs_local_domain_checkpoint(run,"continued.domain");
rs_local_domain_finish(witness,run);
rs_checkpoint(witness,"witness.native.pb");
```

The domain archive retains the grammar, current carrier, fixed policy, logical
cursor and paid history. Numerical preparation and derived chart bounds are
cold after restore and must be rebuilt under the remaining limits. Existing
archive versions 1–3 remain readable; the new archive carries a versioned logical
cursor. A native witness file alone does not retain the grammar or schedule.

Readability is separate from session eligibility: session begin requires known
actual trial history and closed ordinary/prepared owners. A legacy archive with
unknown trial history is not silently granted one. After restoring a previously
completed cursor, use positive advance to rebuild its bracket before trusting
fresh completion. Inspect alone cannot do this, and exhausted remaining limits
can prevent revalidation. Use `active`, `completed` and bracket availability,
not the saved stop label alone, to decide whether further work is required.

Checkpoint verification uses its own persistence allowance and can dominate
elapsed time on large inputs. Record search and publication phases separately;
a bounded search call does not make final verification cheap.

Checkpoint and witness paths use the existing exclusive-publication contracts;
choose fresh paths. Restore's final argument carries any already paid failed
restore persistence work for that same checkpoint. It is zero for a first
attempt.

## Read scientific outcomes

Full-grammar and retained-pool brackets name different domains. A pool lower
bound cannot certify or prune the larger accumulated grammar. A per-class
envelope is a lower bound, not a coherent whole-tree witness. Only independently
verified whole scores establish the reported upper bound and actual UA.

Check the availability flags and require `grammar_bound_revision` to match
`owner_revision` before using a grammar bracket. An unavailable numeric field
is not a zero bound. This controller leaves the retained-pool bracket unavailable:
the incumbent can lie outside the retained inside-optimal pools, so their
envelope need not bound its score. The current owned witness is reported by
`owner_score` and `owner_ua` even when optimization or bracket construction is
incomplete.

Pool one-away closure, completed proposal schedules, part termination and full
joint-chart completion have distinct meanings. Source-best proposals can be
stable while other destinations still contain unseen alternatives. None of
these statuses establishes unrestricted phylogenetic optimality.
Inside-optimal pools minimize the weighted subtree inside-only score, excluding
incoming/outside and UA contributions; enumeration and diversity caps remain
separate from that objective.

Optional retirement expands vanished nested references and reparents surviving
definitions to their nearest surviving owner. It preserves complete correlated
left/right product rows. Optional ancestors containing mandatory content must
remain referenced in every owner context while present; unproved bypasses
refuse atomically. Retirement preserves the old display language; explicit
identity-row additions are separate grammar enlargement.

The fast ordinary bridge supports its explicitly admitted concrete profile and
preserves protection and contextual score checks. Unsupported concrete
projection can use the existing mask-aware RS path; this does not promise
arbitrary scoring objectives, and unsupported policies may refuse. Resource or
invalidity failures do not silently select a different scientific algorithm.
Ordinary projections and numerical caches are disposable; compatible structural
alternatives remain owned by the domain.

For repeated scripted requests in one workspace, use the framed stdio interface
documented in [MACHINE-SESSION.md](MACHINE-SESSION.md).

## Carve an original unresolved tree

A named raw-observation TREE can create a fresh closed-clade domain:

```text
rs_local_domain_carve(run,raw,1,30,1300,2718,600000000000,600000000000,1000000);
```

Arguments after the names are normalization, minimum/maximum logical part size,
seed, cumulative WORK, persistence WORK and trials. Normalization is0 for lexical
comb and1 for input-order comb. Mode2 belongs to finalized native checkpoint
restoration and is unsupported for original carving. The caller supplies original
observations and the selected original topology. Parts are maximal eligible
disjoint proper clades selected before normalization. Condensed names count
individually; parts sort by decreasing logical size then lexical members, and
the first is primary. The exact frozen complement is retained. No eligible part
reports `no_ports` and leaves any previous owner unchanged.

The fresh owner retains original topology, exact members and normalized clade
bindings after source retirement. Native callers can inspect this provenance
through the read-only construction callback. Existing domain archives do not
serialize that original construction object; restore does not fabricate it.
They retain the actual grammar, observations and current carrier. This command
supplies closed-clade parts. Exact arbitrary-set restriction of the accumulated
binary grammar is separately available through
[the induced-grammar interface](docs/RS-INDUCED-GRAMMAR.md); it does not reconstruct
the original unresolved construction object.

## Search rich induced part carriers

```text
rs_local_domain_induced_optimize(run, revision, port, work_limit, prefix_limit);
```

This explicit operation searches coherent displays of the accumulated grammar
restricted to the requested current PLAN part, under its actual fixed exterior.
It can recover alternatives inherited from parent displays that omit an optional
split child. The searched fixed-scaffold family is explicitly different from
the old joint language. Complete endpoints enrich the retained grammar; only a
freshly verified strict whole TOTAL gain adopts. Censoring, publication and
adoption have separate flags. See [the induced optimizer guide](docs/RS-INDUCED-OPTIMIZE.md)
for identity, budgets, failure and retained-session revision fences.

## Use the full per-part loop

After reading the actual current revision, replace session begin with:

```text
rs_local_domain_line_begin(run,1,600000000000,1000000,4,64,2718,3);
```

This selects `profile=full_line` with the captured `induced_rich` language for
new sessions; existing advance, status, discard and checkpoint commands apply.
Old saved policies retain `frozen_plan`. See [automatic rich scheduling](docs/RS-AUTOMATIC-RICH.md).
It replaces the per-part rounds phase. Ordinary enrichment,
enabled splits/seams, pools/family and final verification remain scheduled.
Native options additionally configure up to eight loci per round and their
size band; command defaults are8 and13–100 logical leaves.
Eligible loci are strict proper member subsets of the visited part. A part
with as many logical leaves as the band's minimum has no eligible locus.

Each closed round retains exact used-member identities and RNG, searches loci
against one frozen context, unions best legal endpoints into the accumulated
grammar, and probes that collective language with the existing chart. Neutral
endpoints can enrich it; only a freshly verified strict TOTAL gain adopts.
Cash verifies that the current witness is represented and correctly scored;
it does not assert that a rich grammar's optimum equals that witness.
Even without a new locus, the collective query can adopt an improvement
already represented in the retained grammar.
A censored collective may use base-plus-single-graft fallbacks. Their results
cannot refute unresolved collective recombinations.

The selected PLAN determines which choices can recombine. Left and right
contexts within one partition choose independently, as do reached selected-child
references. Inside one context, ordinary annotation nodes form a fixed tree.
Two grafts inside that same context remain alternatives unless a selected-child
boundary separates their choices. Full-line search does not turn every sampled
locus into a new grammar definition or flatten correlated rows.

Read `completion` alongside `completed`. For captured frozen-plan policies,
`full_line_schedule` includes used-locus
exhaustion and identical draws. `full_line_neighborhood` additionally requires
current-revision uncensored collective refutation and completed single-graft
confirmation for every live part. Neither establishes unrestricted topology
optimality or an exact whole-grammar optimum. Optional joint search retains its
own scope. Last-round `line_*` and aggregate probe/graft counters explain the
attempt; WORK, persistence and trials never refill on yield or restore.
`parts_terminal` records visit-schedule closure, including no-locus entries;
read the completion enum for the stronger neighborhood claim.

New induced-rich policies also search exact restricted carriers in one actual
current exterior after the closed legacy round, sharing its original visit
allowance. Their `full_line_rich_schedule` requires unchanged uncensored
current-revision rich refutations for every live proper internal part;
`full_line_rich_neighborhood` additionally requires the legacy neighborhood
proof. Publication invalidates earlier revision stamps. Rich counters and the
last input-revision record remain distinct from whole-grammar bounds. Cold
restore retains logical history while withholding numerical/current completion
authority until fresh verification; see the automatic guide for exact gates.

Native owners expose retained session history through
`inspect_session_used_locus_count`, `inspect_session_used_locus` and
`inspect_session_used_locus_member`. These read exact canonical global member
ranks and durable part/revision keys without allocation, WORK or mutation.
Stopped/restored full-line policies remain readable. These are distinct from
older acquisition-history inspection. Discarded or scoped policies report
unsupported; failed getters preserve the caller's output.

Resolve a reported `part_key` with native `inspect_part_key_count`,
`inspect_part_key_size` and `inspect_part_key_member`. These read the retained
owner key bank and canonical global member ranks, including historical keys
after retirement. They do not identify current physical port ordinals. Rebase
and archives retain the key namespace; inspection neither refreshes numerical
state nor allocates or debits WORK. Invalid key/member requests preserve outputs.

The legacy bounded part-round operation reports `parts_retired` and each
record's `retired` flag when prior adoption removes an optional definition.
Such an entry discharges the fixed visit schedule without an executed local
search. Its current-port sentinel is unavailable, and its execution counters
remain empty. Mandatory disappearance still refuses; finite limits and closure
requirements retain their existing scope.

A native Legacy whole-locus policy uses3–100 logical leaves, at most16 loci,
1–10 starts,1–3 sweeps and0–1 restart perturbations. Its cut batch is1 and raw
move ceiling is39,601. Configure those bounds explicitly when supplying a
native policy; the authored carve command supplies its valid bounded policy.
The constructor's PLAN band is independent of the local-search band.
