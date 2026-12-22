# A20 · When tight projected blocks cannot share a tree

22 December 2026 · [Campaign](A20-B20.md) · [A19 pricing](A19-repacking.md) · [Signed ledger](../../ogi-phylo-results/larch3-A20-B20.Y4qyDlQF/proof/)

A small library of 78 conflicts between **whole tight projections** excluded 152 of 1,165 signed d10 domains that were still open after wave eight. Every exclusion has an exact feasible point for the previous relaxation. Nineteen came from boxes outside the discovery set. Those 19 account for less than a billionth of the mass in those boxes. Count retained trees as well as successful tests.

This is an unrestricted argument **within each signed domain** at 628. Its input is the A19 cover over 297 named tips, including the fixed reference in scoring. It makes no assumption that a qualifying tree uses the construction grammar. The interval stays 628–629. All numbers below count possible named binary topologies, and a surviving region need not contain any tree with the target score.

## One topology for every equality

Let $z_i$ be the excess over the distinct-state floor for pattern $i$. Use the same variable for sites equal up to simultaneous state renaming, with its full multiplicity in the score. For a block $B$ of sites let $z_B$ sum their excesses and let $b_B$ be its distinct joint-state count minus one, less its singleton floors. Its excess above this block bound is the nonnegative integer $s_B=z_B-b_B$.

At equality the connected projection of the labeled tree onto the observed joint states spends precisely one step per extra state. Each edge changes one coordinate. No extra state or repeated component is affordable. A spanning tree on the observed one-coordinate graph therefore gives a family of necessary clades by deleting each edge and taking the side away from the reference. Keep every possible family. For oversized graphs the implementation keeps just the common bridge clades, a conservative relaxation. Remove options containing a forbidden clade or crossing any required clade. Two remaining options are compatible here if their union is laminar. Passing this check does not guarantee simultaneous realization.

* **Two events.** When no option from $B$ can be combined with any from $C$, $s_B+s_C\ge1$. The search also uses singletons. A repeated site on both sides contributes **twice** to the row. Its objective capacity stays fixed.
* **A clique of three.** Three pairwise conflicts give $s_A+s_B+s_C\ge2$, because at most one event is tight. This can improve a fractional relaxation of the pair constraints.
* **A common choice.** Every pair may have a compatible realization. For a central event $A$, form the set of its options that agree with at least one option of $B$ and do the same for $C$. If these two nonempty subsets are disjoint then $s_A+s_B+s_C\ge1$. Check also that some $B,C$ options agree. The relevant index is a single choice for $A$ used by both neighbors. This test is sufficient, and can miss other infeasible triples.

[Small controls](../tests/topology_family/a20_guards.py) use three mutually crossing clades and the sets of choices $\{a,b\},\{a,c\},\{b,c\}$. All pairs agree but the triple fails. Adding a common choice restores feasibility. Other tests change the sign, the capacities, the price and the strict comparison at equality.

The common-index interpretation is inspired by the earlier ATG and Strassen discussions. The proofs use the spanning-tree condition, laminarity and integrality. They require no conjecture from either project.

## Separate prospective forecasting from exploratory discovery

The [forecast](A20-forecast.md) sealed four ordinary conditional-pair offers per parent before grading. [Wave eight](A20-B20/d10-wave.tsv) visited 96 of the largest A19 domains and checked 1,783 signed trials, of which 813 were strict. A second panel used 903 probes on 49 other parents. These supply two nested covers for the later calculations.

The following research extensions were developed with access to the first results. They are **exploratory**. For the [transfer test](../tests/topology_family/a20_crossprice.py), fit the A19 6,007-row menu on the twelve heaviest wave-seven domains. Search at most twice per domain for pairs with total slack below one. This examined 1,648,654 candidate pairs and used 7,387 simplex pivots. Take the positive multipliers from the last fit per domain. Retain the pair identities alone. Of the [78 selected pairs](A20-B20/d10-pool.tsv), 67 combine two blocks and 11 pair one block with a singleton.

For every wave-eight domain, recompute its admissible options and charge a pair only when both sides remain individually possible and every combination fails. Refit with and without the library. Each arm gets one price search on each domain. The [control](A20-B20/d10-coupled.tsv) used 270,315 pivots and excluded none. The larger menu used 274,108 pivots and removed 17.42% of the incoming count. Seventy-five library rows appeared in a strict certificate. Discovery and compatibility testing cost extra work outside these pivot counts.

