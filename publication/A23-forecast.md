# A23 d10 prospective prices and integer reserve

[Grades](A23-B23/d10-forecast-grades.tsv) · [Paired cases](A23-B23/d10-forecast-comparison.tsv) · [Pricing work](A23-B23/d10-forecast-work.tsv) · [Archive](../../ogi-phylo-results/larch3-A23-B23.7YViPMG3/forecast/)

**The menus that model what remains after 16 offers outperform both direct views combined.** Across 82 representative children, the original direct list excludes 24 at 628, the matched direct list excludes 26, and the union of both lists excludes 27. The residual direct list excludes 30 at the same individual budget. Both the residual spectral list and its shuffled control exclude 31. They tie the much larger pool of all eight methods. This supports the value of the two-view residual design. There is only one representative differentiating the residual spectral and residual direct lists, and the primary shuffle catches it too.

## Matched prospective comparison

The input is [A22's explicit ledger](A22-proof.md), 2,323 disjoint signed regions. For each of its 96 heaviest roots, the forecaster receives two observations. One uses 6,007 source inequalities and the other additionally includes all conflicting pairs of 2,578 projection events. The original observation proves one root strict. The stronger observation proves seven. The [ranking experiment](A23-modes.md) locked its proposals before wave 14 exposed any children. The two direct methods spend up to 32 slots using one observation apiece. Each residual method uses up to 16 matched direct proposals, followed by offers selected from the union of both parent banks, to a maximum of 32. Parent 39 has an empty matched prefix. No slots are refreshed from child outcomes.

The first queue leaves 149 signed addresses on the 96 selected roots. Three roots disappear. Take the heaviest child of each of the other 93 with deterministic address ties. Test the other 56 separately as siblings, keeping the family label for each. Siblings use exactly the same offers as their representative. They provide a sensitivity check on within-family variation. Shared ancestry precludes treating them as 56 independent replicates.

On both cohorts, 11 children have strict all-pair prices, leaving 82 and 45 new opportunities. These 22 binary exclusions include all four surviving addresses under the seven already strict parents. Each other child has a rational feasible point of cost at most 628 for its full pair relaxation. The [oracle](../tests/topology_family/a21_forecast_oracle.py) adds violated rows until a strict packing exists or a complete point survives. The verifier checks capacity in integers and uses a separate [integer separation check](../tests/topology_family/a20_allpairs.py) over all 3,321,753 unordered pairs. All claims concern the given signed subset. An LP point gives no physical tree.

| Menu | Primary strict | Primary mass excluded | Sibling strict | Sibling mass excluded |
|---|---:|---:|---:|---:|
| Matched prefix | 25 | 5.124% | 5 | 0.291% |
| Original direct | 24 | 6.983% | 5 | 0.291% |
| Matched direct | 26 | 5.337% | 5 | 0.291% |
| Both direct lists together | 27 | 7.293% | 6 | 0.291% |
| Residual direct | 30 | 7.391% | 7 | 26.806% |
| Residual spectral | 31 | 8.393% | 7 | 26.806% |
| Residual shuffle | 31 | 8.393% | 7 | 26.806% |
| All eight lists together | 31 | 8.393% | 7 | 26.806% |

Mass percentages use the explicit counts of the respective pair-feasible cohort. The primary comparisons share one address per represented parent. All direct-list victories survive in every residual menu. Ranks 35, 75, 88 and 91 beat the complete union of both direct lists. The additional rank 75 accounts for 1.00236 percentage points over residual direct. One sibling of 74 accounts for a further 26.51583 percentage points in its separate cohort. Across **all** wave-14 survivors of the 96 parents, binary and pooled triple exclusions together remove 60 of 149 addresses and 9.36890% of the count.

A decision uses precisely the ordered purchases on the locked list. A future disappearance or binary contradiction still spends a slot. The verifier checks every paid triple by [literal support](../tests/topology_family/a20_coherence.py), requiring all three binary joins and no simultaneous join. It adds one debit with repeated sites fully charged. Prices may be shared only within the same signed address using [A22's rules](A22-forecast.md). A support must fit the recipient or lose each unavailable debit at its full integer multiplier. A reused point must satisfy every licensed recipient row.

At representative 75 the residual direct witness satisfies 31 of the 32 residual spectral terms. It misses only `(3774,5972,5987)`, purchased at spectral rank 28 and shuffled rank 17. Its exact slack sum is 0.636759659 against a required one. Removing this term alone would leave that witness feasible. The [separate necessity tests](A23-modes.md) examine this mechanism on all five cases.

The 127 pair-feasible addresses each receive 11 decisions, including an independently priced prefix and two larger pools. Of 1,397 decisions, 245 use fresh models, 861 reuse feasible points, 284 reuse all paid debit terms, and seven discount unavailable debits. No interpolation was needed. [Acquisition costs](A23-B23/d10-forecast-work.tsv) include generated comparisons and simplex pivots. They exclude ranking work and final replay. The pooled menus cost more slots and are upper comparisons. The equality of slot budgets applies to individual primary policies, with fewer offers available on some roots.

## Additional pressure on the ledger

The [outside-panel run](../tests/topology_family/a23_forecast_outer.py) starts from ranks 97–600 in the A22 explicit ledger. It first prices all pairs, then allows up to two rounds of [A21 projection support search](../tests/topology_family/a21_support.py). A candidate triple has two neighbors whose supported sets of central options are disjoint. The new LP retains earlier triples and runs pair separation again. Every strict result requires a checked packing. An empty round or a cutoff leaves the region in place. These experiments are exploratory and use no forecast credit.

| Parent ranks | Roots | Pair proof | First triple round | Second triple round | No new offers | Round limit |
|---|---:|---:|---:|---:|---:|---:|
| 97–384 | 288 | 43 | 61 | 0 | 121 | 63 |
| 385–600 | 216 | 32 | 30 | 0 | 111 | 43 |

This leaves 338 of 504 roots open after **166 LP exclusions**. Every one of the 91 incremental wins had a feasible full-pair point beforehand. The [work table](A23-B23/d10-forecast-extra.tsv) counts 2,279 solves and 575,283 pivots. A second triple round supplied no direct closure. Its rows remain available to the following integer stage. There were no unresolved numerical endpoints.

## Integer proof and independent verification

The [reserve](../tests/topology_family/a23_forecast_reserve.py) also prices the pooled sealed menus on unsplit parents with weak all-pair controls. For each still open parent inside or outside the forecast cohort with a latest fractional price in the interval [627.875, 628], try a bounded site-excess branch tree. Use 63 nodes within 0.05 of 628 and 31 otherwise. The root box uses the target cap, known unary floors and forced zeros. Every split covers both integral halves. A failed or truncated path prevents any exclusion of the root.

For rows \(A_j z\ge b_j\), nonnegative integer multipliers \(w_j\), fixed scale \(D=10^{10}\), site weights \(c_i\), and score offset \(B\), write \(r=Dc-A^\top w\). Choose each lower endpoint \(e_i\) for nonnegative \(r_i\) and the upper endpoint otherwise. The box price is \(N=DB+w^\top b+r^\top e\). The exact identity is

\[
D(B+c^\top z)-N = \sum_j w_j(A_j z-b_j)+\sum_i |r_i|\,|z_i-e_i|.
\]

On an integer solution each deviation on the right is a nonnegative integer. If some set of their zero equations is inconsistent modulo two or three, those deviations have sum at least one. Charge the minimum remaining weight on that set, subtract the charge from every participating weight and repeat at most six times. A sum of valid charges can exceed the remaining gap to 628 even when the fractional box price cannot.

The [eliminators](../tests/topology_family/a23_forecast_circuits.py) insert rows in decreasing remaining weight. Their first inconsistency maximizes this bottleneck for each field. Bit planes represent positive and negative coefficients over the ternary field. The independent replay adds signed original rows as sparse integers, checks that the left side vanishes and the right side is nonzero modulo the named prime, and enforces capacities across overlapping supports. Each positively priced event inequality is rechecked on the actual signs. The [small tests](../tests/topology_family/a23_forecast_checks.py) compare 200 systems with exhaustive assignments and reject duplicate terms, overspending and invalid dependencies.

For example, rank 261 is box 53, piece 4, path `0N/0.1.1.0.0.0.5.0`. Its fractional box price is 627.9979910243. Add the [eight displayed equations](A23-B23/d10-forecast-example.tsv) modulo two. The site coefficients cancel and the right side is odd. At least one integer deviation must be positive. Every selected term has remaining weight at least 39,869,944, so the exact lower bound becomes **628.0019780187**, excluding the whole region with no split.

The pooled parent LP closes 24 of the 89 previously pair-feasible roots. The [integer reserve](A23-B23/d10-forecast-reserve.tsv) closes another 89 of 162 attempted roots. The three cohorts contribute 14 of 23, 40 of 73 and 35 of 66. Across all attempts there were 3,498 search nodes and 280,475 simplex pivots. Five roots closed directly with binary circuits. Of 44 strict terminals requiring circuit credit, 19 belong to complete proof trees. Removing the ternary terms from the stored packets loses strictness at six of these terminals across five trees.

In the [paired control](A23-B23/d10-forecast-plain.tsv), repeat the 14 successful searches with circuit-supported terminals, disabling both modular checks while preserving each node cap. All 14 still close. Circuit credits cut visits from 242 to 172 and simplex pivots from 21,368 to 17,081 on this selected subset. Elimination itself has a cost. Measuring end-to-end effects on an unselected panel remains open. A useful next test would compare binary-only pricing, conditional ternary search and a plain split tree at fixed realized work.

## Replay

The [driver](../tests/topology_family/a23_forecast.sh) reads sibling directories `proof` and `modes`. In a fresh campaign use `pre` before the forecast seal. Use the other stages once wave 14 and the seal are present.

```sh
f=tests/topology_family/a23_forecast.sh
"$f" pre "$run/forecast" "$data"
# Seal both parent views and produce wave 14 before the next stage.
"$f" control "$run/forecast" "$data"
"$f" prices "$run/forecast" "$data"
"$f" extra "$run/forecast" "$data"
"$f" reserve "$run/forecast" "$data"
"$f" --check "$run/forecast" "$data"
```

Here `data` is the results root and `run` is the new A23 directory. Default production stages replay archived prices, checking actual dual loads, integer witnesses, signed support and branch receipts. `--check-prices` audits the pinned primary artifacts. `--check` also verifies supplemental hashes and runs the small modular controls. For numerical regeneration use `A23_REFIT=1` and `A23_FIT_PYTHON` with the campaign SciPy environment. Solver versions can affect the byte pins. The primary driver accepts one or two workers via `A23_WORKERS`.

All acquisition runs checked the returned prices and branch proofs with integer arithmetic. A fresh replay of the 96 pre-seal matched controls reproduced both tables byte for byte. Tampering with a copy of the menu prices failed the primary hash check. A second full campaign replay was not run.

`ancestor-excluded.tsv` and `excluded.tsv` refer to surviving wave-14 addresses, with the former already included in the latter here. `extra-excluded.tsv` and `reserve-excluded.tsv` refer to whole wave-13 roots and eliminate all their descendants. These claims also apply after intersecting each root with the preexisting signed predicate. The reductions from separate queues can overlap. Use the [campaign assembly](A23-proof.md) for combined counts. No local exclusion alone raises the unrestricted lower bound.
