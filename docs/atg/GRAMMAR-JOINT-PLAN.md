# A shared grammar for optimization, global proof and spectral discovery

**Implementation plan from `e1e8129`, 14 December 2026.** [Native G0–G3 results](NATIVE-G.md) · [Phase C controls](NATIVE-C.md) · [Earlier workstreams](IMPLEMENTATION-PLAN.md) · [Global proof design](shared-topology.md) · [Phase D](spectral-discovery.md) · [Runnable examples](grammar_plan_oracles.py)

**15 December update.** [G3.1–G3.4, D1 and G4](NATIVE-G4.md) now have bounded implementations and [historical comparisons](bundle-qualification.md). The [D2 implementation](NATIVE-D2.md) compares contact pilots, spectral and direct orders against that [exact census](d1_results.md) and live batch controls. A bounded bank now reuses numerical profiles across grammar generations. The shape proof and small-language coverage use a distinct G4 v1 package. The original v1–5 receipts remain valid.

**After D2.** [Native root-conditioned repair](NATIVE-ROOT.md) combines changes across several branches of one derivation, submits the winning literal to the shared writer and triggers an independent proof attempt. [Adaptive reuse](root_profiles.md) delays persistent profile storage until the incumbent repeats. Both remain optional after [frozen](root_qualification.md) and [generated](root_generated.md) comparisons.

**Adaptive expansion.** [The conditional chart](NATIVE-EXPAND.md) now reuses unaffected responses and admits neighbors of measured improvements. [Higher-order rankings](expand_modes.md) nominate extra contacts. [Joint trials](expand_joint.md) show how improving an immediate repair can lose a better downstream search path. The next comparison should retain both candidates under one total work allowance and measure final trees and independently replayed proof intervals.

**Temporal steering.** [T0–T2](NATIVE-TEMPORAL.md) link physical contacts over time, price future complementarity on the original chart and steer the menu and admission separately. [Neutral retention](temporal_probes.md) demonstrates delayed gains from explicit tied donors. The [four-job comparison](temporal_results.md) favors the current-only fit over the model with one previous donor observation. [Native neutral retention](NATIVE-RETENTION.md) now supports several interventions, exact-use traceback, transported pair responses and a separately fitted retention rule. [Matched branches](retention_results.md) check the same literal against different production sets. The [historical study](retention_frozen.md) tests where the neutral eligibility rule itself limits discovery.

**Choosing the next producer.** [The shared allowance](NATIVE-ROUTE.md) now charges measurement, construction, named requests and conditional pricing. [Matched schedules](route_results.md) compare predictions of the final witness and the verified interval. [Uphill trials](route_oracle.md) allow an initially dearer contact in a jointly improving derivation. [Common-partner closure](route_close.md) uses already measured triples to avoid duplicating a gain, then tests the predicted union with the chart. The [interleaved study](route_temporal.md) tests historical distinctions inside exact current-feature ties. All remain opt-in.

**Conditional rank routing.** [The native pilot](NATIVE-RANK.md) shares its initial chart with wide expansion, projects the cost of exchange and permits abstention. [Fresh comparisons](rank_results.md) found no net advantage for a spectral correction to the direct choice. The [small-grammar audit](rank_oracle.md) and [historical study](rank_frozen.md) support testing contacts with zero immediate gain and measuring the value of leaving the grammar unchanged for later rounds. Rank remains an optional search feature. Proof changes require separate replay.

**Timing and neutral discovery.** [The controller](NATIVE-WAIT.md) can defer expansion or exchange by one slice, decide whether to pay for a pilot and price neutral contacts together. [The trajectory study](wait_results.md) compares their final proof intervals. [Exhaustive checks](wait_oracle.md) and [historical menus](wait_frozen.md) show how reserving neutral seats can help or displace a necessary contact. [Repeated observations](wait_watch.md) identified a specific source of stale prices. A new root can dominate every derivation using the old contacts. A sitewise inside–outside relaxation can screen those contacts for optional prices in the current grammar. Its native cost and effect on later search remain open.

**Give both engines a reason to enrich the same persistent grammar.** The optimizer wants better realizable trees. The certifier wants to isolate the remaining ways any tree could beat the bound. A useful interaction ends with a checked construction, a replayable exclusion or a measured reduction in the cost of obtaining either. A failed search leaves the proof question open.

