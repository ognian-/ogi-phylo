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

Optional reification currently admits disappearing definitions without selected
descendants. More complex nested retirement refuses publication and preserves
the old owner; it is not an unrestricted reparenting implementation.

The fast ordinary bridge supports its explicitly admitted concrete profile and
preserves protection and contextual score checks. Unsupported concrete
projection can use the existing mask-aware RS path; this does not promise
arbitrary scoring objectives, and unsupported policies may refuse. Resource or
invalidity failures do not silently select a different scientific algorithm.
Ordinary projections and numerical caches are disposable; compatible structural
alternatives remain owned by the domain.

For repeated scripted requests in one workspace, use the framed stdio interface
documented in [MACHINE-SESSION.md](MACHINE-SESSION.md).
