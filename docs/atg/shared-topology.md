# G4. How an evolving grammar can help prove a global minimum

**Implementation update.** [Native G4 and replay](NATIVE-G4.md) implement the three-anchor panel and exact whole-language coverage for small grammars. The residual scaffold and unspent-capacity extensions below remain research directions.

[Delivery plan](GRAMMAR-JOINT-PLAN.md) · [D3 spectral proof work](spectral-discovery.md#d3-spectral-work-on-universal-proofs) · [Existing unrestricted proofs](NATIVE-AB.md) · [Small checks](grammar_plan_oracles.py)

Use the cheapest route that changes a decision. **First let the grammar nominate questions for the existing checker.** Next make several proof blocks agree on a small named topology. Attempt explicit coverage of the remaining topology language only where a required scaffold makes the residual choices small.

## 1. Scope and arithmetic

Fix the observations and reference. For this objective each named topology has a minimum cost with free internal states and one fixed UA edge. Subdividing a multifurcation into binary joins can copy its state at zero additional cost. Thus it suffices to exclude every rooted binary tree through an integer cutoff $K$ to prove $\mathrm{OPT}\ge K+1$. Apply that reduction **before** splitting the universal problem into branches. A binary refinement can introduce a clade absent in a fixed multifurcation.

Let $P_g$ be the set of named binary topologies admitted by exact physical derivations of the committed grammar. Denote the binary universe by $\mathcal T$. On a common basis, if independent replay establishes lower bounds $l_g$ on $P_g$ and $l_o$ on a cover of $\mathcal T\setminus P_g$, then

$$
L'=\max\{L_{\rm prior},\min(l_g,l_o)\}
$$

is an unrestricted lower bound. Overlap between the two covered sets is safe for minimization. A missing branch invalidates the claim. A full grammar minimum over additional nonbinary trees is a safe lower for $P_g$ when independently recomputed. A **single attainable tree** gives an upper for its own language and for the global problem. It cannot certify a minimum of the language.

More generally, condition on verified required and forbidden named clades $R,F$ at cutoff $K$. Verify every discarded branch above $K$. A lower restricted to the survivors can raise the whole endpoint at most to $K+1$ unless stronger evidence covers discarded branches. Start with $K=L_{\rm prior}$ to exclude the next score. For a strict-improvement decision one can also test $K=U-1$ when $U>0$. Rebuild cutoff-dependent premises when increasing the target. An unfinished branch keeps its inherited verified lower. If it has none, use the universal singleton floor. No receipt may use timeout as evidence of emptiness.

## 2. First working loop with existing proof machinery

Orient a clade away from the UA. Only nontrivial carriers with $2\le |C|<n$ need a split request. A single named tip always has its pendant edge. A carrier containing all tips can use the UA edge. Generate candidates from newly enabled transitions, tied best parses, donor-only clades, displaced one-change supports and low-cost proof survivors. Use one canonical bitset on the proof's exact sorted names. A grammar-specific slot number cannot identify a universal event.

1. Add an advisory list to [`offer_certification_source_cuts` and `prepare_cutoff_request`](../../src/larch3_topology_certify_combined.cpp). Preserve automatic cuts as a control. The current sweep skips above 262,144 node-mask words and limits the candidate list to 512. On large grammars collect just the touched covers, deduplicate by exact equality and bound both copied words and work. A private [`cutoff_split` plan](../../src/topology_certify_plan.cpp) can prototype the order. The public path can supply the same candidates in memory.
2. Estimate both sides cheaply. For a fully observed binary site, one change is possible exactly when its nonreference carrier set is a clade. Omitting that clade costs at least one extra. Requiring a crossing clade also costs at least one extra. Count each affected original once above the singleton floor. These estimates can order queries. Combining them with unrelated overlapping lower bounds requires joint capacity checks.
3. Reprice both arms on all named observations with [`prove_topology_reprice`](../../src/topology_certify_reprice.cpp) at the same target and parent scope. If omission costs more than $K$, require the clade. If presence costs more, forbid it. If both do, close that branch. If neither does, retain the alternatives and ask the grammar for constructions. A low branch floor does not imply attainment. The proof can also ask for avoidance, alternate attachment or a representative with a specific induced shape.
4. Use the existing [cutoff loop](../../src/larch3_topology_certify.cpp), [continuations](../../src/topology_certify_continuation.cpp) and [refinement chart](../../src/topology_certify_refinement.hpp) where applicable. When a compatible cut groups $t$ out of $d$ whole children of an unresolved vertex, the two resulting arities are $t$ and $d-t+1$. Prioritize plausible forced cuts that bring both sides under the current chart limit of 16. Compare direct crossing count, estimated reduction in refinement count per unit work and D3 proposals.
5. Keep existing receipt formats when the existing verifier already checks the consumed argument. **Replay the numerical premises of any newly consumed scope.** The [cutoff verifier](../../src/topology_certify_verify_cutoff.cpp) can check only the shape of the last unused open attempt. Even a verified receipt can contain such rows. Rebuild them with `replay_topology_reprice` and the full dependency chain before using them as proof premises.

A first success means one complete round moving in both directions. Count how many new masks survive deduplication, how many become forced, which admissions they cause and whether replay costs less than ordinary discovery. On d10 regenerate all premises at 604. The [315 exclusions at 603](cut-basis-native.md) are regression cases only. Include d6's one-spend cases and the d4 controlled witness comparison in [phase C](NATIVE-C.md#what-d4-teaches-about-proof-budgets).

## 3. Share an induced shape across disjoint blocks

This is a finite application of the [ATG shared-index perspective](papers.md). A grammar action can be absent from an optimal tree. A named three-tip restriction exists on **every** binary tree. The three rooted shapes $ab|c$, $ac|b$, $bc|a$ are an exhaustive interface between discovery and universal proof. A rooted triple allows other tips below the distinguishing split. Requiring the exact two-tip clade would exclude valid trees.

Choose a small anchor set $A$ of named tips. Let $\sigma=T|_A$ be the common induced shape after suppressing unary paths, retaining the attachment to the fixed reference. For disjoint original blocks $B$ certify

$$
f_B(\sigma)\le\min_{T:T|_A=\sigma} c_B(T).
$$

For unselected sites use disjoint unconditional floors $b_s$. Then

$$
\sum_{s\ \mathrm{unselected}} b_s+\min_\sigma\sum_B f_B(\sigma)
\ \le\ \mathrm{OPT}.
$$

Every real tree pays each block at its own **same** $\sigma$. Minimizing blocks independently loses this fact. The new expression dominates the independent minima of these tables, with strict gain when the minimizing sets do not intersect. Take the maximum with the best existing universal proof. If there are multiple panels, share a common allocation or combine whole lower bounds by maximum. Never add overlapping panel gains.

**Build the first table with three anchors.** For a block, retain the anchors individually and at least one representative per observed projected genotype when affordable. Keep distinct anchor names even when their genotypes coincide. A smaller representative subset is also valid with a potentially weaker price. Restrict any actual tree to these names and the reference. Suppressing paths cannot raise unit parsimony cost. Enumerate all permitted rooted binary shapes on this subset, or use exact subset DP with the induced anchor restriction. Use all four ancestral states, match concrete leaf states, charge the fixed reference once and compare with independent enumeration. For $ab|c$, forbid any descendant subset intersecting the anchors in exactly $ac$ or $bc$. This is exhaustive on binary trees. If capped, publish the unconditional block floor for the whole missing cell. Never use a partial minimum as a lower. Use the maximum of the proved cell and unconditional block floor.

**Scale only on evidence of value.** Try four anchors (15 shapes) after three. Select anchors whose forced shapes disagree across blocks or across near-optimal coherent parses. Rank a panel by the increase from delaying minimization divided by pricing and replay work. Compare against counting the merged block directly, projected Steiner, existing weighted conflicts and a random matched panel. For several overlapping triples one can relax consistency by admitting extra combinations. Discarding a combination requires a check. On small separators keep the exact intersection of allowed shapes and reuse tables only for identical pinned projections and boundary semantics.

**Feed the result back.** Find the cheapest shape among universal branches and the cheapest parse with that shape in $G_g$. If it is absent or expensive, request a compatible reassociation with its exterior and compensating changes. If a valid construction beats a quoted cell floor, stop and investigate that proof. A discrepancy between an expensive grammar realization and a cheap lower bound alone is expected.

## 4. Cover the residual language when the scaffold is narrow

First compare with [ordinary universal refinement](../../src/topology_certify_refinement.cpp). Adding a grammar recognition state can be slower than solving the entire remaining problem directly. Pay for it only where whole regions can be discharged cheaply or a reusable exclusion justifies it.

**Start with a sufficient coverage test.** At every allowed split of a required region, find a genuine Source parent that is eligible under the caller's slot or UA alternatives, with exactly two child groups matching the split. Require each to cover every permitted refinement on its side. Carry this inductive coverage up to the UA before using a separately replayed whole-grammar lower. A local region can be discharged alone only with its exterior also covered and priced. A failed covering proof leaves work. If one genuine parent offers languages $L_p,R_p$ for the split, any tree missed by the grammar must fail on the left or the right for that parent. Cover the residual by

$$
(\mathrm{Any}_L\setminus L_p)\times\mathrm{Any}_R
\quad\cup\quad
\mathrm{Any}_L\times(\mathrm{Any}_R\setminus R_p).
$$

Recurse on smaller covers with their actual inherited obligations. With multiple possible parents this can include extra trees. With no matching parent take the whole product. Keep all feasible splits, include every remaining named arrangement permitted by the scaffold and minimize over this union. Rejecting a tree requires a complete lower argument.

**Exact fallback for tiny scopes.** For each concrete binary subtree $T$, compute the set $S(T)$ of physical Source roots that can derive it. Initialize by exact leaf identity. At a join include a parent only if its two distinct child groups permit the two child roots together, testing both orientations. At the top require a genuine UA alternative. Support internal unary closure explicitly or refuse that grammar. A stored multifurcation cannot stand for every refinement. The [star fixture](grammar_plan_oracles.py) costs two while one binary resolution costs one.

Join the [refinement DP](../../src/topology_certify_refinement.cpp) with this recognizer. Key rows by named subset, remaining obligations, full response masks and $S(T)$. Keep a minimum baseline and a realizing trace for each identical key. At the root, nonaccepting rows cover the missing trees. **Never union root sets of distinct topologies just because their numerical profiles agree.** That can remove an unseen tree. An exact complement test may cap exponentially. Preserve an inherited bound or fall back to complete universal work. An unresolved low-cost row can propose the first missing production, even if its projected price cannot be attained globally.

**Incremental reuse has opposite directions.** Under checked inclusion $P_g\subseteq P_{g+1}$, the outside set shrinks. An old outside lower remains valid for the smaller set in the same scope. The old inside lower can fail on the new grammar. Repair the inside, including every touched ancestor and new match of a formerly empty root set. A changed scope, restart without inclusion or unverified compaction invalidates this reuse. Frozen all-topology endpoints survive on identical observations through their original receipt packages.

## 5. Optional extension using unspent proof capacity

The [version 5 packing](hybrid.md) already accounts for both original excesses and extra connected occurrences of projected genotypes. With integer scaling $D$, verified numerator $N$, nonnegative variables $z$, row slacks $s$ and checked prices $p,q$, it gives

$$
D\,\mathrm{TOTAL}\ \ge\ N + p^\top z + q^\top s .
$$

Read [`hybrid_packing`](../../src/topology_certify_hybrid_math.hpp) after complete replay. Group a few **distinct priced terms** from the right side. A group can use the same sites as another if the underlying budget terms are disjoint. A bundle minimum contributes only its nonnegative part. Retain the remaining terms at zero or recompute any residual DP with already spent prices zeroed. Round once after aggregation. First implement this as a separately checked experiment.

For a concrete labeled tree rooted at the reference, original excess is the sum of edge changes minus its singleton floor. For an observed genotype $h$ on block $B$, the extra component count is

$$
e_{Bh}=[\mathrm{UA}_B=h]-1+
\sum_{u\to v}[v_B=h,\ u_B\ne h].
$$

Each priced term therefore has a constant and a directed cost per edge. Start with original and occurrence variables. Extend to slacks only after exact reconstruction shows every directed edge cost is nonnegative. For example, the block bridge subtracts at most one observed entry from the Hamming change count on a changing edge. Check the actual scaled coefficient vector including signs. Unsupported terms remain unspent.

A bundle must retain all coordinates used by its terms, including complete genotypes in occurrence variables. Projecting a genotype `00` to its first coordinate could count entries into `01` incorrectly. Reduce the number of terminal names with the original constants fixed, or skip the bundle if its support is too large. For three to five sites, start with all $4^k$ states and a small set of terminal names. Minimize over connecting trees with a terminal subset DP at each possible state, combining disjoint terminal masks then closing under shortest directed paths. Keep UA as the fixed starting state. Include hidden states, zero-cost paths and duplicate anchors. General edge costs need not separate by coordinate. For a conditional version retain actual rooted shapes through joins, including named zero-length branches. Add constants back before taking the nonnegative part. Validate against small labeled trees and plain merged projections. Only pursue a new receipt if the method improves a rounded endpoint or replay cost over the existing hybrid and residue controls.

## Receipt and rejection contract

Prototype new arguments with two independent implementations. Introduce a versioned proof section before native acceptance. Record basis and target, input digests, parent scope, anchors and exhaustive branch order, charged coordinates or exact capacity IDs, projection representatives, complete derivations of supporting floors, fallback bounds, and the final minimum and rounding. A complement argument also needs the actual frozen grammar and a replayable inclusion or membership calculation. Recompute all universal facts without a live optimizer, learned features or trusted cache. Exclude unknown versions and preserve v1–5 replay.

Test removing one feasible branch, replacing a rooted triple by a cherry, accepting an unrelated slot, merging compatible-looking states, reusing an old cut at a higher target, counting an original or slack twice, stale or mismatched identities, overflow, interrupted writes and a one-unit-short verifier. A partial attempt may leave an older endpoint intact. It cannot enter the combined proof as a completed exclusion.
