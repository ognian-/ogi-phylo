# Larch3 direction: steer SPR toward affordable chart recombination

For direct production proposals and coherent outside-response queries, follow
[GRAMMAR-NATIVE-SEARCH-DIRECTION.md](GRAMMAR-NATIVE-SEARCH-DIRECTION.md).
It extends this direction and supersedes SPR-only producer assumptions while
retaining the finite-span, coherence, ownership and verification contracts.

## Status and priority

This is the new Larch3 research and implementation direction. It supersedes
[RS-DIRECTION.md](RS-DIRECTION.md) wherever that document's priorities, search
assumptions or completion gates conflict with this direction. The older document
and results remain historical evidence. Do not continue expanding the RS line as
an independent goal, and do not treat completion of its controller tiers as the
scientific delivery criterion.

The motivation is a correction to the research premise supplied by the user:
the larch2 implementation underlying the RS documents rejected neutral SPR drift
moves, so its apparent plateaus were higher than necessary. It also exhausted
memory by materializing full trees during SPR instead of operating on fragments.
Those implementation failures are not evidence that a broader RS architecture
is needed to escape correctly implemented SPR.

The central opportunity is **cross-tree recombination inside a shared grammar**.
SPR explores individual trees and generates compatible shared structure; merging
productions exposes combinations that no individual trajectory necessarily
visited. The chart optimizes over that span. Research should find SPR steering
that produces valuable, affordable chart inputs. Partitioning and regrafting
make this work scale; they are not the primary source of search quality.

> SPR generates shared structure; merge unions it into a grammar; the chart
> solves and certifies over the span; tension indicates where its value may be
> concentrated; partitioning keeps chart work affordable; and explicitly scoped
> brackets record what the computation actually proved.

This document authorizes no campaign count or new goal by itself. The main
thread should use it to select substantive deliveries. Do not modify unrelated
C/frontend/backend directions as part of adopting it.

The active scientific suite is **startmat and d1–d4**. Retire seedtree from
optimization campaigns and benchmark targets; retain only useful cheap
regression fixtures and historical evidence. Apparent saturation is a research
priority decision, not an unrestricted optimality claim.

The clean-room d1 context-restart delivery reached a checked 11,870 / UA 0 from
11,875, with only 16 new grammar nodes and 34 edges after union. Both exact
charts certified the enriched span; additional chart score gain was zero.
Initial tau-only selection missed the productive zero-tau smaller contexts.
The [automatic enrichment delivery](AUTOMATIC-ENRICHMENT-PLAN.md) now finds
11,870 without supplied target IDs, retains bounded structurally diverse
outcomes, and exposes pattern preparation plus seed-only witnesses before a
full chart. Its seed-basis arm obtains a one-unit chart gain, 11,871 to 11,870;
primary-only outputs also obtain it. Extra retention gives no further gain in
the matched exact-basis control. d2–d4 retain 493, 9,371 and 14,247 under the
declared bounded searches.

The [bounded native round](docs/NATIVE-ENRICHMENT.md) now joins those seams in
scripts and machine sessions, publishes independently owned grammar/tree pairs,
carries prior incumbents and refreshes targets on the edited family. Two d1
rounds retain 11,870 with independently checked whole scores and exact charts;
the second grows by 13 nodes / 28 edges without a score gain. Complete bounded
rounds remain distinct from capped or sampled context convergence.

Descriptor-free structural pricing now covers actual two/four-tree startmat
grammars with 426/873 alternative groups, taking about 11/19 ms and 1.2 MiB
scratch. Counts and histograms agree with an independent raw-wire calculation;
raw derivation multiplicity is not a frontier prediction. Full startmat chart
admission and whole-owner peaks remain unqualified. Next calibrate partition-
local chart work and coexistence, measure conditional complementarity and admit
grammar growth by verified yield/cost. The ordinary optimizer's automatic
admission policy remains separate integration work. Persistent dominance,
proved-regret restriction and automatic re-carving remain unfinished. The
normal merger's degenerate-unary refusal gives an explicit source-preserving
fallback. Seedtree remains retired from active scientific targeting.

## Terminology and representation contracts

### Grammar objects

- **DAG / grammar:** a compressed set of trees. In the intended labeled grammar,
  nodes are `(clade, cg)` pairs and productions are alternative combinations of
  children. One complete coherent derivation is a **parse**, representing a tree;
  all permitted parses form the **span**. SPR output collections and their
  merges are grammars, even though each SPR step searches a particular tree.
- **Clade:** a subtree's exact leaf set. For labeled grammar merging, identity is
  essentially `(clade, cg)`, with exact equality and production semantics checked;
  equal clades alone do not authorize merging incompatible labeled branches.
- **cg:** a node's character state relative to the reference. MAT protobuf stores
  changes along edges rather than necessarily storing the full state at each
  node. Canonicalization and optimal-label tie handling must be explicit when
  comparing or deduplicating grammars from different trajectories.
- **UA:** universal ancestor, supplying the reference/root boundary state. Its
  attachment cost is counted exactly once under the selected score convention.
- **Witness / realization:** a concrete coherent tree with an independently
  checked whole score. A reported witness upper bound always comes from such a
  tree, never merely from a grammar minimum, relaxation or partial row.
- **Comb:** a caterpillar resolution of a polytomy. Its fixed-label score is a
  baseline for the declared normalization, not automatically the free-label
  optimum. Preserve original clade leaf sets and provenance separately: artificial
  comb clades must not be mistaken for natural partition boundaries. “Destroys
  natural clades” here means obscuring natural grouping/provenance, not permission
  to change original leaf sets silently.
- **DAG-level binarization:** conversion to the binary productions required by the
  relevant chart/tension kernel, handling unary and N-ary productions and the UA
  boundary explicitly. State whether it preserves the declared span or introduces
  binary refinements. Added nodes, edge costs and label freedom must be pinned;
  a changed family or score convention requires a new comparison scope.

Every production must remain acyclic and combine disjoint child leaf sets that
cover its parent clade; reference, leaf observations and hard constraints stay
unchanged. Structural sharing is never permission for inconsistent leaf coverage.

The current compact RS expression representation is not automatically identical
to this labeled `(clade, cg)` grammar. Inventory the existing representations and
make their conversion/identity contracts explicit before reusing a kernel.

**Grammar union needs a precise meaning.** Union of productions at shared nodes
retains all input parses and may additionally permit mixed parses. That closure
is the desired recombination opportunity; it need not equal the literal set union
of the input tree sets. Distinguish it from a disjoint root-OR union that preserves
exactly the input spans. Neither operation may invent per-site mosaics that have
no coherent whole-tree derivation under its declared grammar semantics.

### Scores, families and certificates

- **Fixed-label score:** score of the supplied characters on the selected tree.
- **Free-label score:** minimum over valid per-site internal placements on that
  topology, including the specified UA boundary. Fitch/context/tension work uses
  this freedom where declared. Pin which score a chart or comparison actually
  optimizes; fixed and free scores can differ even for the same topology.
- **Family `F`:** the reachable trees under a particular grammar, scaffold and
  per-part grammars, constraints, original observations and score convention.
- **`U_best`:** best checked witness score retained across the run. This is an
  upper bound on the unrestricted optimum. Keep the witness available even if a
  later family restriction excludes it. `U_best` never increases merely because
  the current grammar is restricted.
- **`U_F`:** best checked witness known to belong to the current family. This is
  the upper end of a family bracket. It can worsen after restriction if its old
  witness is excluded. Preserve the incumbent path when useful to avoid this.
- **`LB_F`, bracket and gap:** a valid lower bound on the optimum of `F`, the
  interval `[LB_F, U_F]`, and its width. Gap zero certifies that family's optimum
  when both ends have the required currentness, membership and score checks.

A family lower bound is **not** a lower bound on the unrestricted optimum. The
supplied seedtree observation, family LB 1,635 while a 1,616 tree exists outside
that family, demonstrates the distinction. In particular, `[1635, 1616]` cannot
be called a family bracket by borrowing an outside-family witness. Report
`U_best` and `[LB_F, U_F]` separately. Re-carving changes the family and invalidates
bound transfer unless an explicit relation justifies it.

An exact score-only chart result can certify the family optimum value without
having emitted a checked attaining witness. It does not by itself update `U_best`
or `U_F`. A global incumbent outside `F` may be used as a cutoff for finding
improvements; pruning every member then establishes “no member beats this cutoff,”
not that the family optimum equals that outside score.

### Chart, frontiers and profiles

- **Chart:** exact DP/branch-and-bound over the declared whole span, retaining
  coherent tree choices across classes. It computes the minimum parse score when
  complete and can materialize optimal topologies under explicit output caps.
  This is within-grammar optimization, complementing SPR's trajectory search.
- **Frontier:** live cost-vector states at a node in the relevant chart pass. In
  the supplied terminology its width is the number of distinct live class
  row-keys. Also record the number of coherent frontier candidates when that is
  a separate dimension; row-class count alone must not hide a candidate explosion.
- **Patterns / active patterns:** alignment-site patterns on which alternatives
  actually differ. Keep their weights and the common/inactive baseline exact.
  Full observation coverage remains required even when work uses active patterns.
- **Classes / row-key compression:** equivalence classes of cost behavior induced
  by patterns. Store one vector per equivalent row class where valid. Compression
  must preserve weights, admissible states and all conditional costs needed by
  the consumer. Class compression is a representation operation, not permission
  to choose incompatible branch alternatives independently for different classes.
- **B&B trim / incumbent UB:** sound pruning with a checked incumbent and valid
  bounds. Tie pruning must match the goal: an improvement-only query can discard
  equality, whereas collecting neutral/diverse witnesses may need equality kept.
- **Score-only / materialize / lazy chart:** value computation, bounded witness
  construction, and deferred construction of objects that pruning may eliminate.
  Avoid full-tree construction for candidates or branches that will be discarded.
- **Profile:** class-level cost/content realized by a branch or coherent choice;
  branch granularity, not independently editable site choices.
- **Profile dedup:** removal of genuinely equivalent alternatives for the stated
  interfaces and objective. A hash or equal current total alone is insufficient.
- **Profile pinning / moves:** class masks or column-choice edits. These are not
  the primary search vocabulary: independent class surgery can amputate the joint
  freedom that makes chart recombination useful.
- **Dominance:** an alternative can be removed without changing the optimum when
  another admissible same-clade alternative is no worse in every required class
  and boundary state, with coherent replacement choices. Cross-profile dominance
  generalizes this inside a chart. It is optimum-preserving, not necessarily
  span-preserving, and says nothing about keeping every equivalent topology.

### Tension, coupling and scalable families

- **Tension `tau`:** per-node/per-class dependence of the best branch choice on its
  surrounding state, measured as the spread between conditionally optimal and
  forced choices under a specified definition. High-tension nodes are **carriers**.
- **Tension map:** per-node tension and supporting scope/coverage; a steering
  signal for low-tension cuts and high-tension enrichment, not a proof of yield.
- **Coupling / coupling gap:** difference between the compatible joint optimum
  and composition of independently optimized pieces. State the compared families
  and boundary treatment rather than relying on the sign of an informal “gap.”
- **Carve / re-carve / frozen leaves:** clade partition within `[MIN, MAX]`, changing
  the selected parts, and leaves fixed in the scaffold because they belong to no
  part. Retain unresolved-original provenance for natural-clade selection.
