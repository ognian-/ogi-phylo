# Native DAG free-label chart

`chart_free(OUT, INPUT)` runs a synchronous coherent chart over an ordinary
native DAG in the existing Larch3 workspace. It uses the original native
child-clade groups: each reached group selects one source-qualified alternative,
and groups combine as a product. Original internal genomes identify grammar
nodes; the objective freely reassigns internal characters. Unary and N-ary
topology remain literal. No binary refinement or per-site topology mosaic is
introduced.

The first native implementation accepts concrete A/C/G/T reference and leaf
observations, unique singly named uncondensed leaves, and an ordinary reference
UA with one child group. Unsupported representations return an explicit
unsupported result before publishing. Nonreference UA, ambiguity and condensed
sample expansion require a separate extension of this contract.

```larch3
load(grammar, "merged.pb");
chart_free(winner, grammar);
stats(winner);
save(winner, "winner.pb");
drop(grammar);
validate(winner);
```

The command works in ordinary scripts, submissions and framed machine sessions.
It uses the same authored syntax and semantic grammar in each path. Machine
transport is documented in [MACHINE-SESSION.md](../MACHINE-SESSION.md).

A reported chart value and a checked whole-tree witness are separate results.
Only a published witness is a whole-tree upper bound. An exact chart value
certifies this DAG's family optimum, without claiming an unrestricted optimum.
An incomplete chart with a verified witness reports an upper bound without
claiming closure; incomplete work without a witness publishes no tree.

Witness construction first emits one attaining original-CG parse. The existing
native sampler independently verifies source embedding, selected child groups,
payload and original genomes. Fresh `tree_fitch` then reassigns that topology
against its preserved original observations and actual UA boundary, and its
independent verifier checks the resulting TOTAL including UA and actual UA
contribution. The final tree owns its reference, observations, topology and
labels, and remains usable after the input is dropped.

The public workspace entry point is `workspace::chart_free`; its copied report
retains native chart work, output and verification observations on return.
Workspace reservation includes the transient chart, original-CG witness,
verification scratch and final output limits. Actual allocated peaks are
reported separately. Cancellation is cooperative at the kernel's documented
work boundaries and between workspace phases; publication has a final stop gate.

Finite chart state, combination, work, memory and output limits are captured
when the workspace is created. Output cap zero requests a score-only query.
Output failure can leave a valid exact chart value available while publishing
no owner. A failed command stops its submission's suffix; any earlier committed
commands remain committed. No partial output is published on an invalid input,
unsupported input, allocation failure, cancellation or verification failure.

The six numeric core bounds must be positive and finite; zero is invalid.
`--chart-outputs 0` remains a supported score-only request. The CLI captures
these limits; values are used literally:

| Option | Default | Scope |
| --- | ---: | --- |
| `--chart-work` | 100000000 | Cumulative chart preparation, search and materialization work |
| `--chart-combinations` | 100000 | Coherent child-state combinations |
| `--chart-states` | 100000 | Retained chart states |
| `--chart-patterns` | 100000 | Reference-aware observation patterns |
| `--chart-max-nodes` | 1000000 | Source nodes |
| `--chart-max-edges` | 4000000 | Source edges |
| `--chart-outputs` | 1 | Zero for score-only, one for a checked winner |

The existing `--controller-bytes`, `--score-bytes`, `--working-bytes` and
`--output-bytes` bound chart ownership, transient scratch, the one original-CG
parse and final output respectively. Their conservative simultaneous reservation
must fit `--aggregate-bytes`; it is separate from actual allocated peaks.
Score-only queries reserve the controller and scratch limits. The existing
`--tile-sites`, `--max-active-sites`, `--max-node-site-work`, genome access and
emission policies control the fresh Fitch phases. Source and output graph bounds
also obey the workspace's ordinary node and edge limits.

For example, an explicit larger chart query can use:

```sh
larch3 --script query.larch --chart-work 600000000000 \
  --chart-combinations 1000000 --chart-states 1000000 \
  --chart-patterns 1000000
```

The tagged response contains `outcome`, `stop`, `accepted`, `exact`,
`materialization_stop`, `score_available`, `chart_score`, `native_witness_available`, `published` and
`whole_total_available`. `total` and `actual_ua` describe the independently
verified whole output only when `whole_total_available=1`.
`chart_closure_gap` is a numerical chart diagnostic; it is not actual UA and
supplies no whole-tree witness authority. An output cap or emission
failure can therefore leave `exact=1` and `published=0`.
An independent semantic or whole-score contradiction instead reports
`outcome=invalid`, `score_available=0` and `exact=0`; the literal native chart
fields remain diagnostic observations.