| Relation to the twelve discovery domains | Tested | Extra strict | Verified weaker feasible point |
|---|---:|---:|---:|
| Same box and piece | 650 | 94 | 94 |
| Different piece in a seen box | 147 | 39 | 39 |
| Other box | 368 | 19 | 19 |

The [weaker points](A20-B20/d10-generalize.tsv) satisfy every old inequality under the **same signs**, at a weighted score at most 628. They establish the need for additional information in this relaxation. They do not prove that any particular row is indispensable or construct a topology. Rows share sites and ancestry across boxes.

## Connect the exchanges to the packing

[Single-site pivots](A20-partitions.md) identify 512 site assertions in the 98 regions exposing two or more tight supports. The original unary floor already forces 444 of them to cost at least one extra and another is perfect. In 34 regions site 500 must pay a second unit of excess. Site 564 does too in 33 of those. Pin the exact signed domains and projected prices before using them.

The [five matched fits](A20-B20/d10-locks.tsv) use the old rows alone, stronger unary floors, exact equalities, the conflict library alone and both enhancements. For an exact equality subtract its paid value from all rows and remove the capacity constraint on the identically zero residual. The first three arms excluded zero regions. Each arm with the conflict library excluded the same 13. A real increase in a local floor can be redundant in a reoptimized packing.

## Separate on demand

Take the 48 heaviest regions after the probe pass. Search compatible options at a fresh optimum of the old relaxation. Retain incompatible pairs with each slack below one and sum below 1.3, which also admits some pairs that are only nearly violated. Add every resulting three-clique on the survivors. The [paired fits](A20-B20/d10-separate.tsv) added 17,420 pair rows across 48 domains and excluded nine. For every one a checked primal point proves necessity relative to the old menu. A further 2,754 triangle rows on the 39 survivors yielded zero extra exclusions. Five of the nine had ancestors already removed by the transfer test.

### A triple can matter even if all pairs are available

For each of those 39 surviving points, [the common-choice search](../tests/topology_family/a20_coherence.py) tests hubs whose excess is less than one. Use the remaining exact slack to limit the two neighbors. Require disjoint supports on the hub and a compatible outer pair. These criteria identify [20,237 violations](A20-B20/d10-coherence.tsv) of the previous feasible points. First restore newly violated pair rows at those points. One more domain closes. Then add 19,607 candidate triples over the other 38 domains. **Eighteen close**. Replaying all positively priced [triple occurrences](A20-B20/d10-paid-triples.tsv) checks the literal join of clade sets. The 74 occurrences use 52 distinct triples.

The [smallest paid example](A20-B20/d10-example.tsv) comes from box 46, piece 1, path `0YN/0.2.1.2`. Site IDs are one-based pattern owners. Option indices are local to the signed domain and start at zero.

| Tight event | Live options | Which hub options can it coexist with? |
|---|---:|---|
| Hub with sites 578, 600, 628 and 636 | 4 | 0, 1, 2, 3 |
| Sites 456 and 591 | 2 | 0 |
| Sites 489 and 653 | 3 | 2 |

The two outer events have a compatible pair. Every pair of events can therefore agree in isolation. Yet neither a clade-compatible triple nor a tree realizing all three equalities exists. The new row charges **one** unit of aggregate excess. A positive multiplier in a proof establishes use, not individual necessity.

Could the triple simply be compensating for missed pair constraints? For each of the 18 cases [a separate control](../tests/topology_family/a20_allpairs.py) permits **every pair** among 2,578 indexed events. That is 3,321,753 unordered pairs per domain. Keep the existing tested clique rows as well. Solve again without the new triples, adding violated pairs until a complete feasible witness is available. Exact integer separation can skip a pair only when its two slacks sum to at least one or it admits a compatible option pair. A live event below unit slack must have a remaining option. This took 40 fits, 9,407 pivots and 1,230 additional rows across the panel.