- **Scaffold / fold / graft:** tree with parts excised; compatible reassembly of
  part choices; and the attachment operation. Together these define the family.
- **Seam / placement:** attachment regions between parts and reattachment of a
  whole part. Keep these available when useful, but do not prioritize their
  controller breadth over measured recombination value.
- **Response rows / composite LB:** per-part conditional minima plus the frozen
  contribution can give a cheaply and exactly evaluated family lower-bound
  relaxation. “Exact LB evaluation” is not automatically an attainable coherent
  whole-tree optimum. Mixed, partial or stale rows remain diagnostics only.

### Search operations

- **SPR / neutral drift / plateau:** prune-and-regraft, acceptance of score-neutral
  moves to explore equal-score topologies, and a local claim under a stated move
  neighborhood, drift policy and termination condition. A budget stop is not a
  plateau. Do not confuse a trajectory plateau with a grammar-span optimum.
- **Recombination:** a chart parse mixing alternatives from different trajectories,
  potentially creating a tree no trajectory visited. Verify the resulting whole
  witness and distinguish novelty beyond endpoints from novelty beyond all visits.
- **Context solve:** exact optimization of a target fragment inside a specified
  whole exterior with correct boundary coupling. It is both a scalable escape
  mechanism and a fragment yield oracle. With a fixed exterior it certifies only
  that context family, not all exterior alternatives of the larger grammar.
- **Grammar price probe / frontier mass:** a preflight walk of reachable grammar
  structure and available row-key metadata, predicting chart cost before a full
  chart is admitted. Exactness and linearity requirements are specified below.
- **Union / restrict / collapse:** declared enrichment of productions, restriction
  of alternatives, and selection of a retained coherent branch/realization.
- **Enrichment budget:** an outcome-union ceiling chosen for chart feasibility,
  counting structure and predicted frontier work rather than only seed count.
- **One-away swap / 2-swap / tuple / diverse candidate:** respectively one part's
  witness replacement, paired replacement, the joint assignment space, and choices
  drawn from diverse grammars rather than only their endpoint witnesses. These
  remain useful tools, not reasons to rebuild Architecture-B machinery wholesale.

## Correctness laws for grammar edits

Every edit is explicit about whether it preserves the span, preserves only the
optimum, or accepts bounded loss. Do not silently change an exact-union API into
an optimum-only compressor. Existing APIs and archive readers remain usable until
replacements have actual consumers and qualification; then remove retired paths.

### Enrich by grammar union

Union preserves all old derivations and can add recombinations. The true family
optimum cannot worsen. A verified new witness may improve `U_best` and `U_F`, but
union alone does not produce a better upper-bound witness. Recompute affected
bounds, response rows, class compression, tension and price metadata as needed.

With a fixed monotone lower-bound relaxation, union weakens or preserves `LB_F`.
Arbitrarily different bound methods need not show this numerical monotonicity;
correct family scope and validity matter more than an expected direction of change.

### Replace by union followed by proven dominance

Lift existing chart dominance to persistent edits only after mapping and validating
its actual implementation and interface. The supplied name
`chart_cross_profile_dominance` is a legacy/reference mechanism, not a claim that
Larch3 already exposes a suitable persistent edit API.

For a discarded coherent realization `a`, there must be an admissible retained
replacement `b` such that its conditional costs satisfy

```
for every relevant class c and admissible boundary state s:
    cost_b(c, s) <= cost_a(c, s)
```

For grammar-valued alternatives the required statement is: for each discarded
realization there exists a coherent retained replacement satisfying those
inequalities together. Selecting a different replacement independently for each
class can be unsound. Pointwise minima that are not jointly realizable do not
establish dominance. Include fixed constraints, reference/UA conventions and all
permitted contexts in the interface comparison. Current-context dominance must
not be promoted to context-independent dominance.

A true dominance prune cannot change the optimum in the proven scope, although
it can remove parses and change subsequent steering diversity. Preserve the best
checked witness externally. Do not run an expensive all-pairs dominance pass
unconditionally: use cheap indexing and bounded work, applying every proven prune
available within budget without claiming untested pairs are dominated.

### Collapse without dominance: prove and charge regret

A cold branch may be restricted without dominance, but this is a family change,
not a zero-risk optimization. A low current total or low tension is not a regret
bound. Compute a bound at the same attachment interface used by the context DP.

One conservative construction, when messages and constraints support it, is:
let `m_t(c,s)` be a coherent realization's message including the attachment edge
exactly once, let `A` be the old alternatives and `b` the retained coherent one.
For each class compute

```
delta_c = max over admissible s of
          max(0, m_b(c,s) - min over t in A of m_t(c,s))
R       = sum over classes c of weight_c * delta_c
```

A proof of these message inequalities gives a uniform additive regret bound `R`
for that replacement in any allowed exterior. The lower envelope can be an
optimistic relaxation here because that makes the upper bound conservative; it
must not be mistaken for a realizable dominance witness. Handle infeasibility and
infinity explicitly; loss of an admissible interface may mean unbounded regret.
This bound can be exact to compute without being the tightest possible regret.
A stronger fragment DP is welcome when its actual cost is justified.

For multiple edits, apply valid bounds sequentially against the then-current
family or prove a joint bound. Do not sum stale local spreads for overlapping
edits. Materialize and verify a feasible new family witness before publishing a
collapse if needed; a regret number alone is not `U_F`.

| Edit | Checked global `U_best` | Current-family witness `U_F` | Family optimum / comparable `LB_F` |
|---|---|---|---|
| Union/enrich | Unchanged until a better checked witness; then decreases | Unchanged or improves after witness checks | Optimum cannot increase; monotone-relaxation LB weakens or stays |
| Dominance prune | Preserved | Retain or reconstruct a checked equivalent/better member | Proven optimum unchanged; bound must match the edited family |
| Bounded-regret restriction | Preserved externally | May worsen if its witness was excluded | Optimum rises by at most proved regret; monotone-relaxation LB tightens or stays |

Bracket width is the resource traded for chartability, with separate accounting
for witness quality and family coverage. An affordable family with a five-unit
bracket can be more useful than an unchartable family. An exact optimum value,
an attaining checked witness and unrestricted optimality are separate claims.

## First implementation target: cheap grammar price probe

Before admitting a chart, walk the reachable grammar once, sharing DAG work.
Histogram per-node class-row-key widths; report at least total mass, maximum,
quantiles, the heavy tail and the nodes responsible. Include production counts,
branching, active patterns/classes and coherent candidate counts where available.
Do not enumerate parses or materialize trees to produce this report.
Use bounded/logarithmic histogram buckets and a fixed-size heavy-node list, or
linear selection for exact quantiles; do not add an all-node sort to the promised
linear pre-pass. Mark approximate quantiles as approximate.

The intended cheap complexity is `O(reachable grammar + inspected metadata)`.
It is genuinely linear in grammar size when row-key/class metadata already exists
and is bounded with that representation. Exact future frontier widths may require
DP, antichain construction or context propagation; those cannot be conjured by a
linear structural scan. Therefore distinguish:

1. Current exact/cached widths with matching grammar, score and class-model scope.
2. Structural estimates or safe upper bounds available without full chart work.
3. Missing information requiring a separately metered class/profile preparation.

Unknown is never reported as zero. Do not compute a full chart disguised as a
“cheap probe.” Tension similarly needs valid conditional information; report its
preparation cost and missing/stale coverage separately from the structural walk.

Start with frontier mass `sum_v width_v`, but also estimate merge products, vector
sizes, traversal multiplicity, concurrent live sets and scratch. Peak memory is
not determined by the histogram alone. Include immutable input/output coexistence,
owned observations, active charts, frontier buffers, output caps and worker
replication. Predict both total work and peak bytes; admit with a safety margin
and retain hard fallible allocation/work limits. Calibrate predicted versus actual
peaks and work on real runs rather than presenting an estimate as an OOM guarantee.

Invalidate/recompute affected metadata after edits, including ancestor, exterior
or shared-node effects. Re-carving, new observations, changed score conventions
or class models can invalidate wider scope. Reuse existing revision/dependency
mechanisms and small typed reports; do not build a new scheduler or proof registry.

## Steer SPR for useful shared structure

Use the performant ordinary SPR machinery with correctly accepted neutral moves,
source-removal reuse, destination bounds, changed-neighborhood handling and coherent
cache/promotion maintenance. Retain fragment/delta representations through candidate
scoring and grammar collection. Full materialization belongs at bounded witness,
publication or independent-check boundaries, not at every proposal.

First establish a correctly implemented SPR-plus-drift baseline. Record the drift
acceptance policy, neutral move counts, revisit/duplicate controls, seeds, cutoff
neighborhood, budgets and actual stop reasons. Neutral wandering is intentional
but bounded. Do not silently introduce worsening trajectory moves; any such policy
must be separately declared and budgeted. A strict-only run is a useful control,
not the main plateau claim. Comparisons with external optimizers require matched
inputs, score conventions, drift, stopping conditions and resource settings.

Steer several short trajectories toward complementary conditional branch content,
not merely many endpoints or independently chosen class states. Evaluate seed,
restart, drift duration, fragment size, trajectory sampling cadence and outcome
retention by downstream chart yield per cost. Reuse source sharing, deterministic
canonicalization and allocator/lifetime planning. Keep accepted raw observations
and constraints unchanged.

Count clades and labeled nodes separately: many `(clade,cg)` alternatives on a few
clades can still be expensive. Retain diverse useful intermediate states when
justified rather than materializing every visited whole tree. Budget retained
structure, coexistence and copying as well as trajectory CPU.

## Targeting and fragment yield

Pin the operational tension definition before comparing runs. One possible
steering statistic is worst admissible-boundary regret of forcing the incumbent
production instead of the best allowed production for that class. State which
production is forced, which conditional costs/states are included, how weights
aggregate classes, and whether the result uses an exact table or a relaxation.
This is an example definition to validate, not a claim about the existing legacy
implementation; per-class tension alone is not a coherent whole-tree gain.

Rank hot regions initially by `tension * class diversity`, with price, uncertainty
and overlap taken into account. Rank candidates for collapse by large predicted
mass, low useful diversity and low proven regret. These are steering heuristics,
not certificates. A production dominating all its current alternatives has no
current choice-derived recombination opportunity at that interface; this does not
prove future enrichment there can never help.

For a hot region:

1. Extract an owned or safely shared fragment with exact members and boundaries.
2. Run short, diverse, drift-enabled fragment SPR trajectories and collect their
   grammar structure under the enrichment ceiling.
3. Merge at branch/production granularity; apply proven dedup/dominance.
4. Price the proposed merged grammar, including affected outside/ancestor work.
5. Context-solve in the full selected exterior; verify any whole witness gain.
6. Admit useful unions under price, work and retained-memory budgets, then update
   the affected metadata and current family records.

An isolated fragment score can lose its apparent gain when grafted into context.
Use context-verified whole gain divided by projected incremental frontier work/
bytes as the exploitation signal. If a fragment is already a subgrammar of the
current grammar, a successful context solve may expose an existing improvement
without enriching at all; distinguish the operations.

**Do not require immediate strict gain from every enrichment.** That repeats the
neutral-drift mistake at grammar level. Two individually neutral changes can give
a strict joint improvement. Reserve a small explicit exploration budget for
context-nondominated, diverse neutral or currently worse alternatives, and test
promising pairs/tuples or their merged span. A no-gain solve against one frozen
exterior is not a global no-recombination proof. This reserve is bounded and
measured; it is not permission to accumulate every trajectory outcome.

