# Bounded grammar endpoint experiment

Build target `larch3-grammar-endpoint-experiment`. This opt-in consumer studies
how a bounded grammar edit inventory can reconstruct a known target topology:

```sh
larch3-grammar-endpoint-experiment START.pb TARGET.pb REPORT.jsonl \
  --source G0.pb --mode replay --output-prefix OUTPUT
```

Report and output paths must be fresh. Omitting `--source` derives G0 from START.
START and TARGET are ordinary rooted TREEs with the same exact reference and
concrete named observations. G0 is the initial grammar; START must be a coherent
member. Membership ignores internal assignments but checks actual rooted child
partitions and complete Source-edge choices. Unary levels and hard polytomies
keep their literal meaning.

The target supplies retrospective structural guidance. It is not hidden-target
discovery evidence, an arbitrary endpoint compiler or an exhaustive search.
The durable motivation and intended controls are in
[endpoint reconstruction and controlled grammar-edit studies](../GRAMMAR-NATIVE-SEARCH-DIRECTION.md#endpoint-reconstruction-and-controlled-grammar-edit-studies).
Goal-aware selection is declared in
[PUBLIC.md](../../ogi-phylo-results/grammar-goal-selection.bul2thxc/PUBLIC.md) and
[its additive report schema](../../ogi-phylo-results/grammar-goal-selection.bul2thxc/SCHEMA.md).
The preceding production-closure interfaces are declared in
[PUBLIC.md](../../ogi-phylo-results/grammar-production-closure.dkbk8hbe/PUBLIC.md) and
[the additive report schema](../../ogi-phylo-results/grammar-production-closure.dkbk8hbe/SCHEMA.md).
The [earlier endpoint contract](../../ogi-phylo-results/grammar-endpoint-pool.nt_xq9l_/PUBLIC-ENDPOINT.md)
and the historical
[c2494f88 contract snapshot](../../ogi-phylo-results/grammar-endpoint-pool.nt_xq9l_/endpoint-original-v5/PUBLIC-ENDPOINT.md)
record the unchanged control/alias comparison scope.

## Values and modes

Checked START/TARGET scores are whole-TREE witness values, including reference-UA
changes. The exact grammar value V(G0) can be lower than START's witness value.
TARGET's score is not the optimum of the lowered grammar or the ordinary union
control. `--expected-start` and `--expected-target` verify input scores; supplied
expectations do not establish score authority or drive candidate selection.

Default `--mode replay` evaluates supported edits using all original weighted
patterns and actual checked global chart extension/root repair. Existing control
recipes retain complete trial/actual regional functions and fresh coherent H.
Their regional baselines exclude UA. Exact Q predicts
`min(old V, Q)` only under the checked one-port footprint; unrelated regional
minima cannot replace a coherent whole-root calculation. Literal production
closures have `prediction_available:false`: no binary regional Q supplies their
value. Their numerical authority comes only from actual checked global repair.

`--mode structure` replays supported singleton-name structure and reports the
structural diff/membership evidence. It supplies no grammar optimum, H or gain
authority. Checked endpoint witness scores can still be reported when supported.

## Recipes, subsets and orders

Only actual proper Source ports qualify. `--recipes controls` is the default and
retains the bounded THREE, FOUR, JOIN and FRAGMENT controls, including their
legacy START-parse eligibility gate and ranking.
`--recipes production` selects literal production closures; `both` enables both
inventories under the existing total limits. Target subtree/production matches
rank complete structural candidates, with raw ordinal breaking ties. Canonical
local union remains disabled. Control connector restrictions, whole-root
interfaces, missing donors, canonical insufficiency, represented candidates and
untested inventory retain explicit coverage outcomes. A refused or truncated
prefix does not prove that no endpoint reconstruction exists.

In production/both mode the inventory consists of actual Source-port/literal
TARGET-occurrence pairs. Matching clades are eligible when no child alternative
at that particular port recursively contains the requested occurrence. START's
selected parse is not an eligibility gate in these modes. A coherent subtree
already available elsewhere in Source can still be missing at this local port;
attachment-only repair can therefore require zero new production rows. Distinct
unary occurrences remain distinct even when they share a named clade.

`missing_target_partitions` remains the global Source partition count, and can
be zero with local attachment deficits. `local_port_deficits`/`eligible_cuts`
count eligible port/occurrence pairs; `local_attachment_candidates` counts pairs
whose subtree is globally available. `eligible_ports` and `selected_ports`
count distinct actual ports, while `selected_cuts` counts selected pairs.
Controls keep their old eligibility and zero local counters.

Production ordering first prefers attachment-ready globally available subtrees,
then smaller clades and deeper TARGET occurrences, followed by parent/clade IDs.
This bounded attachment-ready/child-first allocation is advisory: it proves no
equivalence, safe pruning, gain or acyclic attachment. The planner still checks
every admission condition. Later main epochs recheck actual local containment
and skip already represented pairs; an earlier repair does not authorize a
redundant attachment in place of later prerequisites.

### Goal-aware port selection

`--selection ready|goal` defaults to `ready`, preserving the ordering above.
`goal` requires `--recipes production|both`. It chooses a globally missing
recursive literal TARGET subtree with a proper Source placement within the leaf
limits. Ranking prefers more missing recursive productions, then larger clades
and stable occurrence order. A geometrically eligible placement can still be
blocked by a canonical collision; eligibility does not promise construction.

The selected goal reserves one cut. Other slots retain bounded alternate actual
carriers or child-first prerequisite repairs exposed by concrete canonical
blocker diagnostics. The selector follows the blocker's required typed child
groups, including blockers beneath a missing parent partition. It does not use
leaf-set equality or readiness alone as proof of a dependency. Attachment-context
preference is advisory and does not prove complete outside compatibility.
Current is rechecked after every adoption, so a repair that becomes represented
does not consume another macro. Cut inventory is append-only for the whole main
prefix; successful repairs do not refund slots. Goal records plus planner probes
share one cumulative `--max-candidates` allowance.

An explicit focus binds the intended occurrence to the actual TARGET input:

```sh
larch3-grammar-endpoint-experiment START.pb TARGET.pb GOAL.jsonl \
  --source G0.pb --recipes production --selection goal \
  --focus-basis TARGET.pb --focus-target-id 237 \
  --attribution off --output-prefix GOAL
```

`--focus-target-id` is the nonnegative signed-64-bit native protobuf **input wire
ID**, not a reloaded table index. Alternatively, repeat `--focus-name NAME` for
every exact name in the intended clade, including aliases (1..128 distinct names).
When both forms are supplied they must agree. Name-only unary ambiguity refuses.
The required `--focus-basis` must have byte-identical decoded contents to the
actual loaded TARGET; comparison is WORK-metered while both input owners live.
Hashes and cardinality are not identity authority. Malformed option combinations
exit2 before opening a report; mismatched basis or unresolved/conflicting focus
exits1 with an incomplete report. A budgeted comparison remains a cap outcome.

A focused missing clade can lift to its nearest proper literal TARGET ancestor
with a Source port. `goal_seed` distinguishes focus from placement and reports
retained carriers. `goal_obligation`, `goal_probe` and `goal_cut` expose the
concrete cone and cumulative selection cost. `goal_status` distinguishes
represented, partial, blocked, capped, unsupported and absent/pending-goal cases.
The policy stops goal learning after primary-placement regional membership.
That result is separate from full TARGET membership, root score and owned
publication. A truncated cone supplies no impossibility or exact-negative claim.

A production recipe is one atomic, dependency-complete closure at a proper
Current parent/clade port. Its child-before-parent rows reference exact coherent
Current subtrees or earlier rows in that closure. Recursive literal membership
is required; matching leaf sets or an immediate partition alone is insufficient.
Child groups are AND operands; alternatives within an equal-clade family are OR
choices. Child leaf sets must be nonempty, disjoint and cover the parent exactly.
Unary and hard n-ary rows retain literal arity, without binary refinement.

All new connector absolute genomes and metadata are anchored in the captured
pre-macro Current family root, not an assigned context-TREE node. TARGET provides
topology/child partitions only: no TARGET mutation, label or genome payload is
copied. Canonical identity includes kind, exact absolute genome and immediate
named-leaf child partition. A new partition can require a new root at the same
clade/genome. Reuse needs a sufficient actual production; insufficient collisions
and unary same-key ancestor/child collisions refuse. There is no collapse, salt,
self-edge or cyclic dependency, and a partial closure is not published as a graph.

The additive builder retains old runtime IDs, payload table prefixes, absolute
genomes and all old parses. Derived adjacency, kinds and genome handles may be
rebuilt. Only new connectors receive new production groups; the old parent gains
the completed-root attachment at its registered port. Fresh physical IDs exceed
the old nonnegative maxima, and edge mutations encode the anchored genome differences.

One atomic macro can contain several literal production rows. Read
`recipe.productions`, `required_edges`, `recipe_production` and its child records
instead of counting that macro as one primitive production edit. Rows use closure
local, initial SOURCE or earlier creator/connector references. Captured membership
witness edges also carry prerequisites, even when their two endpoint nodes are
old. Replay requires those exact productions/edges; it does not rediscover a
different best match. Candidate `root_target_member` concerns the planned regional
subtree, not global TARGET containment.

Recipes freeze actual required family members and production meaning, including
creator-connector prerequisites. Runtime coordinates and clade hashes are not
portable replay authority. A closed subset starts at G0 and includes every
prerequisite; an unavailable dependent singleton has no zero-gain interpretation.
Changed Current-sensitive family expansion is an ordered transition, not the
same fixed symmetric edit set.

Distinct actual cuts remain distinct. Any deduplication would require the exact
same frozen child family and continuation semantics, not just equal leaf sets.
The current report conservatively has `equivalent_skipped=0` alongside eligible,
selected and truncated counts.

For a common exact baseline and feasible fixed edits, gain is
`g(A) = V(baseline) - V(A)`. Pair interaction is
`I(i,j) = V(i) + V(j) - V(i,j) - V(baseline)`.
Availability additionally requires independent admissibility, joint compatibility
and a checked joint grammar with the same family/production meaning. Caps or
incomplete repairs yield only explicitly available bounds. Signed magnitudes in
`interaction` avoid unsigned subtraction. Do not assign symmetric interactions
to infeasible, nonclosed, unobserved or Current-sensitive combinations.

Subset attribution covers at most the first six recipes, in ascending mask
order. Later inventory remains untested for exhaustive attribution. The two
order controls choose the smallest-ready and largest-ready dependency-valid
orders; they do not enumerate every topological order.

`--attribution on|off` defaults to `on`. Off still runs the requested reference,
main baseline/prefix and owned publication, but executes no subset/order numerical
branches or pair checks. Executed/derived attribution counts are zero; the
attribution summary still reports its scope. This is reduced attribution coverage,
not a change to the main publication proof. For example:

```sh
larch3-grammar-endpoint-experiment START.pb TARGET.pb PRODUCTION.jsonl \
  --source G0.pb --recipes production --production-nodes 32 \
  --production-edges 256 --attribution off --output-prefix PRODUCTION
```

With an empty recipe inventory and attribution on, mask0 and requested order
records derive from the completed unchanged main baseline rather than repeating
cold solves. They have `derived:true`, `work:0` and an explicit empty-inventory
reason. Exactness requires an actually solved numerical baseline; structure mode
cannot gain a value through derivation. No zero interaction is inferred.
The `attribution` summary separates requested, executed, derived and skipped
counts/reasons, with reversed pair checks counted separately. Main summary
`subsets/orders` count executed branches, not derived records. No branch refills WORK.

## Outputs and completion

With `--output-prefix`, optional outputs have separate meanings:

| Output | Meaning |
| --- | --- |
| `.family.pb` | Main-branch lowered additive grammar, preserving old productions and literal payload. |
| `.context.pb` | Owned member selected from a completed retained root chart, freshly assigned and fully verified. |
| `.reference.pb` | Separate ordinary whole-target union control; old literal payload preservation is not promised. |

The reference grammar is not assumed equal to the Source-anchored lowering.
Read each grammar's own completion/exactness and membership results. An assigned
context need not retain Source internal genomes: literal Source embedding is
checked before assignment, and assigned topology membership is checked separately.

For control queries, complete function copies precede H/bank retirement.
Partial H can supply an
attained score upper bound, but no owned witness or updated U_best. Selected
support comes only from a completed retained root chart and then receives fresh
full assignment/verification. An incomplete main repair stops that branch with
explicit bounds/status and publishes neither its candidate nor a new main
context. Its candidate outlives chart destruction; original G0/START files remain
unchanged. On a cap, summary values refer to the last committed Current when
available, not an uncommitted candidate. A completed reference control retains
its separate authority.

An unsupported later atomic closure does not discard a completed shorter recipe
prefix. That prefix can still receive completed root repair and the ordinary
verified publication. This does not permit a partial macro to publish, or waive
the completed-root requirement after a numerical repair stops incomplete.

Main replay and saved family/context use branch0. Subsets use `1+mask`; order
controls use `1000+ordinal`. These report coordinates identify the run's frames,
not a general recipe-file import format.

For a successful main `.family.pb` save, `recipe_production.node` and `anchor`
diagnostics identify its dense native-protobuf wire node IDs. The writer emits
Current runtime indices and appends preserve earlier indices, so earlier main
row IDs still resolve in that final FAMILY. Readers must build a wire-ID lookup;
a reloader's table/vector position and the node's in-memory `source_id`
provenance are not that identity. Base references use preserved Current IDs;
creator/local references first resolve through the recorded production rows.
This correspondence does not apply to context/reference graphs, sampled or
assigned projections, or generic external capture/replay portability.

## Alias support

Exact existing terminal alias/sample groups retain every name and its genome,
independent of sample-list order. Splitting or merging groups across endpoints
is an explicit unsupported comparison; changed reference, named universe or leaf
genomes are semantic mismatches.

Grouped aliases support exact all-name observations, topology diff and coherent
membership comparison only. Native patch preparation is singleton-only, so
lowering/recipes/replay are unavailable in both modes. The historical stop name
is `numeric_sdk_unsupported` even in structure mode. A complete structure summary
then covers comparison only; `target_member=true` means TARGET was already a
member of G0. It does not promise target reconstruction or a new context. No
alias normalization bridge or silent expansion is provided.

## Finite controls and report interpretation

| Option | Default | Scope |
| --- | ---: | --- |
| `--mode structure\|replay` | replay | Supported structural or numerical replay. |
| `--recipes controls\|production\|both` | controls | Existing controls, literal closures, or both bounded inventories. |
| `--selection ready\|goal` | ready | Legacy ready ordering or bounded missing-goal/prerequisite selection; goal requires production/both. |
| `--focus-basis PATH` | absent | Exact decoded TARGET basis, required with focus ID/names in goal mode. |
| `--focus-target-id N` | absent | TARGET input wire ID; optional with complete focus names. |
| `--focus-name NAME` | absent | Repeat for all exact clade names; optional with focus wire ID. |
| `--production-nodes N` | 32 | 1..128 planned nodes per closure, including reused coherent frontier nodes and required production rows. |
| `--production-edges N` | 256 | 1..1024 required new child edges plus attachment per closure. |
| `--attribution on\|off` | on | Optional subset/order numerical attribution; main/reference/publication remain. |
| `--work N` | 20,000,000,000 | One cumulative allowance across all phases and branches. |
| `--seconds N` | 120 | One soft deadline from entry, including preparation. |
| `--discovery-work N` | 100,000,000 | Nested cumulative topology/diff/selection ceiling. |
| `--call-work N` | 200,000,000 | Structural/query/extension call ceiling. |
| `--outside-work N` | 200,000,000 | Per-owner ceiling inside remaining global WORK. |
| `--max-cuts N` | 4 | 1..4 selected cut records: port/target-occurrence pairs in production/both; legacy interfaces in controls. |
| `--min-leaves N`, `--max-leaves N` | 4, 128 | 2..128, with minimum no greater than maximum. |
| `--max-macros N` | 6 | 1..16 selected changed macros. |
| `--max-candidates N` | 256 | 1..256 raw candidates per cut/epoch; goal mode also bounds cumulative goal records plus planner probes. |
| `--subset-bits N` | 6 | 1..6; first min(N,recipes) macros. |
| `--max-subsets N` | 64 | 1..64 ascending masks; nonclosed masks skip explicitly. |
| `--orders N` | 2 | 1..2 dependency-valid order controls. |
| `--reference on\|off` | on | Separate whole-target union control. |
| `--expected-start N`, `--expected-target N` | absent | Optional nonnegative checked input-score assertions. |

Resource values are positive finite uint64, excluding UINT64_MAX. Chart solves
capture remaining global WORK; branches do not refill it. Source limits are 1M
nodes/4M edges; chart/profile limits are 1M states/products/patterns, with 4M
profile choices. Outside limits are 4096 rows, 1M products and 1M context edges.
Reported provider reservations stay below16GiB. All failed prefixes remain paid.
The per-closure node/edge controls do not increase global WORK, time, provider,
cut, candidate or macro allowances. Captured membership witness edges do not
consume the closure edge inventory; their full traversal is separately WORK-metered.
Planning completion is not numerical/root completion: inspect the separate flags.
Declines distinguish production cap from unsupported/canonical cases and missing
dependencies. Overflow and refused prefixes retain their error/cost meaning.

Input admission charges observed record prefixes immediately, including partial
loads. Qualified parser and merger kernels do not expose complete internal WORK
counters; bytes, copies, wall time and provider costs remain separate evidence.
Validation/finalization and persistent-set radix visits are bounded and reported,
not disguised as Fitch-cell WORK. Final owner snapshots overlap phase metrics;
do not add them again as work or elapsed time.

Invalid CLI exits2 before opening the report. IO/semantic failures and leaks fail.
A valid unsupported, capped or no-lowering result can exit0: inspect
`endpoint_summary.stop`, `complete`, `capped`, `value_exact`, bounds and completed
membership records. UINT64_MAX denotes unavailable values; flags govern their
authority. `search_exhausted` remains false. `retirement.all_owned_roles_retired`
is enforced, and budget rows report drained owned roles. The report's finite
coverage supplies no global optimality, arbitrary expressiveness or biological
improvement certificate.
