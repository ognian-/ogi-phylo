# A24 d10 | Modular pricing on signed regions

At target 628 a complete integer search tree can remove an entire signed region. The [frozen protocol](../tests/topology_family/a24_forecast_protocol.txt) compares plain branching, parity debits and mixed mod-2/mod-3 debits on every survivor of one shared LP screen. The unit of work is an LP node. Pivots, circuit construction and measured CPU are reported separately. The comparison was frozen before A24 acquisition. All roots come from one alignment and their ancestry can overlap the historical price streams.

## Region selection and local inequalities

Start at the A23 signed ledger `leaves-15.tsv`. The ranking uses the effective counts in `origins-15.tsv`, with ties broken by numeric box, numeric piece and lexical path. The first 96 roots carry 76.48% of the effective count. Each proof uses the full explicit required and forbidden clades at its address. Removing the entire explicit domain also removes its intersection with the inherited signed predicate. Retain the A23 filter data when combining counts.

The [LP screen](../tests/topology_family/a24_forecast_lp.py) starts with the A19 constraints on excesses over singleton site floors, including exact multiplicities. It adds violated A20 event pairs until it finds a strict dual or a point passing all pair tests. At that point it enumerates violated triples in which two neighbors have disjoint support on one common central event, and each binary join remains possible. Admit these triples once and restore pair separation. This is a partial triple search. The [work ledger](A24-B24/d10-forecast-lp.tsv) counts solver calls, pivots, pair comparisons, generated edges and hub probes.

The first LP excluded **16** roots. The triple round excluded **10** more. One survivor produced no qualifying triple. Each of the remaining 70 roots supplied one fixed ordered dictionary for the matched comparison. This includes the generated pair cuts. The branch search does no further pair separation. On strict LPs and on every priced branch, the verifier checks positively weighted pairs by literal clade compatibility and positively weighted triples by all three binary joins and the empty three-way join. The solver's objective alone never removes a root.

## Prospective integer comparison

The [search](../tests/topology_family/a24_forecast_search.py) starts a separate simplex model for each arm, rotating the order by rank. All arms follow A21's split rule and stop at 31 visited nodes. On visiting an unresolved box the two modular arms run up to six sequential debits. As in [A23](A23-forecast.md), each debit uses an inconsistent set of zero-slack equations. At least one integer slack must be positive, so debit the smallest remaining price on the support and reduce every participating price by this amount. Exact replay checks the signed sparse sum modulo the chosen prime and the remaining capacities.

Each field's first inconsistency in descending weight order has the largest possible minimum weight. We stop early when even paying that amount at every remaining step would only reach 628. Reducing weights and deleting equations cannot increase that maximum. The mixed arm tests parity first and skips the ternary search whenever parity already proves strictness. Shortening a proof can change the simplex basis on subsequent branches. Every reported closure still requires strict leaves on both sides of each integral split.

The [paired results](A24-B24/d10-forecast-comparison.tsv) count strict leaves that need a debit separately from those belonging to complete proofs.

| Arm | Roots excluded | Nodes | Simplex pivots | Strict leaves needing debit | In complete proofs |
| --- | ---: | ---: | ---: | ---: | ---: |
| Plain | 13 | 1,900 | 120,528 | 0 | 0 |
| Binary | 13 | 1,896 | 120,695 | 19 | 2 |
| Mixed | 14 | 1,896 | 121,313 | 24 | 5 |

The mixed search gained one exclusion. It saved four visits overall and used 785 additional simplex pivots. The [measured CPU](A24-B24/d10-forecast-timing.tsv) includes model creation, solve calls and packing, with verification timed separately. The median within-root ratios relative to plain search were 1.039 for binary and 1.171 for mixed. Mixed used less CPU on eight roots. Aggregate times favored binary and mixed, sensitive to the host cycling between 0.4 and 3 GHz during different parts of a trial. The measurement includes cold solver imports on the first attempt per worker. Verification can also reuse literal checks performed by an earlier arm. These timings do not establish an overall speedup.

