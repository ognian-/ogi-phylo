# Which grammar choices have to agree?

*Research continuation, 14 December 2026 · Larch3 revision `2b7cf56` · [Implementation plan](IMPLEMENTATION-PLAN.md) · [Earlier ATG study and historical index](README.md)*

**Keep the hypothesis that spectral work should discover new constructions. Change the unit of discovery to a replacement, what it displaces, and a way to restore that value in context.** The most promising question for a model is which second decision can make an otherwise damaging first edit pay. A triple of sites that would prefer the same production can be a useful clue, but satisfying all three is a poor objective on the historical menus.

| Question | What the new experiments establish | Implication |
|---|---|---|
| Can pairwise similarity erase a real conflict? | [Yes, even for four-state parsimony](lift-controls.md). A stronger example also preserves both column degrees and the lifted singleton Gram. | Keep the actual pair, alternative and backtrace. |
| Will filling a missing triple improve a tree? | [None of 9,796 one-change triple requests](explicit-lift.md) can strictly improve the pinned tree if all three are fulfilled, even with arbitrary completion on those atoms. | Estimate displaced costs and allow a sacrifice. |
| Does quantitative coherence matter? | [165 of 2,420 triple instances](implicit-lift.md) cost more than all exact pair inequalities imply. Zero had three exact zero-gap pairs and positive triple gap. | Predict the size and location of extra cost. |
| Is the SVD already justified? | A centered interaction sometimes helped break ties. At $t=1/2$ its rank-two and direct forms gave identical aggregate captures at three quotas. | Start with direct contractions and strong arithmetic controls. |
| Can a different generator actually win? | [Two new layouts](repairs.md) beat their old finite menus after independent raw-tree rescoring. [Smaller overlapping regions](repairs.md#control-across-overlapping-apertures) let the existing pair generator match both score gains. | Compare across all search regions. Test the harder carrier 15,265. |
| What do physical labels add? | [The 59,420 union](label-audit.md) admits a fully locally supported optimum. Such an optimum requires at least two switches between supporting input languages, and two suffice. | Model transitions between contexts. Test paired transfers. |

These are retrospective numerical experiments and finite arguments. None improves the current best whole tree or the unrestricted lower endpoints in the [earlier study](README.md). No extended native optimizer has been benchmarked.

## 1. Preserve the shared index until the question has been answered

[OpenAI's shared-index construction](https://github.com/openai/math/blob/0a7d702ba75db81ba09de7600adeefcd637588c1/preprints/Arithmetic-tensor-geometry-December-11-2026/build/main.tex#L125-L216) motivates specifying exactly what must be common across the factors. The operational definition here is a **single legal physical derivation** $D$. Internal assignments can differ by site. Several physical parses may induce the same named topology. Their present parsimony cost can agree while their future extension rights differ. The ATG asymptotic spectrum and a singular decomposition of an empirical matrix have different definitions. The finite arguments below stand independently of any asymptotic result. [Paper analysis and transfer conditions](papers.md)

For a fixed grammar, let $c_i(D)$ include the fixed unary ancestor (UA) edge with states reoptimized. Let $m_i=\min_D c_i(D)$ and $e_i=c_i-m_i$. Use the actual original multiplicity $w_i$ exactly once. A useful reference object is the formal polynomial

$$
Z_S(t,z)=\sum_{D}t^{\sum_{i\in S}w_i e_i(D)}
                 \prod_{a\in D}z_a.
$$

The lowest exponent is the coherent excess $\Delta(S)$. The corresponding monomials identify which physical actions coexist at that price. Count each parse once, with its minimized site scores. Counting minimizing ancestral assignments instead would reward labeling ambiguity. For numeric optimization retain only necessary cost and mask frontiers. For neutral constructions retain a packed forest of physical ties or a bounded sample with known coverage. Compute the cheapest cost with a right required and with it forbidden. This exposes necessity, optionality and near-optimal substitutes without treating all high-frequency rights as valuable.

For a **single exhaustive role** $g$, let $a$ be a child alternative or the event that the parent is bypassed. Set $\delta_{ia}=\min_{D:a_g(D)=a}e_i(D)$. Omit impossible events. Then the lowest exponent in the proposed positive contraction is

$$
\operatorname{ord}_{t=0}\sum_{a\in g}\prod_{i\in S}F_{ia}(t)^{w_i}
=\min_{a\in g}\sum_{i\in S}w_i\delta_{ia}
\ \le\ \Delta(S).
$$

The inequality follows by evaluating the chosen action of any one derivation. Equality holds if the action fixes the whole body and coherent exterior, or if minimizing completions coincide at a winning action. For a partial role each site can use a different best completion. A common bypass can hide the entire disagreement. Keep separate roles separate. Pooling columns over unrelated roles gives greater influence to frequently represented decisions and permits agreement on irrelevant choices.

**The first information loss can precede the Gram matrix.** In the [two-switch control](lift-controls.md) two independent slots select $x,y\in\{0,1\}$. Actual unit-cost characters have scores $3+[x\ne y]$ and $3+[x=y]$. Every single-slot conditional excess is zero. Every moment of that matrix misses the gap between 6 and 7. Lifting the structural index to $(x,y)$ finds it immediately. This is the reason to try an incoming edge plus an outgoing tuple, a pair of separated switches, or two choices linked by an exact boundary response. A larger pattern tensor alone cannot recover discarded information.

## 2. What to keep from the proposed spectral operator

The proposed A/B construction is stronger than its zero-temperature version. It is realizable with six leaves. At every $t$, each Gram has diagonal $2+2t^2$ and off-diagonal $(1+t)^2$. The triple contractions are $3t+t^3$ and $1+3t^2$, separated by $(1-t)^3$. A simple production-degree test also distinguishes these two menus. A [matched-degree construction](lift-controls.md) preserves even $M^\top M$ for $M=HF^\top$ while the triple differs. A parity construction agrees through all third moments and differs at order four. Retain the full result on these small tests as an oracle before comparing compressions.

There is an exact shortcut when a role has few choices. With $i<j$, $K=F^\top F$, $Q=F\circ F$ and $\circ$ denoting entrywise multiplication,

$$
H^\top H=\tfrac12(K\circ K-Q^\top Q),\qquad
M^\top M=F(H^\top H)F^\top .
$$

Expand the square and remove its diagonal terms to obtain the first identity. For ordered pairs with repeats, use $K\circ K$. Keep all singleton columns, including repeats with the pair, until extracting distinct triples. Masking them earlier changes the formula. This permits a small production-side eigensolve or matrix-vector products without storing $H$. For one vector $v$, recover individual pair loadings from $F\operatorname{diag}(F^\top v)F^\top$ on demand. The singleton subspace lies in the column span of $F$, and $\operatorname{rank} M\le\operatorname{rank} F$. The new information lies in **which pair couples to which choice**. A list of singular values or singleton vectors alone can lose it.

For $t>0$ the reachable matrix is dense. At zero, 74,706 of 152,773 finite-menu entries were still positive. Prefer bitset intersections for exact support and direct integer excesses for costs. Scan low-arity roles exactly. For wider roles test a streaming low-rank implementation with production identities retained. Log both uniform weighting over distinct physical actions and weighting after quotienting numerically identical columns. Replicating a donor must not create spurious evidence for a new topology.

### Reconcile the archive

* The [coherence project](../../../ogi-phylo-results/hierarchical-spectral-3h/coherence/REPORT.md) already had a 3-to-4 toy, [physical min-marginals and targeted absence](../../../ogi-phylo-results/hierarchical-spectral-3h/coherence/marginals.py), typed separators and conditional factorization. On late d4 the four-site sequence 325, 330, 333 uses best **disjoint** pairs in the middle. The corresponding whole-Source lower went from 13,977 to 13,985. A prior local pair gain of three lost seven elsewhere.
* In [pattern transfer](../../../ogi-phylo-results/startmat-budget-and-pattern-transfer/REPORT.md) protection AUC rose from 0.611 to 0.908 on mixed-label scopes of the nine-scope main test. Top-16 protection rose from 25 to 54 per 144 purchases. Training cost 23,782,901 units outside that comparison. Both policies and all 16 shuffles bought the same first winner. The 12 separately nominated layouts all lost. Transfer is plausible for deciding which displaced demands need attention. There is no observed advantage for strict discovery there.
* The [existing ranker](../GRAMMAR-SPECTRAL-SEARCH.md) smooths measured signed contacts via a normalized incidence operator. It does not compute this pattern Gram. The counterexample gives a mechanism to test but cannot explain the [historical losses](../../../ogi-phylo-results/hierarchical-spectral-3h/RESULTS.md) by itself. The archive also contains ties caused by identical purchases, solved menus, aliasing and preparation costs. [Controls across previous spectral studies](spectral-history.md)

## 3. Turn the signal into decisions

### First use a direct numerical bound

Compute all bypass costs in one outside sweep by finding the first selected edge that loses access to a reachable parent. For each derivation retain its vector $x_i=\max_{a\in D}\delta_{ia}$ of unavoidable excesses. Take componentwise maxima at joins, union at choices and keep Pareto minima. This enforces compatible decisions without paying repeatedly for a site. Then enforce all available pair inequalities **on each vector before minimizing over vectors**. The [proof and replay](implicit-lift.md) recover 155 of 189 extra diagnostic units beyond exact pairs across overlapping triples. One strongest role recovers 90. These units are reused across triples and cannot be summed into a tree bound.

For the four late d4 sites, one role gives 331 and the compatible maxima give 332 against exact 333. The exact numerical cost-and-mask DP also answered every subset of each twelve-site panel with root width at most 136. Check actual widths before allocating a large tensor. Use the existing conditional product engine or stop with the last proved lower bound if a frontier becomes too large.

### Then ask which new choices could release the disagreement

A first production experiment should have a concrete decoder. A singular direction by itself cannot produce a missing named clade or a legal attachment.

1. **Find a demand.** Select an expensive original with a cheap achievable split, or a costly joint role with a feasible alternative in another context. Use the same old masks and paid probes in each arm. Include unmeasured roles under a fixed exploration allowance.
2. **Identify the loss.** Force the proposed clade, list crossing old rights and find the rows losing their last cheap witness. For each such row store the cheapest legal replacement clades, their signed margins and compatible exteriors. Use the [tested repair constructor](repairs.md) as the common starting point.
3. **Propose the complement.** Build a sparse candidate table indexed by a first edit $u$, a second edit or exterior $v$, and original $i$. For priced pairs define $R_{iuv}=c_i(u)+c_i(v)-c_i(uv)-c_i(0)$ under the same coherent context. Positive values measure recovery beyond additivity. A second table records feasible replacement clades and donor transitions. Keep infeasible, unmeasured and measured-zero entries distinct. Rank an unpaid pair by predicted **signed whole gain** $\sum_i w_i[c_i(0)-c_i(u)+c_i(0)-c_i(v)+\widehat R_{iuv}]$ and expected quote cost. For mutually dependent edits without a legal singleton use a separate joint quote.
4. **Decode and test.** Use paired pattern loadings to join compatible replacement intervals or propose two donor switches across shared edges. Keep only legal named covers and genuinely added grammar rights for the expansion experiment. Check the independent refinement floor, construct a legal completion, repair the coherent chart, recover a physical witness, reassign states and verify all originals including UA. Compare $u$, $v$ and their union on the same initial Source. Only call a combination essential if the best available single additions cannot achieve its result.

This design gives a low-rank model a specific prediction target **outside the old menu**. Fit the signed, degree, role availability, singleton cost, multiplicity and price-of-protection baseline on past owners. Cross-fit residuals on whole held scopes. Factor the residual pair table or use the proposed lift to retrieve neighbors for those residuals. Compare with direct counting, centered third moments and nearest neighbors on the same features. Test raw and residual variants. Removing degree in advance can erase the entire example A/B signal. Use uniform randomized probes with recorded selection probabilities so a ranker is not trained solely on what a previous ranker liked.

### Use stored genomes as measurements

Merged edge counts lose joint donor history. [Rebuilding 98 inputs](label-audit.md) shows that 3,271 of 4,138 locally unobserved incoming-plus-outgoing combinations reuse an observed outgoing tuple in a different incoming context. Every one of these combinations is already legal in its merged Source. Enumerating them again cannot improve a completed exact chart. Record the incoming edge, complete outgoing choice and generation **before** interning a donor. Distinguish witnessed tuples from legal-only tuples and unknown history. Join using checked partition and genome identity. Keep original IDs through pattern compression.

Use the extra cost of forcing the historical base relative to the minimum conditional cost at that node as a soft feature. Separate it from the frequency of observed transitions. Reoptimized internal labels remain free. The Hamming union permits 0 to 599 unsupported stars among optimal parses. Its two-switch result concerns a coloring by compatible input languages, with no inference about the historical donor sequence or number of tree moves. Use it as a positive control for a small DP carrying parent color and a switch budget. Try two new contacts at once on neighboring unsolved extensions. For neutral additions replay exactly the same future offers with and without the right, then remove each proposed complement in turn.

## 4. Two additional algorithms worth developing

### Make the shared choice a price, then use it to scout extensions

An alternative to materializing a frontier is dual decomposition with min-marginal averaging. This draws on [Rush et al. on parsing](https://people.csail.mit.edu/mcollins/papers/emnlp10-lp.pdf) and [Lange and Swoboda on decision diagrams](https://proceedings.mlr.press/v139/lange21a.html). The following application is a proposal.

Give each site a separate derivation and a price $\lambda_{iga}$ for choosing action $a$ at role $g$, with $\sum_i\lambda_{iga}=0$ for every role and action. Include bypass. Set

$$
\theta_i(D)=w_i c_i(D)+\sum_g\lambda_{ig,a_g(D)},\qquad
L=\sum_i\min_D\theta_i(D).
$$

On any common derivation the prices cancel, so $L$ bounds the optimum of the fixed language from below. At one role compute adjusted min-marginals $d_{ia}=\min_{D:a_g(D)=a}\theta_i(D)-\min_D\theta_i(D)$. For all feasible actions of this role update

$$
\lambda_{iga}\leftarrow\lambda_{iga}+\frac1{|S|}\sum_{j\in S}d_{ja}-d_{ia}.
$$

Here $S$ is the entire set of site copies participating in this price update and $i\in S$. The zero sum is preserved. Every participating site's new conditional minimum equals its old unconditional minimum plus the same mean gap for that action. **The bound rises by exactly $\min_a\sum_{i\in S}d_{ia}$.** Thus the proposed lowest exponent is a realizable dual improvement. Recompute affected prices after each role. Overlapping gains computed on stale prices cannot simply be added. Account for absence with a constant bypass charge and the selected action's difference on a visit. Use exact rational or checked scaled-integer zero sums for proofs.

At a stall, try pricing a pair of physical decisions jointly, including feasible bypass combinations, or merge the conflicting sites into a coherent block. The two-switch control must defeat the singleton update and be closed by the joint one. Compare against direct conditional cover and the exact frontier with time charged.

For a real grammar extension keep the same zero-sum prices on corresponding events and initialize new actions at zero. Check that the old derivations embed with unchanged prices. At those fixed prices newly available minima can only decrease $L$. A large drop can nominate a bundle. It may also reflect incompatible relaxed choices. A **fully recomputed valid** lower for the enlarged language at least as large as the incumbent excludes a strict win in that language, provided all original costs are included or safely bounded. A forecast, a partial quote or the old restricted bound cannot make this exclusion. A tie may still supply a future right.

### Carry disjunctions into unrestricted proofs

The [global lower-bound work](bound-history.md) needs a separate structural index. A Source omits topologies. **Never transfer a grammar-derived absence, label frequency, $B_1$, $J$ or dual value directly into an unrestricted certificate.**

Use a universal disjunction from the proof engine instead. For example, take all surviving connector families under the d10 cutoff with the [common-basis checks](cut-basis.md). For each family retain lower vectors on disjoint site blocks from its certified splits. Condition the [incidence inequalities](incidence.md) or the [integer residue system](residue.md) on that very same family before minimizing. If a family has alternative valid vectors, keep all nondominated lower possibilities. Prove that every putative tree below the tested cutoff lands in at least one branch with a covered vector. Reuse an unconditional inequality inside all branches, charge each original once within a branch, then take the minimum over branches. If only some branches finish, include a valid fallback bound for every unfinished one.

This is the unrestricted analogue of the 144-to-155 improvement. It remains untested there. Start with d10's surviving score-604 question, rebuilding all premises for that cutoff, and d6's remaining one-spend cases. Compare direct family enumeration, early minimization and delayed minimization on identical inputs. Use exact receipt replay with branch coverage, named labels, reference, capacities and checked arithmetic. Spectral order can propose cuts but cannot delete branches. For affine residue constraints select among proposed orders by actual syndrome cut rank, the [exact ATG special case](papers.md). Report improved verified cutoffs or cheaper complete replay separately from restricted grammar gains.

## 5. A prospective decision plan

| Stage | Implementation and controls | Gate for continuing |
|---|---|---|
| A. Freeze the interfaces | Log old owner, original map, role, incoming edge, complete child tuple, mask profile, paid cost, generation and physical rights. Use [union traces](../GRAMMAR-UNION.md) and [chart extension maps](../../include/larch3/dag_fitch_chart.hpp#L296). | Reproduce the four toy controls, the 74 menu grades, 168 conditional records, two raw-tree checks and the Hamming two-switch result. Unknown provenance stays unknown. |
| B. Establish a strong direct generator | Give signed prices the same replacement and restoration compiler. Include single-site old excess, directed transfer, compatible-pair counting, pair sum minus covered cost, and the [current spectral policy](../../tools/grammar_spectral_rank.py). | Recover the positive controls at 8,700, 4,121 and 15,265. Charge extra mask discovery at 9,398. Include complete flat menus and capped scopes. |
| C. Test the structural hypothesis | Compare one slot, incoming-plus-tuple, and paired contacts. Ablate label deviation, pre-merge co-occurrence and donor switching separately. Shuffle labels within partitions and contexts at matched frequency. | Require useful new physical proposals and verified whole-score gains on held owners. If the direct constructor matches, retain the cheaper version. |
| D. Isolate spectral value | Compare exact support, raw positive contraction, centered direct moments, truncated lift, and residual pair prediction at the same proposal and quote budgets. Freeze $t$, ranks and selection rules on training owners. | Keep an SVD only if it improves held decisions or reduces total cost at equal outcome. Include the time to prepare and update the model. |
| E. Test live use | Feed the surviving producer through the [adaptive host](../../tools/larch3_shared/adaptive.py#L439), [coherent chart](../../src/dag_fitch_chart.cpp#L1107) and [checked traceback](../../src/larch3_native_dag_chart.cpp#L51). Compare cold and incremental evaluation. | Require a benefit in verified admitted TOTAL by deadline or time to reach the same score. Preserve the final complete pass for plateau claims. |

**Primary discovery endpoint.** Freeze each arm's proposals before revealing quotes. Match the same starting owner, reference, seed, processor allocation and deadline. Compare the sets of new named topologies and of added physical rights separately, canonicalizing aliases. Count a strict exclusive discovery only when the lifted arm verifies a whole-score improvement whose topology the matched signed arm never nominated within budget. Report the reverse count, gains relative to the best signed result, and matched score trajectories. Cross-price the union after sealing to distinguish a generation miss from an evaluation miss. A cheaper route to the same score also deserves measurement.

**Avoid leakage and hidden costs.** Reserve future generations and whole owners, carrying aliased numerical tables and homologous apertures together. Treat every example in this report as calibration. Include early, intermediate and late Startmat, d1/d4, smaller d-series controls and 20C where applicable. Use repeated paired seeds and report uncertainty by owner. Log training, extraction, failed proposals, repair, peak memory, native admission and publication. Run both equal-work prefixes and equal elapsed time. Report private literal, admitted, recombined and unrestricted proof endpoints separately. For a neutral claim require a paired future replay that loses the later gain when the proposed right is removed.

**First development choice.** Implement the replacement-and-restoration baseline and the paired donor log. Test whether a model can buy a useful unseen original or second contact. Only then invest in a general spectral implementation. The tested lower-bound improvement and the two menu improvements can be pursued independently.

## Reproduction

From the repository root use the original trusted sibling archive at `~/github/ogi-phylo-results`. Some archive records contain absolute paths. Use Python 3.11+ with assertions enabled and NumPy for the ranking test. The tests read archived code and data. They do not install dependencies, change the owners or publish results.

```sh
python3 -B docs/atg/lift_controls.py
python3 -B docs/atg/explicit_lift.py
python3 -B docs/atg/repair_lift.py
python3 -B docs/atg/verify_repairs.py
python3 -B docs/atg/repair_aliases.py --scan
python3 -B docs/atg/label_audit.py
OPENBLAS_NUM_THREADS=1 python3 -B docs/atg/implicit_lift.py --rank
```

[Implicit DP and SVD results](implicit-lift.txt) · [Repair output](repair-lift.txt) · [Exact replacement shapes](repair.json) · [Historical coverage](README.md#historical-coverage-and-reproduction). The follow-up targets the experiments that can test this hypothesis. The earlier index covers the broader archive. No claim is made of rerunning every historical search.
