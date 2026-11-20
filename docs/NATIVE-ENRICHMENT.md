# Bounded native enrichment rounds

`enrich_round` joins the native chart, checked witness, tension, automatic
context targeting, context SPR, ordinary grammar union and fresh chart into
one bounded operation. It uses the same authored command grammar and dispatcher
in scripts, the REPL and [framed machine sessions](../MACHINE-SESSION.md).
There is no additional transport or retained round controller.

```larch3
grammar_price(SOURCE);
enrich_round(FAMILY, BEST, SOURCE, SEED, TARGETS, OUTCOMES, BASIS);
enrich_round(FAMILY, BEST, SOURCE, INCUMBENT, SEED, TARGETS, OUTCOMES, BASIS);
```

`SOURCE` is a complete ordinary native grammar. The optional `INCUMBENT` is a
complete tree whose original observations and whole TOTAL/actual UA are checked
again. `FAMILY` and `BEST` must be distinct unused names. Numeric arguments are
expressions; `TARGETS` is 1..64, `OUTCOMES` is 1..16 including the primary, and
`BASIS` is 0 for a coherent seed or 1 for an exact initial chart. The seed is
an upper-bound witness, without an exact source-family optimum claim.
Current reference, singleton-leaf and UA admission follows the
[ordinary native chart](NATIVE-DAG-CHART.md).

The initial source-basis witness supplies one immutable baseline and exterior
for every target. A prior incumbent may be better than that witness. It is
explicitly union-added, rather than silently treated as a member of the source
span or used to transfer its lower bound. Targets receive separately declared
finite allowances. Their bounded whole outcomes enter the ordinary merger
synchronously; callback graph leases are not retained and no whole tree is
materialized per proposal.

The round then snapshots the union, runs its bounded chart, materializes and
whole-verifies an available witness, and recomputes tension and automatic
targets against that actual edited family. Returned next-target IDs refer to
the published `BEST` generation only when `next_steering_ready=1`; initial
target IDs and bounds must not be carried across generations.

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

## Checkpoint and completion fields

The main `enrich_round` row separates the following facts:

| Field | Meaning |
|---|---|
| `published` | Both named outputs own distinct private providers. Either input can subsequently retire. |
| `checkpoint_available` | The native call produced a finalized family and whole-verified global best no worse than its baseline or checked prior. |
| `round_complete` | The declared bounded round and fresh steering completed; this is not exhaustive search. |
| `all_contexts_complete` | All requested context starts reached their declared full or sampled no-gain conditions rather than a cap. Inspect individual engine/stop fields. |
| `final_span_optimum_available` | The completed final chart establishes an optimum for this current grammar span. |
| `final_family_witness_verified` | A materialized current-family witness passed whole verification. Optimum attainment also requires the exact-span flag and matching total. |
| `chart_gain_available` | `additional_chart_gain` is established by an exact completed chart and checked attaining witness. Unavailable is not zero. |
| `next_steering_ready` | Fresh complete tension and planning authorize the copied `enrich_next_target` rows on published `BEST`. |
| `deferred_code`, `cancelled` | A later refusal, cap or cancellation can coexist with a valid checkpoint while completion/steering remain false. |

`best_global_total` and `best_global_actual_ua` describe the retained whole tree.
`best_individual_total` includes the baseline, checked prior and checked context
arrivals. Additional chart gain compares that best individual with the verified
exact chart witness; overlapping context improvements are not added together.
`enrich_target` rows retain engine, stop, starts, completion, work and publication
costs, so a sampled null or capped descent does not become a full-neighborhood
claim. No result supplies an unrestricted-tree optimum.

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

## Policies, ownership and native entry points

The round's automatic target defaults remain a 32..96-leaf band, eight hot
carriers and four coverage slots, reduced when `TARGETS` is smaller. Zero-own-tau
descendants may inherit carrier pressure; nested/overlapping targets remain
eligible. Engine defaults are eight starts and twenty complete rSPR sweeps for
at most fifty leaves, or five starts and twelve NNI/sampled-SPR phases above
that size. The command supplies the seed/count arguments and a soft 120-second
scan limit per target. Finite work/trial limits still apply across its starts.
The [context guide](CONTEXT-SEARCH.md) describes these neighborhoods and their
distinct completion claims.

Local optional retention defaults to regret eight, 32 MiB and ten million work
units. `OUTCOMES=1` selects best-only publication. Native chart, tension, target,
publication and mapping allowances are explicit operation policies, not one
silently refilled round counter. The default mapping allowance is ten million
units per individual map proof; the report sums actual proof work.

The native policy starts with 128 MiB per private role, 2 GiB for the merger
and a 12 GiB aggregate ceiling. Reservation includes twelve private role limits,
the merger limit, enabled retention, and both output-provider limits. Held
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
are shared native implementation, rather than another scientific algorithm.
Use the interpreter round for in-memory union/chart integration; use the
diagnostic caller when those detailed control artifacts are needed. This
delivery does not establish persistent dominance, proved-regret restriction,
automatic re-carving or completion of broader ordinary-loop/parity work.
