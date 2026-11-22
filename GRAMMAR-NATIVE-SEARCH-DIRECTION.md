# Larch3 direction: bounded grammar-native search

## Direction and scope

Search may propose bounded **production edits directly in the grammar**. SPR
remains a useful producer and a required comparison, but producing whole trees
and then merging them is no longer the exclusive search vocabulary. Candidate
edits include new compatible child partitions of an existing clade, joint
parent/child or sibling changes, and new intermediate clades. Each proposal
must preserve acyclicity, exact disjoint named-leaf coverage, observations,
reference/UA convention and declared hard constraints.

This extends [SPR-CHART-DIRECTION.md](SPR-CHART-DIRECTION.md), replacing its
SPR-first exclusivity where necessary. Its coherent-parse semantics, neutral
exploration, ownership, verification and cost discipline continue to apply.
The chart is independent of the producer: it minimizes over the finite span of
the supplied grammar, whether productions came from SPR, direct edits or both.
An exact span minimum is neither unrestricted-tree optimality nor search
exhaustion. Grammar union retains old parses and may enable mixed parses beyond
the literal input union; those coherent recombinations are part of the objective.

The present authorization is this durable direction and the first-stage tiny
exactness experiment. It does not initiate a campaign count, production outside
solver, large-data search or automatic optimizer policy switch. The
[declared first-stage plan](../ogi-phylo-results/grammar-native-exactness.62f4xx2c/TASK-PLAN.md)
sets that experiment's execution scope; its results are reported separately.
No timing win, new lower score or biological improvement is compulsory. Broader
non-ML parity remains unfinished; ML/NN is excluded.

## Exact one-edge regional query

Fix a grammar `G`, the original observations, positive integer pattern weights,
reference and unordered unit-edge parsimony objective. A regional realization
and an exterior realization are each coherent topology choices across **all**
patterns. Internal states may optimize independently by site; topology choices
may not. The region is a proper fragment attached through one edge, with the
edge charged exactly once.

For one pattern `p`, let `f_p(a)` be the conditional Sankoff cost at an endpoint,
excluding the attachment edge, `c_p = min_a f_p(a)`, and
`S_p = {a : f_p(a) = c_p}`. For an attainable endpoint with integer costs,

```text
min_a (f_p(a) + [a != s]) = c_p + [s not in S_p].
```

The unit edge saturates every nonminimum state at one above the minimum.
This law also applies to hard polytomies scored by their actual edges; it does
not authorize resolving them or applying an arbitrary binary Fitch fold.
Infeasible conditional states may have infinite cost, but an endpoint with no
attainable state is not a finite profile.

Write a coherent regional profile as `(B, M)`, where `M_p` is its set of
minimum-cost endpoint states and `B` is the weighted sum of its inside minima.
Write a coherent exterior profile as `(C, S)`, including all exterior edges and
the fixed reference/UA boundary but excluding the cut edge. Their exact joined
score is

```text
B + C + sum_p w_p * [M_p intersect S_p is empty].
```

`B` and `C` are aggregate baselines of single coherent realizations, not sums
of independently selected topology alternatives. All original patterns,
weights, reference states and invariant/inactive contributions must occur
exactly once. Locally compressed class IDs cannot be compared outside their
proven basis. If compression aliases patterns with different exterior behavior,
retain the exact original-column multiplicities or refine the common basis.

For a **typed attachment interface** `R`, let `Ext_R(G)` be all admissible
coherent hole contexts in `G`. Define

```text
H_R(M) = min_(C,S) in Ext_R(G)
           (C + sum_p w_p * [M_p intersect S_p is empty]).
```

The minimum chooses one exterior topology for the entire vector. Independent
per-pattern exterior minima are a relaxation, not `H_R`. A response for one
fixed witness `W` is an admissible context only after its exterior and typed
attachment are shown to be represented by the current grammar continuations.
Whole-`W` membership is sufficient but not necessary: exterior/port compatibility
is the condition. Otherwise its response is exact only for its separate frozen
graft family, not `H_R(G)`. Even an admissible fixed-`W` context is not the global
oracle.

Suppose an additive patch preserves every old parse, leaves these exterior
contexts unchanged, and every newly enabled parse crosses exactly this one cut.
If `N_R` contains every newly enabled coherent regional profile, including all
patch-induced regional recombinations and cheaper realizations of an existing
mask vector, then