Only perform class/profile manipulations that preserve complete coherent branches
or have a separate correctness proof. Do not pin, shuffle or splice independent
class choices as a shortcut to grammar search. Class compression and branch
comparison remain useful internal machinery.

## Partitioning and regrafting are scalability tools

Prefer natural clades with low measured coupling/tension at their boundaries,
subject to affordable chart mass. Preserve original construction provenance;
comb artifacts are not automatically good cuts. Use re-carving when the old
scaffold prevents useful search, but start a fresh family scope and recompute its
bounds. A better re-carved witness is meaningful; an old family's bracket is not
transferred by analogy.

Use exact boundary responses/context solves for part evaluation, and merge
compatible results coherently before whole verification. One-away, two-swap and
larger tuple searches are selected tools for a measured coupling problem.
Do not make an ever-larger tier catalogue or seam controller the delivery goal.

The supplied empirical starting envelopes are roughly 3–5k clades / up to 2k
leaves for affordable exact charting, and about one seed per 1–1.5k-leaf part at
scale. They are starting policies, not universal limits or complexity guarantees.
The price probe and actual execution determine admission. Predict normalization
size and explicit source-node caps too; raising a workspace cap does not silently
raise separately captured domain policies.

## Policy loop and integration destination

The ordinary sample/optimize/merge workflow, scripting/interpreter and machine
session should reach this same implementation through small compiled interfaces:

```
correct SPR + neutral drift -> compact trajectory grammars -> merge
    -> cheap price probe + available diversity/tension information
    -> bounded proven dedup/dominance -> refresh price
    -> rank hot enrichment and costly low-regret restriction candidates
    -> extract / short fragment SPR / merge / context-solve
    -> admit exploitation plus explicitly budgeted neutral exploration
    -> optionally collapse with a proved, recorded regret bound
    -> chart when projected work and peak memory fit
    -> bounded materialization -> fresh whole score / observations checks
    -> publish useful owned witness, update scoped bracket, repeat
```

The chart stays lazy and uses a verified SPR/context incumbent when applicable.
Score-only, no-improving-member, exact completion, output-cap truncation, budget,
cancellation, resource refusal and unsupported scope remain distinct outcomes.
Stop/resume preserves actual spending, retained grammar, witness provenance and
policy; it does not replay paid work under a refilled budget.

Reuse existing working fragments, grammar/merge/restrict, context solves,
compressed numerical kernels, buffers, machine sessions and publication tools.
Identify missing capabilities honestly instead of assuming the legacy names are
available in Larch3. Use libogi in shipped C++, explicit fallible ownership and
allocation, bounded scratch and local dependency invalidation. Expose safe
parallel units only after accounting for replicated frontiers and retained data;
do not fix memory pressure by introducing full-tree copies across workers.

Retire superseded source paths, duplicate wrappers and redundant reports as soon
as the direct workflow replaces their real consumers. Keep active compatibility
and historical archive support deliberate. Avoid new authority/registry layers,
large compile-time DSLs and evidence frameworks. Follow the existing
[verification policy](../ckit/VERIFICATION-POLICY.md): affected Release checks and
relevant sanitizer checkpoints, not compulsory broad profile repetition per edit.

## Measurements and a small honest edit record

Use existing result documents and concise operation reports. For each accepted
union, dominance prune, restriction or re-carve retain:

- The before/after family identity, score convention, observations/constraints and
  whether the span changed, the optimum is preserved, or regret was bounded.
- `U_best` with its checked witness; current-family membership and `U_F`; `LB_F`
  with its current scope, completeness and relaxation; invalidated quantities.
- Any regret bound and its coverage, including how sequential edits compose.
- Predicted and actual frontier mass/peak bytes/work, dominance removals, retained
  structure/copies, context solves, actual budget spending and stop reason.

Do not turn this into a growing proof ledger. A small typed result plus a durable
checkpoint and concise human-readable record is enough.

For scientific yield measure the best comparable trajectory endpoint `E` and best
checked chart witness `C`. Report `E - C` as recombination yield only when the
compared endpoints are in the chart family under the same scoring/constraints.
Also compare with the best retained intermediate trajectory tree. Call a witness
“never visited” only if the visit record supports it; otherwise say “better than
retained endpoints” or the narrower actual claim. Grammar closure can create the
novel topology; verify membership and the final original observations.

Separate trajectory time, merge/price/profile preparation, dominance, context
solve, chart score-only, materialization, whole verification and publication.
Track frontier high-percentile/maximum/live-schedule mass, active classes,
coherent states, whole-tree materializations avoided, peak/reserved memory,
copying and worker count. Report chart yield per second and per retained byte
beside absolute witness quality. Feasibility alone is not recombination success;
zero verified yield is a valid finding, not grounds to fabricate a win.

## Historical observations supplied with this direction

These are motivating observations from the earlier work, not freshly reproduced
Larch3 results. Keep their original dataset, score conventions and implementation
limitations attached; reassess targets against the corrected SPR/drift baseline.

| Supplied observation | Implication and qualification |
|---|---|
| Neutral SPR moves were rejected; full-tree SPR materialization OOMed | Repair drift and use fragments before inferring search limitations |
| Startmat monolithic chart reached about 101 GB; crown about 10.8k classes | Preflight price and measure concentrated mass before admitting a chart |
| Seedtree family LB 1,635; a 1,616 tree exists outside it | A family certificate cannot certify unrestricted search or transfer across carves |
| Chart recombination reported a 21-unit seedtree gain | Optimize for novel mixed parses, not only endpoint improvement; re-establish the comparison after drift repair |
| Re-carving reported about 11 units of gain | Scaffold/family caps matter; re-carve changes certificate scope |
| Whole-part seam placement reported about one unit at at most 1,000 taxa | Keep seams available, but do not prioritize them without current measured yield |
| Profile pinning tier at least 59,793 versus joint 59,715; roughly 79 units of reported joint freedom | Independent class surgery can lose the desired freedom; the displayed thresholds alone imply at least 78 units, so pin exact paired conventions before quoting 79 as exact |
| Seedtree census about 575k parses but only 12 minimum topology classes | Many derivations can buy little additional useful diversity; dedup and topology caps matter |
| Marginal recombination yield reported to decay roughly logarithmically with outcome diversity | Test a budgeted policy that trims the costly tail and enriches tension carriers; do not elevate the fit to a universal law |

Do not reinstate old numerical RS/startmat milestones as evidence that current
correct SPR has plateaued. Establish the current verified baseline, then ask what
additional chart yield remains and what SPR steering buys that yield affordably.

## Delivery order for the main thread

1. **Baseline and inventory.** Confirm neutral-drift acceptance and fragment-based
   SPR in the ordinary workflow; pin scores, grammar identity and actual chart,
   compression, tension, context-solve and persistent-edit capabilities. Keep
   matched controls and identify retired RS-only work without expanding it.
2. **Price before chart.** Ship the cheap probe, bounded preparation fallback,
   realistic work/peak prediction and hard admission limits in the normal API and
   scripting path. Compare predictions with actual affordable runs.
3. **Demonstrate the objective.** Use d1–d4 to show how automatic context and
   trajectory enrichment changes downstream chart yield relative to corrected
   SPR endpoints and retained intermediates. Use startmat for scaling and cost
   controls. Independently verify attained winners; honest zero-yield results
   should steer the next scope.
4. **Steering and persistent edits.** Add branch-level dedup/dominance, the
   fragment-in-context yield oracle, tension/diversity targeting and bounded
   neutral exploration. Add collapse only with a proved regret contract and
   family/witness accounting; test complementary neutral alternatives together.
5. **Scale the same loop.** Use partitioning/regrafting and re-carving where the
   price demands it, then evaluate startmat and proportionate 20C controls with
   realistic coexistence, node, work and worker limits. Preserve cheap probes and
   useful checkpoints even when exact charts are refused.
6. **Integrate and simplify.** Make the working sample -> SPR -> merge -> price ->
   chart -> verified witness loop the supported path. Retire displaced code and
   document remaining scientific/scale limits. Algorithmic evidence and useful
   end-to-end behavior take precedence over RS tier-count completion.

A substantive delivery should improve verified witness quality, measured chart
recombination yield/cost, a real scalability limit, or make this direct loop
usable and simpler. More RS reports, controller tiers or unchanged-family closure
alone do not satisfy that purpose. Production/release qualification and broader
non-ML parity remain separate work; do not claim them from a family optimum.

## Measured fixed-exterior delivery: d4 14,245

The native fixed-exterior chart and whole-graft path now implement the regional
yield interface. Exact original-column outside-mask multiplicities survive
inside-pattern compression; current-witness clades, observations and attachment
are checked before whole publication. The ordinary interpreter and machine
session expose bounded same-clade Source variants and optional context
restarts through `chart_context`. See the
[implementation/result plan](AUTOMATIC-ENRICHMENT-PLAN.md) and
[caller guide](docs/NATIVE-ENRICHMENT.md).

D4's retained 14,247 endpoint improved to **14,245 / actual UA 0** by charting the
union of the original grammar and three retained trajectories. Native and frozen
independent charts agree; independent whole scoring and old-production
retention pass. This two-unit gain is below the retained component minima,
not evidence of a never-visited topology or unrestricted optimality.

The new regional path was then tested from 14,245 on eight clades with matched
chart-only/enriched controls. It retained that witness; random restarts were
round- or trial-capped. D1 retained 11,870. A matched 204-leaf startmat region
hit the boundary-preparation work cap before chart initialization, after costly
whole-witness assignment/verification. These outcomes motivated the next work:
retained near-optimal local restart seeds, a sorted observation-name join, and
shared immutable witness/outside preparation across a bounded portfolio.
Follow with complementary disjoint enrichment and useful retained local-family
diversity. Preserve the distinction between exact family closure and incomplete
search; widening all caps is not the remedy for avoidable preparation work.

The [external delivery record](../ogi-phylo-results/coupled-context-chart.kbzok7nq/RESULTS.md)
contains input hashes, policies, measured costs, independent checks and the
22 affected Release/ASan/UBSan qualifications. Seedtree was not used.

## Shared-witness portfolios and retained restart seeds

The sorted observation join, immutable whole-witness/ancestry preparation,
streamed outside-response batch and bounded warm restarts are now implemented.
`chart_portfolio` exposes up to eight explicit regions through the native API,
ordinary interpreter and machine session. Every region uses the original frozen
witness. One owned best survives later refusals; overlapping gains are not added
and no union or rebase occurs implicitly. See the
[caller guide](docs/NATIVE-ENRICHMENT.md) and
[implementation plan](AUTOMATIC-ENRICHMENT-PLAN.md).

Matched controls preserve d4 14,245/UA0, d1 11,870/UA0 and startmat 59,454/UA2.
D4 warm starts complete 32/40 descents versus 8/40, while costing 19.196 s versus
14.889 s overall. D1 completes 8/10 versus 7/10 and costs 5.594 s versus 8.736 s
in this single comparison. These are productivity/cost observations, with no new
lower score or claim that a capped search is exhausted.