Rank 13, box 43, piece 1, path `0YYN/0.0.0.5`, demonstrates the effect of the node limit. All three arms visited exactly 31 nodes. The mixed proof needed a parity debit at `0LRRLR` and ternary debits at `0LRRLLR` and `0RRL`. For example, at `0LRRLLR` the box price was 627.9994149912. Its ternary contradiction added 0.0033158800 to give 628.0027308712. The [terminal ledger](A24-B24/d10-forecast-debits.tsv) records these integer numerators at scale 10¹⁰. The plain and parity-only searches both reached their node limit with an open branch.

In the [exploratory control](A24-B24/d10-forecast-extended.tsv), giving the original plain arm up to 127 visits closed rank 13 in 47 visits and 2,698 pivots. The mixed arm had used 1,879 pivots. This confirms a gain at the frozen node cap. Rank 13 alone accounts for 1.3394% of the starting effective count.

A second exploratory test chose the five largest non-strict LP prices among still-open roots in each half-panel, breaking ties by rank. Add relicensed historical cuts after the existing rows, then retry with mixed pricing for up to 127 nodes. Ranks 7, 82 and 96 closed in 59, 51 and 11 nodes. These trials changed both the dictionary and the allowance. None of their complete proofs required a modular debit.

## Transfer beyond the primary panel

The [historical bank](../tests/topology_family/a24_forecast_bank.py) takes only positive purchases from the ten pinned A23 forecast price streams. Each recipient gets its own surviving event options. A pair must have two live events and no compatible join. A triple needs all three pair joins and disjoint supports at some common hub. Option masks memoize this decision across recipients with the same surviving options. Numerical acquisition retains one simplex basis within each run of consecutive ranks and toggles bounds on rows as their licenses change. Every positive purchase still undergoes fresh literal verification on its actual signing. Open prices here make no claim of all-pair feasibility.

The [transfer panel](A24-B24/d10-forecast-transfer.tsv) used 1,068 historical pair cuts and 575 historical triple cuts. On the first 96 regions **a single LP per region excluded exactly the same 26 addresses** as the two-stage screen. These 96 recipients required 157,728 candidate license checks and activated 65,596 rows. Its strict receipts collectively used 126 distinct pairs and 58 distinct triples. It spent 24,712 pivots. The fresh method used 401 LP solves, 94,779 pivots, 29,686,679 pair comparisons and 9,071,455 hub probes. These comparisons exclude the cost of acquiring the historical library. Individual probes and license checks have different costs. Matching strict outcomes here does not establish equality of the relaxations.

The same library removed 93 of the next 288 roots and 67 of 192 lower-weight roots starting at rank 1,437. The original acquisition started two warm runs at ranks 1 and 1,437. For the available compute budget we retained their verified prefixes through ranks 384 and 1,628, respectively. Their upper endpoints do not enter any pricing decision. The first 384 roots cover 99.0812% of the original effective count. The second sample is a test of transfer at much smaller weights.

The agreement broke on the [matched 31-node integer retry](A24-B24/d10-forecast-substitution-work.tsv). Keeping only the historical support cuts in addition to the A19 rows, mixed pricing closed 15 of the same 70 roots with 1,840 visits and 123,820 pivots. It [gained ranks 7 and 28 but lost rank 73](A24-B24/d10-forecast-substitution.tsv) relative to mixed search with fresh cuts. Rank 13 took 15 visits on the historical dictionary. The transfer test was selected after observing the LP agreement. It cannot isolate whether a successful difference came from stronger inequalities, a different simplex basis or the induced split order.