```text
V_new = min(V_old, min_(B,M) in N_R (B + H_R(M))).
```

`V_old` covers old parses that bypass the region as well as those that use it.
It need not be reconstructed through this cut. When `V_old`, `H_R` and the typed
interface are exact and current, an integer strict-improvement demand is

```text
B <= V_old - 1 - H_R(M).
```

This is a conditional budget on a new inside profile, not a per-site production
permission or a claim that a demanded profile exists. Finite arithmetic must
handle infinity, negative residual budgets and overflow explicitly.

## The attachment type is part of the theorem

A clade name or equal leaf count does not identify a substitution interface.
Bind actual Source child groups/edges, the regional leaf observations, endpoint
and label constraints, attachment cost, original pattern basis, and admissible
parent/ancestor continuations. The type must make all paired region/context
choices compatible. A context admitted for a different port is not evidence
about this query merely because its clade has the same name or leaf set.

Before using the localized update, establish that the patch really has the
claimed footprint. Editing a shared cell can affect several incoming contexts;
canonical folding can admit new cross-products outside a proposed region.
Clone/stage a genuinely local edit, enlarge the declared region/interface, or
use a full coherent chart. A single-cut formula does not silently cover these
effects. Old-production preservation alone does not prove exterior invariance.

With multiple holes, retain joint conditional costs and correlations across
ports and across topology choices. Independent masks or scalar marginal gains
do not capture ancestral coupling, even for disjoint clades. For general edge
costs or other objectives, use the full conditional cost function required by
that interface; the minimum/argmin-mask saturation law is specific to the
integer unordered unit-edge case. Reject unsupported inputs explicitly rather
than applying that law outside its hypotheses.

## A lazy bounded outside oracle

Do not precompute every coherent exterior profile by default. Query selected
regional mask vectors lazily, with finite work, state, ownership and query-count
limits. Cache only against the actual grammar generation, typed port and
original score/basis scope. Reuse valid work through existing dependency and
ownership mechanisms. Establish useful bounds before demanding a complete
outside frontier:

- A certified relaxation over a superset of coherent contexts gives a lower
  bound `L_R(M) <= H_R(M)`.
- Concrete compatible exterior realizations give an attainable upper bound
  `H_R(M) <= U_R(M)`. The minimum over sampled contexts is such an upper bound;
  it is never a rejection lower bound.
- If a new coherent profile has `B + L_R(M) >= V_old`, it cannot strictly improve
  that exact current value. If `B + U_R(M) <= V_old - 1`, its concrete join can
  improve; whole witness publication still requires fresh verification.
- Overlapping bounds remain an unresolved query. Empty samples, cancellation,
  refusal and incomplete enumeration do not establish infeasibility or no gain.

If only a checked incumbent cutoff is available, bounds can answer whether a
candidate beats that cutoff; they do not establish the exact current grammar
minimum or the localized equality above. Keep exact values, certified lower
bounds, attainable upper bounds and unavailable results distinct.

After additive exterior growth, an old retained concrete context can remain an
upper-bound witness if its membership and interface survive. An old exact
outside minimum generally becomes only an upper bound; its old lower bound does
not transfer without a stated relaxation or domain relation. Restrictions,
re-carving and changed score/basis scopes need their own transfer argument.
Stale rows never acquire current authority from equal dimensions or tags.

## Proposals, interaction and adaptive regions

Use a bounded stochastic proposal space of valid structural edits. Initial
operators should be simple and explicit: repartition a clade using compatible
existing child clades, add an intermediate clade, or stage a small joint
parent/child/sibling change. Retain all old productions on admission. Generate
candidate structure without per-proposal whole-tree materialization; materialize
only bounded selected witnesses or publication artifacts.

Exact current no-gain is useful feedback, not a universal rejection policy for
grammar growth. Reserve finite allowance for neutral, diverse proposals and
joint patches. Two individually neutral or worse alternatives can improve
together. Pairwise coupling measurements can guide this allowance but do not
rule out higher-order interactions. Record the tested neighborhood and actual
stop reason; a finite random or ranked prefix is not exhausted search.