The proposed architecture has **one writer for the physical DAG**, immutable views of its committed generations and a separate store of proof obligations on named leaves. Both engines can request new productions. The writer admits them through the same structural checks and chart repair. Each proof still has to account for every relevant topology outside the DAG.

**First deliverable.** Start from the five-tip fixture below. Keep its three options through two search slices, turn an independently proved score into a fourth checked option, and recover the same grammar after interruption. Then price missing choices on held owners. The [delivery sequence](#delivery-sequence) gives dependencies, implementation locations and acceptance tests. The [qualification protocol](#g5-allocate-work-and-decide-what-ships) decides which policies warrant deployment.

## Start with a failure we can reproduce

On five tips `a,b,c,d,z` use `CCCC, CCAA, AACA, AAAC, AAAA` and fixed reference `AAAA`. Attach one of the following four-tip regions alongside `z`. Each of the four original sites pays for changes along all edges, including the edge to the universal ancestor (UA). Internal states are free.

| Region | Site costs | TOTAL | Role |
|---|---|---:|---|
| X = `((a,c),(b,d))` | 2, 2, 1, 2 | 7 | Founder |
| Y = `((a,d),(b,c))` | 2, 2, 2, 1 | 7 | Tied alternative |
| W = `(((c,d),a),b)` | 2, 2, 2, 2 | 8 | Donor of the `cd` subtree |
| Z = `((a,b),(c,d))` | 1, 1, 2, 2 | **6** | Missing construction |

The first two columns require the same `ab` clade for one change. All current options pay two on each, so every conditional excess for those sites is zero. A scheduler that sees only variation within the current grammar misses the main opportunity. A **global** question about `ab` exposes it. Without `ab` the first two sites cost at least four and the incompatible `ac,ad` pair costs at least three. With `ab` the last two sites cost at least four together. Thus any score-six solution must contain `ab`. Request that clade, preserve the `cd` donor, create a legal joined partition, reassign its ancestral states, and compare the resulting whole tree to both the old grammar and the proof. A simple reassociation can also find Z. Treat the two routes as duplicate proposals.

The [fixture](grammar_plan_oracles.py) enumerates 105 rooted binary trees. Their 15 induced shapes on `a,b,c,d` give a shared lower of 6 versus independent singleton minima of 4. The old grammar minimum is 7. After adding Z, another score-six topology remains outside the grammar.

**Measured on both release builds at the starting revision.** The existing `joint` run with X and donor DAG {X,Y,W} closed at [6, 6] through a full connector calculation before search. It exported the checked X at 7. The score is certified, but the attaining construction never reached the grammar. Repeating all four columns four times changed the path. The first interval was [24, 28], one search exported 24 and a second receipt closed [24, 24]. Both runs passed fresh-process replay. The first receipt exposes an attainable score without an actual UA value. Never report the exported literal's UA as that of an unseen optimum. This supplies two separate acceptance cases for proof-to-tree recovery and live search. Repetition adds no independent evidence for a learning method.

```sh
python3 -B docs/atg/grammar_plan_oracles.py
python3 -B docs/atg/grammar_plan_oracles.py --larch3 build/larch3
python3 -B docs/atg/lift_controls.py
```

## Use the same interface to choose the next job

For a panel of [exhaustive named shapes](shared-topology.md#3-share-an-induced-shape-across-disjoint-blocks) let $f_B(\sigma)$ be a checked lower for block $B$ conditional on shape $\sigma$. Use a disjoint partition of all original costs, including ordinary singleton floors for the remaining sites. Define $H(\sigma)=\sum_B f_B(\sigma)$ and $h=\min_\sigma H(\sigma)$. A checked binary tree $T$ of shape $\sigma_T$ then has the exact decomposition

$$
c(T)-h =
\underbrace{H(\sigma_T)-h}_{\text{cost of the shape}}
+\underbrace{\sum_B (c_B(T)-f_B(\sigma_T))}_{\text{unexplained cost within that shape}} .
$$

The first term measures the difference between two proved floors. The second can reflect a poor construction, a weak proof or both. Neither term promises a realizable improvement. $h$ is the floor of **this panel**, which can be weaker than the best verified global $L$. Never substitute a different certificate's $L$ into the identity. For a multifurcating witness use an explicitly scored binary refinement for this diagnostic.

| Observation | Construction to request | Proof computation to request |
|---|---|---|
| Large first term | Identify the first missing attachment on a lower-cost shape and a repair for what it displaces | Try to exclude or reprice every cheap shape that could change the minimum |
| Large second term | Retain the shape, change an interior or the exterior where excess concentrates | Couple the implicated blocks on a finer shared restriction or strengthen a weak local floor |
| Both terms small, other panels disagree | Test whether the same physical parse satisfies the cheap choices | Require a single common refinement across projections, with one budget for overlapping costs |

On X the two terms are **1 and 0**. Within-shape excess alone gives no preference to the missing `ab` decision. The [oracle](grammar_plan_oracles.py) checks this identity on all 105 trees. Before computing a large panel, measure how many expensive decisions would actually change. Use phase C priorities as a fallback.

## What must be shared

[Arithmetic tensor geometry](papers.md) motivates keeping one common choice visible until the last constraint that uses it. At a frozen generation $g$ a derivation $D$ selects a **single** legal child per visited physical slot, together with a coherent exterior. Every site uses that derivation. Stored genomes and historical donors describe its construction. They may help predict transfers even when their ancestral states change after optimization.

| Shared variable | Retain through | Failure when discarded early |
|---|---|---|
| Original coordinate and fixed UA | Global patterns, local compression, block proofs and whole-tree scoring | A local alias spends a site twice or loses its exterior |
| Derivation and physical actions | Cost and mask vectors, ties, conditional queries and donor switches | Sites select mutually incompatible cheap completions |
| Named clade or induced rooted shape | The grammar, all branches of a proof and every charged block | Different blocks pay for contradictory topologies |
| Signed edit bundle and exterior | Nomination, exact pricing, adoption and future replay | A complement appears harmful on its own or its gain is counted twice |
| Common integer cost and slack vector | All overlapping proof rows, residue tests and rounding | Independent proofs spend the same capacity twice |

### State and authority

* **Immutable problem.** Pin the exact reference identity, sequence, scoring, bytewise sample keys, named leaf states, original coordinates and pattern inverse maps. Check equality behind hashes. Apply multiplicity once. A change of basis starts a separate problem.
* **Committed grammar $G_g$.** Store the complete Source DAG, checked additive map from its parent where available, epoch, generation, chart status, exact restricted score when settled, witness, and derivation trace. Preserve the best independently checked literal even if its admission is pending. Separate score, named topology, physical derivation and actual label identity.
* **Proof store.** Keep immutable replay packages with source, optional witness, plan dependencies, arithmetic, observation pins and endpoints. Track cutoff, required and forbidden named clades, remaining obligations and scope for unfinished work. A lower for a chart, a conditional cutoff or a pilot panel has its own type. Only independent all-topology replay may change the verified interval.
* **Proposals and observations.** Record parent partition, incoming edge, complete child tuple, visited or bypassed roles, original sites, context, donor provenance, generation, prerequisites and cost. Distinguish witnessed, legal but unseen, missing, impossible, unknown and capped. A digest collision, unsupported history or lost trace gives no new right. Here a right means permission to use a particular physical alternative at a named slot in its actual context.

### One round

```text
                 committed Source DAG + exact chart + physical traces
                       │                                │
             signed and spectral proposals        named cuts and shapes
                       │                                ▼
                 construction queue  ◀── surviving global cases and attainments
                       │                                │
          checked tree or additive bundle        independent proof replay
                       │                                │
                 single writer                   verified interval
                       │                                │
           adopt → repair → checkpoint ── witnesses ────┘
```

Read one immutable generation per job. At a barrier, replay proofs, update the best literal and verified interval separately, then revalidate each surviving proposal against the live generation. If the endpoints meet, stop score search. When the best available literal is worse than that optimum, spend only the reserved reconstruction allowance on recovering a witness. Publish the exact score even if recovery caps, with the witness gap and reason explicit.

## Delivery sequence

Each row is a reviewable change with a release test. All production paths target native C++/libogi. Keep phase C and the existing standalone commands available as controls. New names below are proposed interfaces. The numerical and proof experiments can proceed independently on saved snapshots.

| Step | Implementation and dependency | Required demonstration |
|---|---|---|
| G0 | Record identities, baseline ledger and tiny fixtures before changing scheduling | Both native paths above, old v1–5 receipts, malformed and stale pins. Reproduce the [phase C archive](NATIVE-C.md) |
| G1 | Extract a persistent search session and a single committing writer after G0 | Resident, checkpoint-restored and cold charts agree after every admitted offer. Refusal and interruption preserve the last committed language |
| G2 | Capture physical derivations, donor history and generation-bound conditional queries after G0, connect to G1 | Recover bypass, correlated slots and label variation. Match the eleven panels and the [98-tree history](label-audit.md) |
| G3 | Implement proof-to-tree recovery and bidirectional requests after G0, then drive G1/G2 | Export trees scoring 6 and 24 in the two fixtures. Trace a necessary clade through request, construction, independent score and admission. Reprice both global branches of a grammar proposal |
| G4 | Implement [shared topology proofs](shared-topology.md) first on frozen inputs, then on committed epochs | Exhaustive tiny coverage, independent verifier and safe partial results. Improve a verified endpoint or reduce the work to reach it |
| D1 | Build direct conditional and contact controls on G2 snapshots | Reconstruct exact single, pair and triple effects, including a flat-pair winner. Account for all aliases and missing data |
| D2 | Run the [higher-order producer](spectral-discovery.md) on bounded expansions after D1 | Decode an actual legal bundle. Compare direct DP and signed proposals on matched budgets, including prospective discovery beyond their menus |
| D3 | Use spectral proposals for G4 proof cuts, conflicts and DP orders | Exact arithmetic or complete replay validates each gain. Reject any spectral pruning without such evidence |
| G5 | Integrate the successful arms, schedule and qualify | Paired end-to-end trials, interruption and replay on both builds, explicit decision for each policy |

**First parallel work.** One person can extract G1 while another builds the G3 connector backtrace and a third instruments G2. Develop the G4 named-shape checker and D1 frozen candidate benchmark against the same G0 fixture format. Merge the first complete loop before adding a learned scheduler or requiring any spectral library.

## Implementation details

### G1. Keep the actual DAG alive

Today [`controller::search`](../../src/larch3_joint.cpp) starts each invocation from `pool[best].file`. Automatic [proofs](../../src/larch3_joint_proof.cpp) use the frozen founder as S and a literal as W. Preserve that cheap proof path. Add a committed grammar view for proposing cuts and a pinned snapshot for a proof that actually consumes the grammar.

1. Extract `open`, `advance_slice`, `checkpoint` and `close` around [`execute_plateau`, `run_search` and `enrich`](../../src/larch3_plateau.cpp). Hold the workspace, [`plateau_owner`](../../src/larch3_plateau_owner.hpp), cancellation token, menu position, per-producer seeds, exchange history and outstanding offers across slices. Run initial SPR once. At barriers use `exact_tree` for materialization. `finish` is terminal. First support TREE bootstrap plus donor offers. Then accept a checked native DAG snapshot with a matching witness and resume manifest.
2. Stage additions from one immutable generation. Check named disjoint covers and embeddings of the previous Source and every donor via [extension maps](../../include/larch3/dag_fitch_chart_extension.hpp). Recombination after node folds can add valid products. Preserve all old derivations and repair the actual new products. A complete named-clade exchange closure remains a proposal space. Require a checked tree or an explicit additive extension for admission.
3. Distinguish adopted, pending and committed. [Extension](../../src/larch3_plateau_owner.cpp) can retire the previous graph before repair finishes. Keep the previous durable commit, use bounded event slices to settle, compare the exact result to the old upper and checked embedded donors, verify materialization against the original observations, then publish the new manifest last. Never reuse a retired handle. On terminal resource exhaustion quarantine the pending snapshot and retain better checked literals separately. Follow [checkpoint accounting](../../src/native_enrichment_checkpoint_session.cpp). A deliberately restarted branch gets a new epoch and only remaining budget. The first restart test should use the [59,408 Startmat donors](NATIVE-C.md#startmat), where search found 59,407 before the chart settled. Compare preserving the pending DAG with the earlier explicit restart that reached 59,406. Report any lost rights and work. Compaction requires a verified embedding or explicit loss of language.
4. Bind every cache to basis, epoch, owner incarnation, generation and relevant input digests. Remap surviving numerical rows through [chart extension](../../src/dag_fitch_chart.cpp). Recompute impacted ancestors, outside contexts, newly reachable choices, aliases, historic mappings and scheduler scores. Identical numerical rows can hide changed rights. Rebuild uncertain dependencies. Stale offers require new legality and price checks. Recompute a guide on literal change even at equal TOTAL.
5. Freeze or serialize the owner during proof work. Subtract resident graph, chart, queues, profiles, staging, snapshots and pending output from the live budget before granting scratch. Charge cold restores, failed trials, readback and replay. Do not reset event, combination, work or time limits at slice boundaries. Test crash points before and after adoption and manifest publication, ambiguous folds, changed reference IDs, expired views, corruption and one-unit-short allowances. A plateau requires a complete unchanged round over the declared menu.

### G2. Preserve which decisions were made together

A cached [`exact_tree`](../../src/larch3_plateau_owner.cpp) can return a tied earlier witness or donor. Remap its actual trace or explicitly request a new chart traceback. Record separately which literal was returned and which derivation was traced. Capture the selected source edges in [`build_native_chart_witness`](../../src/larch3_native_dag_chart.cpp) before reassignment. At [`offer_loaded`](../../src/larch3_plateau_owner.cpp) stage incoming edge and complete outgoing tuples while all graphs are live. Use [union provenance](../../include/larch3/grammar_union.hpp) for single donors and separate mappings for every donor in a batch. Commit witnessed counts only after adoption succeeds, preserving settlement status. Require strict reference identity for the shared owner even where a provenance diagnostic permits projection. Test the Hamming union at 59,420 with zero, one and unrestricted switches. At least two switches among supporting input languages are required for an optimal locally supported parse. A switch is a change of support, distinct from a tree edit. Evicted history becomes unknown. A premerged DAG tells us which combinations are legal, not which were observed together.

Offer bounded queries for cost with a right required or forbidden, a bypass, a pair of linked choices or a particular exterior. Keep full original membership and response masks. Use [inside and outside sweeps](implicit-lift.md), [action-conditioned pair costs](paired.md) and exact coherent frontiers on small blocks. Cross-check bypass against deleting the parent. The port's exterior conditions on reaching that port. It cannot answer avoidance. A dominated numerical profile may still carry a unique physical trace. Retain a separate packed forest or a metered sample of ties and mark its completeness.

### G3. Turn proof information into constructions

* **Recover a score-only solution.** [`seal_score_only_upper`](../../src/larch3_topology_certify.cpp) can report an exact connector or refinement score without a tree. For a full, completed [`small_steiner`](../../src/topology_certify_connector.cpp), replay optimal subset splits and Hamming paths with deterministic ties. Root at the reference, remove redundant cycles without losing terminals, restore all named tips including repeated genotypes with zero edges, suppress unlabeled unary nodes and restore the single UA edge. Follow with [refinement traceback](../../src/topology_certify_refinement.cpp). Check every original by fresh assignment and replay an attainment. A projected connector alone gives a proposed skeleton. Fill missing names and sites and check the whole tree. If a checked literal contradicts a verified floor, halt publication and preserve both artifacts.
* **Export an actionable request.** Extend [`guide_builder`](../../src/larch3_joint_guidance.cpp) with the original positions, named cut or induced shape, scope and cutoff, incumbent cost vector, competing obligations, eligible ports and requested proof or construction. Record which details were verified. An open case may guide search only as an untrusted proposal. Ask for the cheapest derivation under the request. If already represented, return its trace or a scoped failure. If missing, identify the first incompatible partition or exterior and propose a complementary edit. Preserve some search outside every heuristic queue.
* **Build and admit.** Start with [donor fragments and reassociations](../../include/larch3/native_grammar_patch.hpp). Price the trial with the [profile bank](../../include/larch3/native_grammar_profile_bank.hpp) and [coherent exterior](../../include/larch3/native_grammar_outside.hpp). Copy any needed views before retiring the trial. Materialize the actual new rights and their prerequisites. Independently reassign and verify the whole tree, offer, settle and record direct versus recombined gain. For mutually dependent additions check the smallest legal batch atomically. Use a single materialized donor for a multi-contact tree. Expand the current three-input offer cap only with explicit resource tests.
* **Return information to proof search.** Send named cuts, change profiles, alternative witnesses, projected genotype conflicts and ambiguous attachment regions to [G4](shared-topology.md). Useful candidates can be neutral in TOTAL. Reprice all universal claims from the original observations. A failed proposal discharges no proof obligation.

The private grammar modules and union provenance need explicit build wiring before public use. Keep the solver independent of Python and external numerical packages. Add tests beside [chart repair](../../tests/incremental_chart_repair/), [union](../../tests/grammar_union/), [fragments](../../tests/grammar_native_fragment_original/), [joint CLI](../../tests/topology_certify/joint_cli.py) and [replay](../../tests/topology_certify/joint_replay.py). Update the [development build](../../CMakeLists.txt), [public build](../../cmake/Larch3Public.cmake) and the [installed guide](../../README.public.md) only for functionality actually shipped.

### Trace one request from start to finish

Give every request a stable identifier and parent event. Add records to the existing joint ledger so a reader can connect `request → quote → offer → adoption → settlement → replay` even when the owner changes before the answer arrives. Use a typed scope for each record. The example below is a target trace for a policy test with the connector recovery route isolated.

| Event | Required evidence on the five-tip case |
|---|---|
| Request | Basis and receipt IDs, target 6, absence floor 7, required carrier `ab` and the current epoch. State whether the implication has been replayed |
| Quote | Old grammar X/Y/W, cheapest score 7, no legal `ab`, affected mask rows, exterior, missing partition and donor provenance. A partial lookup reports unknown |
| Offer | Independently checked Z at 6, actual UA 0, producer IDs and alternate route through reassociation deduplicated |
| Adoption and settlement | Checked embedding, new generation, old rights retained, exact chart 6, elapsed work and bytes, published source and tree digests |
| Replay | Pinned all-topology lower 6 and an actual attaining witness at 6, possibly from separate receipts. Without that proof leave the global question open |

A losing trial still records the reason, cost and last completed step. A score-only recovery can enter at the offer stage. Neither a duplicate nor a stale offer may increment the admitted count.

## G5. Allocate work and decide what ships

Start single-writer, with fixed interleaving and a measured reserve for repair, publication and independent replay. Then try a bounded queue of read-only workers. Compare continuing an expensive proof, launching a second witness, closing a residual scope, probing an extension and settling a pending batch. Estimate verified gap reduction per **total** second by job class from completed and censored attempts. Track expected cost to the next completed proof stage and the number of viable branches left. Maintain minimum exploration for each live track. A predicted gain may change ordering only. Test deterministic results at equal finite work with 1 and 4 workers before timed races.

| Comparison | Design and decision |
|---|---|
| Persistence | Compare phase C rebuilds, disk restores and a resident owner on identical offers. Then regenerate proposals independently. Compare exact scores, retained derivations, new legal rights, work and peak live memory |
| Two directions | Factor grammar-to-proof and proof-to-grammar on/off on the same persistent owner. Hold S fixed while changing W, then vary S with W fixed. Compare signed search, direct conditional DP, spectral ranking and spectral generation separately |
| Matched budgets | Reproduce the [24 phase C runs](NATIVE-C.md) and both Startmat arms. Separate acquisition from assisted starts. Compare equal work and equal wall time, charging all proposals, preparation, failures, verification and I/O. Use the earlier [scale and interruption panel](IMPLEMENTATION-PLAN.md#evidence-for-each-decision) including 20C where supported |
| Quality | Track trajectories of checked literal, committed grammar optimum, verified upper, global lower and remaining gap separately. Measure time to first verified gain, gaps at deadlines, exclusive admitted gains and stale or rejected work. Compare to the [best known intervals](NATIVE-AB.md), separating supplied plans from automatic proofs |
| Confirmation | Treat all inspected owners as calibration. Freeze new lineages, observations, seeds, budgets and policy before opening outcomes. Keep donor relatives and numerical aliases together. Start with three paired seeds per stratum, alternate order and assess uncertainty by independent owner. A repeated seed is not a new dataset |

**Release criteria.** A lost derivation, unsupported exclusion, mismatched pin, stale guide used as authority or replay disagreement blocks release. Promote each policy only with reproducible endpoint gains at equal cost or equal results at lower cost on held owners. If it helps only wide instances, dispatch by a measurable width or work threshold. If a direct DP dominates a proposed model, keep the DP. Record new discoveries as a small experiment with a failing case, mathematical scope, cheapest control, allowance, falsifier and replay location. Retire or extend a workstream as evidence warrants.