## Retaining and inspecting a chart

The same owner can be retained between commands without copying its immutable
source DAG or restarting completed work:

```larch3
load(grammar, "merged.pb");
chart_begin(search, grammar);
chart_advance(search, 1000);
chart_status(search);
chart_frontier(search, 0);
chart_frontier(search, 1, 0, 4, 0, 16);
```

`chart_begin` initializes once, captures the existing finite chart policy, and
pins the SOURCE handle. Only one native chart session is active at a time.
`drop(grammar)` refuses while that session exists, including after successful
finish. `chart_end(search)` retires its chart and scratch providers and releases
the pin. Workspace cleanup retires the chart before its source graphs.

`chart_advance(SESSION,QUOTA)` bounds closed events: one complete seed/frontier
candidate or UA closure, or one complete relaxed-pattern pass. It retains the
current candidate digits, pattern and node cursors. `events_delta` includes both
candidate and relaxed-pattern events; `combinations_delta` excludes relaxed
passes. An event can have variable cost. The captured WORK, combinations and
states remain cumulative across initialization, every advance and emission;
quota does not refill them. Quota zero, status and frontier inspection perform
no numerical work. Enumeration quota stops resume; global caps, cancellation
and hard errors during enumeration are terminal. No mid-candidate or
mid-pattern continuation is claimed. A separate materialization failure retains
the enumeration cursor and already paid WORK, with its own stop report.

For identical immutable inputs and policy, successful uncensored drains without
interleaved materialization use the same event order and cumulative event,
combination, state, deduplication and preparation/seed/bound/frontier/search WORK
counts, whether drained by `solve` or partitioned into positive advance quotas.
Call counts, timing, allocation and copy observations may differ; this does not
promise identical allocation-failure behavior or wall time across quota choices.

Separate materialization attempts preserve numerical enumeration state and
order. If enumeration still finishes uncensored, its search events, counters
and phase WORK totals match the uninterleaved run, excluding materialization
WORK. Emission still spends the shared allowance, so it can cause an otherwise
successful enumeration to reach a captured cap sooner.

The short `chart_frontier(SESSION,NODE)` form copies one node summary. The full
form is `chart_frontier(SESSION,NODE,ROW_START,ROW_COUNT,PATTERN_START,PATTERN_COUNT)`.
Each command accepts at most 16 profiles and 64 patterns per profile. Oversized
capacities reject; starts at or beyond the available range return empty copies.
`NODE` is a SOURCE runtime node index. UA summaries have whole-family scope;
other summaries contain local subtree INSIDE values. A partial frontier is
explicitly marked incomplete. Profile headers expose the aggregate weighted
baseline and number of child choices. `chart_mask` rows expose each copied
pattern's representative site, reference, weight and mask: A=1, C=2, G=4, T=8.
There is no per-pattern baseline cost in this representation. These are copied
snapshots; partial profile contents can improve after a later advance, and state
IDs are owner-local.

Status labels three different values. `family_lower_bound` is unavailable until
every independent relaxed-pattern pass finishes. It then certifies a lower
bound on this SOURCE family only; exact coherent completion raises it to the
family optimum and preserves the original `relaxed_lower_bound` separately.
`native_upper_bound` is the chart's coherent numerical incumbent, without an
independently checked TREE receipt. `checked_upper_bound` and `checked_actual_ua`
come only from successful source embedding and fresh whole Fitch verification.
The checked value is historical and can exceed a later improved native
incumbent. Its output handle is reported separately;
`checked_witness_current` becomes false if that independently owned output is
dropped. Dropping it does not erase the historical checked bound.

After inspecting completion/cap flags and choosing whether the current
incumbent is sufficient, publish and retire explicitly:

```larch3
chart_finish(winner, search);
chart_end(search);
drop(grammar);
validate(winner);
```

**Finish has one cumulative admitted attempt per session.** Success or failure
spends it, including an early finish with no coherent root witness. Repeated
finish commands refuse without materialization, rescoring or budget refill.
Invalid destination names, name collisions and aggregate-admission refusals
occur before that attempt is spent. A score-only policy cannot finish. The
session remains inspectable and advanceable afterward, but cannot publish a
second checkpoint. Ending a session never solves or materializes it.

Begin reserves only retained `--controller-bytes` and `--score-bytes` providers.
Finish additionally admits one transient `--working-bytes` original-CG parse
and `--output-bytes` result. All reservations include the workspace's existing
owners. The same compiled witness helper serves `chart_free` and retained
finish, with identical independent embedding, original observations, TOTAL
including UA and actual UA checks. The one-shot command drains the same core
state machine. These commands use the ordinary authored grammar in scripts,
submissions and machine sessions.