Start with one proper clade. Enlarge a region when a measured response is
attenuated at a parent or an explicit interaction hypothesis calls for including
the connecting parent, sibling or nearby boundary. Lack of propagation through
one present parent does not prove all future edits there are useless. Charge
the larger interface and test the hypothesis with bounded proposals.

Split when measured cost warrants it. An exact split needs a joint separator
response preserving the relevant conditional choices. If that separator is too
expensive, label the cheaper decomposition as a relaxation and retain its bound
direction; exact reevaluation is needed for an exact score or selected witness.
Dynamic partitioning is a later response to measured cost/interaction, not a
new controller architecture to build before one regional query works.

## Provisional response groups and retained structure

A sparse edit-by-context matrix can organize measured responses and focus the
next query. Equal sampled rows or columns support provisional groups and
bounded reuse, with explicit missing entries. Query held-out contexts/edits and
split groups on counterexamples. Absence of a counterexample in a sample is
not equivalence over all coherent contexts.

Even equality against every **present** operator/context does not establish a
congruence for future grammar-edit transitions. Future growth may distinguish
two presently equal responses. Retain iterable concrete alternatives and their
actual placement/provenance so provisional groups can unfold and refine;
preserve independently owned Source and checked witnesses at publication
boundaries. A hash or group ID cannot replace this information.

Complete mask-vector equality with the lowest aggregate baseline can be an
exact numerical quotient for the current single-edge score interface. Numerical
dominance can likewise preserve an optimum in a proved scope. These facts do
not by themselves justify deleting productions, preserving all parses or
preserving future search transitions. Persistent structural deletion needs its
own admissible replacement/dominance contract, or an explicit family/regret
change. Do not silently turn current chart deduplication into grammar pruning.