The 127-node follow-up had already covered rank 7. Rank 28, box 45, piece 1, path `0YYYN/0.0.2`, adds a further 1.3361% of the starting effective count. Its 23-node transfer proof ends two sibling branches with [nine-equation parity contradictions](A24-B24/d10-forecast-example.tsv). Adding the listed equations modulo two gives zero site coefficients and an odd right side. At `0LRLRRL`, a debit of 0.0174203210 raises 627.9864699308 to 628.0038902518. At `0LRLRRR`, a debit of 0.0110957912 raises 627.9967519225 to 628.0078477137.
The two sibling proofs have the **same nine equations modulo two**. Eight equations agree even before reduction. In the ninth, the left receipt uses the event triple `(5073,5710,5972)` and the right uses `(3764,3774,5972)`. Their right sides agree. Writing $z_i$ for site excess, the extra term is $2z_{628}$ on the left and $2z_{30}$ on the right. Both disappear modulo two. The small audit checks the two signatures and their contradictions independently.

This suggests caching a contradictory system of modular equations across descendants. At the recipient, substitute fixed variables again, check the licenses and find rows with the same modular signatures. For nonnegative integer deviations in a single class, a nonzero common residue forces **every** member to be at least one. For a collection of distinct classes $C$ whose zero equations are jointly inconsistent modulo the chosen prime, nonnegative integer deviations $d_j$ and remaining prices $w_j$ therefore satisfy

$$
\sum_{C}\sum_{j\in C}w_j d_j \;\ge\; \min_C \sum_{j\in C}w_j.
$$

Before reusing prices, subtract the credited amount from each participating class, distributing that subtraction over its members within their individual capacities. This rule allows different representatives across branches. Its benefit for search time remains untested.

## Where to spend modular work

The [threshold test](A24-B24/d10-forecast-gates.tsv) is post hoc. On each stored tree, keep modular credits only where the raw bound has deficit at most the specified threshold below 628. Count an existing complete proof as retained if every terminal still exceeds 628. For the primary mixed arm a threshold of 1/256 retains all 14 proofs while admitting just 116 of 1,325 modular opportunities. A tighter 1/512 drops the recorded debit for rank 71. On the transferred menu the 1/256 threshold misses the first of the two rank-28 debits. At 1/64 all complete proofs in both mixed searches remain valid, with 345 of 1,325 checks on fresh cuts and 312 of 1,272 on transfers.

A prospective follow-up should freeze this selective rule and compare it with unconditional mixed pricing. Retained proof support is a reason to run that test. It gives no runtime measurement or prediction of how a previously unsuccessful search would branch.

## Reproduction

The [driver](../tests/topology_family/a24_forecast.sh) reads the original archives. The first command checks source hashes, branch coverage, stored receipts and tables, and runs small modular consistency, mutation and sign-perturbation tests. The second command replays the archived numerical proposals into a fresh output directory with exact arithmetic, including a fresh enumeration of the primary hub menus, independent all-pair witness checks, debit verification and reconstruction of the branch trees.

~~~sh
data=../ogi-phylo-results
f=tests/topology_family/a24_forecast.sh
"$f" --check "$data/larch3-A24-B24.zSsgzIxi/forecast" "$data"
scratch=$(mktemp -d)
A24_WORKERS=2 "$f" "$scratch/forecast" "$data"
~~~

The default replay uses standard Python. Set `A24_REFIT=1` and `A24_FIT_PYTHON` for fresh acquisition with SciPy 1.17.1. Solver versions can affect basis selection. Timing is excluded from numerical regeneration pins. All fresh acquisition calls also ran the exact proof checks. The independent branch walk checks terminal comparisons and child coverage without relying on search status flags. Replaying both primary LP panels regenerated the hub menus and reproduced the decision and work ledgers byte for byte. The primary and historical-only integer searches reproduced all four ledgers as well. The supplemental historical LP panels and 127-node follow-ups were verified during acquisition and audited by stored receipt and branch coverage checks. Those supplemental stages have not been independently replayed a second time.

The combined forecast queue excluded **204 of 2,873 addresses**, covering **39.5952%** of the starting effective count. The [exclusion summary](A24-B24/d10-forecast-exclusions.tsv) counts each A23 address once, before combining other A24 contributions. `forecast/excluded.tsv` contains whole roots keyed by box, piece and path in the A23 ledger. Intersect these with the other campaign results before measuring the final bound. No local exclusion here certifies an unrestricted score of 629.
