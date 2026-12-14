# Larch3 implementation plan for scalable search and global certification

[First implementation](IMPLEMENTATION-RESULTS.md) · [Native phases A and B, replay commands and open work](NATIVE-AB.md) · [Phase C, joint steering and trials](NATIVE-C.md)

**After phase C** · Use the [shared grammar plan](GRAMMAR-JOINT-PLAN.md#delivery-sequence) to integrate O4–O6 with unrestricted proof search. It includes [global coverage and replay](shared-topology.md), [higher-order spectral discovery](spectral-discovery.md) and [runnable acceptance cases](grammar_plan_oracles.py).

*Proposed work, 14 December 2026. Starting code at `2b7cf56`, calibration files at `b27ac30`. [Research results](README.md) · [Multi-representation study](continuation.md) · [Native workflows](../../README.public.md)*

**Deliver a better checked tree sooner and a tighter independently verifiable interval for the same observations.** A useful bounded run leaves a recoverable witness and the strongest completed proof it can afford. Global optimality is established when the verified endpoints meet. Some instances will remain open.

Start two pieces of work in parallel. On the optimizer, generate a one-change clade and repair the old clades it displaces. On the certifier, verify the saved Startmat shell and complement proof natively. Both have concrete expected answers. Neither requires waiting for a predictive model. Measure end-to-end costs before selecting the next bottleneck.

[Delivery sequence](#delivery-sequence) · [Optimizer](#optimizer) · [Global minimum certifier](#global-minimum-certifier) · [Evaluation](#evidence-for-each-decision) · [Adapting the plan](#how-to-change-the-plan-as-evidence-arrives)

## Delivery sequence

Each row identifies a workstream and a first reviewable change. The two tracks can advance at different rates. Dependencies describe the evidence needed to proceed.

| Change | Needs | First deliverable | Decision it unlocks |
|---|---|---|---|
| [F](#f-common-contracts-and-baseline) | Existing checkout | Frozen inputs, counters, tiny exact oracles and interruption tests | Compare implementations and detect scope changes |
| [O1](#o1-a-direct-testable-replacement-producer) | F | Direct replacement producer with literal verification | Does the constructor add anything after searching overlapping regions? |
| [C1](#c1-verify-selected-evidence-before-optimizing-discovery) | F | Native receipt and replay for selected shells and disjoint conflicts | Can a fresh verifier reconstruct 52,738 within the target budget? |
| [O2](#o2-make-exact-scoring-inexpensive) | F | Sparse chart rows, exterior pricing and incremental parity tests | When is an exact quote cheaper than screening it? |
| [C2](#c2-find-good-projections-within-the-run-budget) | C1 | Budgeted projection discovery and exchange | Can automatic certification approach the saved plan at scale? |
| [O3](#o3-pay-for-promising-work-and-leave-time-to-admit-it) | O1 | Signed screening, paid repairs, adaptive scheduling and admission reserve | Which cheaper baseline should new producers beat? |
| [C3](#c3-combine-site-and-genotype-charges-safely) | F, receipt conventions from C1 | Component repacking, localized incidence and capacity checks | Which global charges can coexist? |
| [O4](#o4-preserve-donor-context-and-test-changes-that-work-together) | F, O1 | Donor records and two-contact constructor | Do physical labels and context create useful new offers? |
| [O5](#o5-carry-site-agreement-through-actual-choices) | F, chart interfaces from O2 | Conditional costs, coherent frontiers and dual prices | Which blocks or extensions merit an exact solve? |
| [C4](#c4-delay-minimization-across-exhaustive-alternatives) | F, existing connector engine | Common-basis checks and conditional integer covers | Can we exclude the next score without enumerating every connector? |
| [O6](#o6-test-the-four-representations-as-a-producer) | O3–O5 as inputs become available | Residual acquisition and spectral nomination trials | Does modeling improve decisions enough to pay for preparation? |
| [C5](#c5-attempt-expensive-algebra-only-where-it-removes-a-cap) | C3 or C4 | Residue ordering and optional forest compression | Can a previously capped proof finish? |
| [I](#i-integration-scale-and-release-decisions) | Each successful change | Native qualification, paired live runs, public build and replay | Promote, restrict to a regime, revise or retire |

Run I after each increment. If O2 makes an exact chart cheap, bypass O5 on that regime. If C1 dominates an entire large-input route, put the next proof budget into new projections. Keep O6 and C5 experimental until a measured decision needs them.

## F. Common contracts and baseline

### Keep the meaning of a result explicit

Let $U$ be the cost of a checked named tree and $L$ an unrestricted lower bound. On a common observation basis, $L\le\mathrm{OPT}\le U$. Use unit cost per original site, free internal states and the fixed reference edge at the unary ancestor (UA). Report actual UA cost separately and include it once in TOTAL. Keep these records distinct.

| Record | Identity and contents | Permitted use |
|---|---|---|
| Observation basis | Reference sequence and convention, ordered original positions, bytewise sample keys, named leaf states, multiplicities and inverse maps for compression | Compare scores and validate proposals. Check full equality after a hash match where needed. |
| Source and offer | Source pin, owner generation, named child partition and physical label, incoming edge, slot, complete choice or bypass, exterior, intact atoms and witness | Test legal derivation, admission and future availability. Remap through a checked extension. |
| Numerical quote | Basis, local mask words, weights, boundary states, direction, method and exact domain, plus recipients and their separate offsets | Reuse an identical calculation across aliases. Check legality and totals per recipient. |
| Scoped result | Fixed menu, family or Source, selected sites, completed coverage, lower, attainable price, unresolved work | Screen that scope. Widening a language can lower its optimum. |
| Global evidence | Observation and input pins, target if conditional, exhaustive branches, original supports, arithmetic and accepted dependencies | Only completed all-topology arguments raise $L$. A global upper requires a verified realization. |

Represent unknown, infeasible, already represented, skipped, capped, checked flat, strictly improving and admitted separately. An empty history means unknown provenance. One tied backpointer does not enumerate every useful production. Any disagreement between a certified lower and an attained upper blocks publication of the combined claim. Preserve both inputs for replay.

### Implement the measurement boundary first

1. Extend the existing [optimizer ledger](../../src/larch3_plateau.cpp) and [certification phase reports](../../include/larch3/topology_certify.hpp) with stable experiment IDs. Log program revision, basis, owner, seed per operator, effective CPU set, wall and CPU time, work, peak live bytes, bytes written, stop and last completed unit. Keep optional profiling out of default hot loops. Capture raw proposals before opening held prices.
2. Keep the existing work, memory, deadline and cancellation paths. Charge preprocessing, cached lookups, misses, failed trials, model updates, native materialization, chart settlement and verification. Count both joint products and touched coordinates. Report elapsed time and measured memory alongside work when counters differ across algorithms.
3. Build small generated fixtures that run without the research archive. Exhaust rooted binary trees for tiny named inputs, compare independent conditional Sankoff and Fitch costs including UA, enumerate grammar derivations and check each proof against the unrestricted optimum. Include multifurcations with fixed versus freely refinable semantics, duplicate genotypes with different names, reference-only changes, bypasses, equal profiles with different rights, dense masks and the [four lift controls](lift-controls.md).
4. Treat the [campaigns](campaigns.tsv), [additional studies](studies.tsv) and all results in this directory as calibration. Save a manifest of fresh owners and future generations for confirmation. Group homologous cuts, shared numerical keys and derived owners together. Keep an untouched confirmation set when a result suggests a new feature.

## Optimizer

### O1. A direct, testable replacement producer

Use the [research host](../../tools/larch3_shared/adaptive_pairs.py) for cheap iteration and the [native paid producer](../../src/larch3_plateau_pairs.cpp) for performance and release. Keep a shared fixture format. Exercise both through the existing checked witness and owner path.

* After aperture preparation, expose active masks, outside mask, current cost, floor, multiplicity and original IDs. Offer a single-row move **before the empty-pair early return**. Preserve the existing exact enumeration when a tiny aperture is already fully solved. Give this producer its own budget and completion status.
* For an old cost above one, generate feasible one-change intervals from the two state masks. Stream compatible choices, retain old clades that do not cross the new split and complete by size. Then restore displaced one-change prices with alternate compatible clades, most constrained first. Try two compatible seeds only on survivors. Use the independent free-refinement floor on that skeleton, then resolve the most expensive remaining loss by the state hitting-set backtrace. Keep a variant allowing a controlled loss on one row. [Algorithm and witnesses](repairs.md)
* Deduplicate canonical named layouts within a frozen exterior. Charge discoveries of previously unpaid originals. Reprice all affected originals and check constants for the rest. Rebuild a literal, run free assignment and validate all names, TOTAL and UA before submitting it. Keep a separate allowance for ties or initially losing donors whose union may win.
* First test the [saved shapes](repair.json) on their exact apertures. Startmat carrier 9,398 has 16 atoms and fits the two-release, debit-eight search. Require 59,926 versus 59,928 in the old menu and report the cost of finding original 5,812. On d4 carrier 1,010 the stored labeling costs 14,802. Reassign to 14,513 and rebind by named covers before testing 14,512. Its five-release, debit-20 historical aperture exceeds the current native limits. Try isolating the changed subconnector before testing a wider budgeted route. Report a missed aperture separately from a bad completion.
* Require the paid-only and all-row controls, 74 menu grades and 23 reference scopes. Reproduce the simple win at 8,700, alternate clade at 4,121 and loss-aware resolution at 15,265. Include the 38 late menus with no observed gain and the [excluded triple requests](explicit-lift.md). A cap is an open case. These fixtures qualify the compiler, not a discovery rate.

**First discriminating trial.** The [overlap audit](repairs.md#control-across-overlapping-apertures) found that ordinary pair backtraces in smaller apertures can match four of those five gains, including both new menu winners. Make this a two-by-two comparison on the same initial tree.

| Producer | Current debit ceiling of eight | Additional pass for debit 9–20 |
|---|---|---|
| Current paid pairs | Unchanged policy | Same pair generator on newly eligible regions |
| Pairs plus replacement | Price and repair at the same apertures | Also restore and resolve on the wider set |

Debit is the rise in local cost from flattening the old connector before repair. At 59,442, carrier 15,265 improves only with the joint two-edge repair in the tested controls. The wider pass adds 619 eligible scopes. A retrospective filter for nested chains with at most four potential pair rows leaves 242, including this carrier. Run the full and filtered alternatives with a separate meter before changing any default. Start the new pass **before** the old debit gate would discard these cases. Normalize the resulting changes to the smallest affected named region. Compare opportunity coverage, duplicate work and time to admission. Report both within-ceiling comparisons and the interaction. Use hard-coded owners and target IDs only for calibration. Freeze the filter before evaluating it on new owners.

### O2. Make exact scoring inexpensive

Start in [DAG Fitch](../../src/dag_fitch_chart.cpp), [extension repair](../../src/dag_fitch_chart_extension.cpp) and [coherent outside pricing](../../src/native_grammar_outside.cpp). Keep dense paths as references and selectable fallbacks.

1. Store a baseline cost and sorted exceptions to the reference singleton mask over **weighted** classes. Merge two sparse replies directly. Use touched-state counters or dense vectors for high degree or density. Include the exterior default mismatch before adding corrections. Recover the exact original column and state orientation from every local class. Rebuild local partitions when a reference, outside context or admissible atom set changes.
2. Preserve a deterministic legal traceback and a compact record of tied physical choices. Reuse an old compatible connector on a tie where that saves repair. For explicitly requested through/avoid or donor queries keep the relevant alternatives distinct. Check cheaper replacement, appended equal profile, changed recipient set, removal and rollback. Compare every node dictionary and reconstructed witness after cold and incremental evaluation.
3. For many coherent exteriors apply [one- and two-competitor dominance](spectral-history.md) sequentially to the numerical minimum. Test tighter finite mask domains, then rational mixtures only if survivors still dominate cost. Restore discarded candidates whenever the domain widens. Never collapse compatible partners by numerical equality alone.
4. Predict work from frontier widths, product counts, support lengths, signature count, degree and active columns. Choose among direct chart, fixed-route warm quote, all-active quotient, subset DP, conditional product or split-by-separator. Compare actual costs with the cheapest completed route. Avoid a relaxation when the exact chart is narrow. On overflow or cap use a safe prior bound, a complete cheaper route or an explicit unresolved status.

**Qualification.** Match all [18 sparse replays](sparse_replay.tsv), [15 exterior panels](exterior_width.tsv), append chains and independent small oracles. Include d8/d9 dense fallback, a high-degree star, weakly compressible masks and wide interacting alternatives. Count conversions and peak coexistence of old and new storage. Reduced position counts alone do not justify enabling the new path.

### O3. Pay for promising work and leave time to admit it

* **Two compatible tree edits.** Use the [signed edge screen](steering-history.md) against the best feasible additive baseline. Index one- and two-unit recoverable capacities and test a second separator only where cheaper than a direct fold. Preserve additive wins with empty interaction support. Reproduce 710 to 17 to five open overlap queries, retaining both winners on the frozen seven-witness test. This screen requires the same exterior and applies to immediate strict improvements.
* **Several sites proposing one layout.** Test [connected sides of a single change](spectral-probe.md) with one integer vector. Use the [signed rescue rule](scored-basis.md) to nominate a third original if undoing its loss would pay. Visit distinct recipients first, buy an identical table once and re-evaluate the live target after each purchase. Compare direct warm repair, fresh triplet, targeted quad and all-active solves. Reproduce 17/17 strict rows among 42 of 169 and eight improvable scopes within ten keys on the old early panel. Also try unseen high-excess originals and alternative exterior assignments.
* **Schedule.** Keep a long uninterrupted SPR lead and compare existing order with moving paid depth one ahead of the long regional pass on large cases. Seed by operator and attempt so reordering does not change the regional draw. Compare a measured cost-based interleave, fresh regional covers, multiple starts, renewed SPR after a grammar win and a small reserve for quiet scopes. Preserve separate pure-refinement and regional opportunities on d1 and d3.
* **Admission.** Update a reserve for [settlement and publication](../../src/larch3_plateau_owner.cpp) from observed repair duration, pending offers, owner width and write costs. Stop launching work that cannot finish or be checked in time. Record private, offered, admitted, recombined and published scores. A change of generation invalidates affected priorities and requires another complete unchanged round before a declared-menu plateau. Report unfinished additions and keep the original menu available as a control.

### O4. Preserve donor context and test changes that work together

Rebuild the [98-tree donor audit](label-audit.md) before adding online collection. Capture only touched incoming edges, ordered outgoing tuples, partition and genome identities, source of support and generation. Use [union traces](../GRAMMAR-UNION.md) for reference. Copy the necessary mappings while the graphs are live in [offer processing](../../src/larch3_plateau_owner.cpp). Commit counts after adoption and keep the score pending until settlement. Remap surviving records on extension. Bound history, mark evictions unknown and never treat edge counts from a premerged DAG as co-occurrence.

For each local choice compare the cost of the stored base to its free conditional minimum with the same context. Store a small histogram over member originals for compressed patterns. Test the separate contributions of mask costs, label disagreement, actual tuple history and transitions. Shuffle labels within matching partitions and shuffle context while preserving marginal counts. Use d5 and d8 as controls for histories with different sources of variation.

* Test a DP carrying supporting input and switch count across adjacent internal nodes. Reproduce the 59,420 optimum with a minimum of two switches among locally supported parses of the archived union. Keep zero, one and unrestricted switches as comparisons. These are compatible input languages. A switch is not an edit count.
* Use a costly transition to propose a new interior, sibling or exterior and its complement. Vary one contact, then both. For independent founder, Hamming split/graft, regional and neutral SPR donors, score the donor alone and compare the old Source extended by $u$, by $v$ and by both from the same frozen generation. Include the cost of making both donors. Try multiple joining edges across cohorts instead of assuming one seam.
* Audit the [host admission filter](../../tools/larch3_shared/adaptive.py) for tied shapes with different physical rights. Use one bounded batch for a mutually enabling pair. If a necessary constituent is infeasible alone, test the smallest legal bundle and record the missing prerequisite. For a neutral claim replay the same later offers with each right removed. An already legal alternative in a fully solved chart adds no language.

### O5. Carry site agreement through actual choices

Follow [the conditional DP](implicit-lift.md) and [the dual update](continuation.md#4-two-additional-algorithms-worth-developing). Start with an instrumented evaluator on frozen Sources. Only integrate computations that influence an expensive decision.

1. Compute singleton inside and outside costs on the fixed-UA basis. At each physical role include all reachable choices and feasible bypass. Compute bypass by the first edge losing access under disjoint child covers and single visits. Compare against deleting the parent and rerunning. Use blocked reachability sets or targeted repairs if full bitsets exceed the budget.
2. Run the exact cost-and-mask frontier and the cheaper componentwise maximum of conditional excesses on identical selections. For each compatible maximum vector impose available pair inequalities **before** minimizing across vectors. Check that the one-role, compatible, conditioned and exact excesses obey the proved inequalities. Reproduce late d4 costs 325, 331, 332 and 333 for independent, one-role, common and exact, plus 330 for disjoint pairs. Match the eleven panels, 168 conditional records and 155 of 189 extra diagnostic units. The latter overlap.
3. For wider instances first remove invariant coordinates with checked constants. Factor disconnected influence components. Try small separators selected by actual residual width, physical cost, direct degree and spectral sweeps. Carry the original positions, feasible partner sets and rights through every numerical collapse. Try packed state-word products or a small frontier before a large tensor. If a frontier grows too wide, stop or relax with a proved bound. Deleting expensive-looking alternatives can overstate a minimum.
4. Prototype zero-sum action prices across sites. Sweep one role, include absence, recompute affected minima and check each predicted dual improvement. On a stall lift to two roles or a coherent block. Test the two-switch control where all individual excesses vanish. Use a price drop on extension only for prioritization until the enlarged grammar is fully repriced. An old restricted lower cannot reject an extension.
5. For neutral value, query the cheapest derivation requiring or forbidding a right. Keep tied physical parses or a bounded sample with recorded coverage. Experiment with the lowest few exponents of the [derivation polynomial](continuation.md#1-preserve-the-shared-index-until-the-question-has-been-answered) on tiny scopes. Count parses with free ancestral minima once. Compare against direct through/avoid queries before retaining more coefficients.

### O6. Test the four representations as a producer

The model chooses an unpaid calculation or supplies a legal candidate to O1/O4. First log how many decisions have any scope to change. Disable fitting on solved components or those with only one affordable action.

| Decision | Candidate signal | Mandatory comparison in that experiment |
|---|---|---|
| Which original or triple to open? | Within each role use zero supports and $F=t^\delta$ at $t=1/2$. Try centered triple moments, then $HF^\top$ modes retaining the actual pair and alternative. | Old excess, support counts, degree, transfer, signed rescue, sum of pair gaps minus the conditioned bound |
| Which new second edit or donor to propose? | Fit the unmeasured interaction $c_i(u)+c_i(v)-c_i(uv)-c_i(0)$ with patterns, conditional masks, typed actions and O4 history. Decode through compatible replacement clades or new donor contacts. | Direct replacements, legal overlap counts, nearest neighbors, unlifted and joint-decision features |
| Which shared computation to buy? | Connect unpaid tables to live recipients. Test leverage, [shared random direction](scored-basis.md) and the [existing graph policy](../GRAMMAR-SPECTRAL-SEARCH.md). | Signed benefit per unit cost, distinct recipients, one-hop prediction and warm-first |
| Which factorization saves resources? | Spectral proposals for cuts and variable orders | Actual frontier size or algebraic cut rank, static, breadth-first, min-fill and direct width estimates |

Use sparse bitsets for support. Positive-temperature matrices can be dense. Evaluate small roles by direct contractions. For large ones stream matrix products or use the [production-side Gram identity](continuation.md#2-what-to-keep-from-the-proposed-spectral-operator). Never allocate the full cubic array by default. Keep pair loadings and production IDs. Fix random seeds, rank, tolerances and tied eigenspace handling. Check reconstruction against exact contractions on small roles.

Define benefit as old minus new. Translate the native new-minus-old delta once. General residuals need their own signed range and missingness fields, since the current [spectral ranker](../../tools/grammar_spectral_rank.py) has bounded contact terms. Cross-fit residuals against observed singleton cost, signed margin, protection, degree and availability on earlier owners. Compare raw and residual variants, probe an explicitly randomized subset and record sampling probabilities. Unpaid cells are unknown.

**Separate discovery from ranking.** First compare candidates on an identical menu, then let each producer originate new choices. Seal proposals and budgets before cross-pricing their union. Count exclusive checked wins in both directions after canonicalizing across overlapping apertures. Track new topology, new physical rights, best score, time to first gain and admitted score by deadline. If direct contractions match SVD at lower total cost, keep them. Retain the spectral route only for an identified regime where it changes an outcome or makes the same result cheaper.

## Global minimum certifier

The unrestricted proof starts from named observations and the fixed reference. Optimizer choices may suggest a cut, conflict, projection or witness. They cannot establish that a split is required or that a missing production is impossible. The certifier can send a hard residual case back as a search suggestion. Materialize and independently check a tree before lowering $U$.

### C1. Verify selected evidence before optimizing discovery

**First patch.** Define a new optional receipt version, provisionally v4, for novel proof sections. Keep v1–v3 replay and unchanged output when no new evidence is used. Proposal format and proof version are independent. Treat external solvers, archive IDs, orderings and proposed prices as untrusted hints.

* Wire owned numerical evidence through [the certificate](../../include/larch3/topology_certify.hpp), [combined state](../../src/larch3_topology_certify_combined.hpp), [version selection](../../src/larch3_topology_certify_response.cpp) and [row writer](../../src/larch3_topology_certify_combined_response.cpp). Append row types to the [frame rules](../../src/topology_certify_verify_internal.hpp). Check version, domain, counts, ordinals, canonical labels, dependencies and bounds before using rows. Exercise [fresh-process replay](../../src/topology_certify_verify.cpp) with independent limits.
* Reconstruct retained projected rows and complement from the original Source. Validate a disjoint exhaustive partition, include UA, deduplicate projected genotypes while retaining all sample mappings and bind shell labels to canonical rows. Validate proper sets, nesting, every close pair and strict separation at distance $2r$. Start with a streaming exact pair scan and a sparse posting-list reference. No dense distance matrix is necessary.
* Check complement state counts and selected cycle witnesses. Each disjoint pair earns one. A triangle earns two only when all three pair constraints hold. Enforce site capacity across groups, include the old base once and reject overlaps. Recompute from [the saved exchange](exchange.json) as a proposal. Match 31,759 retained genotypes, 11,204 shell charges and 7,157 complementary sites. Require $42{,}962+9{,}776=52{,}738$ against both Startmat input modes. Reproduce [52,274 on the original partition](shells.md) separately.
* Seal only fully validated units with the corresponding dependency rows. Interruptions retain the last completed proof. A truncated serialized claim is malformed. A verifier that runs out of budget on a well-formed claim reports unresolved. Test changed UA, renamed sample, omitted close pair, touching labels, projection collision, reused triangle vertex, stale domain, corrupted count, arithmetic overflow and missing dependency. Distinguish a valid weaker subset from a subset claiming the old stronger score.

**Exit.** A new binary replays the old receipts and independently reconstructs the new one without consulting any discovery script. Report proof bytes, producer cost, verifier cost and peak memory separately. A verified supplied plan is the first milestone. Automatic discovery has its own comparison.

### C2. Find good projections within the run budget

Attach the large-input path to [projection selection](../../src/topology_certify_projection.cpp), [complement pricing](../../src/topology_certify_complement.cpp) and the [early return for large Sources](../../src/larch3_topology_certify.cpp#L406-L461). Run before that return and preserve the original fallback. Avoid allocating dense named-cut tables on this route.

1. Stream Hamming distances into odd-threshold components and even-threshold conflict lists. Pack separated labels with fixed and updated degree orders. Seal affordable radii first. The [midpoint cover](shell-contacts.txt) already matches all nine layers on the first retained projection. Prefer alternative partitions over paying for further packing on those same layers.
2. Count the tight pairs threatened by removal of each original. Offer low-exposure sites to the complement, including multistate sites and supported binary sites. Try swaps and small batches in both directions. Allow retained collisions and recompute the distinct count. Recheck the entire affected proof after each batch, since several individually safe removals can break the same pair. Keep the best complete partition by maximum. Never add sides from competing partitions.
3. Scale exact neighbor discovery by partitioning coordinates into $d+1$ disjoint groups for radius threshold $d$. Two rows within $d$ must agree on some group. Enumerate all co-bucket pairs, verify true distances and deduplicate, falling back to blocked streaming if buckets are skewed or there are too few coordinates. No approximate prefilter may silently drop a proof obligation. Compare against exhaustive scans with reference-heavy, repeated and near-identical rows.
4. Meter complete proposal generation, matching, rebuilding and verification. Sweep time and memory limits below and above the archived profiles. Measure the strongest sealed prefix at each checkpoint. Keep the incumbent even if a more ambitious exchange caps.

### C3. Combine site and genotype charges safely

Start with [component repacking](residue.md) in the [weighted engine](../../src/topology_certify_weighted.cpp). Compare legacy local polishing, sparse exchanges on connected components and an offline LP reference. Rationalize candidate weights, clear denominators with checked arithmetic and verify capacities exactly. Charge automatic proposal discovery in full. Retain the old bank for conditional repricing, even if a different bank yields a larger scalar bound.

Then add [localized incidence](incidence.md) after the [winning partition and weighted selection](../../src/larch3_topology_certify.cpp#L605-L642). Use the existing [grouped rank pass](../../src/topology_certify_structure.cpp) for screening. Reconstruct only selected tuples from bytewise name representatives and UA. Test cycles, small dependent supports, selected triples and then wider supports on evidence of remaining slack. Check the claimed nullity by exact elimination or independent null vectors. Bind every clause and unconditional block floor to its partition. Recompute selected projections in bounded storage if scratch rows expired. Integrate in [bank replay](../../src/topology_certify_verify_banks.cpp) before dependent cutoffs.

**A further experiment can unify these two banks.** For site $s$ let $y_s$ be excess over its singleton floor $b_s$. For observed genotype $g$ on block $B$ let $e_{Bg}$ count additional connected occurrences. On a disjoint partition the incidence proof gives

$$
\sum_{s\in B}y_s-\sum_g e_{Bg}\ge d_B,\qquad
d_B=L_B-\sum_{s\in B} b_s,
$$

where $L_B$ must be an unconditional projected floor. Write checked site inequalities as $Ay\ge b'$ and incidence inequalities as $Me\ge n$. Seek nonnegative rational masses $\lambda,\mu,\nu$ satisfying

$$
(A^\top\lambda)_s+\nu_B\le1\quad(s\in B),\qquad
(M^\top\mu)_{Bg}\le\nu_B.
$$

Multiply the three sets of inequalities by $\lambda,\mu,\nu$ respectively and sum. Each site's coefficient is at most one, and each occurrence coefficient at most zero. Nonnegativity proves the floor

$$
\left\lceil \sum_s b_s+\lambda^\top b'+\mu^\top n+\nu^\top d\right\rceil .
$$

Check this proposal first against exhaustive tiny trees, the pure site and pure incidence limits, and the conditional-floor counterexample in the incidence report. Add legacy clauses only after deriving their exact capacity consumption. Maintain the best separate proof if the combined solve loses.

At a fixed integer target $T$, subtract the unrounded expression from $T$. A negative remainder excludes that target and below. Otherwise, any unused site capacity or unused occurrence capacity larger than this remainder forces its associated excess to zero, since excesses are integral. Test these implications in [repricing](../../src/topology_certify_reprice.cpp) and one-spend search. Recompute them for each higher target. This combination and its effects on discovery remain unmeasured.

**Exit.** Recover planned native d1/d3/d7 floors 10,965, 7,778 and 4,207 separately from the incidence goals d1/d3/d4 at 10,988, 7,826 and 10,607. Preserve d5 and d9 exactness. Compare automatic runs at matched limits and check that double-spending any site, occurrence or residual capacity is rejected.

### C4. Delay minimization across exhaustive alternatives

For an all-topology cutoff, build a complete cover of cases. Each branch retains the original-cost vector, required and forbidden cuts, permitted repeated occurrences and its own premise IDs. Apply all valid inequalities to the **same** vector inside each branch, then minimize over branches. This transfers the idea of O5 without importing a Source restriction. If a branch is unfinished, include a valid fallback for it. To exclude $T$ every branch must exclude every score it covers through $T$. Raise the integer lower endpoint to $T+1$ only then.

* Between [occurrence generation](../../src/topology_certify_near_floor.cpp) and [symbolic search](../../src/topology_certify_near_floor_symbolic.cpp), enumerate exceptional vertices and admissible sides for a required cut. Intersect permitted edge masks for two cuts before testing graphic rank. Reuse connectivity by mask, preserving family-specific evidence. For survivors try site-colored edge ranks, connected-side marker prices and common placements for repeated names. Pass survivors to the current checker. [Common-basis proof](cut-basis.md)
* For a marker paid exactly once, price both forced sides and retain the conditional inequality across overlapping triples. Verify the [five-bit example](spectral-probe.md) at nine versus eight. Try connected cells of proved required cuts as a virtual partition inside that cutoff. Derive and verify these premises independently from the observations. Keep the real occurrence floors unconditional.
* Use the [prior hard cases](bound-history.md) as a progression. Recover all 315 d10 score-13 family and scope exclusions while preserving the wide 47-edge survivor. Reproduce exclusion through 603 and rederive every premise before attacking 604. On d2 target the remaining three points with repeated-label and bridge tests. On d6 examine the 30 surviving one-spend owners at 839. On d8 choose affordable forced splits that shrink high arity. Test consensus restrictions on d1 only as conditional diagnostics unless their omission is proved impossible.

### C5. Attempt expensive algebra only where it removes a cap

* Build the [residual syndrome DP](residue.md) from verified integer rows, slacks and exact nonnegative remaining prices. Quotient out free columns, separate components and skip zero targets. Compare small primes by maximum on the same ledger. A modular zero alone proves no absence. Reproduce the d3 parity case, positive-cost synthetic cases and all historical zero-gain controls.
* For a consistent affine system over $\mathbb F_p$, evaluate $b=r(L)+r(R)-r(M)$ at every cut. Compare orders by peak $b$ then estimated transitions. Try [spectral orders](papers.md), direct sparse orders and branching at the peak. The count $p^b$ applies to the unrestricted affine interface. Measure actual states for a constrained chart. Charge ordering and reject a partial DP as evidence.
* If connectivity still dominates, test [exterior-product representatives](papers.md#compress-connector-forests-with-exterior-products) on difficult occurrence graphs. Bucket by identical remaining obligations, partial size and allowed suffixes. Keep cheapest independent representatives only for a numerical completion objective. Cross-check all tiny forests and wide survivors against direct enumeration and the existing decomposition. Skip compression when buckets are already small or the proof needs every physical witness.

## I. Integration, scale and release decisions

### Integrate without coupling correctness to research code

**Phase C update.** [The native controller and paired trials](NATIVE-C.md) exercise both directions of feedback under a shared deadline. Keep this option experimental. On d4, proof quality depends on the distribution of changes and the work budget. Test the choice between deepening one attempt and pricing another at equal total cost. On Startmat, distinct trees can have identical site costs, so keep topology diversity for donor exchange even when it supplies no new proof order.

Keep `optimize`, `topology_certify` and `topology_verify` independently usable. First integrate them in a benchmark driver. Give the certifier the original observation basis and the best checked literal or verified Source. Attach a new witness only after an exact basis check. Preserve the receipt and its pinned inputs when the optimizer changes generations. Combine independently verified intervals on the same basis by maximum lower and minimum upper. Recheck receipt dependencies when changing input objects. If the endpoints meet, verify in a fresh process before reporting global optimality.

Try a shared run budget only after measuring each track alone. Start with fixed splits, then test routing short work slices using recent verified gap reduction per second, remaining frontier width and estimated replay cost. Reserve time for independent proof replay and witness publication. Avoid oversubscribing cores or promising progress from a stale worker. A producer can supply the next candidate even when its own proof attempt caps. A verified proof can rule out further score gain without requiring an optimizer plateau.

* The [native entry point](../../src/larch3_plateau.cpp) currently starts from a TREE. The [DAG research host](../../tools/larch3_shared/adaptive.py) and [host plateau loop](../../tools/larch3_shared/plateau_enrich.py) have separate dispatch. Test them independently. Use explicit producer tags and bind Source-dependent caches to generation. Keep the four existing paid levels compatible and version changes to the declared menu. Prototype new schedules behind opt-in policy selection.
* Put numerical C++ kernels in `ogi_phylo` and command, receipt and replay integration in `ogi_larch3` through [CMake](../../CMakeLists.txt). Preserve the public build without research scripts, numerical packages or the sibling archive. Test CLI and REPL parity, installed build, old receipt replay and unsupported versions. Keep proposal search outside the verifier.
* Parallelize independent scopes and proof components in a bounded queue. Cap aggregate scratch and in-flight outputs before dispatch. Let a single owner commit results after validating generation and dependencies. Test workers 1, 4 and the available allocation, random completion orders, cancellation during merge, exhausted memory and publication failure. Compare exact answers across workers on identical finite work. Timed searches can choose different paths.

### Evidence for each decision

| Test | Baseline and budget | Evidence to retain |
|---|---|---|
| Tiny exhaustive | Every legal parse and all named trees on tractable examples | Independent objective, ties, proof admissibility, every invalidated constraint |
| Calibration | [Core replay](replay.sh), [continuation commands](continuation.md#reproduction), [overlap audit](repair_aliases.py) and the historical data pins | Exact equality of scores, coverage, active originals, work and known failure cases |
| Search comparison | Current native, direct compiler, signed and new policy on the same starts. Include raw, assisted and late runs separately. Reproduce the four-core 480 s wall, 360 s search, 4 GiB Startmat comparison where applicable. | At fixed timestamps record checked private, admitted and recombined TOTAL, publication lag, unwritten results, incumbent trajectory, exclusive gains and missed opportunities |
| Certification comparison | [Native one-worker profiles](bound-history.md). Usually 12B work, 1 GiB, 40 s on d-series. d1 uses 24B, 1 GiB, 80 s. d8 uses 12B, 4 GiB, 40 s. Startmat uses 120B, 4 GiB, 120 s. Independently meter replay. | First lower, last sealed lower, gap to checked upper, cutoff, proof bytes, generation and verification time, peak live bytes and stop reason. Label supplied-plan and automatic runs separately. |
| Scale and interruptions | d1–d10, early through late Startmat, 20C where supported, generated wide, deep, sparse and dense cases. Vary tips, active sites, branching and width independently. | Actual versus predicted resource use, fallback frequency, peak frontier, touched coordinates, work lost on cancellation and strongest recoverable result |

Use paired starts and isolated, interleaved timing. Compare equal candidate counts for diagnosis, equal charged work for algorithmic differences and equal wall time for deployment. Start with three common seeds per search stratum for triage. Expand uncertain comparisons on fresh owners. Report paired gains, losses and ties, median and tail time, and uncertainty at the owner level. Several seeds or thousands of overlapping triples on one owner are not independent datasets.

**Acceptance rules.** A wrong exclusion, observation mismatch, invalid upper, replay disagreement, missing stop or loss of old language is a correctness failure. Fix that before assessing speed. For a default change, seek a reproducible gain in verified endpoints at equal resources or less time or memory at equal results. Record regressions by regime. If results are mixed, retain a measured dispatch rule or keep the feature experimental. Do not trade a worse primary outcome for better AUC, more nominations or fewer uncharged operations.

Start native tests with [plateau producers](../../tests/larch3_plateau/producers.cpp), [CLI](../../tests/larch3_plateau/cli.py), [incremental repair](../../tests/incremental_chart_repair), [grammar union](../../tests/grammar_union), [ranker](../../tests/grammar_spectral/test_rank.py) and [topology certification](../../tests/topology_certify). Extend [verifier tests](../../tests/topology_certify/verify.cpp) for work, memory, deadline and cancellation, malformed v4 and a future unsupported version. Add tiny fixtures to normal tests and keep large runs in the research harness. The following are starting checks with a configured test build and, for the last command, access to the trusted archive. Check the discovered test list because optional targets depend on the build profile.

```sh
ctest --test-dir build -N
ctest --test-dir build --output-on-failure -R 'TopologyCertify|Plateau|IncrementalChart|IncrementalCheckpoint'
python3 -B docs/atg/lift_controls.py
python3 -B docs/atg/edge-screen.py --small
python3 -B docs/atg/spectral_probe.py --synthetic
bash docs/atg/replay.sh
```

Run the [multi-representation probes](continuation.md#reproduction) separately. The core script uses the pinned archived binary. Repeat native qualification with the candidate build and its own receipts before comparing performance.

## How to change the plan as evidence arrives

Keep the correctness rules stable. Treat algorithms, order, thresholds and budgets above as starting proposals. After each paired experiment, record what actually limited progress and choose the smallest next test that can change the decision.

| Observation | Next experiment |
|---|---|
| Better quotes, same admitted score | Locate the delay in handoff or repair. Replay identical offers with a different settlement reserve. |
| Most new layouts duplicate smaller changes | Canonicalize by the affected named region. Redirect effort toward new attachments or paired transfers. |
| A stronger lower costs more than exact scoring | Route that width directly to an exact chart. Keep the lower for wider cases only. |
| A bound improves offline but misses its live allowance | Break discovery into sealable components. Compare the next projection, a cheaper witness or a shorter proof. |
| New counterexample, unmodeled interaction or useful invariant | Preserve a minimal fixture, specify its scope, derive a direct control and test it against an untouched owner. Add a work item if the advantage survives. |

For a new idea, append a small experiment entry to the relevant workstream. Record the motivating failure, scope, dependency, cheapest competing method, implementation hook, budget, predicted outcome, disconfirming outcome, replay location and decision. An exploratory side experiment can start before its neighboring milestones finish. Give it a finite allowance, keep the strongest existing fallback, and mark any inspected holdout as development data. If a method replaces another, retain the old control and explain what changed. This lets a simpler discovery remove planned work as readily as a promising result adds it.