The algebraic framing has precedents: Goodman's
[Semiring Parsing](https://aclanthology.org/J99-4004/) supplies a general parsing
perspective. Hanneforth, Maletti and Quernheim's
[Pushing for weighted tree automata](https://arxiv.org/abs/1702.00304) studies
weight normalization over commutative semifields, with minimization and
equivalence results for bottom-up deterministic automata. Check the algebra,
determinism and recognized weighted-language hypotheses before borrowing such
results. Neither reference implies that this coherent grammar has a small
outside quotient or that present response equality survives future edits.

## Existing implementation and missing pieces

The current implementation provides useful components, not the complete search
loop described here:

- The ordinary coherent inside chart solves actual Source spans, with optional
  relaxation, complete original-pattern mask/aggregate-cost exports and bounded
  witness materialization. Checked additive `extend_source` mappings and retained
  repair reuse unchanged inside work, reconsider cheaper known profiles and
  handle declared canonical folding. Pending repair clears current value/bound
  authority until the affected solve completes.
- Fixed-exterior `native_context_boundary` and regional response capture use one
  immutable whole witness `W`. Retained local families and exact connecting-
  scaffold joins preserve their declared fixed scaffold. These are narrower
  than `Ext_R(G)` over all coherent Source exteriors.
- The existing Source/response bridge observes actual child-group placements,
  parents and bounded ancestor paths. It offers a foundation for typed queries;
  bounded co-observations do not implement a complete coherent outside oracle.
- Native Source inner nodes have fixed child-clade partitions. An alternative
  child partition requires a new compatible node and production/attachment,
  rather than mutation of an existing node's partition. Exact node/edge/group
  mappings and original observations matter more than clade-name aliases.
- The normal merger accepts DAG-capable inputs and supplies ordinary union and
  ownership boundaries. A failed addition poisons its owner; it is not a
  speculative transaction with rollback. Build direct proposals in private
  speculative owners and publish only complete checked objects. No deletion or
  rollback API is implied.

The bounded one-port outside owner, checked additive three-block patch staging
and footprint tests are now implemented; see the d1 execution record below.
Prepared structural/profile reuse and a richer finite bank are now implemented;
see the next execution record. Missing work includes cheap request preflight
before Source copying, broader productive proposals, lazy exterior refinement
and a small policy loop tying actual value/cost to admission. Reuse the existing inside
kernel, additive repair, original response basis, Source embeddings, merger,
finite providers and publication checks. Keep small compiled interfaces and
libogi ownership/allocation conventions. Do not introduce an authority/proof
registry, scheduler framework, compile-time DSL or replacement infrastructure.

## Score equivalence and computation cost are separate

Equal score-response functions do not imply equal construction, reuse, copying,
frontier scheduling or ownership cost. Maintain cost observations separately
from numerical equivalence. The current chart `WORK` counts defined numerical
and inspected-record operations; it excludes allocation/zero-fill, some bounded
storage traversal, semantic validation and graph finalization. It is not CPU
time or RSS.

Charge full proposal-to-decision cost: patch construction and normalization,
map/embedding preparation, original-pattern and outside preparation, additive
repair or cold solve, copying, source/output overlap, live ownership, selected
materialization, fresh whole assignment/verification and publication. Include
failed/refused prefixes and cache preparation/amortization. Report counters,
elapsed phases, provider peaks and process peaks with their different scopes.
Cached queries do not erase their acquisition cost.

Predict future cost with explicit uncertainty. A partial/censored chart prefix
does not measure its completed cost; missing data is not zero. Bound cumulative
query/checkpoint overhead and retain a useful producer/score-only path when
outside information is unavailable. Preserve finite hard limits and measure
whether outside/group preparation actually amortizes before making it default.

## Delivery order and acceptance

1. **Tiny exactness first: the current task.** Declare a finite small-grammar
   universe and limits before execution. Enumerate coherent parses and compare
   independent full four-state Sankoff scoring, selected exhaustive internal-
   state assignments, regional profiles, exact `H_R` queries and the localized
   additive update. Cross-check every positive graph against the real ordinary
   Native chart where it fits the explicitly tiny bridge domain. Include
   exterior topology alternatives, region bypass, hard polytomies, fixed
   reference UA, repeated/weighted/invariant columns, topology coherence across
   sites, neutral/multihole complementarity, typed-port mismatches, partial
   bounds, sampled-group counterexamples and future-growth distinctions.
   Unsupported single-hole claims must be rejected, not counted as successful
   formula predictions. Whole-tree ground truth must not reuse the boundary
   mask formula it is checking. Preserve failures before repairs and retry only
   affected scope; qualify changed Native code with relevant Release and
   ASan/UBSan checks under the shared verification policy.
2. **One lazy proper-clade query, then d1.** Implement the bounded oracle and a
   small direct patch producer at one checked interface. Compare corrected SPR
   production, direct grammar production and a score-only retained/additive-
   repair baseline under matched total budgets. Include preparation, copying,
   coexistence and independent verification, not just successful query time.
   Measure exact value/query coverage, retained diversity, best checked witness
   and cost; an honest null result is acceptable.
3. **Adapt outside effort and provisional groups.** Add query selection, cached
   bounds and sparse response groups only after measurements show useful
   amortization. Test held-out contexts, counterexample refinement and future
   grammar growth. Keep missing/incomplete responses explicit and a bounded
   neutral/joint proposal allowance.
4. **Dynamic partitions only with evidence.** Enlarge for demonstrated response
   attenuation or interaction, split for actual cost using joint separators or
   an explicit relaxation, and compare against the simpler fixed-region loop.
   Extend to larger active datasets only after this tradeoff is measurable.

Acceptance records must distinguish exact `V_G`, exact query/profile claims,
current partial bounds, checked whole witnesses and incomplete search. Check
every old parse's preservation symbolically or by exhaustive enumeration in
the tiny domain, and check the exact patch/exterior interface rather than just
score monotonicity. Report null outcomes and refusals, and include held-out
group falsification and future-growth cases. Stage one establishes bounded
mathematical/implementation exactness; it does not establish manageable outside
width, profitable search, production readiness or a startmat gain. Subsequent
work is selected by verified value and measured cost, without a forced gain or
new framework completion gate.

## First-stage execution record — 2026-11-22

The declared finite experiment passed in Release, ASan with leak detection and
UBSan: 3,600 grammar states, all 6,720 declared production additions, 480 compact
outside-response queries and 3,615 ordinary Native chart graphs. Compact
`(C,S)` queries agree with full conditional vectors and independent whole-tree
scoring. Counterexamples demonstrate why topology coherence, joint interfaces
and provisional rather than destructive grouping are required.

See [the actual results and limits](../ogi-phylo-results/grammar-native-exactness.62f4xx2c/RESULTS.md)
and [the reproducible test](tests/grammar_native_exactness_original/README.md).
This completed stage one for that finite universe. Native outside queries and
direct staging followed in the d1 record below; the cost-aware controller and
scaling questions remain future work. No startmat score or performance
improvement follows from the first-stage result.

## Native one-port d1 experiment — 2026-11-22

Stage two now has a working Native consumer. The public
[outside owner](include/ogi_phylo/native_grammar_outside.hpp) enumerates coherent
ancestor/sibling responses for one actual strict proper parent/group port,
copies the complete original weighted pattern basis, and prices only requested
regional profiles. It retains actual Source-edge contexts, enforces chart
incarnation/generation and finite lifetime limits, and distinguishes partial
attained upper bounds from exact completion. Construction currently enumerates
the bounded outside frontier before queries; lazy exterior refinement remains
future work.

The [patch owner](include/ogi_phylo/native_grammar_patch.hpp) adds either
three-block reassociation using whole existing families, exact leaf partitions
and compatible nodes. All old records/parses survive. Canonical reuse requires
sufficient existing alternatives; unsupported collisions refuse. It emits
owned selected-edge trees for fresh whole assignment and verification.
The [experiment caller](tools/larch3_grammar_experiment.cpp) keeps an immutable
Base inside chart and a separate retained repair owner, so produced regional
profiles are priced before checked additive root repair.

On the frozen current d1 grammar at 11,870, the preregistered geometry rule chose
one 120-leaf port with two actual proposals. All 3 regional queries were exact;
completed scores 11,889 / 12,176 / 11,886 predicted the unchanged whole minimum 11,870
at both successive repairs. The same-clade/frozen-witness SPR control also
retained 11,870, stopping at its incremental phase cap. All old Source parses,
original named observations/reference and independently scored whole witnesses
survive. No unrestricted optimum, exhaustive search or score gain is claimed.

This port retained only one outside response. The 3 cached queries took 64.604 us
after 3.658 ms outside preparation, but required local extraction and cold
profiles brought outside pricing to at least 271.002 ms plus unseparated basis
preparation, versus 160.114 ms for retained root mapping/repair. Both Source patch
copies cost another 357.999 ms shared by the pricing comparison. Cheap cached
queries alone do not establish affordable global search.

The next implementation target is reuse of regional profiles and structural
patch preparation across a larger useful bank, then a preregistered port/bank
selection exposing several coherent outside responses. Preserve exact root
repair as the integration check and retain a bounded neutral/joint allowance.
Do not default to this producer or broaden to a global quotient/controller on
the strength of this one-context, two-edit result. Relevant Release, ASan/leak
detection and UBSan tests plus both caller modes pass on bounded fixtures.

See [full d1 records, costs, limits and the preserved reporting repair](../ogi-phylo-results/d1-grammar-native.1rvm0tcf/RESULTS.md)
and [caller usage](tools/GRAMMAR-EXPERIMENT.md).

## Prepared reuse and richer d1 bank — 2026-11-22

The [prepared patch owner](include/ogi_phylo/native_grammar_patch.hpp) caches
validated leaf partitions, canonical keys and genome origins across private
cumulative additions. The [profile bank](include/ogi_phylo/native_grammar_profile_bank.hpp)
imports complete Base frontiers, caches full families and accepted joins, and
composes new connectors through the existing binary kernel. It preserves extra
alternatives on reused canonical nodes, exact Source-edge derivations and
nonrefilling finite budgets. Revision-bound pending leases and explicit
adopt/discard prevent reused numeric IDs from naming discarded proposals.
Source/root witness matching now avoids graph extraction solely for matching.

The separate [paired caller](tools/GRAMMAR-REUSE-EXPERIMENT.md) retains cold
Source construction and cold local charts as references. The continued d1
grammar includes both previous additions. A preregistered, score-independent
256-port catalogue/pressure rule selected a five-leaf actual port with three
coherent outside responses. Of 30 raw recipes, 24 were represented/no-op,
two refused canonical collisions and four produced distinct new attachments.
All four bidirectional patch comparisons, full mask/minimum-B function checks
and exact root repairs pass. D1 remains 11,870/UA0; the selected neutral topology
is new to the input span. Only one outside response won these four queries, so
profitable use of several contexts remains unestablished.

On the same bank, regional acquisition including all extraction/basis/solve
costs fell from 102.913 ms to 1.137 ms for bank initialization/imports/joins.
Including selected outside preparation and queries gives 130.897 versus
29.121 ms. Prepared Source construction, including its initialization, costs
546.984 ms versus 709.365 ms cold. These are paired phase observations, not an
end-to-end optimizer benchmark. Screening still costs 3.797 s, including
3.043 s and 304 MB of copies for 24 no-ops. All screening, controls, bootstrap,
publication and verification are included in the 6.983 s experimental process.

The next concrete frontier is a cheap checked structural preflight that rejects
represented/unsupported requests before full Source allocation/finalization,
then broader bounded grammar proposals driven by cached exact responses and
demand margins. Keep neutral/joint exploration explicit, compare full costs and
retain exact root/whole-witness checks. Relevant Native and caller tests pass
Release, ASan with leaks and UBSan. The repaired host-only optional-membership
diagnostic does not change production or scientific results.

See [actual protocol, costs, qualification and independent checks](../ogi-phylo-results/d1-grammar-reuse.dldqp1hw/RESULTS.md).


## Checked structural screening

The prepared patch owner now exposes a bounded preflight for one current
Source and captured proper port. It uses the same structural planner as the
materializing build: exact leaf partitions, origin-compatible canonical reuse,
sufficient existing family alternatives, attachment/cycle checks and captured
graph/physical-ID limits. A complete result distinguishes a changed structure,
an already represented structure and an unsupported request. Invalid, cancelled,
allocation-limited or work-limited trials supply no decision. Admission refusals
preserve the caller's existing report, so the returned bool must always gate it.

Preflight constructs no Source graph and grants no score, future-ID, pending
lease or adoption authority. It may grow the bounded canonical set interner and
uses scratch; all work, copies and owner growth remain charged. Probes and builds
consume shared cumulative attempts and WORK. A changed request is rebuilt through
the ordinary checked path before profile pricing, exact root repair and adoption.
This deliberately recomputes a cheap plan rather than introducing a plan-token
registry or speculative mutation/rollback machinery.

The paired experiment retains materializing screening as an explicit control.
Both paths consume identical raw requests and compare complete structural
classification, unsupported reasons, changed attachment sequence and final
Source spans. Skipped no-ops/refusals remain part of the declared prefix and
all-in cost. Continuing an enriched Source must retain its previous additions;
previous winners becoming represented is useful evidence, not a reason to reset
or recount them. Fixed-port replay supplements catalogue selection without
claiming a new global ranking.


## Preflight result and next proposal frontier — 2026-11-22

The continued 1,504-node/2,866-edge d1 Source retains all previous additions.
At the frozen 753:1 port, all 42 raw requests agree between materializing and
preflight screens: 38 represented, 4 canonical-unsupported, 0 changed. The final
Sources agree in both directions. The current-span Base optimum and independent
retained witness remain 11,870/UA 0. This is an exact structural/cost control;
there is no qualifying changed bank, new d1 profile/root repair or publication.

Full screening-arm time, including initialization, is 4.972 s materializing versus
44.544 ms preflight; 38 finalized Source clones become 0. Tracked copies fall from
481,446,742 bytes to 69,120 bytes, all remaining copies in initialization. The 42
preflight calls take 0.508 ms after 43.687 ms initialization. Complete process wall
is 5.829 s/112.055 MiB peak RSS, including both arms, outside preparation and
bidirectional Source comparison; separate host verification costs are recorded.
These paired phase observations do not establish a standalone optimizer speedup.
Affected and new tests pass Release, ASan/leaks and UBSan, including qualified
preflight/paired 7→6 integration beyond the zero-change d1 control.

The next concrete target is a bounded proposal family that adds new compatible
structure beyond this represented local three-block stream. Use preflight to
avoid duplicate Source construction and cached exact boundary responses/demand
margins to price affordable changes. Keep neutral/joint trials explicit and
measure surviving responses and verified whole-score gain against all-in work.
Four unsupported collisions and one tested port are not global exhaustion.
Do not reset/recount previous additions, treat tension as gain, or introduce a
general speculative edit registry/controller before this narrower experiment.

[Protocol, raw costs, reviews and independent checks](../ogi-phylo-results/d1-grammar-preflight.cj1ux4c9/RESULTS.md).
