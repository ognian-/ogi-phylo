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

The delivery records below cover finite exactness, bounded coherent outside
queries, prepared reuse and preflight, four-block edits, graph-free trial pricing,
demand-directed donors, productive ports, shared preparation, confined root-family
union, three-family fragments with breadth catalogues, and the first target-hidden
regional producer. Continue checked canonical-family completion alongside the
[productive-checkpoint study and producer comparison](#productive-checkpoints-and-replacing-spr-merge).
The study evaluates whether grammar-native edits can take over the stochastic
budget currently spent on whole-tree SPR and merge. The
[declared first-stage plan](../ogi-phylo-results/grammar-native-exactness.62f4xx2c/TASK-PLAN.md)
retains that experiment's historical scope. No timing win, new lower score or
biological improvement is compulsory. Production/release qualification and
broader non-ML parity remain unfinished; ML/NN is excluded.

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


## Four-block production enrichment: execution scope

The next delivery expands the current fixed-port root reassociations to
connected four-block skeletons. The blocks are complete actual Source families,
with pairwise disjoint named leaves covering the same proper region. Enumerate
all fifteen rooted binary reassemblies through at most three connectors. This
can change an internal regional split, for example `AB|CD` to `AC|BD`, while
retaining every old production. Complete canonical alternatives must be reused;
insufficient old shared cells remain unsupported. Genome origins are fixed by
actual Source skeleton postorder, not selected or salted to avoid collisions.

Generalize the existing checked planner/preflight and child-before-parent
pending receipt to three connectors, then reuse the existing complete profile
bank, coherent outside owner and full root repair. A missing physical port
production is structural novelty; count new full mask/minimum-B responses,
cheaper existing responses and whole-score changes separately. Compare against
both the frozen original port family and cumulative accepted functions. These
bounded diagnostics neither select proposals nor grant score authority.

The scientific protocol continues d1 Source 1504/2866 and its 11870 witness.
D4 is the predeclared second dataset: retained Source 4160/8012 with a checked
14244/UA0 member. Obtain its current span value from a fresh complete Base chart;
a member or historical checkpoint does not certify the final saved Source.
Both inputs retain prior enrichment. Catalogue the first 256 eligible proper
ports with 16..128 leaves; rank by leaves, then existing pressure, then stable
IDs. Screen at most four exact witness matches, with at most sixteen connected
skeletons and all fifteen forms per skeleton. Fix the accepted bank before data;
the initial experiment uses eight. Complete outside enumeration with at least
one target row and at least one supported changed attachment qualifies. The
three-block default and its existing gates remain unchanged. Explicit tiny
four-block fixtures may lower the generic leaf minimum to four.

Check every selected changed candidate against cold construction and complete
cold profiles, then compare its exact outside prediction with root repair.
Publish one final selected context with fresh independent original-column
score/UA/leaf/state/Source checks, retaining the old incumbent if better. Include
all represented, unsupported and unknown prefixes, initialization, materialized
copies, diagnostic work, repair, publication and retirement costs. Neutral
allowances and no-qualifier/capped/null outcomes stay explicit. Cross-port
outside responses must never outlive their proven exterior epoch.

Independent tiny fixtures cover all fifteen forms and a coupled improvement
beyond a completed root-reassociation pool, plus canonical extras, budgets,
three-connector bounds and leases. Relevant Release/ASan/UBSan qualification
precedes the real trials. Pre-Source profile pricing, shared canonical completion
and a general controller remain follow-up work requiring measured justification.

[Frozen scope, inputs and trial plan](../ogi-phylo-results/grammar-fourblock.idcgx2ra/TASK-PLAN.md).


## Four-block delivery and remaining profitability frontier — 2026-11-22

The checked four-block producer, three-connector receipt, profile-bank extension
and complete response-dictionary diagnostic are implemented. Independent tiny
controls close the root-reassociation pool at 7 and attain 4 through a coupled
four-block edit, both actual UA 1. All 24 focused Release/ASan/leak/UBSan checks
pass, including full CLI publication/reload. One independent checker loader
failure was preserved and repaired by adding its missing finalization call;
production source and scoring assertions were unchanged.

Continued d1 and predeclared d4 each admit eight supported new attachments at
one larger proper port (120 and 123 leaves). Every candidate passes cold versus
prepared Source checks, complete profile-function comparison and exact coherent
outside versus root repair. Their dictionaries gain seven/eight unique mask
keys, with no cheaper existing-mask event. These are exact dictionary changes,
not assertions of cross-mask nondominance or useful outside response changes.
D4 has three complete outside rows, but only one wins this bank's queries.

Both new published topologies are outside their input spans and inside the
final spans. Their scores are 11,887 and 14,245, worse than the retained best
11,870/UA0 and 14,244/UA0. The exact enriched-span minima stay 11,870 and 14,244.
No biological improvement or unrestricted optimum follows. New continued
Sources are d1 1526 nodes/2918 edges and d4 4183 nodes/8080 edges; future work must
retain these additions rather than reset to older banks.

Primary process wall is 7.085s/5.281s, including screening, all cold references,
root repair and publication. Bank acquisition costs 1.952ms/1.314ms versus full
cold extraction+basis+solve 602.185ms/347.265ms. Prepared Source initialization
plus calls still costs 1055.934ms/619.620ms. These phase observations are not
standalone optimizer timings. Same-port three-block controls are structural
only (two/four changed attachments), not a numerical or SPR comparison. Bank8
caps and d4's first256-port prefix remain explicit; search is not exhausted.

The next high-value scope is exact bounded trial profiles from the checked
three-connector structure before full Source construction, with an explicit
outside-demand policy and bounded neutral/joint admission. The cached numeric
work is now small beside changed-Source costs, and the tested structural-first
banks add diversity without reducing current optima. Compare the new policy
under fixed budgets and retain actual materialization/function/root checks on
admitted trials. Shared canonical completion, global quotienting and dynamic
partitions require further evidence and their own footprint/cache contracts.

[Actual protocol, new Sources, costs, reviews and retained witnesses](../ogi-phylo-results/grammar-fourblock.idcgx2ra/RESULTS.md).


## Exact regional trials before Source construction — 2026-11-22

The checked preparation now exposes a bounded typed join description using
actual whole families, existing nodes and backward local join ordinals. Fresh
joins expose no future Source node IDs. Complete canonical reuse retains every
actual alternative. Numeric profile-bank trials use the existing weighted
kernels and stable actual caches, with separate speculative rows and cumulative
work/state/product/choice admission. A trial has no graph, witness or adoption
authority; exact owner/Current/provider/generation/revision leases are required.

The admission experiment compares structural-first materialization against exact
outside-demand ranking on one frozen port and raw request prefix. Demand reranks
against actual Current after each adoption, using complete joined Q rather than
clipping all non-improving proposals to the incumbent. At most two non-improving
exploratory additions are allowed; neutral and worsening prices remain distinct.
Selection and fresh selected revalidation are bounded subsets of each equal
arm budget, including repair-chart bootstrap. Unknown partial functions/prices
are unresolved and cannot serve as exact rejection certificates.

Selected proposals copy their complete function before construction revokes the
trial, discard speculative state, and execute cold/prepared graph checks, full
trial/actual/cold function comparison and independent exact root repair. Complete
function equality transfers the already exact H price; it is not a second
independent H evaluation. Only then may Source/preparation/bank adopt. Each completed arm
publishes its owned retained best even when no proposal improves the score.
This compares observed materialization costs and affordability; it grants no
global proposal ranking, unrestricted optimality or inter-macro synergy claim.

[Bounded execution plan and frozen inputs](../ogi-phylo-results/grammar-profile-trial.qf1j8495/TASK-PLAN.md),
[caller contract](tools/GRAMMAR-REUSE-EXPERIMENT.md). Actual results and the next
frontier follow below.


## Trial admission result and productive-generation frontier — 2026-11-22

The continued d1 and d4 paired runs complete with exact full-function and root
checks on every adopted macro. The common frozen prefix has 240 requests.
Demand performs three Current scans,245/260 complete scan pricings plus two
selected refreshes, with no unknown price or numerical/deadline cap. It admits
two explicitly worsening responses, versus eight structural-first additions.
Observed full Source outputs, including cold controls, fall from 16 to 4 per
dataset; the explicit two-exploration policy contributes to that saving.

Demand selection costs101.063ms/78.346ms. Complete structural/demand arm time
is 5.562s/1.914s for d1 and 4.205s/1.561s for d4, including separate paid repair
bootstrap, references, root verification and retained-best publication. These
unequal-adoption, fixed-order observations establish no standalone optimizer
speedup or improved score yield. Whole paired-process walls are 8.087s/6.381s.

All four owned retained witnesses independently score 11,870/UA0 or 14,244/UA0;
no new score gain occurs. Original states/reference, literal mutations, witness
Source membership and every input parse are preserved. Continued structural
Sources are 1549/2972 and 4206/8143 nodes/edges; demand Sources are 1532/2932 and
4188/8095. Preserve both explicit branches and the prior input rather than
silently selecting or discarding their different alternatives. All 30 focused
Release/ASan-leak/UBSan test/profile combinations pass. Preserved compiler and independent
test-schema failures were narrowly repaired without changing score assertions
or production behavior after runtime.

The next useful step is demand-directed proposal generation. No supported
complete trial in the examined skeleton prefix improves the current score;
unsupported requests were not numerically judged. Supported trials can now be
priced cheaply. Use exact
completion margins to propose bounded compatible production/fragment families
that may satisfy B+H(M)<V. Compare families and locations by verified gain,
surviving responses, numeric work, materializations and storage, with an explicit
small joint/exploratory allowance. Maintain complete Current refresh and root
checks; no global quotient, shared canonical completion or partition controller
follows from these results alone.

[Protocol, full costs, continued branches, reviews and independent checks](../ogi-phylo-results/grammar-profile-trial.qf1j8495/RESULTS.md).

## Demand-directed cross-donor productions — 2026-11-22

The implemented operator constructs one binary regional root from two complete actual
families drawn from different grammar placements. Their exact named-leaf sets
must be nonempty, disjoint and cover the registered proper region. The root uses
a real attached root's identity/genome; sufficient canonical reuse retains its
FULL actual alternatives. No shared cell is completed or identity salted.

Demand now changes the source regions used for generation. Each Current round
prices up to 32 actual attached root functions through the complete same-region
outside H, selects at most four exact observed roots by Q/ID, and discovers donor
families only in their descendant union. A bounded catalogue keeps distinct
complete child-alternative sets and exact complementary pairs. New pair joins
are priced as complete regional functions before Source construction. H is not
a score oracle for partial subsets. The selected Current request is refreshed,
then full actual/cold/function/H/root checks precede adoption and publication.

The paired experiment compares the old fixed-four demand policy with directed
donors under equal total budgets and exploratory allowances. It continues both
retained d1/d4 branches explicitly. This is a bounded heuristic generator; unknown
or truncated catalogues imply no globally best seed, exhausted search or future
operator equivalence. [Execution scope and frozen inputs](../ogi-phylo-results/grammar-demand-donors.allykni7/TASK-PLAN.md),
[caller contract](tools/GRAMMAR-REUSE-EXPERIMENT.md). The qualified results follow.

The independent finite grammar test demonstrates a new parse beyond all fifteen
four-family forms at each original root: the new donor join lowers its exact
whole score from 3 to 2 (weighted/invariant variant 4 to 3). This claim concerns
the original-root forms; it does not establish the closure under future edits.
Complete trial/actual/cold functions and whole-root checks agree. All 36 focused
Release/ASan-leak/nonrecovering-UBSan test/profile combinations pass. Two checker
schema/serialized-origin failures were preserved and narrowly repaired; no
production behavior changed after execution began.

The four predeclared real runs continue both previous branches on d1 and d4.
All eight owned outputs independently retain 11,870/UA0 or 14,244/UA0, every old
parse, original observations/reference and witness membership. Directed donors
make no new attachment. At the selected 120-leaf d1 port, 17/11 attached roots
yield four selected seeds and seven donor pairs: five represented, two refused
by insufficient canonical reuse. At the 123-leaf d4 port only one attached root
and one represented pair qualify. All donor family catalogues retain a truncated
256-family prefix. The reported complete numeric trials are seed probes;
no new donor pair reaches numeric pricing. Unsupported pairs are unjudged.

Both arms use the same two-exploration allowance. The fixed-four controls each
admit two exploratory additions and construct four Sources including cold
controls; directed arms construct none. Directed selection costs 6.493/4.530ms
on d1 and 0.589/0.574ms on d4. These narrower, unproductive catalogues do not
establish equal-efficacy speedups, better score yield or exhausted search.

The next frontier is productive interface and fragment discovery. Screen a
bounded set of proper ports for actual complementary donor diversity and
supported new joins, then use exact whole-region completion margins to select
where to spend numerical work. Retain neutral/joint exploration. If existing
donors remain structurally exhausted in that bounded scope, introduce a small
interior fragment operator that can create missing proper subclades, with its
own exact-function, canonical-identity and affected-cone contract. A root join
alone cannot create those subclades. Treat canonical-unsupported pairs separately
from score rejections; shared-cell completion still requires a separate design.

[Actual results, complete costs, continued branches and verification](../ogi-phylo-results/grammar-demand-donors.allykni7/RESULTS.md).

## Productive interface discovery — 2026-11-23

The opt-in productive port screen extends discovery beyond the first geometric
qualifier. It inspects a bounded ranked witness-member prefix, uses cheap
preflight to find supported new donor joins, and spends exact outside/profile
work on at most four promoted ports. The cheap first-ID seed pool is explicitly
a heuristic: it may disagree with the subsequent exact best-four-Q seed pool.
The latter is regenerated before complete new-pair functions are priced.

Only whole completed Q values are comparable across ports. The smallest observed
value selects one interface, including non-improving exploratory values; no
regional baseline or partial-mask shortcut supplies a cross-port price. A known
exact observation can rank while other prefixes remain unresolved. Unknown,
represented, canonical-unsupported and truncated scopes remain distinct.

One persistent screen work/time scope pays initialization, validation, refused
prefixes, copies and numerical queries. A promotion counts before numerical
initialization. Fixed aggregate attempt/state/product/choice limits survive
per-port retirement. Probe owners share no numerical leases with execution:
the selected port is reacquired by the existing Current-relative fixed-port
batch, with full function, root and retained-best publication checks. Screening
does not construct proposal Sources or change the default port policy.

This delivery selects one port per batch. A controller that switches interfaces
after adoption must rebuild their exact outside responses against Current;
old exterior profiles do not establish completeness after grammar enrichment.
An interior fragment remains a separately bounded extension if actual discovery
results motivate creating missing proper clades.

[Frozen scope, eight continued branches and measurement protocol](../ogi-phylo-results/grammar-productive-ports.8h7s72iz/TASK-PLAN.md),
[caller contract](tools/GRAMMAR-REUSE-EXPERIMENT.md).

The independent nested fixture passes default-first score 3 versus the later
productive region's score 2, including a bounded probe-limit control and
incomplete promoted initialization. All 18 affected CLI test/profile combinations
pass Release, ASan/leaks and UBSan; unchanged core suites retain their previous
qualification. Review strengthened exact new through-price, function coverage,
authority ordering and nonrefunded counter assertions before execution.

All eight frozen real runs complete. Each d1 branch inspects 32 witness-member
ports and finds only 38 represented/three canonical-unsupported cheap requests;
it publishes nothing and retains its previously qualified 11,870/UA0 input.
Each d4 branch finds two supported ports. Three changed-production prices are 14,261 and
14,249 at 923:0, and 14,264 at 922:1. Selection chooses 923:0's 114-leaf region,
then fresh execution admits one exploratory production with one new mask vector.
The complete root remains 14,244/UA0. Four new d4 Source/TREE pairs independently
pass every original column, observations/reference, literals, membership and
old-span checks. A changed production need not have a distinct transfer function
or topology; the selected new mask is the concrete response-novelty evidence.
No new d1 scalar result or real score gain is claimed.

Regeneration exposes a concrete compatibility limit: after the 14,249 addition,
the alternative previously priced 14,261 becomes canonical-unsupported because
the shared key lacks its whole-family alternative. The chosen key is used and
the remaining pair represented, so only one exploration occurs despite an
allowance of two. This is a canonical-union/repair question distinct from creating
missing proper clades. Completing such a cell requires an explicit span edit,
full enlarged functions and affected-cone repair; current refusal remains sound.

Whole-process wall is 2.02–2.17s for d1 and 3.12–3.17s for d4. Screening costs
1.53–1.66s, of which 32 repeated preparations consume 1.37–1.43s. D4's numerical
function/H work is approximately 1.1/0.09ms. This identifies a practical
architecture target: share immutable validation, named-leaf/shape/genome and
canonical facts within one Source epoch, retaining small fresh per-port state
and explicit Current invalidation, ownership and growth/copy accounting.

The initial conditional fragment branch was not activated because discovery is
productive on real d4. Missing-proper-clade three-family/two-join fragments remain
a separate bounded generation candidate, without a diagnosis of missing clades
from these results. Cross-port joint edits require new coherent outside frames
and an affected-cone contract. The heuristic gate and all root/family/pair/port
prefixes still preclude exhaustion or unrestricted optimality claims.
[Actual evidence and next scope](../ogi-phylo-results/grammar-productive-ports.8h7s72iz/RESULTS.md).

## Shared preparation and confined root-family union — 2026-11-23

The next bounded implementation addresses the two measured limits above. A
productive screen may retain one preparation over an unchanged Base and rebind
its actual proper port. Source validation, named-leaf sets, shape, genomes and
canonical-key facts remain in that owner. Each new forbidden ancestor cone is
staged before the binding and revision change. Rebind requires Current to be
exactly the unadopted Base and no pending or trial lease. Numerical outside,
profile and copied-function owners retire before explicit discard and rebind.
No cross-port numerical response is retained. Selected execution creates fresh
private owners and reacquires its Current-relative evidence.

Initialization, refused work, rebinds, growth and copies share the same finite
screen lifetime. Preparation snapshots are cumulative; each call is charged by
its after-minus-before work, and each probe reports a delta. There is one
initialization attempt even if initialization fails. No reset, refill or second
facts provider is introduced. `--preparation shared` opts in; the per-port default
remains available as a same-input cost and exact-output control.

`--root-union local` authorizes one explicit grammar enlargement for donor joins.
A deficient canonical root must already be attached at the selected parent/group,
and **every actual incoming edge** must name exactly that same port. Its identity,
genome, two typed leaf partitions and all existing alternatives remain fixed.
Only missing requested child alternatives are appended to the existing groups.
Shared exterior or intermediate collisions remain unsupported. Default refusal
remains unchanged; a captured flag alone is not an enlargement receipt.

The enlarged root denotes the full Cartesian product of its complete old and
requested child groups. Its function must therefore be recomposed, including
old/new cross-products; neither importing its old same-ID frontier nor unioning
only the two requested whole functions is correct. Pending metadata and frontier
replacements are private and reversible. Discard restores old descriptors and
cache usability; acceptance installs the staged ranges and invalidates every
cached family containing the touched root. Historical rows and lifetime costs
are retained. Zero new nodes and an old attachment can still be a changed edit.

Fresh selected preview, actual pending and cold functions must agree completely.
The complete exterior price and private full-root repair precede Source, profile
bank and Current adoption. Publication independently checks original observations,
reference, whole TOTAL/actual UA, Source membership and preservation of all old
productions. Unknown or capped work supplies no certificate. This remains a
bounded regional insertion operator, without arbitrary deletion, cross-port
joint semantics or a claim that missing proper clades have been solved.

[Frozen implementation and measurement scope](../ogi-phylo-results/grammar-shared-union.dsu9jsie/TASK-PLAN.md),
[ten predeclared runs on eight latest branches](../ogi-phylo-results/grammar-shared-union.dsu9jsie/TRIAL-PLAN.json).

The implementation passes 45 affected Release/ASan-leak/UBSan test/profile
combinations. The full-union fixture proves whole 5→4 through mixed old/new
products. All eight latest real branches publish checked same-ID unions: d1
admits two exploratory edits, d4 one. No nodes are added; each final Source gains
two edges while retaining all old productions. Ten fresh Source/TREE pairs,
including controls, independently pass original observations/reference, literal
TOTAL/actual UA, membership and old payload/span checks. Scores remain 11,870/UA0
on d1 and 14,244/UA0 on d4. Only second d1 demand-branch edits supply one new mask
vector; other admitted functions are numerically already represented.

Same-input controls reduce 32-port probe time 1,446.8→100.7ms on d1 and
1,483.1→103.2ms on d4, with byte-identical Source and TREE. Full screening falls
1,600.6→204.4ms and1,534.4→150.0ms respectively. Shared preparation pays one
initialization and31 rebinds. These are single predeclared observations without
repeat variance or a general speed claim. Cumulative preparation timing and
counter snapshots are differenced; overlapping bank/function work is not summed.

The next bounded generation target is a one-port interior fragment introducing
a proper subclade using three existing disjoint families and two joins. Establish
its exact typed interface, canonical/ancestor guards, complete preview/actual/cold
functions and private-root repair before comparison at identical budgets. Rank
surviving responses against coherent exterior demand and retain bounded neutral
or joint exploration. Current finite results do not diagnose missing clades or
make present response equality a future-edit congruence. Arbitrary shared
completion, cross-port coherent joints and facts reuse after Current changes
remain separate contracts.

Measured donor catalogues retain the 256-family truncated prefix; d4 also caps
the geometry catalogue. Numerical WORK/deadline caps remain false. The 32-port,
32-root and best-four-seed heuristic scope precludes exhaustion claims.

[Actual results, complete costs and qualification](../ogi-phylo-results/grammar-shared-union.dsu9jsie/RESULTS.md).

## Donor-derived interior fragments and breadth catalogues — 2026-11-23

The bounded producer now admits three complete actual donor families whose
nonempty disjoint named-leaf sets cover one proper region. Two binary joins
form one of three rooted arrangements. Unlike connected four-block skeleton
reassociation, donor families may come from separate grammar placements. Both
new connector metadata and absolute genomes use a real attached root; no origin
search or identity salt is introduced. Sufficient canonical reuse retains every
actual extra. Insufficient fragment root or intermediate collisions refuse,
including when the separate donor-join local-union flag is captured.

An opt-in breadth catalogue retains the first distinct complete families in
seed-root BFS order, within the existing 256-family limit. The old balanced
policy remains default. Fragment discovery examines a finite pair prefix and
uses count/fingerprint lookup to locate possible third families. Exact named-
leaf coverage, not the fingerprint, authorizes each triple. No hypothetical
complement sets are interned. A triple emits all three forms; the 256 configured
request slots hold at most 255 forms. Output truncation does not stop the pair
scan: total exact triples, omitted output and configured pair truncation are
reported separately. Every inspected/refused prefix and retained growth is paid.

The same operator and catalogue policy govern cheap promotion and numerical
regeneration, with their already distinct seed heuristics. Binary full-region
self probes still rank the actual seed roots. Only complete regional functions
use the coherent outside response; partial intermediate masks have a different
interface type. Selected Current refresh, complete preview/actual/cold function
equality, private-root repair and owned publication remain mandatory. The generic
profile bank already supports the two joins and needs no new implementation.

[Declared scope](../ogi-phylo-results/grammar-interior-fragments.0mvfei7r/TASK-PLAN.md)
and [frozen same-input comparisons](../ogi-phylo-results/grammar-interior-fragments.0mvfei7r/TRIAL-PLAN.json)
continue all eight latest primary d1/d4 branches. Join/balanced and join/diverse
are explicit controls; fragment/diverse is the primary. These finite prefixes
carry no closure, unrestricted-optimum or forced score/timing claim.

Keep proposal identity separate from actual retained-node history. Trial/build
connector origins name the proposed Root anchor; fresh nodes copy that metadata.
Sufficient canonical reuse instead preserves the existing record and its Base
provenance, which the pending actual-node view reports. The absolute genome can
be equal while these origin IDs differ. Treating the proposed origin as an
actual-node identity would break the distinction between typed structures that
happen to share state bytes. The implementation retains both scopes explicitly.

The delivery passes 51 unique affected Release/ASan-leak/UBSan test/profile
combinations. A finite independent fixture reaches 1 from 2 through a missing
proper six-taxon clade; its declared original single-step connected-four and
donor controls retain minimum 2. This is not a repeated-operator closure result.
One actual Native assertion was narrowly repaired after preserved diagnostics:
pending reused nodes retain their Base histories, distinct from proposed Root
origins. Production code and score assertions stayed frozen.

All 24 predeclared comparisons complete: eight fragment/diverse primaries and
sixteen same-input join controls. Twenty fresh Source/TREE pairs independently
pass original-column TOTAL/actual UA, observations/reference, membership and old
payload/span; four d1 join/balanced controls publish nothing and retain input
hashes. Scores remain 11,870/UA0 and 14,244/UA0. Each primary admits two exploratory
fragments and four nodes, adding two cumulative regional masks, or six on d4
donor branches. Fresh nodes alone do not establish a missing real named clade.

Best observed new Q is 11,886 at d1 port 912:0/R120 and 14,245 at d4 port
41:0/R123; breadth-join controls give 12,520 and 14,264. Fragments fill four
numerical promotions after four or five probes; joins inspect 32. Their observed
prefixes/admissions differ, precluding equal-efficacy speed claims. Selected
fragment outside responses have one row; profitable multi-context compression
remains unestablished.

New roots and interior families actually feed later generation. One fixed d4
branch's fifth root loses a best-four Q/ID tie. D1 selected pools grow
254→255→256 families without truncation; d4 retains a truncated 256-family
prefix. Final rounds still have four exact worsening CHANGED candidates on d1
and twelve on d4. The two-exploration quota makes them ineligible, so
no-eligible-trial is a bounded policy result rather than structural exhaustion.

A useful next scope is Current-aware mixed-operator/port continuation on these
new grammars: alternate existing producers or move the interface after adoption
under one finite budget, refreshing coherent exterior evidence against Current
and retaining inside repair where valid. Measure response survival/interaction
with bounded neutral exploration. Broader canonical completion, lazy outside
refinement, response matrices and joint separators remain separate contracts.
[Actual results, phase costs, qualification and preserved failures](../ogi-phylo-results/grammar-interior-fragments.0mvfei7r/RESULTS.md).

## Current-aware mixed-operator and port continuation — 2026-11-23

The bounded controller binds the actual Current grammar and its exact retained
root chart for each numerical epoch. Scheduling epochs can share one Current
generation when no adoption occurs. It regenerates existing connected four-block,
donor-join and donor-fragment proposals and may reacquire a different proper
port after adoption. Complete regional functions are priced through the coherent
outside of that epoch; only their completed whole scores compare across ports.
Masks, regional baselines and owner-local row IDs do not cross typed boundaries.

An epoch's root chart stays immutable while outside and profile owners borrow
it. Refresh any Current TREE/carriers before creating those owners. After fresh
selection and complete preview/actual/cold equality, copy the required complete
function and actual support. Retire numerical borrowers before extending the
retained chart. Exact incremental repair and prediction equality precede
structural Current adoption. Keep every candidate and old Source alive until
their last borrower retires, including an adopted-but-incomplete repair path.
An unresolved private chart supplies no new incumbent authority.

Adoption starts a new epoch, with a fresh preparation Base and coherent exterior
against the actual Current. Reusing the retained root chart through its verified
additive extension contract is distinct from retaining stale per-port evidence.
Regenerate same-coordinate donor requests when their full alternative families
change; an old request key is not permanent rejection authority. Revalidate
canonical completion and all-incoming-port guards against Current.

All operators, port attempts and epochs consume one declared finite lifetime
allowance. Initialization, abandoned owners, failed trials, copy/growth overlap,
repair and publication remain paid. Adoption, retirement and operator switching
never refill WORK, time, attempts, numerical capacities or exploratory quotas.
Report the actual prefix and policy stop separately from a complete no-winner
result. No full search-space or future-edit equivalence claim follows.

The first comparison continues the eight latest fragment/diverse d1/d4 primaries
and compares the old fixed-port policy with the new controller. Freeze commands
before new scientific runtime. Use independently constructed finite examples
whose exterior changes after an adoption, then verify every real published
witness on all original columns and preserve the old grammar payload/span.
Score gain is an observation, not a required result. This scope does not add
arbitrary deletion, general canonical completion, lazy outside refinement,
response matrices or coherent multiport operators.

[Implementation and verification scope](../ogi-phylo-results/grammar-current-continuation.8inm5ata/TASK-PLAN.md).

The controller passes 27 fresh affected caller/profile checks across Release,
ASan with leak detection and nonrecovering UBSan. Another 27 unchanged native
kernel/profile results retain their earlier qualification by unchanged source,
dependency and executable identities. A finite two-port grammar needs a neutral
addition before a different-port edit becomes strict: the observed sequence
reaches 3 from 4, or 9 from 12 on three repeated original columns. Independent
whole-tree enumeration, stored mutation totals and actual UA1/UA3 agree. Every
complete Current price is independently repriced on original columns; selected
full-function equality also uses the reviewed actual/cold comparator. Per-price
Native mask payloads are not logged and are not claimed independently compared.

Three actual Release test failures exposed checker assumptions about the old
baseline tag, scheduling epochs and pre-bootstrap values. All failing source,
test, executable and raw artifacts remain preserved; repairs changed only those
public protocol assertions. Production bytes stayed frozen. The entry Source
remains caller-borrowed; only owned Current snapshots retire at intermediate
commits. Scheduling opportunities can advance without adoption or a resource
refill. Before unsuccessful bootstrap, numeric values can still carry the
external expected score and grant no new certificate or publication.

All sixteen frozen real-data processes publish independently checked Source/TREE
pairs. Retained scores remain 11,870/UA0 and 14,244/UA0. Every Current primary
adopts two exploratory edits at distinct actual ports: d1 uses a FOUR at 912:0
then a fragment at 915:0; d4 uses fragments at 41:0 then 1603:0. Distinct port IDs
do not establish disjoint named regions or new response masks. Current mode has
no response-novelty dictionary report, so those numerical claims remain open.

Three d1 schedules stop incomplete at the shared 100M discovery sub-budget,
despite using only about 300M of the global 9.6B metered allowance. The remaining
Current schedules finish their finite opportunity prefixes without a strict
gain. Actual admitted Q values include d1 11,904 then 11,887 and d4 second-port
14,486, above the retained incumbent. The synthetic ordering control also shows
that raw request order can spend both exploratory slots on equal responses.
Neither more Source alternatives nor a different port alone establishes value.

The next bounded target should improve reuse in Current geometry/carrier
discovery and the information used to spend neutral opportunities, under fixed
global and discovery allowances. Reuse requires actual unchanged dependencies;
a newly attained exterior can change more than the last edited region. Rank
complete responses using current exterior demand and measured cost, preserve a
small allowance for unresolved complementary edits, and keep equality as a
ranking observation rather than a future-edit congruence or pruning certificate.
Measured port-extraction time totals 4.588–4.742s on d1 and 1.039–1.046s on d4,
the dominant measured Current subset. Reuse work there is a concrete first
target. Record the remaining full discovery/outside/geometry wrappers before
claiming a complete decomposition. Whole process time is complete; several
Current phase timers are absent or placeholders and cannot be treated as zero.

[Actual outcomes, costs, verification and preserved failures](../ogi-phylo-results/grammar-current-continuation.8inm5ata/RESULTS.md).

## Full startmat continuation and explicit caller limits — 2026-11-23

The full startmat delivery keeps all 29,903 original columns and 14,966 patterns,
with productive ports bounded to 16–128 physical leaves. This is no partition
or named-taxon cap: independent verification preserves 33,039 named terminals,
including aliases. Five explicit per-call/publication/selection/refresh controls
permit the large checked calls while retaining old defaults, memory/provider
bounds and cumulative no-refill accounting. Input witness W and exact Source
entry V are separate authorities; preexisting span benefit earns no edit credit.
Here both are 59,446, so bootstrap span gain is zero.

All five fresh Native processes exit 0. Calibration and three comparison rows
publish whole verified pairs at 59,446/actual UA 2; fixed join-only has no qualifying
port and retains the input hashes. Both Current orders finish four opportunities,
32 matched probes, four promotions and two exploratory/no strict adoptions.
They adopt a fragment at 315:1 with Q59,448, then one at 18:55 with Q59,446; later
ports 19:54 and 788:0 do not adopt. Both orders serialize the same final pair.
This establishes neither named disjointness nor new Current response masks.
The independent host checks all four Source payload/span/member results and all
original-column TREE scores, with exact-byte proof reuse for one duplicate TREE.
Thirty fresh R/ASan-leak/nonrecovering-UBSan caller/profile checks pass; 27 unchanged
kernel/profile results retain qualification. Two host collector failures remain
preserved and were repaired before scientific scoring, without Native reruns.

Measured Current wall is 89.606/90.309 s. Bootstrap costs 38.333/38.785 s, two refreshed
geometry wrappers 23.801/23.876 s, publication 11.911/12.043 s and catalogue wrappers
5.723/5.733 s. Final preparation owners cost 2.319/2.334 s; selection is only about
64 ms. These nested measurements are not additive phase totals. Current uses
29.127B of 120B WORK; selection/refresh spend 16.032M/0.513M within 10B/5B limits.
Fixed fragment also records two full Source chart solves, 27.576 s and 28.313 s;
Current has no comparable second Source chart. Bootstrap/arm scopes and producer
coverage differ, so process times do not establish equal-efficacy speed. No
strict scientific gain is observed.

Prioritize exact reuse and attribution of repeated preparation, carrier/geometry
and whole-TREE work under actual current dependencies. Preserve full observations,
fresh function equality, retirement ordering and independent publication checks.
The worse-then-neutral portfolio spends both exploratory slots; improve the
information and order used to allocate that finite allowance alongside reuse.
Distinct ports, larger Source families or larger caps alone are not novelty,
missing-clade or exhaustion evidence. This records the next measured frontier;
it introduces no further implementation or experiment.

[Full startmat outcomes, limits, costs and preserved postprocessing failures](../ogi-phylo-results/startmat-grammar-continuation.upkc5qpo/RESULTS.md).

## Raw geometry, direct matching and response allocation — 2026-11-23

Current uses raw emitted TREE topology for temporary geometry, direct carrier
matching and persistent immutable witness preparation. Temporary stored
assignments are not score receipts: Q comes from the complete refreshed function,
H equality and copied support. Final publication still assigns and verifies all
original columns, observations and Source membership. Preparation reuse requires
the same live geometry object/provider/revision. A paid exact support-set,
equal-price and literal-prefix proof can retain that same object across Current
adoption; it never permits preparation reuse on a replacement. Reset precedes
replacement or retirement. Numerical H/bank frames always refresh.
The redundant Current assignment/extraction branches are retired; SDK parity
controls remain separate.

`--value-policy price|response` defaults to price. Response compares full masks
against the minimum baseline over every actual Current child frontier, then
prioritizes complete new/cheaper nonstrict responses. Strict lowest-Q gain retains
priority, unknown remains unknown, and at most one complement consumes the existing
two exploratory slots. The response ledger is one 200M lifetime allowance inside
selection and the existing 128 MiB role. It is a ranking policy, with no future-edit
equivalence, pruning, guaranteed gain or global-exhaustion claim.

Six full startmat runs preserved all 29,903 columns/14,966 patterns and 33,039 named
observations. Archived fragment/join price took 88.917/91.072 s; optimized price
took 62.839/64.940 s and response 64.593/65.239 s. All published identical final
Source/TREE bytes at independently checked 59,446/UA2, with two exploratory commits
and no strict gain. Response measured new port-union masks but chose the same
winners; the finite fragment control distinguishes price 4 from response 3/weighted 9.
Final byte identity does not establish intermediate support-set identity.
Complete scan pools by opportunity were 1, 1, 2 and 30, with useful counts 1, 1,
2 and 28. Both commitments were uncontested; the richer pools arrived after the
neutral quota was spent. This does not establish ineffective response ranking.
The next policy comparison should retain a bounded wider/cross-port candidate
prefix before spending neutral slots, with strict-gain priority, coherent fresh
Current demand and one paid lifetime bank preserved.

Measured optimized temporary geometry totals fell to 1.356–1.383 s from
23.220–23.618 s; preparation lifecycle events totalled 0.582–0.597 s. Bootstrap
still took 39.000–40.730 s and full publication 11.727–12.101 s, versus numerical
selection at 0.064–0.274 s. These nested/event measurements do not sum to process
wall time. Fragment price peak RSS was about 40.9 MiB higher; configured caps held.
The next measured frontier is dependency-qualified reuse in the remaining
bootstrap/publication work, alongside better response-informed use of the two
neutral opportunities. Preserve original-column verification and exact lifetime
guards; new masks alone do not prove a useful complement or biological improvement.

[Delivery, costs, qualification and preserved test-only failures](../ogi-phylo-results/startmat-geometry-response.ott5mt9v/RESULTS.md),
[public geometry/response contract](../ogi-phylo-results/startmat-geometry-response.ott5mt9v/PUBLIC-GEOMETRY-RESPONSE.md).

## Endpoint reconstruction and controlled grammar-edit studies

### Purpose and connection to grammar-native discovery

Develop a bounded retrospective feature: given a baseline grammar and two
comparable trees, describe their structural differences as replayable grammar
edits, establish which edits current operators can express, and measure their
individual and joint score responses and complete computational costs. Use the
results to design a subsequent target-hidden grammar-native search experiment.
This section specifies a proposed delivery, not an implemented command or a
new campaign/goal allocation. It follows this document's coherent-parse,
typed-interface, exactness and ownership rules.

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


## Bounded endpoint reconstruction and cross-port allocation — 2026-11-23

The first endpoint-study consumer and a two-port neutral-allocation option are
implemented. [Usage](tools/GRAMMAR-ENDPOINT-EXPERIMENT.md) describes the bounded
`larch3-grammar-endpoint-experiment` interface. Exact all-name observations,
reference, rooted clades/partitions and coherent Source membership precede
retrospective target-guided selection of supported THREE/FOUR/JOIN/FRAGMENT
recipes. Fixed creator dependencies, closed subsets and two dependency-valid
orders retain their actual grammar meaning. Complete functions, fresh outside
pricing, retained root repair and verified owned publication stay separate.
An ordinary whole-target union is a separate reference construction. It does
not establish that supported lowering reproduces its language or that a search
has discovered the supplied target. Grouped aliases currently support exact
comparison/membership only, with an explicit singleton-only lowering boundary.

Independent finite controls reproduce `[4,4,4,3]` and weighted
`[12,12,12,9]`, including target replay, fixed feasible subsets, order agreement
and signed interactions. Both real frozen cases expose the current lowering
limit: d1 retains exact 11,875 with no selected recipe, while its separate target
union is exact 11,870; startmat retains exact 59,447 with no selected recipe,
while its target union is exact 59,446. TARGET remains absent from each main
lowered grammar. Target-only clades compare the two endpoint trees; missing G0
productions are a separate inventory. Neither case supplies real edit-interaction
evidence. d1 tests
four of 39 eligible interfaces, all Source carriers of one 120-leaf named clade;
startmat tests two of 21, both Source carriers of one 90-leaf named clade with nonbinary
roots. d1's bounded candidates add no target matches; startmat explicitly
refuses unsupported unary/n-ary productions. These are bounded coverage results,
not impossibility or saturation claims. All original columns and observations
remain in scope. The full endpoint workflows cost 2.220 s and 358.359 s,
respectively, including reference, baseline, empty subset and empty-order checks.

`--neutral-pooling ports` compares two completed port prefixes before committing
an exploratory edit, retaining at most two owned typed descriptors and freshly
revalidating the selected edit. The default remains `eager`. Strict gains retain
priority; Current adoption discards the old pool. The same two exploratory slots,
four numerical promotions and WORK/time/storage limits apply. Fresh selected
validation consumes a promotion; insufficient remaining capacity falls back to
the existing eager behavior. This is opt-in allocation, not an enlarged budget.

Six full-column startmat controls all retain 59,446 and select the same FRAGMENT
at `19:54`, then FOUR at `788:0`; final Source/TREE bytes agree across all six.
Pooling compares these opportunities earlier but spends four promotions in 16
probes and stops incomplete on promotion capacity. Eager schedules complete
32 probes with four promotions. Both numerically visit the same two distinct interfaces;
pooling loses later revisits. No improved adoption, score or matched-coverage
speed is demonstrated by this case. Actual timings and cap scopes are recorded
in the [delivery evidence](../ogi-phylo-results/grammar-endpoint-pool.nt_xq9l_/RESULTS.md).

All ten published roles pass independent whole-original-column checks for
assigned TREE score, actual UA, observations/reference, coherent membership and
old-span preservation; append roles retain exact old payload. Five distinct
TREEs receive fresh scoring and repeated bytes reuse those proofs. These checks
supply no additional Source-optimum or interaction authority.

The next explanatory frontier is a dependency-complete target-production
construction that bridges specific missing clades and partitions, with explicit
hard-polytomy semantics and checked lowering where supported. Deduplicate
semantically equivalent family interfaces before spending cut capacity; preserve
distinct Source carriers where their continuations differ. Avoid repeating full
numerical attribution for an empty recipe inventory. A positive real lowered
replay should precede claims about real pair interactions. Keep reference import
and ordinary optimizer discovery distinct throughout.

For prospective allocation, first reduce the cost of dependency-qualified
selected refresh so that a wider pool can compete without silently consuming
later coverage. Evaluate any revised policy under newly frozen matched limits;
do not reinterpret this promotion-capped run as a successful broader search.
Hold concrete alternatives/provenance, complete numerical checks, no-refill
accounting and explicit incomplete status. Thirty-three fresh affected R/AS/UB
results and 27 retained unchanged kernel results qualify this delivery; three
actual test-only failures and their narrow reviewed repairs remain preserved.


## Literal production closures and local attachment prerequisites — 2026-11-24

The endpoint consumer now has opt-in `--recipes production|both`; `controls`
remains the default. A proper-port atomic closure lists each missing literal
production child-before-parent, including unary and n-ary AND groups. It reuses
coherent Current subtrees and anchors new payload/genomes to Current, without
copying TARGET payload. Canonical reuse must be sufficient and acyclic; repeated
same-key unary levels may refuse. Each closure separately reports its internal
rows and child/witness dependencies. The default per-closure caps are 32 planned
nodes (including reused frontier nodes) and 256 required edges. Existing global,
call, cut and macro allowances remain unchanged.

Production discovery tests actual Source-port/TARGET-occurrence containment.
A subtree present elsewhere in the grammar can still be missing at a required
port. Such zero-new-row attachments are eligible; distinct unary occurrences
remain distinct. Production/both need not stay within START's chosen parse.
Advisory attachment-readiness/child-first priority is bounded allocation, not
port equivalence, numerical pruning or proof of profitability. Default controls
retain their earlier discovery rules. No equivalence merging is inferred from
leaf-set equality. Actual generic chart extension/root repair supplies the value;
binary regional prediction is unavailable for these literal closures.

Fixed replay includes creator dependencies on actual appended witness edges,
even when both endpoints are old nodes. All old payload/span and observations
remain. Main FAMILY wire IDs follow the declared dense owned save; reload vector
positions and context/reference projections have separate identity scopes.
Attribution can be disabled; empty inventories derive only from an actually
solved unchanged baseline, with explicit bounds/gain availability and no repeated
cold subset/order solves. A completed shorter macro prefix remains valid when a
later same-key closure refuses; a partial macro is never published as complete.

Independent finite checks cover hard-star construction, unary levels, coherent
membership traps, old-node edge creators, actual appended-node/AND-group/edge
geometry, payload, weighted values, exact subsets/orders and honest caps.
Release, ASan with leak checks and nonrecovering UBSan pass on the affected
consumer/exporter. Fifty-seven unchanged pool/kernel profile results retain
qualification. Actual build/test failures and their narrow repairs are preserved.
[Usage](tools/GRAMMAR-ENDPOINT-EXPERIMENT.md),
[delivery evidence](../ogi-phylo-results/grammar-production-closure.dkbk8hbe/RESULTS.md).

The broad d1 and startmat runs spent their selected cuts on existing-subtree
attachments, adding no literal production rows and retaining 11,875/59,447.
These are useful capability/coverage observations, not score improvements. The
d1 four-edit study completes all sixteen subsets, two orders and six extra pair
checks; its available exact interactions are zero. The old empty-inventory d1
control now uses two chart solves rather than five, deriving its empty subset
and order records without additional solves.

A separately frozen 70-leaf count-window d1 run selects three actual Source
carriers of TARGET occurrence 237 and reconstructs the supplied 11,870 topology
without the whole-target union. Its first macro creates thirteen binary
productions/twenty-seven edges at one carrier and remains 11,875. A dependent
one-edge attachment at another carrier then reaches exact 11,870/UA0 and full
TARGET membership. Source dimensions become 1,175 nodes/2,155 edges. This is a
known-target reconstruction through productive prerequisites, not new discovery,
extra recombination below TARGET, or independently admissible pair interaction.
Attribution is off in this run; the dependent singleton has no zero-gain meaning.
Process wall is 7.430 s within the original 20B WORK/120 s allowance.

The 90-leaf count-window startmat run still chooses two other globally available
TARGET occurrences (34592 and 31875), adds two neutral edges and retains exact
59,447/UA2. It never selects missing-production occurrence 25774. Cardinality
selection therefore does not demonstrate failure of literal n-ary construction
or identify a unique named clade. Full original columns and observations remain
in scope. The reduced attribution/reference coverage is declared; these process
times are not matched-coverage performance comparisons.

The next selection frontier is demand on the missing-production goal and its
prerequisite cone. Preserve useful lower attachments without allowing unrelated
ready ports to consume every cut. Bind explicit occurrence/named-clade controls
to the actual input identity; leaf count alone is insufficient. Keep global
missing partitions, local coherent deficits, response novelty and attained root
gain separate. The d1 trace also motivates evaluating legitimate Current donor
anchors separately from attachment placement, retaining exact canonical and
single-port checks rather than salting genomes to force admission.

Use measured work/copies/ownership overlap and complete root response to assess
such policies. Budgeted neutral exploration is justified by a productive dependent
example, not a claim that neutral additions generally pay. Retrospective TARGET
information must remain absent from deployed prospective features; establish a
newly frozen, accurately scoped comparison before claiming search improvement.


All eight published roles pass independent whole-original-column scoring,
actual UA, reference/named observations, Source membership and old-span checks.
Five additive outputs retain exact old payload; three ordinary reference unions
have their separate up-to-ID span contract. Six distinct TREEs receive fresh
scoring and two repeated outputs reuse exact-byte proofs. For focused d1,
independent topology checking establishes TARGET absent from G0 and present in
the published Source. These checks validate the attained witness/grammar
membership, not a host proof of Source optimum or interaction.


## Goal-aware endpoint port selection — 2026-11-24

The endpoint study now separates missing-goal selection from ready-port allocation.
The opt-in `--selection goal` policy selects a globally missing recursive literal
TARGET subtree, reserves its primary proper Source placement, and uses the
remaining bounded cut inventory for concrete prerequisites and alternate actual
carriers. The default `ready` policy retains its earlier behavior. This remains
retrospective structural guidance, not a deployed prospective search policy.

A canonical blocker is useful causal evidence only when the literal planner
identifies the actual insufficient Current node and corresponding TARGET
occurrence. Follow its typed required child groups, including nested blockers
beneath a not-yet-constructed parent partition. Keep actual parent/clade/anchor
identities: the earlier d1 reconstruction needed construction at one carrier
followed by attachment at another. Equal clades and attachment readiness alone
supply neither port equivalence nor a dependency proof. Rank constructible
prerequisites child-first and revalidate against Current after each adoption.

Goal records and planner probes consume one owner-cumulative candidate allowance.
Selected cuts are append-only across the main prefix; completion does not refund
slots. Existing macro, closure, WORK, discovery, call, time and provider limits
still apply. Partial cone discovery may execute useful prerequisites but cannot
certify that a goal is impossible or that untested alternatives have zero value.
Goal learning stops when primary-placement regional containment is established;
full TARGET containment, whole-root value and publication are separate results.

Explicit focus accepts a TARGET input wire ID and/or the full exact named clade,
bound to byte-identical decoded TARGET input while both input owners are live.
A size, hash, leaf count or reloaded table index cannot replace this binding.
Ambiguous unary occurrences require disambiguation. A missing focus can lift to
a proper literal ancestor with an eligible Source port, with focus and placement
reported separately. A globally missing goal with a legal geometric placement
can still be canonically unconstructible; that is an explicit bounded outcome.

The finite distraction fixture and four-arm same-budget d1/startmat study are
specified in [the delivery evidence](../ogi-phylo-results/grammar-goal-selection.bul2thxc/TRIAL-PLAN-FINAL.json).
[Consumer usage](tools/GRAMMAR-ENDPOINT-EXPERIMENT.md#goal-aware-port-selection)
defines the options and distinguishes focus binding, regional repair, root score
and actual owned output.


The frozen four-arm delivery reconstructs d1's supplied11,870 topology with
exact input-bound focus237/all70 names: one atomic closure adds five anchored
rows/eleven edges under the broad unchanged4..128 leaf window. Automatic startmat
now selects missing occurrence25774 (90 leaves), adds three rows/fifteen edges,
and reaches59,446 from59,447. The regional goal is represented; the full supplied
TARGET remains absent on startmat. Independent whole-original-column scoring,
actual UA0/2, old literal payload/span and witness membership pass all four
published outputs. These are known-target reconstructions, not prospective
search or new score records. Attribution/reference are off throughout.

Ready d1 remains11,875 with four neutral edges. Automatic d1 chooses larger
occurrence181 and hits the unchanged production cap before edits; its incomplete
report and solved baseline publication remain explicit. Construction-cost-aware
shortlisting or bounded typed decomposition is therefore the next allocation
frontier. Do not discard a canonically blocked goal merely because it needs real
prerequisites, or treat a capacity cap as proof of an impossible goal.

Affected Release, ASan with leak detection and UBSan pass; unchanged pool/kernel
coverage is retained separately. Two actual fixture/CLI failures and narrow
repairs are preserved. Exact same-size foreign-basis and malformed duplicate-name
guards remain. [Result/cost/limit record](../ogi-phylo-results/grammar-goal-selection.bul2thxc/RESULTS.md)
keeps regional membership, whole TARGET membership and attained root score
separate and records the next bounded scope.

## Target-free closure portfolios and affordable exact evaluation

Direction update, 2026-11-24. This section sets the next implementation and
experimental priorities after goal-aware endpoint selection. It does not mark
the planned producer, closure-pricing or batch-completion work as delivered.
Historical results above retain their actual inputs, coverage and authority.

The central path is:

```text
retained Current and checked witness
  -> bounded region/carrier portfolio
  -> target-free fixed-exterior local search
  -> owned local topology and complete response
  -> typed literal closure planning and staged pricing
  -> jointly admitted family batch and affected-cone repair
  -> selected verified witness / deferred publication
```

Use the existing native owners, local-search interfaces, incremental chart and
machine-session/enrichment facilities. Add small compiled interfaces where a
concrete seam is missing; do not introduce a new controller framework, authority
registry or scheduler. Keep shipped code on libogi, with explicit ownership,
fallible storage, finite cumulative budgets and measured copy/growth overlap.

### Evidence motivating the producer priority

The bounded small-operator experiments have produced little numerical value,
while stochastic fixed-exterior regional solving and trajectory unions have
supplied useful new structure. This supports prioritizing proposal quality and
subclade creation. It is an empirical diagnosis for the tested enrichment line,
not a structural exhaustion theorem for THREE/FOUR/JOIN/FRAGMENT or all SPR.

On one binary witness skeleton, THREE has the familiar NNI interpretation.
Complete grammar families retain alternatives outside that witness, however,
and FOUR covers all fifteen rooted four-block shapes. FRAGMENT explicitly adds
connectors and can create new proper parent clades. The limitation is retaining
the interiors of atomic donor families, not an inability to create any subclade.
Local optimality of one TREE does not prove that all grammar-family operations,
multi-step paths or new donor interiors are unproductive.

The d1 restart that reached 11,870 from a 23,917 random start used 434 strict
moves: 433 NNI and one SPR. This demonstrates the value of diversification and
descent in an exact exterior context. It does not establish that the intermediate
moves, interpreted as grammar additions against a common G0, have strongly
super-additive value. Additive grammar value cannot worsen; a poor added TREE
may merely be neutral, and a partial edit may be infeasible without prerequisites.
See [the context-search result](D1-CONTEXT-SEARCH-PLAN.md#delivered-result).

The later canonical 14,261 alternative was refused after the 14,249 addition;
it was not a worse adopted root score. The root remained 14,244. That record
diagnoses insufficient canonical family reuse and motivated the delivered
exclusive-port root-family union; it does not prove that changing genome keys
would improve scores.

### A shared regional closure compiler

Extract the topology-driven literal compiler from the endpoint tool into a
small reusable interface. Keep retrospective `(G0,S,T)` studies and target-free
production as separate callers of the same checked construction mechanism.
The target-free caller consumes locally generated topology, not a hidden future
TREE, endpoint difference, expected winning score or target-derived cut list.

The existing [literal planner](tools/larch3_grammar_endpoint_production.cpp)
already constructs unary and n-ary productions, reuses sufficient coherent
Current subtrees and anchors new payload in Current. Its present shape/universe
admission expects the whole named observation universe. By contrast,
[`materialize_local_topology`](include/ogi_phylo/native_context_boundary.hpp)
encodes only the region and a fresh reference UA. Connect these through a
checked regional leaf-ID/shape adapter into Current's global universe. Do not
require whole-TREE graft/publication for each solver outcome merely to satisfy
the endpoint caller's admission form. Discard the local synthetic UA at this
adapter; preserve the original exterior attachment and observations.

`search_local` offers borrowed topologies and response rows whose leases end
when its joined sink returns. Copy selected topology, response basis and
provenance into separately budgeted consumer-owned immutable storage before
returning. Keep the prepared boundary, original witness and providers alive
for every later use. Materialization alone supplies no whole score, actual-UA
or Source-membership authority. Callback/consumer work must be charged separately
where the search report explicitly excludes it, without double charging shared
preparation.

Current local search supports proper regions with singleton, singly named
uncondensed observations. Preserve full versus sampled neighborhood and
root-slot distinctions. A 40..150-leaf portfolio is a deliberate controller
scope decision: the endpoint CLI currently stops at 128 leaves, while the local
search interface supports larger regions. Declare any extension and its closure
limits. Record a large unconstructible outcome as censored coverage, or decompose
it through sound typed obligations; do not silently refill or raise limits to
force a result.

### Complete closure pricing before Source construction

Production closures currently bypass the legacy graph-free `price_build`
path. The [profile bank](include/ogi_phylo/native_grammar_profile_bank.hpp)
and its preparation descriptors have fixed binary/three-join storage as well
as numerical caps. Generalization needs a bounded variable-arity descriptor,
not just a larger constant. Use child-before-parent rows with explicit Current
references, earlier-row references, required child groups and original basis.

The outside owner already handles n-ary contexts and arbitrary complete mask
vectors. Reuse the existing exact unit-edge reduction in the ordinary chart:
for child cells `(c_i,M_i)`, the parent's baseline and mask are

```text
c_parent = sum_i c_i + k - max_s count_i(s in M_i)
M_parent = argmax_s count_i(s in M_i).
```

This preserves actual unary, binary and hard n-ary edges. A hard star with
leaves A,A,C,C costs two; the binary refinement `((A,A),(C,C))` costs one.
Sequential binary Fitch joins would change the grammar's meaning.

Exact pricing evaluates the compiled family, including every complete reused
Current frontier, all new AND-group products, cheaper realizations of existing
mask vectors and canonical-reuse extras. The solver's one concrete `(B,M)` can
be priced first as an attainable upper-bound signal after construction and
interface feasibility are established. It is not generally the complete
closure response: reuse deliberately retains more than that one literal TREE.
A negative result for that witness cannot reject opportunities in the richer
family. A positive compatible witness is useful even before the full family
pricer is available, so that pricer need not block an initial producer study.

The localized equality `V_new=min(V_old,min(B+H(M)))` retains every condition
in the earlier theorem: unchanged exterior, the same typed cut, every new parse
crossing it once, and complete newly enabled regional responses. New nodes plus
one attachment edge are not a replacement proof. Shared canonical completion
or another edit can alter exteriors; enlarge the scope or use coherent global
repair when the single-cut footprint does not hold.

First establish complete trial-function equality against the built candidate's
cold regional chart, then compare the localized prediction with root repair.
Cover unary/binary/hard-nary productions, sufficient canonical reuse with extra
alternatives, zero-new-node attachments, refused collisions and capped trials.
Incomplete functions remain unknown and cannot supply an exact no-gain result.

### Actual carriers, family batches and admission cost

Evaluate bounded compatible carriers instead of identifying a region by leaf
count or named clade alone. A strict price through one old coherent compatible
context is attainable after sound additive admission. A miss on old contexts
is inconclusive for a joint enlargement that can create new contexts. Compile
or revalidate per actual parent/group/anchor: canonical reuse can make the
compiled family differ between carriers even for the same literal topology.

Prefer a checked witness-path carrier for an inexpensive attained control and
clean initial attribution. Prefer the smallest affordable proper region enclosing
the intended structural differences. These are ranking heuristics, not eligibility
filters or equivalence rules. Retain bounded alternate carriers; previous d1
reconstruction needed creation at one carrier and attachment at another. Current
production-ready allocation already prefers available subtrees and smaller/deeper
occurrences. The automatic goal policy's missing-count/size priority and
first-changed-plan admission still motivate an affordable multi-goal shortlist.
Preserve useful canonical-blocker prerequisites while distinguishing their
evidence from a capacity-limited larger goal.

Admit several useful outcomes at a frozen port in one repair when joint
canonical admission and resources allow. A batch is not necessarily the union
of independently priced root functions: shared root/intermediate identities
can create child-family cross-products absent from either standalone closure.
Complete those functions and validate the affected footprint jointly. Existing
exclusive attached-root union does not automatically solve arbitrary shared
intermediate completion. Multiple ports require joint coherent repair; do not
add independently measured gains, even for disjoint taxa.

Charge actual products, work, admitted states/choices, copying, old/new growth
overlap and retained width. Width alone does not bound failed product enumeration
or lifetime admissions. Retain a small count ceiling as a safety limit while
allocating exploratory effort by measured cost rather than only two first-come
slots. All probes, refused preparations and discarded trials remain paid.
Numerical mask deduplication must retain iterable structural alternatives and
their editable provenance.

Improve canonical refusal diagnostics locally: sufficient reuse, insufficient
Current family, repeated planned identity, forbidden ancestor/cycle, and resource
cap should be distinguishable. A matching compound key and insufficient family
are related causes, not independent "genome versus family" categories. Stored
internal genomes do not constrain free-label Sankoff scores, but they participate
in canonical sharing and hence can change the grammar span. Compare legitimate
deterministic unsalted anchors under the preserved payload/span contract; do not
choose a genome merely to bypass a refusal or mutate old identities. General
shared-family completion remains an explicit grammar edit with its full response
and repair consequences. When extracting dependency bookkeeping, check every
shift/index against its representation bound before relaxing today's 16-recipe
cap; the current cap does not itself expose a shift past bit 63.

### Observed-state veto: accepted theorem and scope

Assume a nonempty proper region, singleton leaf observations, free internal
states, unordered unit edges and positive integer pattern weights. Reference/UA
and the cut edge have the earlier exterior convention. Let `O_p` be the set of
observed states below the region and `d_p=|O_p|`. For every admitted regional
topology, with inside minimum `b_p` and root argmin mask `M_p`:

```text
b_p >= d_p - 1
M_p is a subset of O_p.
```

For the first claim, contract every connected equal-state component of any
assignment. At least `d_p` components remain in a tree, requiring at least
`d_p-1` changed edges. For the second, use induction and the unit-edge saturation
law. An unobserved root state is absent from every child's argmin mask, so it
pays one above each child's minimum. Choosing a state from any child's minimum
mask saves at least one and cannot cost more on the other child edges. This
argument includes unary and hard n-ary nodes.

For a coherent outside row `r=(C_r,S_r)`, therefore:

```text
Q_r >= C_r + sum_p w_p * (d_p - 1 + [O_p intersect S_r,p is empty]).
```

Taking the minimum over all admissible coherent outside rows preserves this
lower bound. If it is at least the exact current `V(G)`, no regional re-solving
under that typed interface and unchanged exterior can strictly improve `V(G)`.
A certified relaxation covering a superset of contexts can also supply a
rejection lower bound. A minimum over sampled/witness rows cannot establish a
global veto: it covers only the corresponding frozen exterior family. Apply
the test separately to actual interfaces; one port's veto is not all-carrier
or future-grammar exhaustion.

Count all original pattern weights and inactive contributions exactly once.
Private active preparation already folds inactive contributions into its
constant and is not a raw full four-state response. Do not add a second
full-pattern term to that projected constant. The virtual inside pair
`(sum_p w_p(d_p-1), O)` may be unrealizable; it is a relaxation, never an
attainable upper-bound witness or publication receipt.
Use checked weighted arithmetic and explicit infinity/unavailable values;
overflow or an incomplete row family must not become a finite rejection bound.

The stated `d_p-1` rule cannot count the union of ambiguous observations: two N
leaves have union size four but minimum cost zero. An ambiguity extension needs
a separately justified bound, such as the minimum number of states hitting
every allowed-state set minus one. Fixed internal observations, including a
synthetic UA inside the region, and non-unit edge objectives need their own
proofs and interfaces. Do not enable this theorem for them by analogy.

Cache a proved no-gain result against the complete numerical row contents,
including baselines, typed interface, original observations/basis, completeness
and valid dependency scope. Exterior growth can lower H; new rows or cheaper
baselines must reopen the affected test. Equal masks, dimensions or an unchanged
winning row are insufficient. Reuse through known unchanged dependencies is
preferable to blanket recomputation. A lower incumbent cutoff does not invalidate
a previously proved veto when the exterior domain and other hypotheses stay
unchanged. A short unsuccessful stochastic probe is ranking evidence, not this
certificate.

### Exploration uses complete responses, not scalar hard filters

For two inside profiles compared against the same current typed H,

```text
Q_e - Q_i = (B_e - B_i) + (H(M_e) - H(M_i)).
```

Log these terms. They distinguish inside improvement, boundary attenuation and
mask novelty and can guide bounded parent enlargement, joint proposals and
retention. Comparing to a nonoptimal witness's `Q_i` is not automatically a
comparison to `V(G)`. Keep the existing cutoff/root-value availability explicit.

Do not require all exploratory outcomes to have equal inside cost and different
masks. Inside-worse/current-boundary-neutral profiles can become useful after
exterior growth; inside-better attenuated profiles can complement another edit.
Enlarging a parent after attenuation is a proposal hypothesis, not a compulsory
alternative to retaining the original response.

A concrete unit-edge example uses six leaves a1,a2,a3,b1,b2,b3 and two patterns:
`AAA BBB` of weight two and `AAB BBB` of weight one. The binary trees

```text
T_i = ((a1,a2),(a3,((b1,b2),b3)))
T_e = (b1,(b2,(b3,((a1,a3),a2))))
```

have `(B_i,M_i)=(3,(A,AB))` and `(B_e,M_e)=(4,(B,B))`. Against outside row
`C=10,S=(AB,B)`, both H values are ten: the second response is inside-worse and
boundary-neutral. After adding an admissible row `C=2,S=(B,B)`, their completed
values are seven and six. These exterior rows can arise with fixed singleton
observations and UA B: an old A-dominant mixed-cherry sibling versus a new
A-cluster/B-background sibling, with the second column all B. This is an
algebraic response example, not a measured dataset result.

Use complete-response dominance for sound numerical rejection in its proved
interface scope. Scalar strata and sampled response similarity guide allocation;
they do not prove future-context dominance or authorise deleting structural
alternatives. Retain a finite allowance for distinct nondominated responses and
complementary bundles, recording their actual cost and uncertainty.

### A target-hidden corpus and bounded interaction study

Build a corpus of solver outcomes and closure attempts across profitable,
flat and unresolved cases. Start from earlier d1 and d4 checkpoints where
ordinary SPR still finds gains. Reserve the d1 plateau cases for transfer and
admission checks, and use startmat to test scaling. Follow the
[checkpoint and proposal sampling plan](#productive-checkpoints-and-replacing-spr-merge).
Census eligible mid-size proper regions and actual carriers. Declare the
size-band and producer schedule, seeds, exclusions and cumulative caps before
execution.
The inspected records do not establish a complete 40..150-leaf band sweep.
Existing inherited-pressure/descendant selection already goes beyond the old
tau top-eight; extend its coverage rather than describing it as unchanged.
Tau or inside-gap density is a ranking hypothesis, not recoverable gain.

Measure interactions between fixed, jointly admissible closures at a common
baseline, including selected pairs at different ports. The old four d1 contexts
are nested/overlapping, so they are not automatically independent interventions.
Preserve closure meaning, actual canonical admission and prerequisites. An
infeasible dependent singleton has undefined gain, not zero. The internal
NNI/SPR steps of one closure are not independent grammar atoms merely because
they occurred consecutively during descent.

Use cheap compatible graft witnesses to bound subset values before spending
cold-chart solves. Establish that each graft belongs to the tested subset
grammar. An attained `U_A < V0` proves an improvement exists. Upper bounds alone
do not prove no gain, exact gain or generally an interaction sign. Retain the
earlier interval law, for exact baseline V0:

```text
L_A <= V_A <= U_A
g(A) in [V0-U_A, V0-L_A]
I(e,f) in [L_e+L_f-U_ef-V0, U_e+U_f-L_ef-V0].
```

Escalate when these intervals do not resolve the requested question. Apply the
known additive monotonicity where valid, and propagate an inexact baseline's
interval rather than replacing it with a witness score. Keep selected exact
controls; do not require 64 cold subset solves for every production corpus.

`publish_local_tree` is not a cheap score query: it requires an already known
exact fixed-exterior expected total and performs fresh whole assignment and
independent verification. Price a local topology/response against a prepared
compatible witness exterior first; that price is an attainable graft upper
bound after membership/footprint checks. Defer actual whole publication to
selected winners or the final checkpoint.

### Amortisation and measurements before adaptive allocation

Reuse the existing retained chart across epochs and extend useful preparation
across regions/invocations. Endpoint `run_branch` already initializes one chart,
repairs across its epochs and publishes at its end. Machine sessions retain a
workspace, and ordinary `merger_enrich` already supports retained chart/Source
state and no-output calls. The missing work is connecting the target-free
closure producer to those owners, not inventing another session architecture.
See [machine sessions](MACHINE-SESSION.md) and
[native enrichment](docs/NATIVE-ENRICHMENT.md).

The historical roughly 40-second bootstrap, 12-second publication and
64..274-millisecond selection figures describe a different Current consumer;
their nested timers cannot simply be added or transferred to the endpoint
consumer. The latest startmat goal run took 275.100 seconds overall, with a
26.978-second baseline chart and 27.284-second whole replay step. The chart row
named `endpoint_repair` reports 9.600 seconds measured from before Source
construction: it includes the separately reported 8.870-second build. The
roughly 0.730-second remainder covers retained extension/solve plus intervening
overhead, consistent with the review's roughly 0.7-second repair estimate;
9.600 seconds is not repair alone. Build-through-repair is nested inside the
27.284-second step; adding it again to the build or whole step double counts.
The baseline chart is separate from that replay step. START/TARGET assignment
plus verification took 9.457/9.378 seconds. Publication reports work without its own elapsed
timer. Most wall time is not attributed by those counters. Add nonoverlapping
phase timers for full shape/universe construction, membership initialization,
discovery/probes, preparation, trial/build/repair and publication before claiming
which dominates or how much a longer session removes. These are observations,
not performance targets or mandatory timing wins. The
[qualified run record](../ogi-phylo-results/grammar-goal-selection.bul2thxc/RESULTS.md)
retains the full scope.

Use a progressive evaluation ladder with accurately scoped results: typed
admission and sound veto; shared witness-exterior preparation/probe; local solve;
complete family/outside pricing where justified; joint construction/repair; and
selected verified publication. Per-row H queries may be cheap once prepared,
but price formation, all-carrier coverage and complete outside construction
have separately measured costs. Do not turn a measured millisecond query into
an unmeasured whole-operation cost promise. Existing batched witness preparation
can share one original-pattern DP stream across up to eight carriers.

Record `(action, cost, result)` under the deterministic schedule before adapting.
Include region/port and producer, closure rows/edges/reuse, response masks and
baselines, B/H decomposition, current cutoff, profile/products/width, actual work,
time, copies, memory overlap, preparation reuse, propagation and verified gain.
Record attempted, unsupported, incompatible, budget-capped and completed-no-gain
outcomes and separate their denominators. Unsupported, incompatible and capped
attempts are not no-gain labels. A completed exact no-gain closure is a valid
zero-immediate-gain label for that Current/interface scope. An unsuccessful
stochastic probe records only zero attained gain under its declared budget,
not zero regional potential. New-context uncertainty must remain explicit.
A small cost-aware allocation table may follow enough evidence; no bandit,
learned policy or framework is justified merely by two positive examples.

### Recommended implementation order and acceptance

1. Extract the checked regional closure core and global leaf mapping, with
   bounded owned topology/response capture. Keep endpoint replay using that same
   core and preserve all previous construction/payload/span assertions.
2. Add variable-arity complete closure trials and compare their full functions
   with independently built/cold-chart controls. Keep hard polytomies literal,
   canonical extras complete, and capped trials explicitly unknown. Target-free
   positive-witness screening may proceed in parallel without claiming exact
   closure-family rejection.
3. Integrate the local solver and bounded carrier portfolio into retained Current
   using existing session/enrichment owners. Share valid preparation, compare an
   affordable shortlist before consuming inventory, and stage small jointly
   admitted family batches. Refresh only dependency-invalidated responses.
4. Build the checkpoint corpus and test coarse and fine signals against exact
   outcomes before adapting allocation. Run selected feasible interaction controls.
   Keep target-hidden generation separate from known-target replay. Report complete
   responses, attained whole gain and measured costs under the declared budgets.
5. Compare the ordinary, hybrid and direct producers from common starting states.
   Refine decomposition, retention and allocation from the measured results.
   Keep future target information out of proposal and allocation features.

Every adopted grammar batch still requires the existing structural/canonical
admission, preserved old span/observations and declared payload contract, and
complete-root numerical checks. Retained no-output Current is not publication.
Every exposed owned whole-TREE winner or witness checkpoint additionally requires
fresh whole assignment and independent verification over all original columns,
with exact TOTAL, newly measured actual UA and unchanged leaf observations;
deferred publication does not waive those gates. Source-only artifacts retain
their separate structural/numerical scope. Keep honest incomplete/no-winner
distinctions.

Preserve failed Source/tests/executables/raw before narrow repair and affected
retries. Run affected Release and meaningful checks, plus relevant sanitizers
under the [shared verification policy](../ckit/VERIFICATION-POLICY.md) when
memory/lifetime/bounds or arithmetic assumptions change. Pure direction edits
create no Native verification workload. No new campaign count, `/goal`, default
optimizer switch, release gate or obligatory biological improvement follows
from this direction update.

### First target-hidden regional producer delivery

The checked literal compiler is now shared by endpoint replay and
`larch3-grammar-regional-experiment`; see the
[regional experiment interface](tools/GRAMMAR-REGIONAL-EXPERIMENT.md). Its bounded
owned plan maps named observations to the actual Current port, retains complete
canonical alternatives and builds a literal closure without replanning it.
Endpoint replay uses the same compiler rather than keeping a second constructor.

The regional consumer takes only Current and a supplied witness. It maps one
coherent witness derivation to Current, selects proper witness regions, runs the
fixed-exterior local solver, copies retained topologies and optional complete
responses out of leased search storage, and compiles useful outcomes into
additive closures. The supplied witness stays fixed across adoptions. One root
chart survives the bounded portfolio; whole-tree publication is deferred to its
final checkpoint. Work, copied storage, preparation, search, construction,
repair and retirement have separately scoped records.

This first consumer admits strict attained candidates. Its fixed-witness price
Q becomes an attainable grammar upper bound only after actual exterior
admissibility and literal inclusion are established. An exact repaired root
must satisfy `Vnew <= min(Vold,Q)`; it can beat that Q through recombination.
Failure to find a qualifying Q is not an exact negative for the closure family
or another exterior. Optional response-capture censorship is separate from
native search completion, and sampled completion is not a complete neighborhood.

Variable-arity complete-family trial pricing, shared canonical completion beyond
the supported literal contract, neutral family batching, all-compatible-carrier
pricing, adaptive allocation and an ordinary-optimizer default switch remain
future work. Extend this consumer into the existing session/enrichment owners;
do not create a second session architecture. Next measurements should determine
whether solver outcomes are being lost in generation, capture, canonical
admission or global propagation before expanding any budget.

The [first fixed d1 portfolio](../ogi-phylo-results/grammar-regional-producer.ed_bsgjt/RESULTS.md)
now localizes that loss. From the 11,875 Current, the target-hidden producer
copied five fixed-witness Q=11,870 outcomes across four regions; all five failed
with `insufficient_current_family`, before construction or chart repair. Both
the 11,875 and 11,870 controls published their unchanged baselines, independently
checked over all 10,649 original columns with actual UA zero. Each tested eight
of fourteen eligible regions under a one-million-trial cap. This is neither a
full-band sweep nor a negative certificate for regional potential.

Prioritize checked completion of the missing productions in existing canonical
families. Preserve their old productions and literal payload, expose shared-node
dependencies and the actual affected repair cone, and recheck candidate literal
inclusion. A shared-family change can affect more than one exterior occurrence;
it must not inherit a one-cut pricing theorem without its preconditions. These
observed refusals concern family coverage, so they do not justify changing or
salting genome keys. Extend complete-family trial pricing and batching on that
sound construction basis.

## Productive checkpoints and replacing SPR-merge

Test whether stochastic exploration can move from whole-tree SPR and merge to
the grammar itself. Search would choose which productions to propose, which
compatible groups to try together and when to spend work on exact derivation.
Replacing the whole-tree loop and removing SPR from regional proposal generation
are two separate milestones. A grammar-led optimizer can still call a regional
SPR solver as one producer. A direct grammar producer must also be able to
create useful intermediate clades, supply their prerequisites and preserve
compatible alternatives for later recombination.

### Study where improvements are plentiful

Freeze early and intermediate checkpoints from several ordinary SPR and
SPR-merge trajectories. Declare checkpoint positions and characterize their
productivity by ordinary acceptance and gain per unit of work. Track the earliest
phase separately, since abundant easy moves can hide failures on edits that
depend on grammar alternatives. The archived d1 and d4 pilots provide starting
points. Their common fresh witnesses improved from 12,536 to 11,876 and from
14,528 to 14,262 under strict SPR. Pin the actual Current and witness artifacts
and recompute the baseline for each selected checkpoint.
[d1 pilot](../ogi-phylo-results/spr-chart-pilot.fy15dxgy/D1D2-RESULTS.md) ·
[d4 pilot](../ogi-phylo-results/spr-chart-pilot.fy15dxgy/D3D4-RESULTS.md)

At selected checkpoints, pair the same witness with a single-tree grammar and
a modest trajectory-enriched grammar that contains it. Measure gain against
each grammar's own chart baseline. This separates the role of the surrounding
alternatives from the witness score and exposes gain already present in the
starting span. Use different datasets to test broader transfer and retain d1's
11,875 to 11,870 plateau as a separate challenge. Its endpoint reconstruction
also remains a useful check of closure admission and dependent attachment.

Use ordinary accepted steps and selected trajectory segments to identify
concrete production changes and compatible prerequisites. Replay them at a
declared baseline to measure their grammar gain. In parallel, sample legal
target-hidden edits from Current using declared producer and size bands.
Include simple attachments, new partitions of existing subclades, new
intermediate clades, and bounded dependent or joint edits. Record which
producers can generate each class, including direct producers that draw only
on Current grammar information. Document the generation mix and the budget
spent on each class.

Study the profitable cases to propose classes. Use the full screened proposal
counts and a stratified random sample for calibration. Include low-ranked
proposals and retain their sample sizes by stratum, so missed gains and gain
frequency can be estimated. Measure exact or bounded outcomes at a common
baseline within each comparison. Keep canonical refusals, unsupported scopes,
infeasible prerequisites and censored solves separate from exact zero gain.
Set aside entire evaluation trajectories before deriving ranking features.

### Classify how edits affect the root

Use the edit's affected boundary and response as the basis for progressively
more expensive evaluation. Keep actual production identities, dependencies and
editable provenance inside every class.

| Level | Measurements | Use |
| --- | --- | --- |
| Coarse | Required productions, reuse and prerequisites, affected parent interfaces, estimated frontier products and copy overlap, and one prepared witness exterior price when available | Estimate a broad gain and cost band and select which families to sample or refine |
| Fine | Complete weighted regional responses where affordable, survival through actual siblings and parents, and scores under selected coherent outside contexts | Break ties, identify an obscuring boundary or a promising joint scope, and choose which proposals earn repair |
| Exact | Admitted closure or jointly feasible bundle, complete coherently priced boundary where the cut theorem applies, and retained root repair for global evaluation | Establish the score change, measure work and memory, and calibrate the preceding levels |

Distinguish gains usable by the current witness exterior, gains exposed by
other exteriors, local responses absorbed at an ancestor, and gains enabled by
prerequisites or compatible edits. Record the first observed absorption and
the scope of the check. Use these outcomes as labels for evaluation. A ranking
can use only features available at its stage, including any refinement it
already paid for. A class can guide proposal frequency and where to refine.
Numerical pruning or merging requires a proof at the relevant typed
interface. A completed graft gives an attained upper bound once its actual
attachment and literal inclusion are established. A negative result against
sampled contexts leaves the other contexts unknown. Use the existing complete
response and footprint conditions for exact one-cut pricing. Shared canonical
completion or multiple interacting attachments may require joint or root repair.

Evaluate the hierarchy by gain frequency and gain magnitude within coarse
bands, and by the additional verified gains found through fine tie-breaking
under the same total allowance. Record how many profitable edits the earlier
levels miss in the exact audit sample. Charge shared preparation, speculative
work, copied state, refused proposals and invalidation. Reserve a bounded share of
the budget for randomly sampled families, uncertain contexts and feasible
bundles. If a simple band table predicts gains on held-out data, use it to shift
stochastic effort toward productive producer and footprint classes. Track how
calibration changes between early, intermediate and plateau states.

### Compare producer policies under common limits

Once admission and measurement support the same score and ownership contracts,
compare three arms from identical frozen Current and witness inputs:

1. Ordinary whole-tree SPR, sampling and merge as used by the baseline loop.
2. Grammar-led selection of direct edits and bundles, with fixed-exterior
   regional SPR available as a producer.
3. Grammar-led selection of direct edits and bundles, with runtime proposals
   generated solely from Current productions, clades and interfaces. A direct
   production edit can express a topology that an SPR move could also reach.

Use the same wall-time and memory ceilings and a common checkpoint evaluation
schedule. Charge generation, preparation, refusal, construction, verification
and repair. Record verified root improvement over time, cost to attain gains,
peak memory and retained grammar growth. Keep bootstrap gains separate from
changes attributable to generated edits. Include a random allocation control
on the same bounded candidate population when assessing the ranking itself.
Check that each arm preserves observations, old span and the declared literal
payload contract and that published witnesses pass original-column checks.

An advantage for the hybrid supports moving control of stochastic effort into
the grammar. The direct arm tests whether direct edits can replace SPR
enrichment itself. Evidence for either change should cover held-out productive
checkpoints as well as behavior near the plateau and at startmat scale. A
promising class or successful known-target replay can guide the next experiment.
A default switch depends on a prospective comparison of the complete policies.

### First productive-start signal results

The [first productive-start study](../ogi-phylo-results/grammar-productive-signals.GZopaC1K/RESULTS.md)
used direct four-block edits at 13 frozen ports on early d1 and d4. Four d1
scopes paired the same witness with a singleton and a richer initial grammar.
All 98 admitted candidate closures had complete regional functions, coherent
outside prices and matching exact retained root repairs. Seven candidate prices
beat their starting chart values. Four adoptions lowered their current root
values, including 12,536 to 12,529 on singleton d1, 12,533 to 12,526 on the
richer d1 and 14,528 to 14,515 on the best d4 bank. The paired d1 gains use
the same 37-leaf regional topology in different exteriors. Whole original-column
checks verified all 13 saved contexts and preserved old span in all families.

The strongest measured low-cost ranking signal was the completion price
against one prepared coherent exterior. In a projection of two slots per
already measured bank, it captures six of seven strict candidate prices and the
best price in all four improving banks. Minimum inside cost captures four of
seven and the best in two improving banks. New masks occur in 95 of 98 proposals,
so presence of novelty alone gives little discrimination. More observed added
nodes and edges generally track larger repair scope within these banks. That
footprint is heavily tied and gives a weaker signal for construction work.
These comparisons guide which features to carry forward. They use admitted
closures on their actual sequential frames and measure no new ranking policy.

The first-three-exterior probe changes none of the 98 prices. Twelve ports
retain one numerical exterior response. The only two-response port has eight
flat proposals. Two rich ports with over 180 million structural exterior
derivations each still retain one response. For a useful fine-tier test,
freeze additional ports by numerical exterior diversity on the existing
grammar before pricing any new bank. Seek exteriors that discriminate among
inside masks, then check whether extra rows or actual parent propagation change
the shortlist under the same total allowance. Charge the acquisition of those
responses. This study's probes share the full prepared outside owner and
regional functions. Their query costs cannot estimate the cost of a staged
policy that acquires less information.

All 130 refused structural attempts hit insufficient canonical whole-family
coverage. Extend checked admission in parallel with the response-diversity
study. Keep refused proposals out of score labels and measure their cost.
Intermediate checkpoints, wider exterior comparisons, interactions and the
three-arm replacement study remain the next sources of evidence.

### Seeded banks and the exterior ranking test

The [follow-up study](../ogi-phylo-results/grammar-exterior-refinement.xJu93V4s/RESULTS.md)
used fresh ordinary SPR checkpoints on d1 and d4, including 12 and 32 strict
commits for the intermediate states. The next single accepted commit at each
start gave four known-gain controls. Three proper scopes fit the literal replay
limit and reproduce their 159, 77 and 4 unit gains exactly in the chart. The
fourth gain covers a 1,002-leaf region and falls outside that replay scope.
These controls retain the actual accepted endpoint and run on their singleton
starting grammars. They supply known-gain labels without steering the separate
prospective draws on the richer Sources.

A candidate-blind census checks 128 d1/d4 ports across the early and intermediate
states. It finds 117 single-response and 11 two-response ports. The first up to
three coherent exteriors show zero strict preference reversal on sampled existing
inside responses or over the unrestricted product of nonempty masks. Four ports
have a positive but constant correction on their Base panel. The exploratory
startmat prefix completes eight single-response ports. For fine ranking, a
uniform price correction should be treated as a calibration control, separate
from a change in order. A larger grammar alone gave no wider useful response
coverage in these bounded samples.

Ten seeded banks at five frozen ports check 80 admitted direct FOUR edits, with
all low-ranked candidates included in exact repair. The wider prefix lowers
48 candidate prices, by five on each d1 correction cut and by 23 at the d4
intermediate correction cut. Each correction is uniform within its bank. The
full prices contain no strict gain against these rich baselines. A projection
with common paid work and up to two repair slots per bank funds 19 checks with
the first row and 15 after paying for the wider probe, with the same rank order.
These are measured bank costs and a projection. A new order can change
dependencies, admission and repair work.

Use a coherent representative with proved dominance where the cut permits it.
For a two-row complete cut, a strict preference in one direction on an attained
inside profile, together with an exact absence of strict reversal over all
allowed masks, establishes weak dominance at that fixed typed cut. Reuse that
order only while both contexts remain compatible at the unchanged exterior.
The next fine-tier experiment
should preserve context alternatives with differing mask preferences before
sampling edits. First measure whether corrections vary for actual inside
profiles and then whether that variation changes an affordable shortlist. Keep
canonical-family completion and the four-block producer's coverage in view.
Score labels do not extend to refused or unattempted draws.

### Deliberately crossed exterior control

The [crossed-exterior study](../ogi-phylo-results/grammar-crossed-exteriors.cMY85GN9/RESULTS.md)
retains two coherent exteriors at the same physical cut. A finite independent
whole-tree oracle certifies opposite strict preferences on existing responses.
For two admitted edits the first exterior prices them at 12 and 13. The full
pair prices them at 12 and 11. The rank reversal finds the gain with one repair
slot at the same projected WORK allowance. Fresh-Base standalone replays of
the two choices independently attain 12 and 11. Reversing exterior storage
order makes the first row sufficient on this pair. The original wider seeded
bank refuses the winning form after other adoptions leave a canonical family
without its required alternative. Hold this construction limit separate from
the known score of a legal closure.

On archived d4 observations, two deliberately constructed grammars preserve
the original witness and independently score four coherent inside/exterior
combinations each. Native confirms complete two-row outside owners and strict
preference crossover at both cuts. The bounded d1 scout finds no such cross.
The four held-out d4 banks repair 29 admitted candidates exactly. Wider
pricing lowers seven intermediate prices, changes ties and the second choice,
and leaves every first choice and best attainable score unchanged. No sampled
proposal strictly improves its starting chart value.

Distinguish the exterior that wins for a particular inside response from the
inside proposal that wins overall. The first can vary while inside cost gaps
keep the second stable. Use crossover to identify where two contexts can
matter, then measure correction size against the differences near the actual
shortlist cutoff. Paying for a second context should depend on that decision
margin, the exact acquisition cost and remaining repair inventory. Preserve
all observed dependencies if a scored proposal needs an earlier adoption.
The finite result establishes a mechanism. The bounded d4 comparison provides
no evidence yet of a positive return for a general refinement policy.

### Classify productive edits before allocating more search

The [productive edit classification study](../ogi-phylo-results/grammar-edit-classification.Ux9Rz5OX/RESULTS.md)
uses early and intermediate d1/d4 starts. The candidate-blind portfolio
covers 82 proper cuts, including two prior crossing controls. Exhaustive rooted
NNI within each cut and bounded anchored rSPR produce 7,202 edit-at-cut
labels, representing 4,888 distinct topologies with the original exterior
within the four cohorts. A complete declared bank of up to four coherent
exteriors gives 220 strict improvements over its witness span. Eighty-one
distinct topologies improve at one or more cuts. These finite products
measure score response to tree-generated structural edits. An arbitrary
rich Source can have additional contexts, and Native literal insertion
requires its own feasibility check. The d1/d4 bank met the study's coverage
floor. Startmat remains the scale test for a qualified policy.

**Coarse score and edit footprint.** Record both the inside change and the
completion price under the fixed witness exterior. Among sixteen ordinary
strict SPR checkpoints, twelve keep the isolated inside cost unchanged.
Their fixed attachment supplies the entire 292-point gain, and each adds
one clade key and two productions at the smallest unchanged proper cut.
Twelve of the sixteen fit within 128 leaves and account for 453 of the
aggregate 485 points. Four need wider proper cuts of 157–1,002 leaves despite
small production footprints. The finite candidate bank also contains 15
profitable proposals without an inside gain and 15 inside improvements
that miss the finite-span threshold.

Use a concrete child-partition edit and its dependencies as the proposal
unit. Cover the two-production attachment-sensitive shape, then escalate
scope with a separate allowance for sparse edits across wider proper cuts.
A witness completion price and its margin provide the first measure of
global response. Carry the inside and attachment contributions separately.
A novelty bit alone leaves 2,151 proposals in the candidate bank and cannot
express how their response scores change. The two sampling regimes measure
different opportunities. Ordinary SPR gives positive examples of gain
mechanisms. The corpus gives rate and ordering information for its declared
neighborhoods.

**Refine only consequential margins.** With the frozen stable tie rule,
the first exterior recovers both top choices at all 82 cuts. Other rows
lower 3,136 prices and expose 49 further gains against the finite-span
threshold. Those 49 were already improvements over the singleton witness.
Price corrections vary within four cuts. All 18,766 two-edit interaction
terms are zero for these sampled products. The prior d4 control cuts still
exhibit strict preference crossovers, so keep rank certification distinct
from empirical ordering and keep joint proposals in the exploration budget.
Choose the best exterior of the unchanged witness once per cut when the rows
are already available. That candidate-blind choice gets all strict labels
and both ranks in this corpus. It prices 7,195 of 7,202 exactly. The seven
small errors occur in the deliberately crossed controls. Anchoring the
lazy cascade there certifies all strict labels with zero extra candidate
prices and both ranks with three. Choosing the anchor uses 294 witness-row
prices across the portfolio. Charge witness row selection to owner preparation and use its chosen row for the first
actual candidate query. A scalar correction copied from the witness can
underestimate a candidate's price.

Start with the correction permitted by the directional state additions from
the first outside mask to an alternate row. Limit those additions to observed
descendant states when the same typed cut, unit-cost states and reference
convention justify it. A clash at the first row can disappear only where an
added state matches a candidate inside state. If the scalar margin still
overlaps the decision, reuse the first query's clash bits for a tighter
bound. An inspected row supplies an upper price. Query another row only
while the interval can change strict eligibility or the required stable
ordering. Preserve unknown labels and rank positions when a cap stops work.
Invalidate prepared bounds with the outside owner or typed cut version.

The lazy cascade recovers every strict label and both ranks with 59 and 75
extra row prices, respectively, out of 18,766. Its nominal packed-word
work including bound preparation is about 31% of exhaustive pricing. A
simple scalar directional bound uses 429 and 331 queries and slightly less
nominal arithmetic. Evaluate both starting points under real owner
preparation, memory and query costs before deciding which to run. Outside
discovery, profile construction, scheduling and retention of first-row masks
remain separately chargeable.

**Separate construction from ranking.** On four singleton Native controls,
the regional solver found 15 fixed-exterior endpoints better than Current
at their proposal time. Six passed literal construction and exact repair.
Nine lacked a required alternative in an existing canonical family. Use
recursive typed containment and missing child alternatives as a separate
admission and repair-cost feature. A profitable price and a valid retained
edit answer different questions. Keep safe family completion and independent
old-span and original-column verification in the same delivery.

The selected small ports had 16–18 leaves. Witness starts attained the
best local score on 23 of 24, while random restarts consumed 91.5% of
search trials. Equal-score starts may still yield distinct usable
topologies. Prospectively compare a small witness-first allowance and
selective random escalation on fresh cuts and wider bands. Log proposed,
scored, refused, repaired, adopted and capped outcomes with separate work
and memory charges. Compare with a random allocation on the same proposal
bank, then add a direct-production arm drawn from Current. Include
startmat when measuring retained ownership, bootstrap and repair costs
under controlled time and memory.

### Allocate stochastic work by edit class and paid global response

The [edit-space strategy study](../ogi-phylo-results/grammar-adaptive-strategy.lPckYhw3/RESULTS.md)
separates production geometry, numerical propagation, admissibility and the
cost of evaluating a later alternative. It uses direct family productions
from a typed grammar projection, exhaustive two-production rebrackets
and compatible pairs on frozen trees, bounded live trials, and actual
Native search and publication. Its profitable edits and exact negatives
apply to the declared trials and Sources.

**Choose a producer, then price a concrete edit.** In the d1/d4 direct
grammar experiment, adding a complementary partition with already available
families gives 23 strict finite-span gains in 216 draws. Three-family
bridges give 247 in 5,471, and four-family repartitions give 118 in 5,816.
Complementary families exist only in the richer input projection in this
sample. A classifier trained on the other dataset finds some useful
producer strata, with poorly calibrated gains on either held-out dataset.
Local inside minimum changes provide weak coverage of global value.
331 of 388 strict edits leave the minimum at the edited clade unchanged,
and 62 of 119 lower local minima never improve the complete cut price.

Start with the grammar's actual available, compatible complete families.
Keep existing-clade partition additions, new-clade bridges, rebrackets and
regional solver outcomes as separate producers. Log paid inventory and
zero-yield classes as well as changed proposals. Use a coherent
witness-best exterior to price the first actual response, then refine
only where the decision margin requires it. The witness-best row captures
the strict labels in these declared panels. Larger incomplete owners still
require exact bounds or an unresolved status. Charge the owner and
first-row preparation once per valid version.

**Protect a single-edit budget, spend joint work at a typed interaction.**
An exhaustive compatible pair study over 1,769,000 rebracket pairs finds
23 joint-only gains. All are nested in a reused donor whose outside
response changes under the outer edit. In the d4 late control, the
individual totals are 14,244 and 14,245 against 14,244, and the exact
combination reaches 14,243. Adding its literal four-choice family also
improves the archived rich Native Current by one point, with UA zero
and all old production payloads preserved. Large carriers can expose this opportunity
with just a few changed columns at the shared donor. Taxon count is a
work and memory signal. It does not predict the strength of coupling.

Group candidates by compatible interface and changed original-column
support. An unchanged mask can still carry a changed scalar inside
minimum, so preserve the cost term. In a fixed unit-cost exterior,
support disjointness makes two score deltas additive. For nested edits
intersect the outer change in outside masks with the inner change in
inside masks at the same donor. For disjoint branches use their
first common combining interface. On overlapping support of size (n),
the signed interaction in the tested exact formulation is at most
(2n) in magnitude. Sparse site postings enumerate these overlaps
without scoring all combinations. Intersect typed and still-current
support, check composition, and compare the resulting score interval
with the best paid singleton or compatible group. The arithmetic is
conditional on the declared context and geometry. In a multi-context
Source carry the bound across complete coherent contexts or leave the
decision open.

In the measured rebracket scan, support disjointness covers 98.5% of
pairs. The potential nonadditive gains requiring a query are 2,448
pairs after the singleton-margin bound. Sum of paid singleton prices is
a better query order in the measured controls than geometry, overlap
count or best possible bound. Treat support and the lower bound as a
gate. Retain one-step joint prospects in a private queue keyed by typed
interface and owner version. A candidate can earn that space despite a
flat or slightly adverse singleton score when a priced compatible
partner leaves real room for improvement. Whole Current admission is
still a separate construction and chart decision.

**Use measured phase feedback and preserve exploration coverage.**
A fixed budget for pairs can underperform when singles still yield
in a tight budget. The offline sensitivity shows that static
cross-dataset family priorities can work well for tree-derived edits.
For direct grammar producers at a modest nominal budget, balanced
sampling and online gain per paid work outperform a globally transferred
prior. Changing the retention cost or budget changes that order. Use a
small protected trial allowance for each eligible producer and retain
a singleton reserve. Reallocate the rest using verified gain against
actually paid work and a bounded allowance for unresolved complementary
responses. Keep incumbent improvements, constructor refusals and censored
outcomes separately. Re-evaluate on new Current. Hard budgets stay in force
when a warm estimate is wrong.

A live host controller regenerates direct production candidates after every
checked adoption. Across 48 finite layouts, response-adaptive selection
with strict admission gains 1,201 points in aggregate. Uniform selection
with the same margin pricing gains 925. The adaptive neutral-enabled
arm gains 1,098. A bad neutral transition costs 107 points in one layout
by changing the later inventory. These separate-layout sums measure
coverage under the finite profile budget. Keep speculative complements
in a private versioned queue and let proof of a joint or strict gain
lead retained admission. Reserve enough work to finish exact commit
checks even when a trial budget is nearly exhausted. A matched reserve
for a staged winner's remaining exterior updates removes three caps
and recovers three gains with 237 other outcomes unchanged.

For regional stochastic search, attempt the witness first and reserve
random restarts for slopes or scopes that have measured room. In the
early/intermediate Native control, extra restarts increase trials from
516,288 to 2,598,905 under common ceilings. They improve local completion
on two of 58 matched ports, both d1 in the 65–128-leaf band, and crowd
out seven later ports. Preserve a wider/new-start producer for later
states and deliberate exploration. A legal completion still depends on
canonical family contents. Native one-start controls refuse 30 of 42
strict offers under Current in literal planning. In the d1 late control,
a random restart in a 66-leaf region attains the known five-point
fixed-witness gain, and both strict offers fail that same admission check.
Keep the exceptional producer available while making recursive
canonical-family completion explicit.

For the exact tier, compare warm, owner-local repair costs and check
missing typed alternatives before cloning. Cross-dataset predictions
from cold geometry and preflight show 75.2% median WORK error here.
After a paid calibration repair, previous repairs in the same bank
give 2.2% median error on subsequent calls. A 25% reserve still misses
two calls in this measured setup. Actual resource limits and incomplete
outcomes provide the enforcement. Features and estimates guide
scheduling. They supply no pruning proof.

The full startmat controls hit an earlier cost boundary. Four selected
ports on the early singleton ask for more than thirteen million
intermediate edge slots each, with only one logical outside response.
A same-input cost-aware replay acquires a complete coherent row,
prices 42 candidates and finds zero strict. An independent one-exterior
scout prices 1,004 three- and four-block covers across 40 early cuts
with zero strict. The two rich late policies
publish 59,446/UA2 with two exploratory adoptions and zero strict.
Owner preparation and output dominate the measured calls. Replace
repeated ancestor edge vectors with immutable parent-context and
selected sibling references. Keep row versions tied to their
backing witness support, then flatten only requested coherent results.
Account for the predicted support acquisition or leave that owner
unresolved. A prepared representative of the unchanged witness can
still give an attained price on a checked compatible port. Broader
exact claims require a complete relevant coherent owner.

The controller can now be tested as an in-process interleaving of three
paid steps. Price and admit the best verified single actions. Allocate
bounded stochastic production where measured opportunity exceeds its
construction and repair budget. Open a separate joint queue where
compatible transferred responses and their margin justify it. After
adoption refresh affected intervals, preserve independently validated
owners and defer a whole owned TREE materialization until verified gain
or a checkpoint. Compare with a same-Source balanced producer schedule
and same-Source structural schedule, then with an ordinary SPR/merge
control. Report work, verified gain, ambiguous intervals, admission
outcomes and retained width separately at every checkpoint.

### Shared-witness pair search on full startmat

The [wider startmat pair experiment](../ogi-phylo-results/startmat-pair-search.uwX1YG1e/RESULTS.md)
uses all original columns and named observations from the archived early
59,918 and late 59,446 witnesses. It shares numerical outside messages
and indexes the outer responses by the exact reused donor. It prices
binary rooted rebrackets and compatible nested pairs, preserving hard
multifurcations. The early inventory reaches outer carriers above
32,768 leaves. The retained scores and topology checks apply to the
frozen finite inventory and selected coherent contexts.

The early pass finds 23 strict singletons in 26,398 prices. Of 17,684
singleton ties, 17,165 change the carrier response. Counting the typed
subtree intervals gives 26,938,164 compatible nested pairs. The donor
index takes 61,316 mask intersections and finds just 710 nonzero
overlaps. The score bound leaves 392 pairs open against their local
better singleton. Exact pricing finds two joint-only gains at 59,917.
The best supported independent pair reaches 59,914 from two exact
59,916 singleton prices. After that additive baseline, only two
nonlinear pairs can compete with it on the bound, and neither improves
it. The measured filtering gain is much larger than the effect of queue
order. The paired thresholds certify the declared nested scan, with
other operators and nonlinear disjoint combinations outside its scope.
Native replays of the selected four-choice Sources own and verify both
59,917 and 59,914 with actual UA two. A default 64 MiB profile arena
stops before a score. The replay succeeds with the established large
startmat capacities on identical input bytes. Outside support sharing
and the Native chart profile arena are separate size constraints.

The 50-leaf and 37-leaf carriers of the selected joint-only pair both lie
inside the earlier leaf band. Their singleton exteriors exceed the old edge-slot
cap by about eightfold because of shared deep ancestry. For one fixed
witness, the exterior support is the two intervals outside the clade
subtree and its entering edge in an immutable DFS edge order. An
independent edge walk confirms this representation on 180 early and late
cuts, including those previously censored. Use a shared fixed-tree
representation wherever that contract applies. A richer Source needs
coherent support choices backed by immutable shared ancestry, selected
sibling records and owner versions.

The late witness has substantial hard multifurcations. The binary
operator covers 4,118 singletons and 8,488 compatible nested pairs
with only three eligible carriers of 513 or more leaves. Fifty-four
competitive nested pairs are exactly priced and the best stays at
59,446. A separate rich panel uses nine compatible ports up to 6,409
leaves. It finds six extra numerical contexts from 36 tested coherent
sibling substitutions. The added contexts shift total prices by a
constant across the tested pair cells and preserve the edit deltas.
This is bounded evidence to diversify the later producer, including
typed complete families available around multifurcations, before
spending much more on sorting equal-score binary edits. Preserve
the hard-polytomy scoring contract for existing choices and measure
the scope of added production alternatives explicitly.

### Native degree-preserving multifurcation exchanges

The [regional multifurcation producer](tools/GRAMMAR-REGIONAL-EXPERIMENT.md#multifurcation-producer)
extends the late startmat search to adjacent internal nodes where either
arity exceeds two. It exchanges one child of the connector with a sibling
at its parent. Both degrees and the original named leaf set stay fixed.
The exact n-ary fold prices the resulting child partitions with their
actual edges against one shared fixed-witness exterior. The identity
start, finite search caps and independently verified retained repair
distinguish a scored topology from a complete neighborhood or a
published Source gain. Accepted closures keep all old hard-polytomy
choices and other productions.

On the archived late 59,446/UA2 rich Source, six frozen carriers reach
1,069 leaves and arity 170. Native records 11,005 trial attempts. The
four smallest carriers complete their full neighborhoods. The 526- and
1,069-leaf carriers stop at the configured search work cap. A separate
exact original-column scan completes all 83,462 exchanges in those six
regions and confirms the same fixed-witness minimum. A score-blind
wider host sample prices 24,583 exchanges and also finds zero strict
gains. Native publishes a verified 59,446/UA2 context in the byte-identical
Source. These results establish the tested degree-preserving neighborhood's
coverage and yield. Further compound or different family choices require
their own probes.

The positive finite Native control lowers 8 to 6 and verifies complete
literal addition, retained repair, preservation of the old choice,
original observations and the owned result. The real cost split still
favors amortizing exterior preparation across useful producers. On this
run shared exterior preparation takes roughly 41 seconds, while the
six search phases take under six including local capture. Improving
the producer inventory and sharing acquisition remain distinct levers.
[Implementation, tests and data](../ogi-phylo-results/startmat-multifurcation.S1ayIosH/IMPLEMENTATION.md)

### Paired degree-preserving exchanges on late startmat

The shared-donor pair scorer reproduces late d4's exact four-cell
scores of 14,244, 14,244, 14,245 and 14,243 before testing startmat.
Use the changed inside and outside mask supports at the same donor to
screen pairs. With disjoint updated productions and a reused donor, the
sum of the two singleton scores less the witness score and twice the
shared changed-column count is a lower bound. Keep scalar cost shifts
when mask propagation stops. Exact pair pricing resolves every bound
that still permits an improvement within the tested inventory.

On the late 59,446/UA2 fixed witness, the six complete regional scans
and the broader frozen sample supply 106,598 distinct single exchanges.
All are repriced. The nested pass covers 842,566,820 compatible ordered
pairs from these banks. Only eight bounds permit a strict gain. All 129
strict or tie survivors receive exact original-column checks, with four
ties and zero gains. At the first common ancestor of disjoint carrier
pairs, the two edits affect separate child inputs. Of 2,915,134,713
geometrically disjoint pairs in the same bank, five bounds permit a
strict gain. Exact pricing resolves all five without a gain.

Two bounded controls extend coverage. The same-junction sample prices
22,648 distinct joint topologies with zero gains. A separate rich Source
panel prices 16,067 selected nested pairs across 31 proper ports and 44
distinct coherent exterior rows. Eighteen pairs gain one point against
their additive predictions, with a best TOTAL of 59,448 among them.
All 7,982 comparisons with the sampled alternate exteriors preserve the
relative edit deltas.

Two independent Native runs chart the full rich Source after adding
literal four-choice products. One adds a favorable nested interaction
and a neutral same-junction pair. The other adds the best tied nested
pair from the completed fixed-witness scan. Both preserve the input
choices and certify 59,446/UA2 over all 29,903 original columns and all
33,039 named observations. The strict-gain question is resolved for the
paid nested and disjoint banks. Wider producer and exterior coverage
remain separate experiments from raising the cap on those banks.
[Experiment and independent checks](../ogi-phylo-results/startmat-compound-exchange.tbnYJnLX/RESULTS.md)

### Larger bundles, regional closures and coherent outside choices

Use early and late startmat for distinct parts of the test. The early
59,918 witness gives scope to measure producer and ranking yield. The
late 59,446 witness and its archived rich Source test transfer to the
plateau. Freeze rule, geometry and work allowance before scoring each
study. Keep per-port exterior response, exact witness value and exact
root-chart value separate.

The three- and four-exchange study prices 1,843 early and 1,866 late
complete subset sets. At equal early caps of 256 quotes per arity,
the singleton margin queue finds 45 triples and 15 quads that beat
every proper subset. Mask overlap plus margin finds nine and eight,
and seeded order one and zero. The best early scores are 59,913 and
59,912. The four-edit improvement combines four additive singleton
gains and independently verifies in an exact 16-choice Native chart
at 59,912/UA2. Exact pair corrections explain all but two full bundle
scores in the measured bank. Both exceptions are harmful three-way
terms. Keep those corrections as a second-tier ranking signal with
an explicit acquisition cost. Complete subset scores decide adoption.

The regional study enumerates all assemblies of one frozen five- or
six-piece frontier cut per sampled carrier. It prices 724,992 early
alternatives and 63,104 from all 106 eligible late cuts. The early
17,063-leaf case reaches 59,917 with a change of two or three clades
where every one-clade edit is flat or worse. Ordering ports by the
per-column relaxed margin finds that case after 30,208 full quotes
compared with 520,144 in the seeded order. Within a port, fewer new
clades ranks best at small early quote caps. A separate late operation
preserves the branching degrees of five existing productions and
reassigns six intact pieces. It prices 71,281 exact alternatives at
209 ports, including hard junctions up to arity 480. These late
inventories find no gain. Some ties introduce clades and change
complete boundary masks, which makes them eligible for bounded replay.

Outside topology differences can disappear before they reach a port.
In late startmat, 2,707 coherent witness or one-, two- and three-sibling
exteriors have identical masks at their respective 56 cuts. Only one
of the 476 sampled distinct sibling alternatives differs at its own
root, and the first parent fold removes that difference. A separate
panel of 275 coherent exterior paths includes 207 with changed ancestor
partitions and nine with a different cut mask at four ports. Exact
repricing of the associated 60 singles and 1,808 pairs preserves their
margins.
The known early ancestor rebracket makes a fixed regional edit go
from tied to profitable, even with added sibling substitutions.
Track mask changes along the actual outside path so structural width
does not determine the number of exact regional prices.

A late Native full-chart replay adds one verified 16-choice product
and four tied regional trees to the rich Source. It preserves all old
choices and certifies 59,446/UA2 before and after. The frozen scopes
support efficient filtering and prioritization. Wider candidate and
context generation remain the open parts of the late search.
[Study and independently verified results](../ogi-phylo-results/startmat-extended-search.g3ksc152/RESULTS.md)

### Multi-epoch grammar-native enrichment on early startmat

Run the primary discovery arm from a pinned 59,918 TREE with short
direct-production epochs. The native-only arm combines adjacent
rebrackets, bounded frontier closures and archived recipes rebound to
the current topology. All three timed arms keep the full original
reference and observations and share one 420-second, single-core
resource envelope. Use the SPR/drift and hybrid runs to expose useful
geometry and bound structure. Their trees stay out of discovery in the
primary arm.

The primary arm completes eleven exact active product epochs and
reaches 59,845/UA2. All selected changes are individually strict.
Twenty-six points come from adjacent choices, 33 from five- and
seven-piece closures, and 14 from 13 archived recipes that were
already strict before rebind. The exact product matches the coherent
greedy fixed-port batch in every epoch. One tied layout differs and
independently prices the same. An exact repriced antichain from the
saved and active alternatives ties ten epochs and improves one by only
a point. Keep compatible batching and archive repricing, with their
observed benefit attributed to composing strict alternatives.

The warm chart totals 0.206 seconds and peaks at four frontier rows.
It factors the first product's 2.47 trillion coherent choices by
complete changed-mask support. The wider nine-piece proposal lane
uses roughly 88 percent of closure folds and supplies zero root
candidates from 604 capped openings. Regulate width by the measured
arrival of complete root candidates and their gain per fold. Retain a
small exploration budget when bounds leave candidate value unresolved.
The final independently verified Native replay completes at 59,845 on
the winner-preserving two-parse projection of the last active product.
Keep that Native certificate scoped to the actual projected family.

The SPR/drift/union control reaches 59,530 with 378 strict commits and
zero neutral commits. Bound checks avoid full exact pricing at almost
all 1.82 billion considered positions. Its endpoint contains 473
named clades absent from the final native-only witness. For 279 of
those clades, any single frontier replacement on that witness needs
more than nine intact pieces. This is a necessary one-replacement
bound. The current producer can gain reach through successive edits
or a change in scaffold rather than making every closure wider.

The bounded hybrid reaches 59,563/UA2. Its four cold exact charts
agree with the first standalone SPR result and keep the same family
and tied chart TREE bytes throughout. The later three charts spend
119.42 seconds to re-certify that identical Source. Each later burst
repeats 3,010 zero-edge contractions and returns no new production.
Treat a verified no-op union as a reuse case, and maintain a distinct
optimizer continuation state at tied checkpoints when comparing
future hybrid policies. Exact equality of the current score leaves
proposal geometry and continuation cost observable.

In a separately verified native-only diagnostic, exact contraction
of 21,312 equal-assignment edges preserves 59,918 and opens 4,967
multifurcating sites. Keep the expanded and contracted shapes as
proposal representations even when they share current score. For
each column of a candidate child group, the exact held-parent-state
saving is `max(0, max over t != s of N[t] - N[s] - 1)` where `N[t]`
counts selected child masks allowing state `t`. A positive sum gives
an attainable gain by inserting the new child clade. Index co-paid
columns so the generator can propose these groups without opening
every possible subset. Price the candidate under the actual outside.

Guided regrouping yields 388 strict quotes in 388 trials across four
small epochs and independently reaches 59,823/UA2. Seeded choices
from the same eligible port pool contribute 15 strict quotes in 3,051
trials. Keep seeded exploration for gains that need reoptimization of
the initially held parent. The same rule gives a separate strict
59,845 to 59,819/UA2 result after the main arm's existing closures.
These diagnostics support using the new producer before growing the
exact chart or unconditionally opening wider binary cuts. Track both
proven score-preserving compression and the proposal geometry it
enables. The next direct arm should test this producer alongside
small closures under the same budget, with the wider group rule
admitted by exact scope and an explicit work cap.
[Matched comparison, detailed ledgers and independent checks](../ogi-phylo-results/startmat-epoch-comparison.ejfG2TVz/RESULTS.md)

### Adaptive startmat discovery with wider production reach

Compare both proposal views and all three producers from a single assigned
TREE. Retain five- and seven-piece closures, guide multifurcation grouping
by co-paid columns, and compile an intact donor removal and reception
as one checked proper-scope production. The receiving site may be an
existing node or a new connector on an edge. Both endpoint changes must
agree on cover and fresh IDs. Share one exact removal residual across
receivers. On a fixed early bank, 96 builds become eight and pricing drops
from 1.339 to 0.162 seconds. Block pruning is safe on that bank and costs
slightly more than plain shared queries. A verified node transfer requires
at least 37 pieces in a single closure on the expanded view. Some wide
compacted transfers fit a small cut on the expanded view. Measure reach
in the actual proposal geometry before spending more on closure width.

With a common 420-second score checkpoint on the early 59,918 TREE,
the first fixed seed reaches 59,808 with small closures, 59,757 with
regrouping, and 59,740 with regrouping and transfer. The nominal adaptive
portfolio reaches 59,740 with the same seed and 59,730 with the second
seed (fixed 59,732). On a separately sealed 59,563 input both policies
reach 59,562 in the first closure and then exhaust their action budgets.
The earlier SPR/drift/union reference reached 59,530 from 59,918.
Retrospective widths on the newer 59,732 and 59,747 witnesses still
show 283 missing reference clades needing above nine pieces in one
replacement on both geometries, including 165 above 64. Keep the older
endpoint for retrospective calibration only.

Schedule by typed production availability and charged completed work.
Check the legal cover and numeric boundary before publishing a candidate.
For ranking, the structural class gives a coarse allocation signal.
Exact fixed-exterior prices distinguish candidates within that class.
Include baseline rows, use disjoint carriers and factor on response support,
and measure the difference against the same-inventory greedy batch.
An unchanged carrier mask can still carry a lower inside scalar. Both
value and masks belong to the response. Spend separately measured work
on overlapping or exterior-changing edits when their joint effects
can survive the exact boundary; the independently reproduced d4
14,244 → 14,243 four-parse control shows one such effect.
Of the best matched early arm's 188 points, 126 come from composing
compatible choices beyond the best standalone per action. All selected
choices are strict individually. The exact products tie the compatible
greedy batch on this inventory, and each arm uses under two seconds
of charged exact product kernel time. Proposal pricing, acquiring an
applicable geometry and retaining owned results account for the major
costs. Favor production reach before increasing exact product budgets.

Restore compatible archived clades only against the current child
partition. In the measured paired 59,757 checkpoint, the compacted
view holds its score in twelve continuation actions. The restored view
reaches 59,747 in twelve and costs 59.63 seconds including 15.18 seconds
of restoration. The independent proof checks retained leaf names, original
states, exact score and actual UA. Measure the restoration charge explicitly.
Start with the cheap compacted view while junction gain is available,
then test partial restorations at stalled carriers before a full-view
rebuild. Maintain separate geometry identities and retire stale prices
when the typed dependencies change. Shared parent assignments give an
attaining upper bound on expanded cost. Exact repricing decides whether
the new view ties or improves.

The deeper 59,732 fixed checkpoint gains six in a restored 28-action
continuation and two on the compacted control. The restored charge is
101.13 seconds including 14.08 seconds of restoration, against 44.97
seconds for the compacted view. Keep these equal-action checks separate
from a matched-time result. To lower restoration cost, scope archive
eligibility work itself before broadening restoration across carriers.
The 4,096-clade pilot ranks by compatible clades per current child and
charges 15.40 seconds for restoration. A complete inventory still costs
11.54 seconds, and the pilot preserves none of the full six-point gain.
Use changed-port information or durable inventory reuse before testing
another partial policy.

Persist enumeration progress on stable geometry. The unchanged-input
continuation reproduces the exact next quote prefix across restart, and
the closure-only run duplicates 31.48% of adjacent quotes on deterministic
prefixes of unchanged geometry. The narrow rejected-price tape is scoped
to one geometry and preserves the later exact family and reservoir
choice. Charge its acquisition as well as reuse. Pursue a live,
transition-aware cursor and stable pricing keys before growing the
allocation rule or repeating the same search on a tied witness.
The 180-action continuous extension reproduces the 128-action primary
path and all TREE bytes. It reaches 59,728 by its 420-second checkpoint
and owns 59,726 when the active action finishes at 421.52 seconds. The
separate fresh 64-action restart holds 59,730. Persist the actual
producer and scheduler state before claiming warm resume across
sessions. Replacing reserved quanta with shrunk observed charges
changes the first-seed action order and eventually rejoins the same
59,740 TREE, reaching it 18.30 seconds later. Treat both schedules as
tested references for a wider proposal inventory.

The sealed 59,446 TREE yields 46 complete exact active products
and no strict successor in 128 actions. Its 347 admitted alternative
occurrences change masks and tie by standalone whole price. This
scope has one starting topology. Price diverse exteriors and nested
changes in a separately declared richer Source before assigning value
to neutral proposals. The two actual Native replays establish 59,844
over the complete four-parse transfer product and 59,730 over a
two-parse winner projection of the matched final closure. Continue
to distinguish exact certificates for these literal scopes from the
coverage of the full search. Integrate shared price acquisition,
transition-aware search state and productive scope changes before
expanding the native product solver.

[Experimental results and independent proofs](../ogi-phylo-results/startmat-adaptive-discovery.3cApWh04/RESULTS.md) ·
[Deferred experiments and integration scope](../ogi-phylo-results/startmat-adaptive-discovery.3cApWh04/DEFERRED.md)

### Preserve paid search state and explore distinct Source geometry

Checkpoint the actual owner at a completed action, including ordered
typed geometry, the separate compacted view, numerical profiles,
scheduler history, archive, exact active products and adjacent quote
progress. Pin the observation basis and executable dependencies. A
split early run reproduces all 18 uninterrupted action rows and
59,758 TREE bytes. A fresh nine-action suffix from the same checkpoint
reaches 59,759. The held control also reproduces all 11 actions and
reuses 1,012 stored adjacent quotes on its first resumed closure.
Independent cold recreation checks both exact profile views and both
cached products. Changed geometry, profile bytes and executable
dependency controls refuse before publication. Continue to charge
rebuilt in-action residuals and unfinished frontiers.

Use a bounded numerical tape for repeated work on one geometry. The
48-action late closure experiment on 59,446 preserves every realized
retention choice and current score. It avoids 117,594 folds and 55,930
attachment-price calls per attempt after acquisition, with about
21.8 KB live storage. An alternating-order direct-quote diagnosis
measures 19.2 percent steady pricing savings. A brief host-wide
frequency drop makes one reversed whole-run timing comparison
inconclusive. Keep exact work, process wall and publication distinct.

Keep a laminar archive in its source-leaf interval coordinates. For a
current child, its minimum, maximum and cardinality suffice to test
containment in the archived interval. Disjoint intact children must
sum to the interval's exact count. This tests carriers locally and
avoids scanning the full archive per trial. Direct restoration can
quote newly exposed adjacent and small closure alternatives against
the original carrier's exact exterior without publishing a separate
score-tied TREE. An independently checked continuation from 59,724
owns 59,713/UA1 after five strict restored actions. The same starting
compact closure control retains 59,724/UA2 under the shared
120-second envelope. Record actual UA per published assignment.
Reference and leaf observations stay fixed.

Structural reach needs its own cost and value signals. Joint
redistribution across two connected productions gives a width-140
early example. All 415 identity, single-relocation and one-exchange
choices at that cut tie 59,918. The simultaneous arrangement scores
59,909 with unchanged carrier masks and a lower inside scalar.
Separate exact active products using two and three productions reach
59,906 and 59,903. Both classes also produce strict changes from
the earlier 59,726 checkpoint. Size proposals by charged construction
and owned gain. In the first budget calibration six cuts per stratum
reach 59,769 within 180 seconds and sixteen reach 59,778.

Choose transfer sources with protected exploration and share an exact
removal residual during receiver discovery. A complete descendant bound
can avoid building child cavities. An optimal residue labeling uses
only states occurring among descendant leaves or admitted at that
subtree's boundary. Recoloring a same-state component with no leaf
or boundary anchor to an adjacent state would reduce cost. This gives
a conservative receiving envelope with the exact residual cavity.
On 36 paired complete donor panels it skips about 98 percent of
route occurrences. The earlier local bound also skips quotes while
adding net price cost. The first complete-receiver sample misses the
productive ranked sampled donors. Acquire source floors lazily and
track source selection independently from receiver coverage.

A 180-source scout from the intermediate 59,563 TREE finds two
strict donor layouts. With the earlier closure, all three checked
compatible edits give 59,560/UA2 from the same anchor. A fresh
transfer continuation owns 59,559/UA2 by reusing a removed binary
junction at its receiving edge. The new receiving clade needs 40
pieces in a single closure on the preceding anchor. Price every
joint admitted topology under its actual coherent exterior.

For a column with a nonempty common allowed-state intersection among
the leaves of a cut, any topology on that cover has zero inside cost
and root argmin equal to the intersection. Fold the fixed attachment
contribution into each coherent exterior scalar. Keep the cheapest
row at each residual response with its concrete exterior derivation.
The full late census reduces 2,659 rows to 1,568 at varying cuts,
collapsing all 1,041 cuts with only homogeneous affected columns.
The remaining 261 typed cuts expose 304 potentially informative
cut-column pairs. A topology-free floor counts the minimum number
of states needed to intersect every original leaf mask and the
outside argmin mask. Use this bound and complete small-region prices
to veto further generation at certified scopes under the current
Source.

Track local response, attainable whole price and distinct named
Source geometry as separate controller evidence. At one late aperture
a held-witness 59,448 layout ties 59,446 under another actual exterior.
At a distinct nine-tip clade absent from the witness, the exterior
rows share one mask and a lower inside scalar supplies the strict
59,445/UA2 Native owner. Query Source-only named holes when
witness-centered generation has spent its budget without gain.
Use the existing checked literal builder at the actual physical
placement and retain old Source closure across exact repair.
Share weighted sibling cavity arithmetic while retaining separate
coherent provenance. The all-slot scan agrees independently at
all 27,973 physical positions and reduces packed sibling inputs
from 2,675,814 to 109,228.

Re-evaluate scope after a strict Native publication. The 59,445
owner contains 438 covers absent from the previous 59,446 TREE.
Relative to the previous Source the exact local completion minimum
changes at 1,089 of the 1,841 previously studied outside-witness
covers. Keep numerical caches and vetoes keyed to the actual Source
generation and physical placement. A later bounded search on the
refreshed 59,445 Source finds an independently published 59,443/UA2
owner using a nine-atom closure on a 129-name cover present in the
refreshed TREE. Its real coherent exterior uses all 13 productions
appended by the first strict edit. The four price controls verify
additive gains of one and two points in the declared topology
family. Both the new cover inventory and the retained path are
observable.

Keep fixed scheduling as a reproducible control and measured-cost
adaptation as a competing policy. With the same 420-second envelope,
fixed and adaptive reach 59,724 and 59,727 on the first early seed,
and 59,729 and 59,721 on the second. Adaptive has the higher mean
owned gain across each early curve. Both intermediate policies tie
59,562, and the sealed late TREE stays 59,446 in both arms. More
quotes under the same bounds can leave the relevant donor, receiver
or Source cover untouched. Regrouping supplies 476 of 772 early
owned points including charged tails. Exact composition recovers
additive gains over standalone edits and ties same-inventory greedy
in these runs. Increase producer reach when measured misses identify
which coverage dimension is absent. Preserve actual costs and
separate numerical equality from equality of reachable edits.

The early restoration branch reaches 59,706/UA1 over separately
charged continuations. Four grammar-only paths form an exact
Source. The Native chart reaches 59,700/UA1, six below the best
input and outside the previous two-TREE span, in 24.99 seconds
including merge and publication. Compared with the two-TREE union,
the new Source adds 40 named covers. Covers absent from the
respective winners increase from 14 to 67. Archive decisions can
measure that geometry alongside exact admission and subsequent
chart work. The same complete floor census leaves 31 open cuts
versus six in the narrower Source. The four small open cuts tie
59,700 under exhaustive one-hole pricing. The larger 27 remain
outside that finite test. The older SPR/drift/ordinary-union run
on the same early TREE remains a 59,530 reference. The improvement to
59,443/UA2 starts from the explicitly declared rich late Source.
Its end score answers a different discovery question.

[Research ledger and proof links](../ogi-phylo-results/startmat-grammar-research.OHZkAW3t/LEDGER.md) ·
[Verified results](../ogi-phylo-results/startmat-grammar-research.OHZkAW3t/RESULTS.md) ·
[Concrete next tests](../ogi-phylo-results/startmat-grammar-research.OHZkAW3t/DEFERRED.md) ·
[Native integration audit](../ogi-phylo-results/startmat-grammar-research.OHZkAW3t/portfolio/NATIVE-INTEGRATION-AUDIT.md)