## Steering SPR inside hot clades

The initial gap-density helper below remains a bounded comparison API. The
direct restart-search path now uses exact witness-clamping tension and permits
nested targets; see [native context search](CONTEXT-SEARCH.md) and its
[implementation plan](../D1-CONTEXT-SEARCH-PLAN.md).

`rank_chart_hot_clades` consumes copied complete node summaries and an explicit
current, independently verified witness-to-chart SOURCE map. It selects proper
inner clades with positive local coherent-inside versus relaxed-inside gaps,
subject to leaf and portfolio limits. Ranking divides the gap by a structural
internal-pair envelope, then uses internal stored-record pressure and stable
ties. Disjoint DFS intervals form the bounded portfolio. This is a search
heuristic; the gap and pair estimate neither predict yield nor prune SPR.

The ordinary synchronous C++ job accepts the selected region directly:

```cpp
job.region_source = &verified_witness;
job.region_root = portfolio.work_roots[rank];
```

The WORK must be a fresh direct topology over that same immutable whole TREE;
normalization must be disabled. Cut sources and destination incoming edges stay
strictly below the current carrier. A carrier suppressed by an accepted binary
SPR is rebound to its surviving bridge child before later candidates are used.
Initial subtree members and accepted grafts define the region, and storage is
admitted before a trial can mutate the topology.

The exterior topology with the clade collapsed to one slot and its attachment
parent remain fixed. A replaced incoming edge follows ordinary SPR's unit-weight
rule. Ancestor character states and actual UA may change: scoring and acceptance
retain the exact whole-tree objective and original leaf/reference observations.
Neutral moves require equal whole TOTAL; strict moves require a lower TOTAL.

Strict, neutral, ancestor and new-graft searches share the same region and
existing cumulative source, pair, pass, commit, time and publication caps.
`regional`, `regional_converged`, `initial_region_root`, `region_root` and
`region_rebases` expose that scope. A regional plateau uses `regional_plateau`
and leaves global `converged` false. It certifies only the declared regional
neighborhood. The unbound job retains its ordinary whole-tree behavior.

Each retained endpoint needs fresh whole-Fitch assignment and verification.
Adding it to a grammar creates an explicitly enriched family: recompute its
chart bounds and source mapping. The old family's lower bound cannot prune the
new SPR proposals or be copied to the enriched family. The current hot-clade
selection and inside job are C++ interfaces; the retained chart commands above
remain available through the interpreter and machine transport.

### Bounded d1 enrichment control

The first inside-clade experiment started from the preceding enriched family
(1,161 nodes, 2,123 edges), whose checked optimum was 11,875 including UA, with
actual UA 0. Every job used the same verified witness, a 10,000-source / 5-million
pair ceiling and one neutral pulse of at most 16 steps. Different regional and
whole-tree domains are not a same-domain performance comparison.

| Job | Clade leaves | Local gap | Sources / pairs | Neutral moves | Optimizer time |
|---|---:|---:|---:|---:|---:|
| Whole-tree control | all 244 | — | 4,830 / 1,653,597 | 16 | 7.123 s |
| Small rank 0 | 5 | 7 | 87 / 416 | 3 | 0.106 s |
| Small rank 1 | 7 | 2 | 132 / 1,166 | 3 | 0.111 s |
| Wide rank 0, seed 3907 | 162 | 136 | 3,329 / 828,398 | 16 | 5.914 s |
| Wide rank 0, seed 2718 | 162 | 136 | 3,297 / 819,098 | 16 | 5.817 s |

Every endpoint independently checked at TOTAL 11,875 / UA 0; no strict gain
occurred. All jobs stopped at the declared neutral-pulse limit, without a global
or regional convergence claim. The caller repeated chart/witness preparation
for each process; its roughly one-second fixed cost is outside optimizer time.
Root independently replayed the accepted topology edits, checked regional
containment and exterior invariance, and checked original observations and
whole-tree scores with the frozen independent four-state oracle.

Merging the five distinct endpoint files once each added one node and four
edges. All five topologies embed in the resulting family. Native and independent
exact charts agree on 11,875; the relaxed 11,733 remains family-scoped. The
11,870 target is still open. Positive inside gaps alone did not produce useful
new combinations in these two small clades; subsequent enrichment should
measure new grammar structure per paid work alongside its local pressure.

The [external trial and verification evidence](../../ogi-phylo-results/hot-clade-spr.0cbbl3of/RESULTS.json)
retains the actual budgets, endpoints, merge, independent checks and failures.
