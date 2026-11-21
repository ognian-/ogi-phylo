# Bounded native enrichment and chart cost controls

`enrich_round` joins checked whole witnesses, bounded regional enrichment and
ordinary grammar union. With an incumbent it defaults to a
[retained-family round](#ordinary-retained-family-rounds); without one it keeps
the eager chart/tension bootstrap. It uses the same authored grammar and dispatcher
in scripts, the REPL and [framed machine sessions](../MACHINE-SESSION.md).
There is no additional transport or retained round controller.

The [ordinary producer handoff](#finite-admission-after-an-ordinary-producer)
adds finite gain/growth admission and a neutral reserve.
[Closed Source-rooted parts](#closed-source-rooted-chart-parts) provide local
chart cost calibration. Their scores retain their own local reference-UA scope.
The [coupled regional chart](#exterior-coupled-regional-chart) instead keeps an
exact frozen-exterior objective and can publish a freshly checked whole output.
Its [bounded portfolio](#frozen-witness-regional-portfolio) shares preparation
across regions and admits near-optimal local restart seeds.
[Whole-source admission feedback](#whole-source-feedback-during-admission)
optionally measures the actual candidate union and steers later bounded policy.

```larch3
grammar_price(SOURCE);
enrich_round(FAMILY, BEST, SOURCE, SEED, TARGETS, OUTCOMES, BASIS);
enrich_round(FAMILY, BEST, SOURCE, INCUMBENT, SEED, TARGETS, OUTCOMES, BASIS);
```

`SOURCE` is a complete ordinary native grammar. The optional `INCUMBENT` is a
complete tree whose original observations and whole TOTAL/actual UA are checked
again. `FAMILY` and `BEST` must be distinct unused names. Numeric arguments are
expressions; `TARGETS` is 1..64, `OUTCOMES` is 1..16 including the primary, and
`BASIS` selects the eager path's initial witness: 0 for a coherent seed or 1
for an exact initial chart. It creates no Source-chart prerequisite in retained
mode. The eager seed is
an upper-bound witness, without an exact source-family optimum claim.
Current reference, singleton-leaf and UA admission follows the
[ordinary native chart](NATIVE-DAG-CHART.md).

In eager mode, the initial source-basis witness supplies one immutable baseline and exterior
for every target. A prior incumbent may be better than that witness. It is
explicitly union-added, rather than silently treated as a member of the source
span or used to transfer its lower bound. Targets receive separately declared
finite allowances. Their bounded whole outcomes enter the ordinary merger
synchronously; callback graph leases are not retained and no whole tree is
materialized per proposal.

The eager round then snapshots the union, runs its bounded chart, materializes and
whole-verifies an available witness, and recomputes tension and automatic
targets against that actual edited family. Returned next-target IDs refer to
the published `BEST` generation only when `next_steering_ready=1`; initial
target IDs and bounds must not be carried across generations.

## Ordinary retained-family rounds

An incumbent-supplied `enrich_round`, and the checked incumbent handed off by
`merger_enrich`, default to retained mode. `--enrich-round-mode eager` selects
the eager reference control. `--enrich-round-mode retained` keeps the default;
without an incumbent the ordinary eager bootstrap still applies. Command
arity, scripts and framed machine-session requests are unchanged.
`--enrich-target-leaves MIN:MAX` supplies one explicit positive finite target
band with `MIN<=MAX`, before policy conversion and workspace narrowing. For
example, `--enrich-target-leaves 5:5` permits a matched tiny-fixture control;
it promises no selected carrier, completed chart or known winner score.

The retained path freshly assigns and independently verifies one whole
baseline, then shares its immutable original-witness preparation across
selection, local enrichment and joint charting. It does not seed, chart or
compute tension on the whole Source grammar first. The corresponding
`initial_chart_attempted`, `initial_tension_attempted`, `final_chart_attempted`
and `next_tension_attempted` fields remain zero. `BASIS` cannot turn these unused
stages into prerequisites.
`retained_fresh_checks` and `baseline_check_reused` separate actual checks from
borrowed preparation. For the first admitted merger round, the admission
owner reports the actual `initial_fresh_checks`, `initial_assignment_ns` and
`initial_verification_ns`; a reused round receipt has zero fresh check costs.
Regional reuse flags and copied observations grant no extra work allowance.

Selection ranks a finite scalar prefix of stored proper Source roots, then
matches their complete named-leaf observations to the original witness.
The candidate band inherits `targets.min_leaves/max_leaves` (32..96 by default),
also bounded by the context and workspace leaf ceilings. It does not inherit
the standalone chart-part planner's 128-leaf minimum. The default prefix and
attempt limits are 64; at most eight proper pairwise-disjoint carriers are
admitted, with a default of two, further reduced by `TARGETS`. `TARGETS` is an
upper bound, not a promise to fill that many slots.

By default, one structural coverage choice precedes seed-deterministic exploration of the
remaining ranked prefix. Unmatched, duplicate, overlapping or oversized
candidates do not consume a selected slot; selection continues within its
finite limits. Truncation, underfill, attempted candidates and each rejection
remain visible. Structural ranks are heuristics, with no tau, score, lower
bound or expected-gain authority. `source_root` and `original_w_carrier` belong
to the two original input frames of that invocation; they are not next-round
IDs.
Under cost pressure with one selected slot, feedback can set `explore_first`
so the first choice comes from that bounded seeded ordering. This offers
probabilistic fresh coverage, not a guarantee of a different carrier.
`effective_explore_first`, `next_explore_first` and the selected origin rows
keep applied policy and proposed next policy distinct; the default remains false.

Selected regions retain their mandatory witness topology, Source alternatives
and bounded local search outcomes under the same frozen exterior. Regional
outcomes are encoded locally, including admitted neutral alternatives, without
regional whole-tree publication. Their exact historical `local_q` values are
single-carrier endpoint receipts, not additive gains or local-family optima.
The fixed-scaffold grammar `RF` is then solved jointly through the same exact
join used by `chart_join`. A selected strict winner is expanded through real
family edges and freshly whole-assigned and independently verified.

The published ordinary `FAMILY` normal-unions Source, RF and the checked BEST
as needed. RF's exact value or lower bound belongs only to RF. It supplies no
optimum or lower bound for that larger union, no original-Source bound and no
extra-chart-gain certificate. `rf_value_available`, `rf_value_exact`, `rf_total`
and `rf_exact_nonwinner` therefore stay separate from
`published_family_optimum_available` (zero in retained mode) and the published
whole `best_global_total/best_global_actual_ua`. A resource or union refusal can
preserve the Source grammar and the checked best with incomplete/deferred
status and unproved best membership. Literal unary topology is preserved;
the merger never contracts it to force a union.

`--enrich-response-diversity on|off` controls only ordinary retained rounds;
the default is on. Within one immutable pattern/exterior basis, optional
retention prefers distinct already-evaluated root argmin masks and weighted
inside minima before structural diversity. Exact topology remains the identity
for deduplication. This is a bounded preference, with the same best, regret,
count, byte and work limits; it neither accepts neutral moves nor suppresses
future proposals. Manual `chart_enrich` and other reference commands keep their
existing disabled default. Response-specific refusal preserves the primary,
previous optional bank and strict descent. `response_selected_distinct` is
unavailable when `response_refused=1`; work/copy counters are subsets of the
existing retention totals and must not be added again.

The main response reports `path=retained|eager|unattempted` and the effective
controls. `enrich_retained` records captured selector limits, shared and RF
costs; `enrich_selection_attempt`, `enrich_retained_region` and
`enrich_retained_start` retain original input IDs, regional completion and
diversity diagnostics. Merger variants use the `merger_enrich_` prefix and
explicit last-attempted-candidate scope, even if that candidate was rejected.
In retained mode, main-row `selected` counts actual structural selections and
`attempted_targets` counts attempted local-family regions. Detailed retained
rows keep those original-input selection/local scopes; legacy tau target rows
remain eager-only.
Initial IDs are never emitted as fresh next-frame IDs. Next-target rows require
actual `next_steering_ready` plus publication; unavailable means unavailable.

All newly operative work and providers are captured before conservative
admission. Rank/extraction/local-search and chart-kernel work narrow against
the chart ceiling. Whole checks, shared preparation, local emission,
composition, joint preparation/profile construction, expansion and full
assignment use their independent finite allowances narrowed by
`--max-node-site-work`. A low chart-work cap does not refill or replace a whole
publication allowance. The profile emitter records independent materialization
work without changing chart work; joint chart and expansion use independent
meters, with no materialization subtraction. Response work/copy subsets are not
additional costs.
Held input owners and overlapping private/provider limits are reserved
together. Successful paired outputs own their bytes and can outlive both inputs.

## Repeating a round

This script names both checkpoints, carries the previous best explicitly, and
retires its inputs after they are no longer needed:

```larch3
load(source, "family.pb");
grammar_price(source);
enrich_round(next, winner, source, 3907, 8, 3, 0);
save(next, "round1-family.pb");
save(winner, "round1-winner.pb");
drop(source);

grammar_price(next);
enrich_round(final, best, next, winner, 3908, 8, 3, 1);
save(final, "round2-family.pb");
save(best, "round2-winner.pb");
drop(next);
drop(winner);
validate(best);
objects;
```

For a small admitted input, run with `larch3 --script round.l3`. Workspace chart
and memory ceilings still govern both calls. Larger experiments should declare
them explicitly, for example:

```sh
larch3 --script round.l3 \
  --memory-bytes 536870912 --aggregate-bytes 17179869184 \
  --controller-bytes 536870912 --score-bytes 536870912 \
  --working-bytes 536870912 --output-bytes 536870912 \
  --chart-work 600000000000 --chart-combinations 1000000 \
  --chart-states 1000000 --chart-patterns 1000000
```

The example does not assert that both rounds complete or improve the score.
Inspect the first result before deciding whether to admit another round. In a
machine session these commands are ordinary request payloads; decode framed
data and inspect each `done` record as described in the transport guide. A
transport success or accepted checkpoint is not scientific completion.
Each invocation starts a separately budgeted round. Checkpoint graphs preserve
structure and a checked witness; they do not archive paid work or RNG state for
continuing an interrupted invocation.

## Finite admission after an ordinary producer

`merger_enrich` joins one ordinary sample/productive-SPR/merge producer with a
finite admission loop:

```larch3
merger_enrich(FAMILY, BEST, BUILDER, SEED, ROUNDS, TARGETS, OUTCOMES);
merger_enrich(FAMILY, BEST, BUILDER, INCUMBENT, SEED, ROUNDS, TARGETS, OUTCOMES);
```

`BUILDER` is the existing ordinary merger. `ROUNDS` caps native admission rounds,
with an upper limit of eight. The command uses one ordinary sample and one
ordinary outer iteration under the existing workspace optimizer caps. `SEED`
supplies ordinary sampling and native context seeds. C++ callers can configure
producer start/count/options independently through `workspace::merger_enrich`.
`FAMILY` and `BEST` are distinct unused names; `TARGETS` and `OUTCOMES` use the
same per-context bounds as `enrich_round`.
The producer must use the supported ordinary productive-endpoint policy;
legacy producer drift modes and chunk continuation are outside this handoff.

Pass the previous checked best explicitly when carrying one across calls. The
optional incumbent is checked against the merger's owned original reference
identity and current observations, then retained before sampling. Without it,
the carried incumbent comes from this invocation's captured producer checkpoints.
Only existing whole checkpoints are captured, with strict best replacements;
the handoff does not materialize a whole tree per proposal. All producer native
workers and borrowers drain before the snapshot/chart handoff.

For example, using a prior from the same original observations and reference:

```larch3
load(input, "family.pb");
load(previous, "previous-best.pb");
merger_begin(builder, input);
drop(input);
merger_enrich(next, best, builder, previous, 3907, 3, 8, 3);
save(next, "admitted-family.pb");
save(best, "admitted-best.pb");
merger_retire(builder);
validate(best);
```

The producer mutates the existing merger under its own finite policy. Its
committed prefix survives later producer, snapshot or handoff failure; inspect
effects before replaying a failed command. `published` alone grants the two
new named outputs. Their publication does not replace the builder's actual
producer prefix. After inspecting the admission result, use explicit
`merger_add` or a replacement builder to adopt the retained family for a later
ordinary loop. Keep the returned best independently and carry it explicitly.
The merger owns its original reference-ID provenance after `merger_begin` and
input retirement; this handoff restores it in its new outputs. This does not
change the metadata contract of every generic merger publication path.
Read `producer_completed`, `snapshot_available`, `handoff_attempted`, named
publication and admission completion separately. A producer endpoint or a clean
finite admission stop does not establish optimizer convergence.
Copied producer, keeper, admission and output observations are declared in
[`larch3_merger_enrichment.hpp`](../include/ogi_phylo/larch3_merger_enrichment.hpp).
Use an explicit coexistence plan such as the CLI limits above: producer
checkpoint capture, snapshot, admission candidates and final output limits all
participate in reservation. Small input size alone does not make their combined
provider limits fit an aggregate ceiling.

The native
[`run_admitted_native_enrichment`](../include/ogi_phylo/native_enrichment_admission.hpp)
handoff consumes an immutable complete Source grammar and a required carried
whole-tree incumbent from the ordinary sample/SPR/merge path. It rechecks the
incumbent's original observations and uses the same bounded round kernels.
Each trial starts from the last admitted family and retained global best.

Strict verified whole-score gain admits a family within the declared growth,
payload and work caps. Equal-score grammar growth spends a finite neutral
allowance. A complete no-gain candidate with no increase in node or edge count
stops on a size heuristic; equal sizes do not prove an unchanged grammar span.
Neutral admission applies to grammar
growth and leaves the context search's move-acceptance rules unchanged. Growth
caps are cumulative from the invocation's original Source, rather than reset
after each admitted round.
An incomplete postchart or steering refresh stops the invocation. A complete
sound union with a verified strict whole-score gain may still be retained within
the caps; this is an incomplete checkpoint, without an exact-span certificate
or fresh-steering authority. Neutral admission requires a completed round.
For the joined command, that Source is the post-producer snapshot. Producer
costs and mutations precede this admission scope and have separate policies.
Admission round, work and neutral counters belong to this invocation. Retaining
the merger prefix does not retain an interrupted handoff's continuation state;
a later invocation declares a fresh scope and budget.
The builtin neutral reserve is one. Valid policies require `max_rounds` in
1..8 and `max_neutral_rounds` in 0..`max_rounds`, including zero for a strict-only
allowance. `OUTCOMES=1` controls per-target retention and does not
disable this separate grammar-growth reserve.
`--enrich-neutral-rounds N` explicitly sets that allowance in 0..8, narrowed by
the invocation's `ROUNDS`; it does not change context move acceptance.

Native defaults allow three rounds, one neutral admission, at most 4096 added
nodes and 16,384 added edges, and 256 MiB of family table payload. The round
count is bounded by eight. Table payload excludes real genome/index allocation
and is separate from the graph/provider limits. Admission caps do not erase an
original Source checkpoint already above them; returning that family still
requires sufficient output-provider capacity. Candidate family and best-tree
providers default to 128 MiB each, with a 12 GiB aggregate policy ceiling;
reservation includes candidate pairs, applicable private roles and both final
output limits. Active feedback also reserves alternating checked-global
outputs and the maximum sequential checkpoint stage, including the still-live
first baseline session. Held producer/input/workspace ownership is separate.

Before starting a trial, the handoff reserves its full captured metered-work
bound against a finite cumulative allowance, then debits actual metered work
once. The default cumulative allowance is 100 trillion units. This count sums
chart work including emission, tension, planning, maps, context search,
primary/extra publication and retention. Whole validation/assignment, merge and
copy costs outside these round counters have separate finite graph/provider/Fitch
limits and reported times. Enabled global checkpoints have a separate meter
including full assignment/verification cells; admission's total meter includes
round and checkpoint work once.
It is not an end-to-end CPU-time bound. Failed, incomplete or unstarted work is
not silently retried under another allowance.

A refused grammar does not erase a better checked global tree. The returned
family and tree can therefore have different trial provenance. Inspect
`family_from_trial`, `best_from_trial`, `source_span_preserved` and
`best_member_verified`; an outside global tree does not acquire a family bound.
The report's `last_round` describes the last attempted candidate, including a
rejected one. Its next-target rows apply to the retained outputs only when
`retained_next_steering_ready` grants that authority.

Native success grants a finalized owned family plus a whole-verified best no
worse than the carried incumbent. `completed` describes a clean finite policy
stop, without an exhaustion or unrestricted-optimality claim. Later refusal or
cancellation can preserve a useful pair with incomplete status and an explicit
stop/deferred cause. Output publication and ordinary-owner adoption remain
separate facts; callers must inspect their handoff report before replacing a
producer's current family.

## Whole-source feedback during admission

`--enrich-global-feedback off|observe|steer` controls optional checkpoints in
native admitted enrichment and the ordinary `merger_enrich` interpreter/framed
machine-session handoff. The default is `off`. Direct `enrich_round` is unchanged,
including its eager bootstrap/reference control and retained RF path; this flag
adds no global checkpoint to that standalone command. No new grammar command
or retained controller is created.

Each checkpoint receives the actual ordinary Source-preserving candidate
union, including every original sample, rather than RF, a local extraction or
a projected profile. It runs ordinary structural price, a coherent
reference-UA chart and bounded actual frontier inspection. A completed chart
may emit one real Source parse, then freshly assign and independently verify
its whole TOTAL/actual UA and family membership. That checked tree can improve
the candidate best in both `observe` and `steer`, and a better whole tree
survives later grammar rejection with membership authority kept separate.

Observe and steer use the same checkpoint, cadence, count, work and memory
policy. Observe preserves subsequent proposal/admission controls. Steer may
narrow the declared selection/outcome ceilings, choose a deterministic next
seed and defer a cost-pressured neutral family after finite exploration.
Existing growth and ordinary neutral caps remain hard. When the original
counts allow them, pressure retains a carrier and an extra response; it does
not remove all coverage or silently raise a captured budget.

The caller controls are captured before producer/handoff admission:

| Option | Meaning |
|---|---|
| `--enrich-feedback-work N` | Total metered work per checkpoint; default two trillion. |
| `--enrich-feedback-owner-bytes N` | Independent global chart owner; default 2 GiB. |
| `--enrich-feedback-role-bytes N` | Each global query/scratch/working role; default 128 MiB. |
| `--enrich-feedback-checkpoints N` | Count allowance in 0..8; default two. Zero disables checkpoint operations. |
| `--enrich-feedback-every N` | Positive finite trial cadence; default one, with the first trial due. |
| `--enrich-feedback-total-work N` | Cumulative checkpoint overhead allowance; default four trillion. Zero disables it. |
| `--enrich-feedback-soft-work N` | Heuristic measured/predicted work pressure threshold; default 100 billion. |
| `--enrich-feedback-soft-peak-bytes N` | Heuristic private-provider pressure threshold; default 2 GiB. |

Checkpoint operations are disabled when mode is `off`, checkpoint count is
zero, or cumulative checkpoint work is zero, including in `observe`/`steer`.
Native capture then skips operative checkpoint narrowing and reservation:
no global attempt, checkpoint work or global owner is created. Captured unused
sub-limits may retain their requested/default values; they are neither active
whole-source allowances nor permission to exceed workspace bounds. The ordinary
producer, proposal and admission paths still use their own operative limits.

Observe/steer comparisons keep all these settings and existing `--chart-*`
ceilings equal. A declared plan can use global owner 2 GiB, role 128 MiB,
chart work two billion, one million states/combinations, two checkpoints every
round, work pressure one billion, peak pressure 1 GiB and ordinary neutral
allowance two. These are limits and heuristic thresholds, not a claim that
the actual Source fits or completes within them.

Global chart-owner and role limits are independent of local RF provider
limits. A 2 GiB global owner does not require raising every ordinary 128 MiB
role. The separate raw materialized-tree limit still narrows against workspace
working/output ceilings. Chart work, states, combinations, patterns and input
graph bounds narrow against corresponding workspace chart/global graph
ceilings. Full assignment/publication has independent finite workspace/Fitch
bounds. The response reports effective limits, including full assignment and
publication, rather than assuming requested values survived narrowing.

All held object inventory, producer/keeper/snapshot owners, candidate pairs,
checked-global outputs and overlapping private stages participate in hard
aggregate reservation. Sequential proposal/checkpoint stages use their native
maximum instead of blindly summing disjoint private stages. Provider charge
observations are not RSS. `caller_held_bytes_known=0` leaves whole-coexistence
cost unavailable; a partial known-provider sum is not a zero-cost claim.

Checkpoint WORK sums price, chart including ordinary emission, frontier
inspection, map proof and full assignment/verification cells once. Ordinary
emission uses the same remaining chart WORK, with an additional emission
ceiling; no allowance refills. Count, cadence and cumulative overhead are
separate limits. A cumulative work refusal closes checkpoint admission in
that invocation. A capped checkpoint may also trigger a conservative
`feedback_uninformative_skipped` scheduling choice when candidate counts and
checked best repeat. Equal counts do not prove an unchanged grammar span.

Availability stays scoped to the checkpoint's actual candidate generation:

| Row/field | Scope |
|---|---|
| `merger_enrich_policy` | Captured invocation controls and hard checkpoint limits, before later per-trial narrowing. |
| `merger_enrich_proposal` | Actual trial seed and applied `effective_selected/effective_outcomes`, proposal score before the global checkpoint, then the admission candidate result. |
| `merger_enrich_global` | Actual whole Source dimensions, chart value/LB, complete or censored cost, optional checked whole witness and provider/timing observations. |
| `merger_enrich_feedback` | Heuristic next-policy decision and uncertain estimates, separate from what a later trial actually applies. |
| `merger_enrich_global_budget` | A provider's limit/current/peak/copy charge. Output is always provider lifetime history. Owner/scratch/working/raw are provider lifetime history on retained routes, and invocation charges on cold reference/fallback routes. |

`cost_scope` follows the native operation receipt, not `censored` alone:

| Receipt | `cost_scope` |
|---|---|
| Valid complete requested checkpoint (`cost_complete=1`) | `complete_checkpoint` |
| Native operation attempted (`report_attempted=1`) but not complete | `censored_prefix` |
| No attempted native checkpoint receipt (`report_attempted=0`) | `unavailable` |

Admission can refuse a cumulative allowance before calling the checkpoint and
record `censored=1` with `report_attempted=0`; its scope remains `unavailable`.
An actual attempted partial checkpoint can report `censored_prefix`.
Scheduled/refused/censored metadata does not create a native receipt or a
measured zero cost.

Generation is an invocation-local immutable candidate tag, not a content hash,
persisted handle or ownership certificate. A global value or lower bound belongs
only to its reported Source generation; it is not transferred to the published
family or to unrestricted tree space. `current_candidate` and
`current_candidate_value_available` distinguish a fresh observation from an
older receipt. The published-family optimum remains unavailable unless a
separate contract grants it. RF optima retain their narrower scope.

`family_value_exact` can survive a later bounded publication refusal while
checkpoint `status` remains incomplete/censored and `whole_total_available`
is false. A capped prefix never becomes an exact nonwinner, final affordability
estimate or zero result. An exact nonwinner certifies no additional whole-chart
gain over that proposal in this candidate grammar. `proposal_gain` and
`additional_chart_gain` are separate checked quantities, with an availability
flag for the latter; neither is inferred from regional Q sums.

Measured complete costs can support a checked size-ratio estimate for the next
batch. The model repeats the last counted growth and marks the result
uncertain; it is neither a final-work bound nor a linear scaling claim.
`estimated_peak_basis=checkpoint_private_provider_high_water` identifies its
private-provider basis, not whole-coexistence memory or RSS. Censored costs may
cause pressure while the final estimate remains unknown. Stale observations
cannot become current facts. Estimate arithmetic overflow uses the explicit
`policy_fallback/policy_code` diagnostic and ordinary policy; it does not
manufacture a score, cost estimate or new allowance.

Native entry points and copied contracts are in
[`native_enrichment_feedback.hpp`](../include/ogi_phylo/native_enrichment_feedback.hpp)
and [`native_enrichment_admission.hpp`](../include/ogi_phylo/native_enrichment_admission.hpp).
Callers retain the earlier checked best independently. Checkpoint resource
refusal does not invalidate an already completed retained proposal; completion,
global value, checked whole output and later admission remain separate receipts.

## Checkpoint and completion fields

The main `enrich_round` row separates the following facts:

| Field | Meaning |
|---|---|
| `published` | Both named outputs own distinct private providers. Either input can subsequently retire. |
| `checkpoint_available` | The native call produced a finalized family and whole-verified global best no worse than its baseline or checked prior. |
| `round_complete` | Eager: the bounded round and fresh steering completed. Retained: the owned identity RF, exact joint solve and Source-preserving union completed; RF/join are vacuous for an empty selection. Optional local search/capture caps can coexist with this flag. Neither means exhaustive search. |
| `all_contexts_complete` | All requested context starts reached their declared full or sampled no-gain conditions rather than a cap. Inspect individual engine/stop fields. |
| `final_span_optimum_available` | Eager mode only: the completed final chart establishes an optimum for this current grammar span. Retained RF values use separate fields. |
| `final_family_witness_verified` | A materialized current-family witness passed whole verification. Optimum attainment also requires the exact-span flag and matching total. |
| `chart_gain_available` | Eager mode only: `additional_chart_gain` is established by an exact completed chart and checked attaining witness. Unavailable is not zero. |
| `next_steering_ready` | Fresh planning authorizes copied `enrich_next_target` rows in actual published output frames. Retained mode currently reports this unavailable; no initial IDs are reused. |
| `deferred_code`, `cancelled` | Local caps may coexist with retained bounded completion. A later-stage refusal or cancellation can preserve a checkpoint with incomplete round/steering flags; inspect each receipt separately. |

`best_global_total` and `best_global_actual_ua` describe the retained whole tree.
In eager mode, `best_individual_total` includes the baseline, checked prior and checked context
arrivals. Additional chart gain compares that best individual with the verified
exact chart witness; overlapping context improvements are not added together.
`enrich_target` rows retain engine, stop, starts, completion, work and publication
costs, so a sampled null or capped descent does not become a full-neighborhood
claim. No result supplies an unrestricted-tree optimum.
Retained mode uses its own regional rows. Its `all_contexts_complete` and
deferred/capture diagnostics preserve local exhaustion even when
`round_complete=1` establishes the completed owned RF/joint/union workflow.
A completed empty selection needs no RF/joint solve; its RF value remains
unavailable rather than becoming an optimum claim.

If a union becomes unusable, `source_family_fallback=1` identifies a copied
unchanged source family. Its global best can lie outside that family. A historical
`incumbent_union_added=1` does not restore membership after fallback. No
current-family bound may be attached to that outside tree.

The existing normal merger cannot represent an edge whose adjacent unary
nodes canonicalize to the same clade and character-state identity. It refuses
that input. The round preserves the literal source through its fallback and
keeps the checked global tree separately; it does not contract unary nodes to
obtain a completed union. A finalized ordinary input can therefore yield a
useful incomplete checkpoint under this existing merger limit.
This direct unary self-canonicalization refusal records
`deferred_error.code == errc::unsupported`; work and memory refusals retain their
own causes. The round preserves the first underlying deferred error.

Successful snapshots preserve the source reference identifier in owned output
storage before witness verification. Reference and leaf checks remain strict.

Publication is paired: preflight/staging failure publishes neither output and
leaves existing objects intact. A later response-output failure can occur after
successful publication. Inspect committed effects rather than replaying the
command blindly; machine-session requests do not roll back prior commands.

## Structural price before pattern preparation

`grammar_price(SOURCE)` runs a descriptor-free `O(nodes + edges)` structural
walk with bounded scratch. It reads node,
edge, group and topological metadata, without reading leaf/site observations,
preparing patterns, building a seed, running a chart or materializing a tree.
It checks structural ranges, reciprocal adjacency, ordering and reachability;
the caller still supplies ordinary source/observation validity. The probe does
not reprove disjoint leaf sets, reference/genome consistency or score semantics.

The `grammar_price` row reports source/group counts, work and scratch, plus
capped direct combinations and raw AND/OR derivation multiplicity:

```text
direct(node) = product over child groups of the group's edge count
D(leaf)     = 1
D(node)     = product over child groups of sum over their edges D(child)
```

Empty leaf products are one; UA and leaves participate in the counts. These
are derivations of this source grammar, not distinct topologies or forecasts of
future chart frontiers. Sharing and profile deduplication can reduce actual
chart work considerably. No score lower bound or whole-chart peak follows from
them. `frontier_width_prediction_available`, `whole_peak_prediction_available`
and `score_bound_available` remain false.

The builtin uses the native defaults of one million nodes, four million edges,
100 million structural work units and a multiplicity cap of one million,
narrowed by workspace node/edge and chart-work ceilings. A capped count means
the true count exceeds the cap; equality at the cap remains exact. Inspect each
`*_capped` flag. The two sums, root count and capped-node counts have separate
fields; a capped root is not a claim that the future frontier has that width.

Sparse `grammar_price_histogram` rows use log2 buckets: bucket `b` covers
`[2^b, 2^(b+1)-1]`. Group alternatives include every source child group;
direct-combination buckets include only uncapped node products. Capped direct
nodes are counted separately. Up to sixteen copied `grammar_price_heavy` rows
rank capped direct products first, then product, child-group count and outgoing
count descending, with runtime node ID as the final ascending tie break.
`alternative_edges` counts excess edges, `sum(group width - 1)`, rather than all
edges in groups containing alternatives.

All probe scratch retires before return. Its direct allocation charge and the
query provider's peak are measurements of this probe, not whole-chart or RSS
predictions. Source-provider measurements can include other objects sharing
that provider. Partial counts after work, memory, source or cancellation refusal
are diagnostics, without completed-count authority. Only accepted and completed
probes authorize consuming their histograms or heavy rows.

## Closed Source-rooted chart parts

The part commands select stored Source clades and extract their complete closed
descendant DAGs for bounded local chart calibration:

```larch3
chart_part_plan(SOURCE, MIN_LEAVES, MAX_LEAVES, PARTS);
chart_part_extract(PART, SOURCE, ROOT);
chart_part_summary(PART, SESSION);
```

Planning excludes UA, leaves and all-taxa roots. It ranks capped raw derivation
multiplicity, excess alternative edges, direct combinations and leaf count,
with the Source runtime ID as the final tie break. It keeps at most eight
choices. The native selection defaults are 128..2048 leaves and four parts;
the command supplies its positive finite leaf band and a count in 1..8.
Selected roots can have equal taxon sets, overlap or nest. Stored-clade selection
does not establish natural
or original construction provenance; that remains a caller property. The
ranking is a cost-steering heuristic, without a yield or disjointness claim.

Use a `ROOT` from the plan for the same immutable Source generation. Extraction
retains every descendant alternative and each shared descendant once, preserving
the selected leaf observations and full reference identity/coordinates. It
adds a fresh ordinary reference-UA edge that reconstructs the selected root's
absolute Source genome. The part owns its copied bytes and genomes. Native
callers can request output-owned node/edge maps to exact runtime Source IDs;
the synthetic UA and its attachment use the `UINT64_MAX` sentinel.
The workspace publishes one fresh unused part name with an independent output
provider; its source may then retire. Its copied report distinguishes the
Source root/generation and output local root, without retaining map-array or
Source borrows. Full maps are optional native outputs.

The resulting objective is **local reference-UA parsimony**. It does not retain
the original exterior's conditional response. A local chart minimum or winner
therefore supplies neither a whole-context score/gain nor a transferable
whole-Source or unrestricted lower bound. The part's leaf set is a subset of
the original dataset; a checked local tree is not an attaining whole-dataset
witness or a graft certificate.

After extracting a chosen part, reuse the existing captured chart session:

```larch3
chart_begin(local_chart, part);
chart_advance(local_chart, 1000000);
chart_part_summary(part, local_chart);
```

Inspect actual chart completion, witness availability and the captured output
allowance before requesting `chart_finish(local_winner, local_chart)`. Further
`chart_advance` calls spend
the same captured cumulative allowance. `chart_part_summary` only inspects the
existing chart and requires its exact part object/generation; it performs no
hidden seed, relaxation, frontier or materialization work. End the chart before
retiring its pinned part or beginning the next part's chart: the workspace
retains one native chart session. A checked `local_winner` has independent
ownership.

Summary completion means the inspection walk completed. It does not mean the
chart completed. Likewise, `all_nonua_frontiers_complete` excludes the UA
closure; read the chart's own completion/optimality fields for an exact local
value. Positive observed widths use floor-log2 histogram buckets;
unstarted and started-zero-width nodes remain separate. Leaves participate and
UA is excluded. Up to eight heavy local nodes rank observed width descending,
then local runtime ID ascending. Partial widths are observed prefixes. Retained
chart work, profiles, backpointers and owner peaks remain separate measurements;
neither width totals nor raw derivation counts predict future frontiers or
whole-chart memory peaks.

The native extraction defaults cap the Source at one million nodes/four million
edges and the part at 100,000 nodes, 400,000 edges and 2048 leaves. The command
uses a smaller requested part cap of 8192 nodes and 32,768 edges, retaining the
2048-leaf ceiling. Traversal work defaults to 100 million units. The workspace
narrows the effective graph, leaf and work limits against its captured policy.
Selection and extraction use `score_bytes` for their query provider; extraction
also reserves `output_bytes`. Summary observes the existing chart without new
storage. Semantic validation is separately timed and
graph/provider capped, outside traversal `work`. Incomplete plans, extraction
refusals and partial summaries retain explicit stop/completion fields. Failed
native extraction leaves any partial graph destroy-only and clears optional
maps; only a completed owned extraction authorizes a part workload.

The native contracts are in
[`native_chart_part.hpp`](../include/ogi_phylo/native_chart_part.hpp), with
copied workspace reports in
[`larch3_native_chart_part.hpp`](../include/ogi_phylo/larch3_native_chart_part.hpp).
These reference-local commands remain cost-calibration controls. The coupled
operation below supplies a separate fixed-exterior objective; automatic
re-carving remains outside the part controls' contract.

## Exterior-coupled regional chart

```larch3
chart_context(OUT, SOURCE, WITNESS, ROOT);
chart_context(OUT, SOURCE, WITNESS, ROOT, ENRICH);
chart_context(OUT, SOURCE, WITNESS, ROOT, ENRICH, VARIANTS);
```

`ROOT` is a proper stored root's runtime ID in the current `SOURCE` generation.
The joined operation freshly assigns the complete whole `WITNESS` and
independently verifies it against the Source observations. Its baseline TOTAL
and actual UA come from that checked assignment, rather than incoming labels
or stored scores. This temporary uses the already reserved RAW role and retires
before local materialization. Matching, boundary preparation and search retain
the original input runtime IDs. The selected Source clade is matched by exact
named leaves and observations. Its carrier is the deepest matching witness node
(LCA); unary ancestors with that same leaf set remain in the unchanged exterior.
Witness runtime IDs, extracted-part IDs and protobuf payload IDs cannot replace
the Source root argument.
`ENRICH` is an optional 0/1 control, default 1; `VARIANTS` is optional after it,
in 1..16 with default 8. They accept ordinary checked integer expressions and
invalid values refuse before native work. For example, `ENRICH=0, VARIANTS=1`
keeps the witness-part/selected-Source union while disabling context restarts
and additional same-clade Source variants.

The operation locally unions bounded same-clade Source root variants, the
witness part and optionally bounded context-restart topologies. The selected
Source root comes first, followed by matching variants in runtime order. This
is an explicitly edited graft family. It can exceed the original whole Source
span even though each Source part came from that grammar.
`variants_truncated` records omitted variants; exact closure still covers only
the retained edited family. The response tags this objective as
`objective=fixed_exterior_graft`, with
`bound_scope=frozen_exterior_graft_family`.

The chart replaces the artificial reference-UA attachment objective with the
exact outside response for that fixed whole exterior and attachment:

```text
O_i(s) = c_i + [s is not in outside_mask_i]
outside_constant = sum_i c_i
```

Every original reference column contributes once, including locally invariant
columns. Identical inside patterns can have different outside masks; their
multiplicities remain represented. The outside constant is included once.
Exterior topology and the attachment stay fixed, while fresh whole Fitch
assignment may change ancestral character labels.

A complete coupled chart establishes an optimum only for this frozen-exterior,
retained local graft family. It supplies no original whole-Source or unrestricted
bound. A Source-CG local parse preserves the chosen grammar topology/labels for
embedding checks; its stored local labels, reference-local score and the chart's
numeric coupled value do not alone establish a whole-tree witness. Charted-graft
publication freshly assigns and independently verifies the complete whole tree,
preserving original observations/reference and checking TOTAL including actual
UA against the expected coupled objective.

For a whole witness over the same original observations/reference, begin with:

```larch3
load(source, "family.pb");
load(baseline, "witness.pb");
chart_part_plan(source, 128, 2048, 4);
```

Choose a plan root for that same Source generation whose clade is displayed by
the witness. Replace `ROOT` in the next fragment with its numeric runtime ID:

```larch3
chart_context(candidate, source, baseline, ROOT);
validate(candidate);
save(candidate, "context-candidate.pb");
```

The command checks the exact clade match and refuses a root not displayed by
the witness. Separate machine-session requests can probe roots independently
without appending later probes to a failed submission's suffix.

Keep `baseline` while inspecting the result. A successful `OUT` is a verified
charted graft, a preserved context-search checkpoint or a freshly verified
witness fallback after a cap. A charted graft or context checkpoint may be
worse than the checked baseline; the witness fallback retains that baseline's
score. Compare the published output's whole TOTAL/actual UA and `improved`
status before choosing it as the next incumbent. The original witness remains
the caller's separate checkpoint.

Ordinary whole-grammar adoption is explicit:

```larch3
merger_begin(builder, source);
merger_add(builder, candidate);
```

This union is a further declared family edit. It needs its own price/admission,
snapshot and fresh whole-Source bounds; a coupled graft-family certificate does
not certify that union. Keep finite neutral exploration deliberate when a
verified equal-score alternative is retained for possible later recombination.

Read native and workspace authority separately. Workspace `published` grants
the independently owned whole output. Native `producer` distinguishes
`charted_graft`, `context_checkpoint` and `witness_checkpoint`; `materialized`
alone describes a local parse. `whole_verified`,
`graft_family_optimum_available`, `completed` and `improved` are separate facts.
An exact graft-family value can survive resource-limited emission or graft
failure without a whole attaining output. The response's
`whole_total_available` refers to an actual owned published whole tree;
exact-value flags alone do not attest a fallback's score or its attainment of
that value. Completion includes the declared enrichment and exact chart work,
without an exhaustive-search or unrestricted-optimum claim. An incomplete
chart can still leave a usable whole checkpoint. Deferred or sink errors do
not turn a partial number into a verified tree, and sink success does not
establish original Source membership.

The native policy defaults to at most eight same-clade Source variants, with a
hard capacity of sixteen. Optional enrichment is enabled with two billion local
work units, one million trials and three outcomes; explicit native policies
can disable it. These are finite declared controls, not a promise of a strict
improvement. Native reservation includes thirteen private role limits, the local
merger, enabled retention and the output limit; held input ownership is charged
separately. Defaults are 128 MiB per role, 512 MiB for local merge and an 8 GiB
aggregate policy ceiling.

The command narrows phase work and graph policies against captured workspace
limits. Its private role size follows controller/score/working capacity; part
caps request 8192 nodes and 32,768 edges including the synthetic UA/attachment,
with leaves bounded by `max_search_leaves`. `--chart-work` supplies separate
ceilings for each extraction attempt, matching, boundary preparation, optional
enrichment/publication, whole graft publication and the chart itself. Bounded
Source variants and context inputs can require multiple extraction attempts;
`extraction_work` sums their work. Low work can refuse before chart
initialization.
`--chart-states` and `--chart-combinations` apply only to the chart.
After outside/witness-part preparation, chart or emission caps may select a
witness/context fallback. The selected charted graft or fallback uses one
finite `graft_work` publication allowance and one output provider. A publication
refusal starts no second fallback attempt and refills no work budget. A small
`graft_work` cap or output refusal can therefore leave no whole output even
when an exact graft-family value is available.
The joined command has no paused continuation owner; a later invocation starts
a separately declared operation.
`chart_context` requires exactly one output allowance; `--chart-outputs 0`
refuses this publication path before native work. Existing retained
`chart_begin`/`chart_advance` controls remain reference-only.

Native callers can use the coupled `dag_fitch_chart::initialize` overload for
score-only work. Its boundary view is consumed into private chart storage and
must have established whole-witness/carrier provenance. Objective and boundary
extent tags can appear on refused or partial preparation; only readiness and
the relevant bound flags grant numerical authority. Ordinary tension's
reference-objective pattern-basis check rejects a fixed-exterior chart.
The retained chart still borrows its Source and observation graphs until
reset/destruction. The reusable outside preparer separately pins its whole
witness and providers until reset, including for verified graft publication.

The public contracts are
[`native_context_chart.hpp`](../include/ogi_phylo/native_context_chart.hpp),
[`native_context_boundary.hpp`](../include/ogi_phylo/native_context_boundary.hpp)
and [`dag_fitch_chart_boundary.hpp`](../include/ogi_phylo/dag_fitch_chart_boundary.hpp),
with copied workspace observations in
[`larch3_native_chart_context.hpp`](../include/ogi_phylo/larch3_native_chart_context.hpp).
The optional native sink receives a synchronous read-only whole-checkpoint
lease; a normal merger may consume it before return. It cannot retain the
lease or mutate invocation providers. All inputs/providers remain pinned for
the joined calls, while a published output owns its storage independently.

## Frozen-witness regional portfolio

```larch3
chart_portfolio(BEST, SOURCE, WITNESS, "ROOTS", SEED, MODE);
chart_portfolio(BEST, SOURCE, WITNESS, "ROOTS", SEED, MODE, STARTS);
chart_portfolio(BEST, SOURCE, WITNESS, "ROOTS", SEED, MODE, STARTS, VARIANTS);
```

`ROOTS` is a quoted comma-separated list of one to eight decimal Source-runtime
root IDs from the same current `SOURCE` generation. Whitespace around IDs is
allowed. Each root must satisfy the proper-clade and exact witness-match
requirements of `chart_context`. Root order, repeats, nesting and overlap
remain explicit; the portfolio is not a disjointness claim. The remaining
controls accept ordinary checked integer expressions. `SEED` controls
reproducible sampling and search.

| Control | Meaning |
|---|---|
| `MODE=0` | Chart the selected local families without context restarts. |
| `MODE=1` | Use the witness identity start followed by random binary starts. |
| `MODE=2` | Use identity, admitted near-optimal local seeds and remaining random starts. |
| `STARTS` | Total starts per region, including identity and warm starts; default 8, valid 1..8. |
| `VARIANTS` | Retained same-clade Source variants per region; default 8, valid 1..16. |

Every region uses the **same original frozen `WITNESS`**, its observations and
its carrier-specific outside response. A winner from an earlier region does
not rebase a later region. `BEST` owns the minimum of the freshly assigned and
independently verified baseline and all verified regional arrivals; earlier
ties win. Retain the original baseline while inspecting receipts. A later cap,
refusal or cancellation preserves an already available checked best, while
completion and regional errors remain separate. A successful baseline-only
result can therefore be incomplete; a false return grants no output authority.
`--chart-outputs 0` refuses before native work: the command publishes one `BEST`.

Warm mode draws a bounded pool of local minimum-record trees, fairly
distributed across retained Source variants, with seeded repeated tie draws
when there are fewer variants than pool slots. The native pool defaults to
eight candidates and accepts a policy limit of 1..16. Each candidate is matched
by exact reference, named leaves and absolute genomes, then repriced under the
region's exact frozen exterior. Its stored local labels or reference-local
score supply no whole-score authority.

Exact rooted duplicates, including identity, are omitted before restart
admission. Candidates are ranked by exact coupled whole objective and input
order. At most `min(3, STARTS-1)` candidates within regret 8 of the best score
among identity and all scored candidates become warm starts. Identity remains
restart zero; random starts fill the remaining total. Rejected or duplicate
seeds consume work but no restart slots. This deduplication does not suppress
later search proposals. A failed warm-sampling prepass leaves the portfolio
incomplete even if the random-filled starts finish; its error remains visible.
Malformed or incompatible seed graphs refuse that region.

Shared preparation freshly assigns and verifies the whole witness once. An
immutable observation/name/ancestry owner uses a sorted exact name join, and
one bounded outside batch shares whole-pattern DP across the matched carriers.
Region reports mark `witness_check_reused` and
`boundary_preparation_reused`: their copied assignment, verification and
boundary metrics are receipts for shared work, not new regional timings.
`boundary_new_work=0` identifies a reused regional boundary receipt. Count the
batch's `shared_dp_work` once. A preparation owner by itself is not a whole
verification receipt. Historical regional receipts do not establish ownership
of the final `BEST`; read its publication fields separately.

The native `shared_work_limit` defaults to 20 billion units and separately
caps shared witness preparation and the single outside batch. Their summed
`shared_work` can exceed this scalar; it is not an aggregate invocation cap.
The workspace narrows this shared limit against `--max-node-site-work`.
Regional chart, matching, per-extraction-attempt and search allowances retain
their captured `--chart-work` ceilings. In `chart_portfolio`, the independent
`enrichment.max_publication_work`, `enrichment.outcomes.max_publication_work`
(one aggregate cap across all extras in that region, with no per-extra refill)
and `graft_work` allowances narrow against
`--max-node-site-work`, rather than the local chart cap. Each remains positive
and finite. This leaves legacy
`chart_context` caps and the single-publication semantics unchanged. The shared
allowance does not refill another phase's budget. `metered_work` is a saturating
sum of reported shared and
regional numerical work, with an explicit saturation flag. Graph validation,
allocation, minimum-record sampling and full-Fitch work retain their separate
finite graph, provider and site-admission limits; this sum is not total CPU
work or an aggregate hard work ceiling.

Reservation charges the shared witness owner, prepared boundaries, one active
region, retained best and current candidate together. Native defaults allow
128 MiB for the shared owner, 128 MiB for boundaries, 256 MiB for retained best
and a 16 GiB aggregate ceiling, subject to captured workspace limits. Shared
preparation and all regional scratch retire before return; no prepared handle
or borrowed Source view escapes. Native callers keep original graphs and
providers immutable and alive through every borrowing owner and call, with
fresh output providers distinct from inputs and preparation providers.

For example, inspect a generic family and its checked whole witness first:

```larch3
load(source, "family.pb");
load(baseline, "witness.pb");
chart_part_plan(source, 32, 96, 8);
```

Copy chosen proper-root IDs from that same Source generation into the quoted
list. If the selected rows report roots 12 and 27, the next submission is:

```larch3
chart_portfolio(best, source, baseline, "12,27", 17, 2, 8, 8);
validate(best);
save(best, "best.pb");
```

These are ordinary commands in scripts, the REPL and framed machine sessions.
Normal adoption remains explicit, for example `merger_add(builder, best)` on
an existing compatible merger. There is no implicit union or new incumbent
steering within the portfolio. Each regional exact value retains its own
fixed-exterior graft-family scope: do not add overlapping gains, treat one
regional optimum as a joint optimum, or transfer its bound to the original
whole Source or unrestricted tree space.

The native entry point and copied reports are in
[`native_context_chart.hpp`](../include/ogi_phylo/native_context_chart.hpp) and
[`larch3_native_chart_portfolio.hpp`](../include/ogi_phylo/larch3_native_chart_portfolio.hpp).
Reusable immutable preparation is defined in
[`native_context_witness.hpp`](../include/ogi_phylo/native_context_witness.hpp),
with boundary batching in
[`native_context_boundary.hpp`](../include/ogi_phylo/native_context_boundary.hpp)
and warm-start admission in
[`native_context_search.hpp`](../include/ogi_phylo/native_context_search.hpp).
The existing single-region and reference-local chart controls remain supported.

## Retained local families and explicit joint charting

```larch3
chart_enrich(FAMILY, SOURCE, WITNESS, "ROOTS", SEED, MODE);
chart_enrich(FAMILY, SOURCE, WITNESS, "ROOTS", SEED, MODE, STARTS);
chart_enrich(FAMILY, SOURCE, WITNESS, "ROOTS", SEED, MODE, STARTS, VARIANTS);
```

`chart_enrich` publishes **one owned ordinary whole fixed-scaffold grammar**.
It retains bounded local alternatives without constructing and whole-verifying
a whole tree for each outcome. It performs no chart solve and returns no
selected whole tree, family optimum, TOTAL or actual-UA receipt. `FAMILY` is a
fresh ordinary merged-result name, usable by existing sampling, merging and
chart commands after publication. It needs one output allowance;
`--chart-outputs 0` refuses this publication path before native work.
The main response identifies `output_kind=ordinary_fixed_scaffold_family` and
`scope=fixed_witness_scaffold_grammar`.

`ROOTS` uses the quoted one-to-eight Source-runtime-ID format above. Every
requested clade must match the original frozen whole witness exactly and map
to a distinct proper inner carrier, containing at least two but fewer than all
whole-witness leaves. The carriers must be pairwise disjoint. Duplicate,
nested or overlapping requests refuse the entire operation; no hidden subset
is selected and no target is enlarged to an ancestor. The witness stays frozen
through all local searches and composition.

| Control | Meaning for `chart_enrich` |
|---|---|
| `MODE=0` | Retain Source variants and the mandatory witness part only; perform no local search or chart. |
| `MODE=1` | Add identity and random local search outcomes. |
| `MODE=2` | Add identity, admitted warm starts and random local search outcomes. |
| `STARTS` | Total starts per searched region, default 8, valid 1..8. |
| `VARIANTS` | Retained same-clade Source variants, default 8, valid 1..16. |

Each local family normal-unions its mandatory witness identity part, retained
Source variants and available selected local arrivals. Strict search and warm
admission retain the portfolio's semantics. Optional neutral capture adds
eligible proposals whose exact Q equals that restart's own current Q and is
within the declared regret of the best Q so far. Capture defaults to at most
32 candidate attempts, one million work units and regret 8; existing outcome
count, byte, work and final-regret checks also apply. This captures alternatives
without accepting neutral trajectory moves or removing a proposal's later
eligibility. A dedicated capture-quota refusal stops further optional capture
while preserving strict search, the primary local best and previously retained
rows. An overall outcome-retention-store resource refusal releases its optional
bank while preserving strict search and the primary local best. Invalid topology
or a score contradiction refuses local delivery.

The local sink receives one synchronous immutable batch: primary first, then
selected extras. Local node IDs carry no Source identity; terminals retain
original whole-witness leaf IDs. Leases expire when the sink returns. A native
consumer can copy topology into separately budgeted immutable storage or emit
and normal-union local graphs before returning. It cannot retain the lease,
mutate invocation providers or publish a whole-score claim from it.

Composition splices every local root alternative into its fixed carrier slot
in the witness scaffold. It preserves the unchanged unary/n-ary exterior,
original reference, terminal names and absolute observations, with no Cartesian
enumeration of joint trees. Internal labels are normalized to reference states;
terminal edges encode absolute observations. These stored labels, mutation
record counts and ordinary sample-record scores are **not Fitch scores**.
Response fields `family_mutation_records` and `family_allele_records` are
literal normalized record counts.

Read the resulting authorities separately:

| Receipt | Scope |
|---|---|
| `family_available` | Both native `family_published` and workspace `published` hold: a complete independently owned ordinary grammar is available. |
| `contains_checked_witness` | The checked witness topology and original terminal observations occur in its topology span; its old labeled internal parse need not survive normalization. |
| Checked baseline TOTAL/UA | The original whole witness was freshly assigned and independently verified once; this is baseline authority only. |
| `local_q_available[i]`, `local_q[i]` | An actually delivered historical single-carrier endpoint was evaluated under that carrier's frozen exterior. No whole UA is available, and this is neither a local-family optimum nor a joint parse. |
| `completed` | The declared joined work completed; a valid capped local search can still publish a sound grammar with this false. |

Local Q includes the frozen exterior mathematically, but supplies no canonical
whole-tree assignment/verification receipt. Regional Q values are nonadditive.
The output's `whole_score_available`, `whole_verified`, `source_bound_available`
and `original_source_membership_available` remain false. The edited grammar is
not a labeled parse or bound of the original `SOURCE`. `local_families`,
`local_outcomes` and `neutral_outcomes` count retained families/outcomes, not
the number of complete parses or an enumerated Cartesian product.
`chart_enrich_region` rows carry the historical local endpoint receipts.
The main row has no whole `total` or `best_total`; whole-publication counts and
`family_optimum_available` remain zero/unavailable.

Local-family storage defaults to 512 MiB across all retained families at once.
`local_emission_work` defaults to 100 million cumulative units across every
local emission, without a per-outcome refill. Composition has separate finite
node, edge and cumulative work caps; native defaults are one million nodes,
four million edges and one billion work units. Shared preparation, local search,
retention, emission, composition and final output retain separate finite
allowances and cost fields. Admission includes all simultaneously held local
families, shared preparation, active search/scratch and output overlap.
The workspace narrows local search, capture and extraction work against
`--chart-work`; local emission and composition each narrow independently
against `--max-node-site-work`. There is no embedded chart on this path.

Every requested family must actually contain its witness identity and remain
owned and sound. A valid search cap may leave useful grammar output; structural,
extraction, merge, missing-family or composition failure publishes no partial
or subset artifact. Failed output is destroy-only. After success the whole
grammar owns its bytes and genomes and survives retirement of every input and
preparation owner. Native callers keep those providers immutable and alive
through composition, using fresh output and separate query providers. External
whole-checkpoint sinks are unsupported on this path.

Select and verify a joint whole witness explicitly with
[`chart_free`](NATIVE-DAG-CHART.md). For example, after selecting two disjoint
roots reported as 12 and 27 in the current Source generation:

```larch3
chart_enrich(family, source, baseline, "12,27", 17, 2, 8, 8);
validate(family);
save(family, "enriched-family.pb");
chart_free(winner, family);
save(winner, "winner.pb");
```

The joint chart chooses among the grammar's coherent combinations, then freshly
assigns and independently verifies a selected whole output when its separate
finite policy permits. Its exact value, materialized parse and published whole
witness remain separate results. A large full chart may refuse while the
previously published grammar remains useful for later sampling, merging or a
separately bounded chart. Keep the checked baseline independently available.
These commands use normal script, REPL and framed-session dispatch.

The native joined contract is
[`native_context_chart.hpp`](../include/ogi_phylo/native_context_chart.hpp),
with copied workspace reports in
[`larch3_native_chart_enrich.hpp`](../include/ogi_phylo/larch3_native_chart_enrich.hpp).
Local leases/capture are defined in
[`native_context_local.hpp`](../include/ogi_phylo/native_context_local.hpp),
local emission and deferred single-choice whole publication in
[`native_context_boundary.hpp`](../include/ogi_phylo/native_context_boundary.hpp),
and fixed-scaffold composition in
[`native_context_compose.hpp`](../include/ogi_phylo/native_context_compose.hpp).
Existing eager whole-output context and portfolio calls retain their contracts.

## Active preparation and bounded joint selection

```larch3
chart_join(BEST, FAMILY, WITNESS, "WITNESS_CARRIERS");
```

`chart_join` explicitly solves a retained whole fixed-scaffold `FAMILY` using
the original whole `WITNESS`. Its quoted list contains one to eight **original
witness runtime carrier IDs**, available as `witness_root` in
`chart_enrich_region` rows. Source roots, FAMILY runtime IDs and protobuf
payload IDs cannot replace them. Carriers must be proper inner nodes with
pairwise disjoint leaf sets; duplicates, ancestors and overlaps refuse the
entire request. There is no automatic ancestor substitution, numeric-control
suffix, retained controller or hidden full-chart fallback.

The call checks exact original reference and named-leaf observations, incoming
carrier attachments and the complete fixed scaffold outside those attachments,
including literal unary/n-ary paths. Artifact origin IDs are not proof. Every
alternative inside an admitted carrier remains available. Shape, reference or
observation contradictions are semantic failures rather than useful checkpoint
successes. `chart_enrich` retains its grammar-only contract, and `chart_free`
remains the ordinary full-chart control.

The retained-family producer now defaults to invocation-private active outside
preparation: carrier-variable original classes plus exact inactive constants.
It preserves original class weights and obtains its checked baseline through
fresh whole assignment and independent verification. Native `full_reference`
preparation remains a matched all-column control. The diagnostic
`--enrich-outside-preparation active|full` selects these paths for `chart_enrich`
only, defaulting to `active`; `chart_join` and legacy calls are unchanged.
Neither path accepts a caller-supplied verification flag or score.
`chart_enrich` mode zero skips unused outside DP under either flag.
Active/inactive statistics distinguish classification from actually performed
pattern DP.

A projected boundary remains valid for its fixed-leaf local searches, local
encoding and verified graft publication, while omitting inactive-column
four-state responses. `response_available()` is false for that private
projected representation: it cannot be passed off as the full raw outside-mask
view. Public `initialize`/`initialize_batch` retain their full-response contract.

For joint selection, maximal fixed off-port subtrees become private typed
minimum/mask terminals on **real FAMILY nodes**. Unit child edges, connectors
and the ordinary UA remain exact. The kernel keeps the root-reachable active
subsequence and all admitted child-group alternatives; it creates no synthetic
taxon, fake observation graph or contracted export. A materialized choice
expands hidden fixed subtrees through their literal real FAMILY edges.

Typed profile descriptors use original one-based representative sites,
original reference states and positive original-column weights. Masks are
pattern-major four-state masks. The fixed offset contains inactive-column cost
and weighted active fixed-terminal minima once. Direct diagnostics retain
`original_classes`, `active_classes` and `active_columns`.
`active_baseline_cost` is the weighted whole-witness identity cost on active
columns; `inactive_cost` is the checked baseline minus that cost. When
`reduced_family_value_available` grants the direct reduced-value receipt:

```text
lifted_family_value = reduced_family_value + fixed_offset
```

Chart root values already include this offset; do not add it again. Proper-node
inside values exclude it. Zero active patterns still define a constant-offset
model. `closure_gap` is a root-response diagnostic, never the expanded whole
tree's actual UA. The profile model is not an ordinary whole-observation or
tension basis.

The main response is scoped as `fixed_scaffold_whole_family`. Read its value
and output facts independently:

| Receipt | Meaning |
|---|---|
| Checked baseline TOTAL/actual UA | Fresh full assignment and independent verification of the original witness. |
| `requested_carriers`, `carriers_validated` | Counts of requested and validated original-witness carriers; a successful two-carrier validation reports two. `scaffold_verified` is the separate Boolean flag. |
| `family_value_available`, `family_value_exact` | Available/exact numerical value for this admitted whole FAMILY, including the offset once. |
| `exact_nonwinner` | A completed exact FAMILY value is at least the checked baseline; a cap alone never establishes this. |
| `producer=baseline`, `baseline_kept` | The owned checked baseline was retained on a resource cap or nonwinner; it wins ties. |
| `producer=chart`, `whole_total_available`, `whole_verified` | A selected whole output was expanded, freshly assigned and independently verified; inspect `published` and membership separately. |
| `output_family_member_verified` | Membership is established for that published whole output. |

A retained baseline need not belong to FAMILY or attain its optimum. Do not use
it as a FAMILY upper bound unless `baseline_family_membership_available`
explicitly establishes membership. Family value/bound availability does not
grant whole-tree ownership. A strict family winner must expand through the real
FAMILY, preserve the full original reference/observations and pass whole
assignment plus independent verification at the lifted value before it grants
a whole receipt. Regional Q values are not added to derive this joint score.
All certified values and bounds belong to this FAMILY, not the earlier Source
or unrestricted tree space.

Preparation, chart work and expansion/publication use independent positive
finite allowances. `--chart-work`, `--chart-states` and
`--chart-combinations` cap only the chart kernel. Preparation and full
expansion/assignment/publication narrow separately against
`--max-node-site-work`; one allowance does not refill another. Native defaults
admit at most 32,768 active nodes and 16,384 terminals, with preparation work
20 billion and expansion work 600 billion. Conservative reservation charges
sixteen private role limits, two retained whole checkpoints and final output
simultaneously; inputs remain separately held. Defaults are 128 MiB per role,
256 MiB per retained checkpoint and an 8 GiB aggregate ceiling, narrowed by
captured workspace limits. One owned output allowance is required.

A resource cap can leave a published checked baseline with `completed=false`;
an exact value can also remain available without an attaining whole output.
Semantic contradictions refuse output authority. Failed output is destroy-only.
All input graphs/providers remain immutable and alive through the call; the
published tree owns its storage after inputs and private preparation retire.

For example, if the preceding enrichment reports original-witness carriers 41
and 93, submit the joint selection with those IDs, rather than its Source roots:

```larch3
chart_join(best, family, baseline, "41,93");
validate(best);
save(best, "joined-best.pb");
```

This uses the normal script, REPL and framed-session dispatcher. Normal merge
or incumbent adoption remains explicit. A failed or capped solve leaves the
previously owned raw FAMILY available; its normalized record counts remain
distinct from every chart or whole-witness score.

The native joined contract is
[`native_context_joint.hpp`](../include/ogi_phylo/native_context_joint.hpp),
with copied workspace reports in
[`larch3_native_chart_join.hpp`](../include/ogi_phylo/larch3_native_chart_join.hpp).
The typed real-node profile model is defined in
[`dag_fitch_chart.hpp`](../include/ogi_phylo/dag_fitch_chart.hpp); active outside
preparation and full-response readiness are described in
[`native_context_chart.hpp`](../include/ogi_phylo/native_context_chart.hpp) and
[`native_context_boundary.hpp`](../include/ogi_phylo/native_context_boundary.hpp).

## Chart seeding and exact arithmetic controls

Ordinary reference-UA charts default to one coherent first Source parse for the
initial upper-bound witness. Its planned walk selects the first alternative in
each reached child group. Relaxation and complete frontier enumeration still
cover every Source alternative. The seed preserves original observations,
reference, weights and root closure; it does not restrict the grammar or grant
an optimum. `first_parse_value_available` grants the historical native family
upper bound `first_parse_value` only after successful selected-parse root
closure. That value remains recorded after a better full-chart value is found.
It is unavailable under all-node reference seeding. Fresh materialization,
whole assignment and verification remain separate output gates.

The ordinary interpreter and framed machine session accept three CLI controls:

| Control | Default | Reference choice |
| --- | --- | --- |
| `--chart-seed-mode first-parse\|all-nodes` | `first-parse` | `all-nodes` seeds every non-UA Source node |
| `--chart-singleton-reuse on\|off` | `on` | `off` enumerates deterministic inner frontiers normally |
| `--chart-reductions unit\|general` | `unit` | `general` uses the general exact arithmetic path |

Singleton reuse applies only where every recursive child group has exactly one
alternative. Unit reductions preserve exact four-state unit-edge costs,
infinity/overflow behavior, original weights and root closure. These controls
change preparation and arithmetic costs; all eight combinations retain the
same family objective. They create no cross-generation cache. The separate
`larch3-context-search` diagnostic executable uses the Native defaults and does
not expose these three CLI controls.

The flags are copied into ordinary `chart_free`, retained `chart_begin`, regional
charts, joined charts and admitted global checkpoints. Nested Native policies
retain an explicit false request: workspace capture combines each requested
boolean with the corresponding workspace boolean. Workspace defaults therefore
do not enable a Native reference control that the caller disabled. An existing
retained chart keeps its captured controls through advance/status/finish.
Global checkpoints remain ordinary charts of the actual candidate Source;
retained-family profile receipts keep their original RF scope.

Fixed-exterior and typed-profile charts use their existing all-node seed and
frontier path. They report requested flags separately from effective
`first_parse_seed=0` and `singleton_reuse=0`; `unit_reductions` remains applicable
to their exact arithmetic. The corresponding `first_parse_seed_fallback` and
`singleton_reuse_fallback` flags identify this objective/profile applicability,
not a failed solve or a hidden full-chart fallback. Uncreated/invalid owners do
not grant applied-control availability. `seed_controls_available` describes an
admitted applicable configuration, and `seed_plan_ready` separately describes
a completed seed plan. Neither grants a witness, bound, completion or output.

Responses append requested flags, effective flags, the historical first-parse
receipt, and direct counters `seed_planned_nodes`, `seed_skipped_nodes`,
`seed_selection_work`, `deterministic_nodes`, `deterministic_work`,
`singleton_frontiers`, `binary_join_patterns` and `unit_edge_reductions`.
Planned/seeded/skipped counts exclude UA. Deterministic nodes include terminals;
singleton frontiers count reused inner rows only. Selection and deterministic
work are subsets of preparation work, so summing them with preparation work
double counts. Existing `seed_work`, `bound_work`, `frontier_work`, states,
patterns, `profile_bytes` and `backpointer_bytes` remain direct native metrics;
payload bytes do not predict provider peaks or RSS. Numeric payloads remain
printed when unavailable and require their availability flags.

`chart_free` and retained session rows use these names without a prefix;
`chart_context`, `chart_join`, portfolio region rows and
`merger_enrich_global` use `chart_`. Retained-round summaries use `rf_chart_`.
Global policy rows expose `chart_first_parse_seed_requested`,
`chart_singleton_reuse_requested` and `chart_unit_reductions_requested` even if
checkpoint mode/quota leaves them unused. A global row's checkpoint status and
cost scope remain independent of seed readiness and its historical upper bound.

## Retained additive Source updates

An ordinary reference-UA chart can retain its coherent frontiers across a
checked additive Source publication:

```larch3
chart_begin(c, original);
chart_advance(c, 1000000);
chart_status(c);
// After the original coherent solve is complete:
chart_extend(c, enlarged);
chart_advance(c, 1000000);
chart_status(c);
chart_finish(best, c);
chart_end(c);
```

`chart_extend(SESSION,SOURCE)` requires the supported completed ordinary owner
and a real production embedding. It checks original named observations,
reference identity/sequence, child-clade partitions and every old node/group/
production mapping. Counts, hashes, payload IDs or unchanged best scores do not
establish reuse. Canonical folding may admit new cross-products that require
repair. Fixed-exterior/profile updates keep their existing cold path.

The proposed and old graphs stay live throughout the call. Refusal preserves
the old Source binding and its valid certificates, while paid counters remain.
Successful adoption rebases the graph/observation borrow and pins the new Source
before the old pin retires. The old graph may then drop. Adoption marks current
numerical repair pending: a prior exact value is an old-span value and an upper
bound for the proved enlarged span, never its new lower bound or optimum.
`chart_advance` repairs affected products, including cheaper duplicate profiles
and previously losing products. Reuse/affected/repaired/unchanged counts are
actual diagnostics, not a promised incremental speedup. All captured chart
work/state/combination caps and the single admitted finish allowance remain
cumulative; extension, pause and publication never refill them. Unsupported
updates refuse without a hidden cold rebuild. Explicit `chart_end` followed by
`chart_begin` is a distinct cold operation.

`--chart-relaxation on|off` defaults to on and independently controls the
optional per-pattern relaxed pass. Off still solves the complete coherent
Source family and can export a freshly whole-verified witness. A completed
coherent solve can grant its exact root lower bound while relaxed/per-pattern
facts remain unavailable. Changed relaxed dependencies are not certified by
an unchanged coherent frontier. Read each channel's current availability;
historical payload numbers grant no current relaxed/tension authority. Native
explicit false survives workspace default on, as with the seeding controls.

Ordinary admitted `merger_enrich` now retains a checkpoint session for the
existing merger lifetime, across rounds and successive invocations.
`--enrich-feedback-update incremental|cold` defaults to incremental;
`--enrich-feedback-fallback refuse|cold` defaults to refuse. Cold reference and
explicit unsupported/nonadditive fallback are labelled separately from retained
initialization, repair, unchanged reuse and refusal. Lifetime exhaustion never
triggers a cold retry. Direct `enrich_round` keeps its existing workflow.

Adoption into the ordinary producer remains explicit. After a successful
`merger_enrich` publication, use `merger_add(M,FAMILY)` before retiring FAMILY
and invoking the next call with the carried BEST. Merely keeping a session,
equal graph counts or retaining a rejected candidate does not prove the next
producer Source contains it. An uncarried last checkpoint may therefore refuse
the next embedding or take only an explicitly enabled cold fallback.

The session owns two immutable Source snapshots and the chart; it borrows no
transient Source or output after a checkpoint. The positive finite controls
`--enrich-feedback-source-bytes`, `--enrich-feedback-session-calls` and
`--enrich-feedback-session-work` capture, by default, 512 MiB per snapshot,
eight calls and eight trillion lifetime metered work. Snapshot memory is
independent of ordinary RF role limits. Mapping uses its captured node/edge
bounds and a separate positive finite per-call ceiling narrowed against
`--max-node-site-work`; it also consumes retained chart work. Held inventory and
the Native phase reservation charge all coexisting providers once. Changing an
active session's captured policy refuses without resetting/replenishing it.
Off/count-zero/total-work-zero creates no new owner; a previously retained owner
remains charged even during off/cold calls. Merger retirement destroys it.

`merger_enrich_session` reports historical retained ownership and lifetime
calls/work before and after an invocation, independently of each trial's
`merger_enrich_global` actual candidate receipt. Global rows expose route,
retained generation, current Source/repair readiness, reuse and per-call
`chart_work_delta`; `chart_work` is cumulative on retained routes. Session rows
identify previous, proposed and actually bound Source handles. Historical
checked outputs identify their original Source frame. The shared extension
counters report paid mapping/metadata/remap/repair work and actual affected/
reused/folded/repaired rows. Work subsets must not be summed again with chart
work. Family value/LB, optional relaxed readiness and freshly verified whole
TOTAL/actual UA retain separate availability; no unrestricted optimum follows.

Provider observations retain their own time scope. Budget rows for owner,
scratch, working and raw use `scope=provider_lifetime_history` on retained
initialization/repair/unchanged/refused routes; cold reference and cold fallback
use `checkpoint_invocation_provider_charge` for those four fresh providers.
Output-bank rows always use lifetime history. The global row's
`private_copy_scope` is `provider_lifetime_history` for retained routes and cold
fallback: fallback combines paid persistent-session history with the fresh cold
prefix. Cold reference uses `checkpoint_invocation_provider_charge` for that
aggregate. These copy/provider histories are not per-call deltas;
`metered_work` and `chart_work_delta` retain their per-call meaning. Retained
ownership remains separately visible in `merger_enrich_session`.

Public update/session contracts are
[`dag_fitch_chart_extension.hpp`](../include/ogi_phylo/dag_fitch_chart_extension.hpp),
[`native_enrichment_feedback.hpp`](../include/ogi_phylo/native_enrichment_feedback.hpp)
and [`larch3_native_chart_session.hpp`](../include/ogi_phylo/larch3_native_chart_session.hpp).


`repair_ready` describes the surviving retained chart owner: it is current,
coherently complete and has no pending repair. A completed retained initialization
can set it even though no extension occurred. An exact cold-reference result
can have `current_source_ready=1` and `repair_ready=0`: no retained owner survives
that operation. Its current completed/optimal/value flags still establish its
own exact Source result. Readiness and occurrence of a repair are separate facts.
A semantic `chart_extend` refusal may happen in wrapper preflight with an
unattempted Native route, or after a Native attempt with a refused route. In both
cases the old binding and its numerical facts must be checked separately from
unavailable attempted-extension fields.

## Policies, ownership and native entry points

The eager round's automatic target defaults remain a 32..96-leaf band, eight hot
carriers and four coverage slots, reduced when `TARGETS` is smaller. Zero-own-tau
descendants may inherit carrier pressure; nested/overlapping targets remain
eligible. Engine defaults are eight starts and twenty complete rSPR sweeps for
at most fifty leaves, or five starts and twelve NNI/sampled-SPR phases above
that size. `enrich_round` supplies the seed/count arguments and a soft 120-second
scan limit per target. Finite work/trial limits still apply across its starts.
The [context guide](CONTEXT-SEARCH.md) describes these neighborhoods and their
distinct completion claims.

Local optional retention defaults to regret eight, 32 MiB and ten million work
units. `OUTCOMES=1` selects best-only publication. Native chart, tension, target,
publication and mapping allowances are explicit operation policies, not one
silently refilled round counter. The default mapping allowance is ten million
units per individual map proof; the report sums actual proof work.

The native enrichment-round policy starts with 128 MiB per private role,
2 GiB for the merger and a 12 GiB aggregate ceiling. The eager reservation
includes twelve private role limits, the merger limit, enabled retention and
both output-provider limits. Retained mode reserves its own overlapping
selection/shared preparation, local-family, composition, joint and output
providers through the native reservation entry point. Held
source/incumbent/workspace ownership is charged separately. The workspace
narrows the effective policy against its controller, score, working, merger,
graph, chart, output and aggregate ceilings before staging. Raising one CLI
ceiling does not raise a different captured limit. Conservative reservations
are not allocated-byte or RSS predictions. The response's
`private_peak_bytes_upper` (native report field `private_peak_bytes`) sums role
high waters rather than simultaneous process memory.

The free native interfaces are
[`run_native_enrichment_round`](../include/ogi_phylo/native_enrichment_round.hpp)
and [`price_native_grammar`](../include/ogi_phylo/native_grammar_price.hpp).
The workspace exposes `workspace::enrich_round` and
`workspace::price_native_grammar`, with copied reports in
[`larch3_native_enrichment.hpp`](../include/ogi_phylo/larch3_native_enrichment.hpp).
Inputs/providers outlive each joined call; output providers outlive their
independently owned graphs. No caller may retain a context outcome lease or
mutate invocation providers during its callback. Native cancellation is
cooperative; an already valid checkpoint may survive a downstream cancellation
with `cancelled=1`, without completed-steering authority.

`larch3-context-search` remains the diagnostic/control caller for explicit
targets, tau controls and per-start files. Its witness checks and map helpers
are shared native implementation. Keep `enrich_round` for deliberate single
rounds and matched controls; ordinary producers can use `merger_enrich` for the
joined handoff and admission policy. When a consumer moves, remove its displaced
manual round loop and duplicate checkpoint glue while retaining useful controls.
Reference-local part commands remain cost-calibration controls. `chart_context`
adds exact coupling to one fixed exterior and a checked whole output, followed
by explicit normal union when chosen. Retire duplicate scoring/graft helpers
only after their actual consumers use the shared native path; retain the
reference-local controls. Persistent dominance, proved-regret restriction,
automatic re-carving and broader parity remain separate work.