[All 18 witnesses](A20-B20/d10-all-pairs.tsv) satisfy the complete indexed pair relaxation at or below 628. Thus reweighting those pairs cannot give the same strict decisions. Of the 74 positively priced triple occurrences, 73 cut the associated all-pairs witness, including at least one per address. The smallest of the 18 address-wise maximum violations is 0.257670684. The deficit column in the paid-triple table is in billionths of one excess change. This says nothing about unindexed blocks, stronger graph projections, other three-cliques, branching or different cutting planes. The experiment is retrospective and the 18 regions are related.

## Branch, compare and combine

The [matched branch test](A20-B20/d10-branches.tsv) starts on the same 16 largest parents after the first adaptive pair exclusions. Each search computes 1,607 marginals. The control used 303 trials, 20,283 pivots and 35 first-present tests. The library used 249 trials, 15,985 pivots and 27 first-present tests. The library yielded a smaller count on nine parents, the control on one, and six were ties. Their total retained fractions were almost identical, 0.34294362 and 0.34294265 respectively, because both left the same large exterior population untouched. The two searches choose their own disjunctions, so opportunities below the parent differ.

For the [final assembly](A20-B20/d10-frontier.tsv), discard a probe descendant only under a proved exclusion of the ancestor or the descendant itself. At every [eligible common parent](A20-B20/d10-selection.tsv), keep one whole partition with the smaller total. Do not mix individual branches from different decompositions. The trial verifier reconstructs each all-absent exclusion and every ordered first-present cell. Each new nonempty signed cell also passes the independent inclusion-exclusion count. The A19 and wave-eight signs are pinned.

| Successive signed cover | Regions | Original boxes | Possible trees at 628 |
|---|---:|---:|---:|
| A19 wave seven | 1,077 | 20 | $1.650418 \times 10^{558}$ |
| Wave eight | 1,165 | 20 | $2.242793 \times 10^{555}$ |
| Fresh probes | 1,183 | 20 | $1.580297 \times 10^{555}$ |
| Transferred pairs and site prices | 1,031 | 19 | $1.310417 \times 10^{555}$ |
| Remaining adaptive pair exclusions | 1,027 | 19 | $1.226654 \times 10^{555}$ |
| Extra pair and shared-choice exclusions | 1,008 | 19 | $6.511738 \times 10^{554}$ |
| Best complete partition at each surviving parent | 1,015 | 19 | $3.059167 \times 10^{554}$ |

Ten of the 16 matched parents disappear under the extra exclusions. Of the six remaining, four prefer the library, one the control and one ties. The final count is about 1/5,395 of A19. The wave-eight split alone gave most of that reduction. The order of accounting matters because the methods overlap. The largest estimated chart still has $8.312082 \times 10^{65}$ cells. A positive upper cover cannot certify a 629 optimum.

## Reproduction and safeguards

Use the [campaign driver](benchmark-a20-b20.sh) or the following stages in a new directory. The exact replay uses Python integer arithmetic, with the original numerical proposals supplied by the [archive](../../ogi-phylo-results/larch3-A20-B20.Y4qyDlQF/proof/). Set both `A20_REFIT=1` and `A20_FIT_PYTHON` to an interpreter with SciPy 1.17.1 to regenerate the numerical searches. Floating-point comparisons affect search order only. Every positive price is rescaled to fit all site capacities. Strictness requires a numerator greater than $628$ times the denominator. The verifier checks the nonzero projection rows against literal clade families. It can ignore unpaid proposals. The quantity of proposed cuts and solver pivots are work diagnostics.

~~~bash
t=tests/topology_family
root=../ogi-phylo-results
out=$(mktemp -d)
bash "$t/a20_forecast.sh" --lock "$out/forecast" "$root"
bash "$t/a20_proof.sh" wave "$out/proof" "$root"
bash "$t/a20_forecast.sh" --finish "$out/forecast" "$root" "$out/proof"
bash "$t/a20_chai.sh" "$tool" "$out/partitions" "$root" "$out/proof/leaves-8.tsv"
bash "$t/a20_proof.sh" prices "$out/proof" "$root"
~~~

The [manifest](A20-B20/d10-proof.sha256) binds the retained proposals, trial ledgers and derived results. An early integration run applied the old row limit to both fits. Its partial output is excluded. The paired fitter now checks both model sizes against the installed library.