Startmat now completes the shared response and both scoped charts, then publishes
both regional whole outputs. The new portfolio separates whole-publication
allowances from local chart/search limits: an independent long-invariant
regression reproduces the former coupling and passes after the narrow repair.
Legacy `chart_context` mapping remains documented. The final matched startmat
modes cost 65.262 s chart-only, 84.979 s random-only and 120.485 s warm-plus-random;
all retain 59,454/UA2. Warm completes 4/10 descents versus 2/10 but pays 63.745 s
for whole publications, in addition to 41.130 s shared preparation. The shared
20-billion-unit phase ceiling is larger than the earlier refused 2-billion cap;
these runs do not establish an equal-cap speedup over that refusal.

Those measurements identified useful local topology/family retention without
whole-tree materialization for every alternative. Keep exact fixed-exterior Q,
finite ownership/work and fresh whole verification for selected arrivals. Then
explicitly combine complementary disjoint/neutral alternatives and measure
downstream chart yield. A portfolio exporting only the earlier tied best can
discard neutral diversity that a later chart needs. Reduce the measured streamed
outside-DP cost as well, without retaining dense node-by-pattern planes.

The [delivery record](../ogi-phylo-results/warm-context-portfolio.tlr_4zs0/RESULTS.md)
contains original controls and their preserved Native artifact, the final
publication retry, independent whole checks, Source/test reviews and the
26 affected Release/ASan/UBSan qualifications plus focused successor checks.
Family-optimum, whole-witness, completion and exhaustion claims remain distinct.
Seedtree was not used; the broader scientific enrichment and parity scope remains
unfinished.

## Owned local families and explicit joint choice

`chart_enrich` now retains local search outcomes and bounded neutral proposals
without whole-tree publication per outcome. It composes all requested proper,
pairwise-disjoint carrier families into one owned ordinary fixed-scaffold
grammar. Exact local Q remains tied to the original witness exterior; it has no
whole-UA or family-optimum authority. The existing `chart_free` makes the joint
choice and independently verifies its selected whole tree when affordable.
Raw internal labels normalize to reference, so mutation-record/sample costs
must not be read as Fitch scores. Existing eager commands remain compatible.

An independent control has baseline 12 and individually worse alternatives
13/13, but exact joint optimum 11/actual UA 3. This demonstrates coupling through
ancestral states even for disjoint carriers. The new composed span retains all
four coherent parses; no scalar marginal addition or unrestricted optimum is
claimed. Source and independent math/tests were reviewed separately, and thirty
affected Release/ASan/UBSan checks pass.

Real d4/d1 warm artifacts retain useful neutral diversity and chart exactly at
14,245/UA0 and 11,870/UA0. Their paired creation-plus-chart costs are
1.880 + 0.704 s and 2.843 + 0.756 s versus eager controls 3.000/3.813 s. These
single observations establish no general speed guarantee or new lower score.

Startmat creates its reusable 6.21 MB grammar in 55.936 s with zero repeated
regional whole publications, versus 116.633 s eager. The eager control remains
59,454/UA2. A separately capped 20-million-work chart probe produces no witness;
there is no full-family optimum or new startmat tree. Independent raw-wire
checks establish original observations, baseline topology membership and that
every admitted alternative preserves the exact outside scaffold. All owned
artifacts survive Source/witness/preparation retirement and reload.

The next dominant cost is shared outside preparation (40.907 s here), followed
by baseline checks (9.938 s); local emission/composition cost only 0.008/0.214 s.
Target carrier-variable original patterns with sound inactive constants, and
investigate an affordable exact joint chart over the connecting scaffold and
retained alternatives. Preserve honest refusal, ownership and scope boundaries;
no monolithic-chart or biological-gain gate is required.

See [the delivery record](../ogi-phylo-results/retained-local-families.j0hgrjsq/RESULTS.md)
and [caller guide](docs/NATIVE-ENRICHMENT.md). Broader scientific enrichment and
non-ML parity remain unfinished. Seedtree was not used.

## Active original classes and exact connecting-scaffold joins

The preceding preparation/scaling frontier is now delivered. `chart_enrich`
defaults to original classes variable inside edited carriers, with exact
inactive cost from private fresh whole-baseline checks. Full preparation is a
control and MODE0 skips outside DP. `chart_join` solves the admitted real FAMILY
over the connecting scaffold and all retained port alternatives, using exact
fixed-tree min/argmin profiles. It adds one offset, preserves coherent choices
and reference-UA, and never adds regional Q values. A strict winner expands
through real family edges and passes fresh whole assignment/verification.
Resource caps and exact nonwinners preserve the owned checked baseline with
explicit producer/value/whole scopes.

Matched startmat outside preparation falls from 41.354 to 1.725 seconds; family
creation falls from 56.660 to 16.551 seconds, with byte-identical output and zero
regional whole publications. The 46,597-node family charts exactly at 59,454
using 2,136 active nodes, 593 projected patterns and 6,323,641 owned kernel bytes.
The joined operation costs 11.939 seconds including fresh baseline checks.
These are single paired observations, not general timing guarantees. The native
root closure diagnostic is one while independently measured whole actual UA is
two. No new lower score is claimed.

d1 and d4 also chart exactly at their incumbents, 11,870/UA0 and 14,245/UA0,
matching ordinary full chart controls. Original observations, whole scores,
literal records, exact family membership and every alternative's fixed scaffold
were independently checked. Active/full local Q values agree and family bytes
match for all three datasets. Source and independent mathematical reviews are
separate; 34 affected Release/ASan/UBSan checks pass, with failures and narrow
repairs retained in the [delivery record](../ogi-phylo-results/active-scaffold-chart.dn86ox0b/RESULTS.md).
No monolithic startmat chart was repeated, and seedtree was not used.

Next use this affordable exact join in ordinary enrichment rounds, choosing new
disjoint carrier families and conditional diversity for measured profitability.
These particular spans contain no gain below their incumbents; local capped
searches remain incomplete and richer Source/unrestricted optima are unknown.
Spend the saved preparation work on useful new alternatives, preserve finite
admission/ownership, and independently verify selected whole improvements.
Avoid new controller/authority layers or an assumed biological-gain gate.

## Ordinary retained-family rounds and productive next coverage

The affordable active-pattern/scaffold machinery now runs through ordinary
enrichment when an incumbent is supplied, including bounded admission and the
sample/productive-SPR/merge handoff. Automatic finite-prefix selection matches
proper original witness clades and selects disjoint structural-coverage and
seeded-exploration carriers. One private genuinely fresh baseline/shared witness
serves selection, enrichment and exact joint choice. Whole-Source chart/tension
passes are no longer prerequisites. Eager bootstrap and explicit reference
controls remain usable.

The exact value belongs to the retained fixed-scaffold family RF. Publication
unions Source, RF and checked best through the normal merger and preserves the
original Source span; that wider union has no claimed optimum. Bounded workflow
completion means owned RF, exact join and required union completed. It does not
mean optional local search or capture exhausted its neighborhood. Conditional
external-response retention stays a finite preference, separate from topology
identity and strict descent. New steering requires a fresh frame.

Automatic frozen-policy runs retain d1 11,870/UA0 in 6.138 seconds and startmat
59,454/UA2 in 13.184 seconds. d4 improves 14,245 to **14,244/UA0** in 3.064
seconds using disjoint 71- and 32-leaf carriers. Independent whole four-state
checks, original leaf/reference equality, literal-record checks and symbolic
universal Source-span preservation all pass. The real d4 producer handoff
admits a gain round and a neutral round, then stops at its two-round cap with
14,244/UA0. No regional whole publication or full startmat chart is required.
The published union's optimum remains unknown.

These are single measurements under the recorded inputs and limits. The d4
gain is already a single-context gain, not a demonstrated recombination bonus.
Response preference on/off reaches the same scores; startmat's tested two
windows add no distinct-response extras. Forty-one unique affected cases
qualify per Release/ASan/UBSan profile, with focused successor checks and
preserved status/reporting failures. Source and independent mathematical/test
reviews remain separate. The obsolete unused one-shot checked-witness helper
is removed; the shared private session is the maintained implementation.

Next prioritize profitable new disjoint windows and finite conditional-response
alternatives, carrying actual admitted Source/best forward and measuring yield
per work/copy/ownership cost. Extend that frontier with bounded global-chart
feedback into enrichment and admission, as detailed in the
[next-frontier scope](AUTOMATIC-ENRICHMENT-PLAN.md#next-frontier-enrichment-guided-by-whole-dag-chart-feedback).
At finite checkpoints, measure the actual proposed accumulated Source + RF +
checked-best union, including alternatives outside the current ports. RF-only
chart costs and optima remain explicitly narrower facts. Calibrate predicted
incremental global frontier work and peak storage from actual complete/partial
observations and refusals; use that signal with measured yield to steer carrier
coverage, SPR trajectories, retention and admission. Preserve finite neutral
exploration and useful search/publication when global feedback is unavailable.
Bound cumulative checkpoint overhead; censored prefixes are not measured final
costs and unavailable feedback never means zero cost.

Test feedback off/on under pinned comparable allowances on startmat and small
controls. Prefer full-DAG charting when captured work/memory admission permits;
select partitioning/re-carving from observed cost or explicit uncertain estimates,
not leaf count alone. A successful restricted full-sample family does not prove
the accumulated Source fits. Restrictions/dominance must retain their declared
family and proof/regret scope, with original Source and checked best preserved.
The existing bounded window/RF fallback is usable; general automatic re-carving
remains separate unfinished work.
Report whether an exact untruncated full-DAG solve actually completed; resource
emptiness and local caps never become optimum or exhaustion certificates.

Avoid repeated unproductive coverage and preserve explicit neutral-growth,
search and chart limits. The bounded global-feedback implementation and first
measurements are delivered below. No full-chart completion, timing win or
biological gain is compulsory. Broader enrichment and non-ML parity remain
unfinished.
See the [delivery record](../ogi-phylo-results/ordinary-scaffold-round.i64s0uke/RESULTS.md),
[implementation plan](AUTOMATIC-ENRICHMENT-PLAN.md) and
[caller guide](docs/NATIVE-ENRICHMENT.md). Seedtree was not used.

## Actual whole-Source checkpoints feeding enrichment

Global feedback now runs through the ordinary native admission and existing
`merger_enrich` surface, with off/observe/steer modes and finite checkpoint
cadence, count, work and coexistence limits. It charts the actual accumulated
Source + RF + checked-best candidate using full original observations. Global
costs and values never borrow RF scope. A complete exact solve may publish a
fresh whole-assigned, independently verified Source-member witness. Resource
refusals preserve useful retained-round completion and checked best. No new
controller, persistent authority layer or Source-pruning API is introduced.

Observed complete costs calibrate uncertain next-batch estimates; censored or
pre-call refused costs remain unavailable as final estimates. Pressure can
narrow carriers/outcomes, choose a seeded first carrier and defer further neutral
growth after a finite reserve. The optional seeded-first policy retains the
same bounded prefix and matching/disjointness checks and is not a promise of a
new carrier. Captured invocation controls, applied trial controls and next-policy
predictions have distinct public rows and exact availability meanings.

Pinned d1/d4 runs complete global Source charts at 11,870/UA0 and 14,244/UA0.
Both startmat modes independently verify **59,447/UA2** with identical best
bytes. That improvement is already in the producer's sampled baseline, with
zero committed SPR moves; no extra chart or feedback score gain is claimed.
Observe costs 81.697 seconds, attempting three rounds/admitting two; steer costs
67.326 seconds, attempting two/admitting one before explicit feedback deferral.
Its second proposal actually uses one carrier/two outcomes and seeded-first
exploration instead of two/three. These are single observations with different
deliberate enrichment spending, not a fixed-work performance guarantee.

Startmat's full-Source probe initializes 14,966 patterns on 62,369 nodes and
119,880 edges, then reaches the two-billion-work cap while seeding, before a
root value or lower bound. It takes 3.942 seconds with about 133 MiB RSS and a
125.4 MB conservative private-provider high-water sum. The 2 GiB chart-owner
limit is not exhausted. Actual live candidate checkpoints also stop during
seeding. Full-DAG unpartitioned startmat completion remains unproved; a work
cap does not prove a partition is necessary. Complete small controls and useful
censored steering are different results.

All 46 affected Release/ASan/UBSan cases qualify, with separate Source/test
reviews and preserved narrow frontend-contract repairs. Independent checks
confirm original leaf/reference states, whole TOTAL/actual UA, literal records,
owned reload and universal original/producer Source-span preservation. See the
[delivery record](../ogi-phylo-results/global-chart-feedback.66cpmi3j/RESULTS.md).

Next profile and reduce actual Source seeding work and redundant row preparation,
then declare a calibrated finite experiment that reaches relaxation and full
frontiers when affordable. Continue measuring conditional-response and fresh
window yield per paid global cost, with the checked 59,447 incumbent. Keep
partitioning as a cost-based fallback; persistent dominance/restriction proofs,
automatic re-carving and broader non-ML parity remain unfinished. Seedtree was
not used.

## Whole-Source seeding and exact startmat completion

Ordinary reference-UA charts now seed one complete real Source parse, retaining
all named leaves, rather than preparing every alternative node before root
closure. Recursive single-production proofs permit deterministic inner seed
rows to serve as complete singleton frontiers. Exact binary Fitch and four-state
unit-edge reductions reduce repeated arithmetic. All Source alternatives remain
in relaxation/full-frontier/root enumeration; original patterns, weights,
reference-UA and coherent choices are unchanged. Fixed-exterior/profile seeding
and reuse retain their established fallback. Explicit reference controls and
requested/effective/readiness/cost diagnostics remain available.

The actual accumulated startmat Source (63,245 nodes, 128,866 edges, 29,903
columns, 14,966 patterns) completes unpartitioned under a newly declared
allowance of 60 billion chart WORK and 2 GiB for the owner. Its exact span minimum is **59,447**;
the owned witness independently scores **59,447 / UA 2** with original observations,
reference, literal records and Source membership checked. First parse 59,449
improves to the already known carried score; there is no new biological gain.
The relaxed 59,208 lower bound belongs only to this Source span. It is not an
unrestricted-tree lower bound.

The process takes 311.310 s, peaks at 587.1 MiB RSS, closes every Source node and
observes maximum full-frontier width 2. Chart WORK is 44.220 billion, including 27.813 billion
relaxation, 11.268 billion frontier and 5.089 billion seed work. Solve takes 261.921 s and whole
publication 48.090 s. These are single observations. No matched full legacy
startmat run was made; at the same old 2 billion cap both modes still stop during seed,
although optimized reaches 31,430 states versus 13,426. Small complete d1/d4
controls retain 11,870 / UA 0 and 14,244 / UA 0 in 1.167/1.718 s versus 2.169/3.472 s
reference. Fifty affected cases qualify per Release/ASan/UBSan profile, with
separate Source/test reviews and a preserved cap-oracle failure repaired only
in its first-parse expectation.

Next implement retained chart repair across additive Source enrichment, alongside
reducing obligatory relaxation work for callers that need only an exact coherent
value. Keep explicit policy and honest missing-bound/tension flags; retain eager
relaxation where those rows are required. Also reduce dense row preparation/copies
and whole publication cost. Use this actual global cost with
new productive windows/productions and finite checkpoint cadence. Full-DAG
charting fits this Source; future Source growth still needs measured admission.
Partitioning remains a cost-based fallback, while persistent restrictions,
automatic re-carving and broader non-ML parity remain unfinished. See the
[delivery evidence](../ogi-phylo-results/source-chart-seeding.hcq3pczr/RESULTS.md) and [caller guide](docs/NATIVE-ENRICHMENT.md).

## Next frontier: incremental alternative insertion and repair

The scope below defines retained work across actual SPR -> merge -> chart
enrichment generations. The first implementation is described after the
acceptance requirements; within-solve singleton reuse remains distinct from
these checked inter-generation updates.

Initially support additive ordinary reference-UA grammars with unchanged named
observations, reference, original columns, pattern masks/weights and objective.
Use the normal merger publication boundary and an explicit checked mapping of
retained nodes, child groups and productions. Preserve all old productions and
their parses. Canonical node folding can admit new cross-products and must be
handled explicitly. Unsupported changes require an explicit cold fallback or
refusal, with no incremental-completion claim.

Retain coherent frontier rows and valid Source-qualified choices. Evaluate new
productions and affected combinations, including a cheaper derivation of an
already known profile. Repair must reconsider previously losing combinations
that can become best after child costs decrease. Propagate through actual parent
dependencies and stop coherent propagation only when the complete profile-to-
minimum-cost result is unchanged. Unchanged row count or root score is insufficient.

Keep coherent and relaxed/tension validity separate: an alternative dominated
under the aggregate coherent objective can still improve a per-pattern relaxed
row. Repair those channels independently, or mark affected results unavailable
until a fresh bounded computation completes. The old exact root value becomes
only an upper bound after additive enrichment; new exactness requires completed
repair. A completed coherent solve may certify its exact root value even when
optional relaxed/tension rows remain unavailable. Preserve a separately checked
owned incumbent throughout partial, cancelled or refused repairs.

Integrate reuse into the ordinary enrichment and machine-session paths, with
explicit cold controls and useful fallback. Account for mapping, row/version
repair, copies, coexistence and retirement under finite cumulative budgets.
Old snapshots must remain valid until all surviving choices are safely owned or
translated; output witnesses must survive chart and Source retirement. Keep the
mechanism local to the existing chart/merger interfaces and libogi storage.

Qualify against independent tiny-grammar oracles and fresh cold solves on the
same final grammar, then d1/d4/startmat enrichment sequences. Compare exact
profiles/costs, objective values and independently checked Source-member
witnesses; tied representatives need not be byte-identical. Record actual reuse
and paid update cost separately from initial construction. No fresh score or
timing win is compulsory, and an incomplete cold comparison proves no equivalence.
Detailed delivery and acceptance requirements are in the
[implementation frontier](AUTOMATIC-ENRICHMENT-PLAN.md#next-frontier-retained-chart-repair-across-enrichment).

### Implemented: retained repair across additive Source publication

Ordinary reference-UA charts now accept checked additive Source extensions through `chart_extend(SESSION,SOURCE)` and the Native extension API. The mapper verifies the reference and named leaf observations, complete child-clade partitions, and concrete images of every old node, group and production. Canonical folds may introduce new cross-products; equal counts or hashes establish no reuse.

Repair retains coherent profiles and appends immutable versions when an existing profile becomes cheaper. Parent dependencies therefore preserve valid historical choices while reconsidering previously losing products. A direct leftmost-delta-group iterator visits affected products: earlier groups select old options, the pivot selects a new or cheaper option, and later groups select all options. Folded and new nodes rebuild their local products. Complete profile-to-minimum-cost equality stops coherent propagation; all current UA alternatives are closed before exact root authority returns.

Coherent repair and per-pattern relaxation remain separate. Optional relaxation can be disabled without disabling exact coherent solving or verified whole export. An earlier optimum supplies an upper bound after enlargement, never a new lower bound. Pending repair cannot materialize a current witness; relaxed/tension facts require their own current computation.

### Limits and next cost frontier

Updates currently require a completed ordinary owner and an unchanged observation/pattern/objective basis. Profile/fixed-exterior updates, deletions and other unsupported edits require an explicit cold operation or refusal. Owned snapshots and translated choices permit old Source retirement; verified whole outputs remain independent of chart lifetime.

The next cost work is mapping and snapshot copying, safe retirement of historical row versions, optional relaxation, and whole publication. Measure these costs while steering useful new productions. This implementation does not complete automatic restrictions, re-carving or broader non-ML parity.


### Actual additive sequences and ordinary integration

All nine complete warm/cold comparisons across the three d1/d4/startmat normal-
merger generations match every proper node's full profile-to-minimum-cost result.
Independent checks confirm original leaf/reference states, literal records,
whole four-state TOTAL/actual UA, Source membership and preservation of all prior
Source parses. Owned scores remain 11,870 / UA 0, 14,244 / UA 0, and 59,447 / UA 2.
Old Source providers retire after rebinding; outputs survive merger retirement.

Startmat's first update costs 1,518,164,101 chart WORK including mapping/remap/
repair, versus 16,379,924,105 cold, and reuses 61,380 nodes. The second costs
61,025,995 versus 16,402,955,551 cold. Its final Source has 63,249 nodes and
128,888 edges. Optional relaxation is explicitly off: coherent exact values are
available, while relaxed bounds/tension are unavailable. The 214.118 second
process includes three cold controls, full semantic inspection and publication;
it is not a standalone warm timing or a timing ratio.

Actual two-call ordinary sequences also retain the checkpoint across invocations,
with explicit family reingestion. Startmat calls take 89.971 / 64.482 seconds;
chart-work deltas fall from 16,407,041,552 to 93,509,217. Whole publication/checking
still consumes substantial time. Next avoid redundant publication when a checked
owned incumbent already attains the new exact value, with current Source/basis
proof retained; reduce mapping/snapshot copies and plan bounded retirement of
historical row versions. Restrictions, re-carving and non-ML parity remain
unfinished. No fresh biological win or unrestricted optimality is claimed.
See the [delivery and qualification](../ogi-phylo-results/incremental-chart-repair.he2w9i0o/RESULTS.md).

All 55 affected cases qualify per Release/ASan (leaks enabled)/nonrecovering
UBSan profile. Source and tests have independent frozen reviews; actual reporting-
scope failures and narrow test-only successors are preserved externally.


## Bounded interacting-clade startmat experiment — 2026-11-21

Eight separately bounded single-clade producers enriched two nested/sibling
clusters against one frozen Source and checked witness: parents have 236/219
leaves, with disjoint children of 59/38 and 78/37. Selection used Source
alternative pressure matched to actual witness clades. Normal union accumulated
2/4/8 calls while preserving the complete original Source. Fresh full-DAG cost
controls admitted each following stage; no partition or restriction was used.

The Source grew from 63,249 nodes / 128,888 edges to 63,419 / 129,521. A bounded
256-draw host control finds 131 distinct whole topologies, including 123 outside
the original Source span; universal containment confirms all eight local-family
spans survive the final union. These are sampled novelty counts, not exhaustive
or uniform topology counts. All four same-generation warm/cold comparisons agree
on complete proper-node mask-profile/minimum-cost frontiers. Independent original
leaf/reference, literal-record, four-state TOTAL/actual-UA, Source-membership and
source-containment checks pass. Every exact Source value remains 59,447 / UA 2.

The three retained updates cost 91.165 / 83.587 / 66.123 million chart WORK versus
16.461 / 16.511 / 16.544 billion cold. Native mapping/adoption plus repair takes
0.727 / 0.739 / 0.704 seconds versus 28.389 / 29.147 / 29.623 for cold initialization
plus solve on the same inputs. These single observations exclude loading,
inspection, comparisons and whole publication. Owner peaks remain about 790 MiB
under the captured 2 GiB allowance. Optional relaxation is off throughout.

Maximum width stays two, with 19 width-2 proper nodes at every stage. This
establishes cheap growth and genuine topological novelty, while leaving actual
wide-response-frontier capacity untested. Acquisition/retention is the next
constraint to isolate: all eight neutral capture banks hit their 32-attempt
count limit; only three outcomes are retained per call; warm-parent searches
start 3/8 requested restarts before their effective two-billion-WORK limit.
Other searches also remain bounded/incomplete. No search exhaustion or fresh
biological improvement is claimed.

Next expose the existing Native response-aware retention policy to manual
chart_enrich and run a matched-budget on/off control. Measure response novelty
before retention, after retention and after merge, so generator coverage and
retention loss can be distinguished. Keep chart ceilings fixed until genuinely
wider frontiers stress them. Existing restrictions/re-carving/non-ML parity work
remains separate. Production and Native binaries are unchanged; the previous
55-case Release/ASan/UBSan qualification is retained, not rerun for this experiment.
[Detailed experiment and evidence](../ogi-phylo-results/startmat-richer-dag.ro2gojn8/RESULTS.md).


## Matched response-aware startmat retention — 2026-11-21

Sixteen bounded acquisitions compare the existing Native response-retention
preference OFF/ON on identical frozen Source/witness inputs, clades, seeds and
finite policies. All eight pairs match observed scalar trajectories, per-start/
warm-input reports and non-timing fields of the serialized `search` row.
Optional retention/response reports differ. Rejected-proposal sequences are not
exposed. The external caller changes only the preference flag; production
remains unchanged. OFF reproduces all three preceding cumulative Source files
byte-for-byte.

ON records 386 bank-relative comparisons, including 92 distinct events and four
selected-distinct extras in the 38/37-leaf child calls. These are not globally
unique-response counts or a retention-loss denominator; OFF metrics are
unavailable. Two emitted families change. Final ON has 63,419 nodes / 129,523
edges versus OFF's 63,419 / 129,521. All six cumulative full-DAG cold charts are
exact at 59,447 / actual UA 2, with maximum width two and nineteen width-two
proper nodes. Equal scores and widths do not establish equal dictionaries
between arms, nor an unrestricted-tree optimum.

All eight same-generation retained/cold comparisons finish and agree on every
proper-node mask-vector/minimum-cost dictionary. All six retained updates are
incremental, with 66.12–91.17 million WORK versus 16.46–16.55 billion cold, about
0.71–0.76 seconds for mapping/adoption plus repair, and an owner peak around
790 MiB under the unchanged 2 GiB allowance. These single observations exclude
loading, inspection, comparisons and whole publication. Independent original
observation/reference, literal-record, four-state TOTAL/actual-UA, Source-member,
prior-Source-span and complete local-family-span controls pass. The caller
passes affected Release, ASan/leak and UBSan controls; a genuine earlier caller
diagnostic failure and its narrow reviewed repair are preserved externally.
The existing production qualification is retained rather than rerun wholesale.

The next bounded frontier is a semantic bridge for the two changed child calls:
compare complete ON-family, OFF-family and incoming-DAG dictionaries at explicitly
mapped carrier alternatives, then after union. Map Source identity and original
pattern coordinates; equal taxon sets or runtime IDs alone are insufficient.
Separate new mask keys, cheaper existing keys, already represented semantics
and minimum-cost deduplication. Individual selected-endpoint signatures are
needed to attribute mask-only versus cost-only changes; current counters do not
supply that decomposition.

All sixteen capture banks hit the 32-attempt count limit; warm-parent calls start
3/8 restarts at the two-billion-WORK ceiling. Other searches also remain partial.
After the semantic bridge, test capture/restart allocation at held budgets if
justified. There is no evidence here requiring larger chart ceilings or a default
policy switch. Full RS and non-ML parity remain unfinished.
[Detailed experiment, qualification and evidence](../ogi-phylo-results/startmat-response-retention.0qd7sfm8/RESULTS.md).


## Chart-response bridge at startmat — 2026-11-21

Complete mask/minimum-aggregate-cost exports resolve the scoped emitted-response
question.
For the 38/37-leaf child ports, OFF and ON have the same two mask keys; each
adds one key to the selected incoming Source port. ON lowers the secondary
key's weighted inside cost 75→69 and 65→64. Four isolated normal unions preserve
those dictionaries exactly. In the actual final cumulative unions the 38-leaf
cost becomes 67 in both arms, while 37 leaves remains 65 OFF/64 ON. Equal width
histograms therefore hid a real cost difference. Primary/secondary label fixed
mask keys rather than cost rank.

Both emitted parent dictionaries, and the compared final parent dictionaries,
are identical complete mask/minimum-cost functions. The carrier advantage does
not change the first-parent response in these tested lineages. All eleven
full-graph charts complete exactly at 59,447 with fixed 200B WORK/2 GiB owner,
relaxation off. A fresh independent whole check confirms the unchanged input
witness TOTAL 59,447/actual UA 2; no new whole witness is published here.

Bindings follow actual original producer-selected Source edges and actual
family parent/group alternatives. Frozen exterior-hole proofs and conditional
context membership complement fourteen exact node-key/production-preserving
embeddings; stored-genome aliases alone do not establish placement. All vectors
share an independently reconstructed 14,966-class/29,903-site original basis.
The external inspector passes 36 independent complete-dictionary comparisons
under Release/ASan-leaks/UBSan, including full 256-cell/row pages and 64 requests.
Production remains unchanged. Selected endpoint signatures were not captured,
so emitted dictionaries cannot attribute gains to particular retained extras.

Next steer feedback with new/cheaper responses that propagate through the first
parent/ancestor path, using explicit current Source slots and the original
pattern frame. Capture individual selected signatures; keep a bounded allowance
for topological exploration within equal response classes. Test a held-budget
propagation preference or parent/sibling context enrichment before increasing
chart ceilings. Reuse the existing repair machinery and small typed reports;
full RS/non-ML parity remains unfinished.
[Detailed semantic bridge and evidence](../ogi-phylo-results/startmat-response-bridge.loo3mujz/RESULTS.md).

## Selected endpoint capture and propagated Source responses — 2026-11-22

Optional response capture now exposes each final delivered local endpoint's
complete root-mask vector and one weighted aggregate inside minimum. The
original observation classes include inactive and invariant columns; an
explicit original-site-to-class map keeps their coordinates interpretable.
These class IDs belong to the endpoint preparation, rather than an ordinary
chart's pattern ordinals. Endpoint topology and historical contextual `Q`
remain separate from the aggregate inside value `B`.

The native joined callback is delivery-only: it observes the selected primary
and extras after retention, with independent finite ownership/work limits.
It neither changes search/retention ranking nor enumerates rejected proposals.
Callback views expire on return; separately owned payload copies retain no
live boundary or verification authority. Resource, sink or file refusal is
reported independently of the primary family delivery; semantic contradictions
still refuse the affected delivery.

The existing authored grammar accepts an optional final response-file path:

```larch3
chart_enrich(FAMILY, SOURCE, WITNESS, "ROOTS", SEED, MODE[, STARTS[, VARIANTS]][, "RESPONSE_FILE"]);
```

For example, with valid disjoint Source-runtime roots:

```larch3
chart_enrich(family, source, witness, "12,27", 17, 2, 8, 8, "selected-responses.txt");
```

`--enrich-response-bytes N` supplies a finite file ceiling, default 64 MiB,
with at least 8192 bytes required for a file. Publication uses a temporary
file and refuses replacement of an existing destination. Read the explicit
capture/file completion and refusal fields, including the final
`scope=delivery_only` marker. A published partial diagnostic file supplies no
complete-capture claim. `chart_enrich` continues to publish a grammar without
a selected whole tree, family optimum, TOTAL or actual-UA receipt.

Admitted `merger_enrich` workflows can separately compare actual ordinary
Source functions before and after retained chart repair. Each selected root
is observed at its actual incoming parent/clade ports. A port function takes
the minimum aggregate baseline for each complete original-pattern mask vector
over **all** alternatives in that child group. Comparison also observes the
actual parent node and bounded incoming ancestor paths; UA is an exact scalar
observation with zero profile/row counts. Every old mapped preimage contributes
to the before function. Genuine checked embeddings and complete chart/basis
readiness establish the comparison; dimensions, generation tags and stored
genome aliases do not establish placement or equivalence.

Enable typed comparison through the existing CLI controls:

```text
--enrich-global-feedback observe
--enrich-feedback-response on
--enrich-feedback-update incremental
--enrich-feedback-fallback refuse
```

Use the ordinary command in scripts, the REPL or framed machine sessions:

```larch3
merger_enrich(FAMILY, BEST, BUILDER[, INCUMBENT], SEED, ROUNDS, TARGETS, OUTCOMES);
```

The global mode defaults to `off`; response comparison is separately opt-in.
`off`, zero checkpoint count or zero total checkpoint WORK disables the global
operations. `observe` measures the bounded response without changing subsequent
proposal/admission policy. `steer` can prefer roots whose port change survives
at their actual parent, alongside existing cost-pressure controls. Preferences
apply within the existing ranked candidate prefix and bind the actual candidate
Source; they are carried forward only with that admitted Source. Batch ancestor
changes report co-observations, without causal per-proposal gain attribution.

An enabled comparison may explicitly prime a missing retained baseline before
the first proposal. This baseline is paid from checkpoint count, cumulative
checkpoint WORK, session calls/work and chart ownership limits, while preserving
the first-round reservation. A completed retained baseline can be reused. The
prime is visible in reports and creates no new whole-score receipt.

Native response defaults bound eight roots, sixteen slots, two ancestor hops,
four branches, sixty-four observations, 512 normalized rows per function,
100,000 patterns, two million inspected/stored cells in each respective ledger,
32 MiB private reservation and 256 million cumulative prepare/finish WORK.
Workspace capture may narrow these limits. Embedding work and comparison work
share the response ledger; checkpoint accounting charges prepare once and the
additional finish delta once. Session/chart limits never refill. Intentional
hop/branch coverage can yield an available measured prefix marked `path_capped`;
resource exhaustion or interruption leaves the response unavailable and grants
no propagation preference. Such missing measurements are never treated as flat.

Response equality does not erase topology exploration. With multiple selected
slots, the default response policy reserves one for bounded seeded exploration;
a single-slot policy alternates the seeded route without enlarging its prefix.
The separate existing `--enrich-response-diversity on|off` controls local
retention preference. Whole-score authority remains with completed scoped
charts and freshly assigned, independently verified whole witnesses. Both
`observe` and `steer` can retain such a checked checkpoint winner under the
existing admission rules; response novelty alone supplies no score gain,
unrestricted optimum or affordability guarantee for wider frontiers.


The comparison stages its checked maps and retires each after copying its
bounded coordinates or baseline banks. It reserves each local query against
the remaining shared private arena, with checked map-owner/header headroom;
there is no fixed half-arena split, uncharged external scratch or increased
32 MiB/256M WORK default. Original graphs remain immutable and live through
finish. This implementation uses the existing numerical chart repair.

[Qualification and bounded startmat evidence](../ogi-phylo-results/chart-propagation.ftoctmia/RESULTS.md).

Measured closure: startmat's two same-cap comparisons completed with2 and1 new
child-port profiles, all blocked at their parents. Capture neutrality and all
six full endpoint signatures independently pass; the checked59,446/UA2 winner
comes from ordinary bootstrap SPR before feedback. The next enrichment target
is the coupled parent/sibling context, retaining the existing ceilings and
seeded topology allowance. See the linked evidence for exact scoped claims.

## Bounded coupled parent contexts: implementation contract

A fresh, complete, Source-bound comparison can find a changed child-port
response whose actual parent function stays flat. Opt-in parent focus then
requests the actual matched parent clade, including the triggering child's
sibling groups. The parent's own siblings remain in the fixed exterior.
Selection rechecks the child/parent/clade edge, proper inner parent, sibling
groups and strict clade growth. It matches the complete parent clade to the
current W using exact reference, named leaves and original observations;
stored internal genomes and taxon counts cannot establish this placement.
An unmatched parent is omitted, never replaced by a larger W LCA. Existing
family search retains the whole sibling context at its actual incoming W
attachment. Manual `chart_enrich` ROOTS remain strict about overlaps.

Enable this separate policy with `--enrich-feedback-parent-context on` under
`--enrich-global-feedback steer` and `--enrich-feedback-response on`.
Parent focus defaults off; its Native policy defaults to two requests and a
128-leaf ceiling. `--enrich-feedback-parent-leaves N` supplies a positive finite
ceiling, narrowed by existing workspace, context, selection/regional extraction,
boundary and local-search limits. It can deliberately exceed the ordinary child
band, but raises no hard cap, chart allowance, provider limit or WORK budget.
`off` and `observe` do not change producer selection; observe can report
suggestions. Planning also requires retained mode, room for at least two
selected candidates/prefix entries/attempts, and no explore-first bypass.

Requested parents are protected/coalesced within the same combined prefix of
at most64 candidates. Low ordinary nonrequested entries may be displaced;
an ordinary seeded exploration opportunity is preserved. Actual W matching,
deduplication, disjointness and existing finite attempt/WORK limits still decide
which contexts run. A planned request is neither a matched carrier nor a search.

After searching P, measure the incoming grandparent/group FAMILY envelope over
all P/P-prime alternatives. A new alternative can improve that envelope while
the old P vertex stays unchanged. Historical request-root bits join each trial's
selected/focused/searched/completed parent records to remapped response slots;
they confer no causal per-proposal credit or cross-generation identity. Exact
Source loans transfer only with the admitted candidate and retire with that
frame. Rejected, stale, unknown or resource-capped comparisons cannot steer.

Reports separate suggestions, eligibility, matching, selection, paid search
prefixes and bounded completion. Available response prefixes remain limited to
their declared coverage; missing measurements are not flatness proofs. Local
and joint chart results remain relative to their represented families. This
policy guarantees no gain, full search, affordable frontier or unrestricted
whole-Source optimum; whole TOTAL/actual-UA authority still requires the
existing independent witness checks.

`parent_eligible` counts structurally eligible request records, including a
duplicate later marked `duplicate_parent`; `parent_in_prefix` counts distinct
admitted parents. Read operative ceilings from the invocation policy. A trial
that never evaluated feedback carries unavailable default payloads, which grant
no policy or Source authority; produced decisions report their captured ceiling
or the additionally narrowed ceiling of an active parent loan.

## Endpoint reconstruction and controlled grammar-edit studies

### Purpose and connection to grammar-native discovery

Develop a bounded retrospective feature: given a baseline grammar and two
comparable trees, describe their structural differences as replayable grammar
edits, establish which edits current operators can express, and measure their
individual and joint score responses and complete computational costs. Use the
results to design a subsequent target-hidden grammar-native search experiment.
This section specifies a proposed delivery, not an implemented command or a
new campaign/goal allocation. It complements
[GRAMMAR-NATIVE-SEARCH-DIRECTION.md](GRAMMAR-NATIVE-SEARCH-DIRECTION.md), retaining
that document's coherent-parse, typed-interface, exactness and ownership rules.

Two endpoints reveal changes sufficient to reproduce a target. They do not
recover the original optimization history, identify a unique decomposition or
shortest path, or show that every target change was individually beneficial.
Reconstructing a known answer is useful intervention evidence; discovering an
improvement without that answer is a separate experiment.

The latest startmat continuation supplies a concrete motivation. Complete scan
pools by opportunity were 1, 1, 2 and 30, with useful-response counts 1, 1, 2 and
28. Both exploratory commits were uncontested; the broader pools appeared after
the two exploratory slots had been consumed. Across scanning, 32/34 comparisons
reported new masks relative to their actual Current child unions, without a
retained score gain. These are scoped row events, not 32 globally distinct
responses. This neither demonstrates ineffective novelty ranking nor proves
that an omitted structural edit caused the plateau. It motivates separating
proposal coverage from the timing and information used to spend exploration.
[Actual scope and measurements](../ogi-phylo-results/startmat-geometry-response.ott5mt9v/RESULTS.md).

The study should answer distinct questions:

| Question | Required evidence |
| --- | --- |
| Can the representation express the known improvement? | One coherent target derivation in a checked constructed grammar. |
| Can existing bounded operators produce it? | Successful lowering and replay, with unsupported differences enumerated. |
| Which additions supply numerical value? | Complete response, current outside demand and retained-root comparisons. |
| Which additions need one another? | Feasible conditional subset/bundle interventions against a common baseline. |
| Can ordinary search find and select them affordably? | A separate target-hidden discovery/allocation comparison with complete costs. |

### Freeze the problem as `(G0, S, T)`

Use `G0` for the baseline grammar, `S` for the starting TREE and `T` for the
target TREE. Reserve `A` for an edit set. Bind immutable input identities and
declare original observations, reference/UA convention, objective, constraints,
normalization, providers and finite limits before scientific execution. A simple
two-tree user form derives `G0` as the single-tree grammar of `S`; an optional
existing `G0` studies the optimizer's actual retained state. Make that choice
visible in the report.

`S` must be a checked member of `G0`. Independently score both endpoint
topologies on every original column, including invariant contributions and
actual UA. Check the exact named observation universe, aliases/condensation,
reference and weights. Equal sequences do not authorize collapsing different
sample identities. Compare leaf sets through one exact named universe; handles
from different stores are not interchangeable. Hashes may prefilter exact
comparisons but do not replace them.

The score of `S` is not necessarily `V(G0)`, the minimum over the grammar. `G0`
may already contain `T`, or a different parse as good as or better than `T`.
Record those outcomes separately from missing target structure and generated
gain. With only a checked starting witness and incomplete Source chart, retain
the witness upper bound and available grammar bounds; do not invent `V(G0)`.

Topology identity means exact rooted named child partitions under the declared
normalization. Pin the biological root and synthetic UA boundary separately.
Optimizing the root character state is not permission to relocate an exterior
attachment. Preserve hard polytomies and actual edge costs; a binary refinement
is a different family unless a specific conversion proves otherwise. Different
internal assignments or mutation annotations alone do not establish a useful
topological difference. Keep target topology, endpoint assignment and archival
payload/provenance as separate objects.

Choose genuinely distinct endpoints. In the latest startmat price/response
comparison the entry and published TREE bytes coincide, despite DAG growth;
that pair has no nontrivial endpoint transformation to explain. Endpoint-only
analysis also omits retained grammar alternatives absent from the best TREE.
The `G0` comparison is needed to expose this distinction.

### Structural difference, construction and operator lowering

Compute exact common clades, target-only clades and changed child partitions.
Common clades provide candidate boundaries, not independent score components.
One clade can have several typed placements or canonical nodes, and a node's
partition may differ even when its leaf set agrees. Preserve full productions,
attachment scope, observations and origin information throughout.

Build missing target structure child-before-parent. A changed partition needs
the appropriate new compatible node/production; do not mutate an old node's
fixed partition. Emit a bounded prerequisite graph and recipes referring to
semantic clades/partitions and their captured interfaces. Bind those recipes to
actual Current node/group/edge coordinates at each replay prefix. Saved trial
views, numerical frames and runtime IDs from another owner or generation are
not portable replay authority.

Provide two separately labelled construction paths:

1. **Direct target construction/reference union.** Introduce target productions
   through a complete valid construction and prove target containment. Ordinary
   whole-tree merger ingestion already supplies a useful end-state control,
   including root partitions outside regional patch support. Its canonical
   scientific projection is not an archival, prefix-preserving graph copy.
   Report its mapping/payload contract accurately; retained regional production
   replay must keep its existing exact old-payload/span preservation contract.
2. **Existing-operator lowering.** Lower supported differences into THREE/FOUR,
   donor JOIN and donor FRAGMENT requests. Preserve every required whole donor
   family and recheck canonical sufficiency, actual origins and typed placement.
   Report what was expressible, refused, already represented or left untested.

These paths need not produce equal grammar spans. Source-anchored connectors,
different internal genomes, sufficient reused nodes and full retained donor
families can enable different additional coherent parses. Target containment
or equal scores alone does not prove language equality. Compare complete
functions or spans only where the declared finite domain supports that claim.

Current direct patches require attached strict proper regions and particular
binary skeletons or exact-cover donor families. Clade presence alone does not
supply an admissible donor. Report whole-root/no-proper-interface changes,
nonbinary productions, missing donors, incompatible coverage and insufficient
canonical collisions explicitly. Do not invent a synthetic wrapper or salted
identity to bypass an unsupported interface. A whole-tree reference union is
not itself a regional patch priced through a single frozen outside response.
[Patch contracts](include/ogi_phylo/native_grammar_patch.hpp),
[ordinary merger](include/ogi_phylo/merge.hpp).

An edit to a shared canonical cell may affect several incoming contexts. A
fragment import that attaches to every matching context is not interchangeable
with a single-port edit. Establish the actual footprint and exterior invariance
before using the one-cut formula; otherwise enlarge the declared interface or
repair/solve the full coherent grammar. Failed normal merger additions poison
their owner. Use existing private staging and destruction contracts, without
assuming rollback or introducing a transaction framework.

### Replay obligations and the two score trajectories

Keep explicit replacement-tree paths separate from additive grammar replay.
A valid selected TREE path may temporarily worsen. A dependency-valid grammar
insertion order does not by itself specify such a path, and materializing the
best parse at each grammar prefix does not measure a tree-space score barrier.
Declare the allowed tree moves and selected realizations if studying that
additional trajectory; finding a shortest tree path is not an initial goal.

For grammar replay, let `G_A` be the precisely defined grammar after feasible
edit set `A`. With unchanged objective and all old parses retained:

```text
V(G_A) <= V(G0)
g(A) = V(G0) - V(G_A) >= 0
```

If the final grammar contains `T`, its exact value is at most both `V(G0)` and
the independently checked score of `T`. It may improve on both endpoints by
coherent recombination. Report that bonus separately from merely importing the
better endpoint, and separately from any pre-existing Source-span advantage
over `S`. A capped solve may retain a checked target witness without certifying
the enlarged span minimum.

Target containment requires one complete coherent derivation matching `T`'s
normalized named topology. An inventory containing every target clade somewhere
is insufficient. Construct an actual Source-edge selection, emit and verify its
literal witness, compare its full named topology/observations with `T`, and
perform the required fresh assignment and independent whole-score check.
An independently reassigned target need not pass literal Source provenance or
all-genome equality against its imported representative. The existing sampler
verifier checks that stricter contract; do not weaken it into an implicit
topology-only membership test. [Sampling contract](include/ogi_phylo/sampling.hpp).

Identical fully defined final grammars have identical exact values, irrespective
of insertion order. Order experiments measure intermediate gains, acquisition
and reuse costs, and what fits before a budget stop. Different final values
require explaining different resulting productions/canonical closures,
compatibility, refusals or incomplete evaluation. They are not evidence of an
intrinsically order-dependent exact value for the same grammar.

### Feasible counterfactuals and interaction

An edit may require a clade or production created by another edit. Its singleton
gain is then undefined at `G0`, not zero. Enumerate prerequisite-closed feasible
subsets, or condition comparisons on an explicitly constructed common
prerequisite set `P`, with `G_P` as the shared baseline. Distinguish atomic
production additions from operator-sized bundles; changing granularity changes
the interactions being measured. Do not silently include prerequisites in one
comparison and omit or double-credit them in another.

Pin each edit's complete production/family meaning at the counterfactual
baseline. Rebinding changes physical coordinates, not the declared edit. If a
Current-sensitive operator selects a different donor family, origin or set of
extra alternatives after another addition, record that changed meaning. Use a
fixed declared closure for an edit set, or label the result as an ordered
transition experiment and distinguish both orders. Different resulting
grammars cannot stand in for one symmetric set intervention without this
qualification.

For individually admissible and jointly compatible additions `e` and `f` at
that common baseline:

```text
g_P(A) = V(G_P) - V(G_P union A)
I_P(e,f) = g_P({e,f}) - g_P({e}) - g_P({f})
         = V(G_P union e) + V(G_P union f)
           - V(G_P union {e,f}) - V(G_P)
```

Positive interaction demonstrates more joint gain than the two separate gains
in this declared experiment. Negative interaction demonstrates overlapping or
less-than-additive benefit; it cannot mean an additive insertion removed an
earlier attainable winner. If two individually legal edits conflict canonically
or otherwise cannot coexist, their pair interaction is undefined. Separate
structural prerequisite effects, explicit incompatibility and numerical
complementarity. Pairwise tests do not exclude three-way or larger dependencies
and establish no general submodularity law.
Minimal productive bundles, where tested, are minimal only relative to the
declared candidate family and tested subsets.

Use exact grammar values for exact gain/interaction claims. If `V0 = V(G_P)` is
exact and a scoped evaluation supplies certified `L_A <= V_A <= U_A`, report:

```text
g_P(A) in [V0 - U_A, V0 - L_A]
I_P(e,f) in [L_e + L_f - U_ef - V0,
             U_e + U_f - L_ef - V0]
```

Intersect with known additive monotonicity where applicable. If the baseline
also has only an interval, propagate that interval rather than substituting a
witness value. An interaction sign is certified only if the whole resulting
interval establishes it. Unsupported, incompatible, cancelled, budget-capped,
unavailable and complete-no-gain outcomes remain distinct. A failed or censored
solve is neither zero gain nor evidence of interference.

### Response, propagation and cost observations

Against each actual Current and original basis, record the following together:

| Observation | Interpretation and limit |
| --- | --- |
| Target production coverage and coherent target membership | Expressiveness and replay progress; counts alone do not prove membership. |
| Complete `(B,M)` functions against all Current port alternatives | New masks, cheaper same-mask baselines, equal or dominated responses; not future-edit equivalence. |
| Current `H_R(M)`, attained outside witnesses or certified query bounds | Whether the present exterior can exploit the response; no stale-frame reuse. |
| Through-price `Q` and retained whole-grammar `V` | Separate a proposed realization's price from the benefit of retaining it alongside old alternatives. |
| First completely checked parent/ancestor where the change disappears | A scoped coupling/boundary hypothesis, not proof of permanent uselessness. |
| Feasible joint gain and conditional interaction | Evidence for a larger bundle/region under the tested baseline and granularity. |
| Attempts/opportunities before a productive candidate is available | Whether exploration is spent before informative alternatives can compete. |
| Preparation, repair, copy, retirement, ownership and publication costs | Whether the information and improvement are affordable in the real consumer. |

Numerical frames bind the actual grammar generation, placement, observations
and pattern basis. Reprice after relevant changes. Independent one-port prices
or scalar gains do not replace a coherent joint response for several coupled
ports. Parent propagation comparisons need compatible typed interfaces and
complete checked functions. Batch co-observations do not automatically provide
per-patch causal credit. Equal current responses remain ranking observations;
retain concrete editable alternatives and provenance for future refinement.

Charge synthesis, lowering, discovery, semantic/canonical validation, no-op and
refused attempts, imports, maps, outside/profile acquisition, copying, repair,
growth overlap, selected materialization, fresh assignment/verification and
publication. Include private trial owners, simultaneously live old/new snapshots
and their dependent loans. Keep original inputs immutable and reset dependent
owners before replacement.
Do not retain borrowed trial/function storage merely to make replay convenient.

Correctness counterfactuals share a mathematical baseline; selected replay
orders separately measure warm-cache behavior. Record cold preparation and its
amortization, cache state/dependencies, total and marginal WORK/time, provider
peaks and process RSS with their different scopes. Existing WORK counters are
not elapsed time or a complete count of allocations, zero-fill and validation.
Missing phase data is unknown, and the cost of an incomplete prefix is not its
completed cost. Keep root-coordinated build/memory limits and reserve native
measurements without competing builds; no new scheduling infrastructure is
needed.

### Retrospective explanation and prospective allocation

Retrospective target-derived edits are an oracle-assisted intervention family.
They can identify missing expressive support, demonstrate conditional numerical
value and reveal acquisition costs. They cannot establish that ordinary
grammar-native proposals will find those edits. A target-selected port, cut or
candidate pool leaks the answer even if the final ranking features omit it.

Freeze a subsequent policy and candidate-generation rules before a held-out
prospective comparison. Use Current-only structural/response/demand information
and declared seeds and limits. Compare target-derived interventions with random
valid proposals only under their accurately stated retrospective scope; for a
discovery claim, generate ports and candidates without target guidance too.
Using an earlier state from an endpoint case already studied provides within-case
validation. Hiding the target during that run does not erase information used to
design its policy. Report this separately from endpoint-independent holdout
results. Match controls by declared operator, region/interface size and
pre-evaluation cost estimates. Actual completed cost and target distance are outcomes, not
permitted hindsight filters. Preserve failed discovery and censored cases.

The immediate policy hypothesis is to collect a bounded wider/cross-port prefix
before spending neutral opportunities, or reserve one existing exploratory slot
for a later informative opportunity. Compare price, current response ranking,
bounded deferred allocation and a declared seeded-random control under the same
total allowances. Preserve priority for independently qualified strict gains.
Do not enlarge the two exploratory slots or refill attempts, WORK, time or
storage to make the comparison favorable.

Retain only bounded owned descriptors/functions needed by that consumer, rather
than full speculative Sources for every candidate. Charge the bank and all
abandoned work. Current adoption invalidates numerical authority where
dependencies changed: rebind recipes, recheck compatibility and refresh selected
prices before use. A provisional pooled score is not an adoption certificate.
The study must establish whether this extra acquisition amortizes; delaying
admission can also cost useful search progress.

### First delivery and experimental sequence

Implement a small consumer using existing merger, patch, profile/outside,
retained-chart repair, ownership and publication facilities. Its inputs are a
frozen `(G0,S,T)` case and finite study controls. Its outputs are a bounded
structural/prerequisite description, supported replay recipes, explicit refusal
and coverage results, selected owned witnesses, and response/cost records.
Choose concrete command/report integration during implementation. No general
patch compiler, shortest-path solver, universal deletion/rollback mechanism,
learning framework or authority registry is required.

1. **Finite exactness control.** Reuse the existing finite 4-versus-3 response
   control and weighted counterpart, with independent whole four-state scoring.
   Add explicit checks for prerequisites, neutral pairs, overlapping benefits,
   stale frames, invalid coverage, hard polytomies, root refusal, canonical
   collisions, caps and owner cleanup.
   Cross-check direct construction, supported lowering and complete cold/root
   repair in the explicitly finite domain.
2. **Historical explanatory TREE pair.** Seedtree may be used as a cheap
   retrospective/regression example. This exception does not restore it as an
   active optimization benchmark or require a new lower seedtree score.
3. **Focused real d1 study.** Freeze the archived 11,875 plateau grammar/start
   and checked 11,870 target. Start within one or two valid protected interfaces
   and a small set, normally four to six, of declared bundles. Enumerate every
   feasible prerequisite-closed subset of that small set; evaluate selected
   valid replay orders for cost. If the full difference requires more bundles,
   report that inventory and untested coverage rather than claiming exhaustive
   attribution. Include the whole-target union control. The known five-unit
   improvement does not require a pairwise recombination bonus: one large graft
   can already attain it. [Existing d1 delivery](D1-CONTEXT-SEARCH-PLAN.md).
4. **Early startmat scaling check.** Prefer an archived exact 59,447 span/start
   and the later independently checked 59,446 target, freezing actual artifact
   identities and comparability at execution. The
   [propagation delivery](../ogi-phylo-results/chart-propagation.ftoctmia/RESULTS.md)
   records the later bootstrap improvement. The earlier
   [global-feedback delivery](../ogi-phylo-results/global-chart-feedback.66cpmi3j/RESULTS.md)
   can also supply a control where sampling improves a witness within an
   existing Source; do not assume that every endpoint score improvement required
   grammar enrichment. Bound cuts, bundles, outside queries, pairs and orders
   rather than attempting all combinations over the full difference. Retain
   all original columns, named observations, reference and constraints. No
   sampled-taxon proxy or mandatory complete large-union chart is implied; two
   input trees can already enable many coherent recombinations and exceed a
   chart budget.
5. **Target-hidden policy comparison.** After the explanatory findings, freeze
   a Current-only discovery/allocation comparison on a held-out case or earlier
   state. Test whether the supported edit family and allocation timing deliver
   better verified value or useful response coverage per complete charged cost.
   More new masks, successful replay or larger retained DAGs alone are not
   prospective search success.

Extend to d2/d3/d4 where they distinguish the resulting hypotheses; completing
every dataset is not a prerequisite for the first focused study. Existing
controls and archives avoid manufacturing a positive interaction or forcing a
new scientific score. The early startmat check keeps scaling relevant while
the small cases make interpretation and independent verification practical.

### Acceptance and interpretation

A case reported as complete target replay must contain a checked coherent target
derivation. Outside-domain real differences and partial replays must receive
explicit coverage/refusal results.
Check old-parse preservation, exact old payload where promised, target topology,
observations/reference, actual UA and every published whole witness on the
original columns. Validate small-domain values independently of the boundary
formula being tested. Compare retained repair with a cold solve where both
complete; do not turn a resource-capped control into an equality receipt.

Report per-prefix and final exact/bounded/unavailable status, prerequisite and
canonical expansion, operator coverage, tested subset/order coverage, numerical
frames, root gains, real costs and ownership drainage. Preserve actual failures
before narrow repairs and retry affected checks. Follow the shared verification
policy for implementation: focused affected Release checks and relevant
ASan/UBSan for ownership, lifetime, bounds or arithmetic changes. Documentation
alone requires no native build or scientific rerun.

A successful reconstruction demonstrates declared representability and checked
replay. A positive interaction establishes only the tested conditional family.
A policy improvement requires the separate target-hidden comparison. None
establishes unrestricted optimality, global saturation, a complete edit basis,
production readiness or guaranteed future gain. The desired advance is a small
affordable edit family and allocation rule whose usefulness can be assessed
from Current information, with retrospective endpoints explaining why it works.
