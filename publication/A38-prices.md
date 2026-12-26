# A38 · Two disjunctions complete the d10 four-site test at 628

[Campaign 38](A38-B38.md) · [The d10 bound](A38.md#d10-at-628) · [Why linear prices can miss an allocation](S38-vectors.md) · [Direct comparison](A38-B38/s38-sites-sparse.tsv)

**Exactly two physical midpoint checks remain after linear pricing at score 628.** This statement concerns integer allocations in the [original unconditional d10 model](../tests/topology_family/a19_repack_rows.py). It asks whether each eligible selection of four binary sites admits a tree with charges at most the proposed values. Different selections may use different trees. The best known score interval remains **628–629**.

## The two tests

Let $c_i$ denote total changes assigned to physical site $i$, including the edge to the fixed ancestor. Apply all nonnegative linear prices on each eligible set of at most four binary sites. Also require both of these conditions.

1. At least one of $c_{162},c_{459},c_{591},c_{619}$ must exceed two.
2. At least one of $c_{306},c_{471},c_{546}$ must exceed two, or $c_{336}$ must exceed three.

The [machine-readable tests](A38-B38/s38-sites-guards.tsv) subtract the floor of one at each of these sites. Each rule follows from its four-site support, so each remains necessary at any score. Completeness of this particular pair of rules uses the **628** budget and the 6,007 unconditional rows.

| [Verified example](A38-B38/s38-sites-instances.tsv) | Physical sites | Proposed charges | Two attainable vectors |
|---|---|---|---|
| 8 | 162, 459, 591, 619 | 2, 2, 2, 2 | (2, 3, 2, 1) and (2, 1, 2, 3) |
| 7 | 306, 336, 471, 546 | 2, 3, 2, 2 | (3, 3, 1, 2) and (1, 3, 3, 2) |

For each row, the proposal is the mean of the displayed vectors. No linear price valid for both can separate the mean. Every other eligible quartet admits the proposed charges, **19,190,604 successes and one failure** in each allocation. The two examples show that neither rule can be removed from this list. This says nothing about the minimum size of an arbitrary test using more sites.

The [complete allocation inputs](../tests/topology_family/a38_allocations.tsv) record positive excesses once per representative. An integer search fixed the four charges, minimized total cost, tested the result on physical columns and added prices for other failures. The inputs preserve the resulting witnesses, independent of solver choices. The [verifier](../tests/topology_family/a38_branches.py) checks every row, total, physical address, rejected support and midpoint. Example 6 is an additional allocation at 629 that needs the second test. The actual R21 tree at 629 passes the full scan.

## A standalone C++20 check

From the research checkout run

~~~bash
bash tests/topology_family/a38_verify.sh
~~~

This [driver](../tests/topology_family/a38_verify.sh) checks the source digests, builds the verifier and prints the two conditions above. No Python, optimizer, installed Larch3, earlier trial directories or compressed charts are needed. For a minimal reproduction, copy only the [verifier](../tests/topology_family/a38_verify.cpp), [cube header](../tests/topology_family/a38_vectors.hpp) and [input](../tests/topology_family/a38_quartets.txt) into one directory and run

~~~bash
c++ -std=c++20 -O3 a38_verify.cpp -o check
./check <a38_quartets.txt
~~~

The 582,186-byte text input defines the problem being certified. It contains the objective multiplicities of 180 representatives, 148 binary site addresses, the 6,007 unconditional rows on the excess variables, two integer allocations and 106 exclusion certificates. Each binary column is represented on the 183 **distinct** projected words in sorted order. The first is all zero. Leaf identities, nucleotide labels and frequencies of repeated words are absent. Site multiplicities, which affect the objective, are retained. The input suffices to check these allocations and local budgets. It cannot be used to count named trees.

The verifier recomputes the 7,841 observed four-site supports and the attainable budget thresholds. At each triple of caps it begins at the largest failing fourth cap. One separating price excludes every smaller fourth cap. Otherwise it requires an exact midpoint, records that exception and continues down. A cap of eight or more has no effect on feasibility. To exclude a whole range of such charges with one inequality, the separating price must have zero weight on that coordinate. The scan tests this explicitly. All 110 physical occurrences are recovered without reading a list of exceptional quartets.

For each exclusion, `packing` gives zero-based row indices and positive integer multipliers. Each `price` gives four physical addresses, four weights and one multiplier. The verifier derives the minimum on the actual support, subtracts the fixed charges and free floors, and rounds up. It checks all 1,279 such terms, chooses the denominator from the free loads and requires a strict contradiction at 253 excess. Every condition has to be covered exactly once or isolated by one of the two integer witnesses. Both witnesses must pass every original inequality and all 19,190,604 other physical quartets. The check used about 2.4 CPU seconds here, excluding compilation.

To check the input against the original observations and receipts as well, run

~~~bash
bash tests/topology_family/a38_verify.sh --audit ../ogi-phylo-results
~~~

The [exporter](../tests/topology_family/a38_packet.py) derives the model again from the R21 witness, proof and pinned A7 and A18 inputs. It reads the A38 packing receipts and selects one positive exclusion per eliminated condition. The driver requires byte equality with the compact input. It then [tests 16 corruptions](../tests/topology_family/a38_packet_test.py) directly on the native verifier, bypassing the digest. The mathematical guarantee concerns the supplied model. The archive comparison establishes its connection to d10. This comparison also passed with a separate results root containing only the [twelve required files](../tests/topology_family/a38_inputs.sha256), about 17 MiB. Keep their relative paths.

## Deleting a physical tip

Each d10 selection reduces to a [minimal case](S38-vectors.md#minimal-midpoint-obstructions) when we choose one tip per nonreference word. Restore repeated words to see what the deletions cost on the actual 297 tips. A word disappears only after its last copy goes. Word zero remains at the fixed reference.

| Selection | Nonreference words | Named trees tested | Names at the two endpoints | Single-tip deletions that restore feasibility |
|---|---:|---:|---:|---|
| 162, 459, 591, 619 | 7 | 10,395 | 13 each | 38, 50, 135 |
| 306, 336, 471, 546 | 8 | 135,135 | 65 each | 17, 36, 85, 93 |

The [indices](A38-B38/s38-sites-physical-cores.tsv) start at one in the sorted d10 observations. The names and endpoint counts refer to the reduced supports. The single-tip deletions refer to the physical alignment and restore feasibility only for that projection at the displayed caps. No observation is removed in the score or population runs.

## Why there are only two

**Model.** The 199 informative physical columns belong to 180 pattern classes. On a given tree a simultaneous renaming of states does not change a site's optimal cost. Let $x_i$ be integer excess at representative $i$, with $m_i$ copies. The base is 375 changes, so require $\sum m_i x_i=253$, $x\ge0$ and all 6,007 rows $Ax\ge b$. For excluded cases we may allow the sum to be smaller. The binary screen uses the 148 eligible physical columns, which reduce to 129 representatives. The full allocation still pays every copy and satisfies the original nonbinary rows.

**Exhaustion.** The [four-site calculation](S38-vectors.md#why-fractional-budgets-need-more-prices) proves that a failure invisible to all local linear prices has to be one of 291 midpoint cases. Any cap larger than eight can be clipped for feasibility. In particular a failure at a cap above eight must already fail on the other three coordinates. A tree on those three projections can always be extended by the fourth binary coordinate for at most eight changes, one at each three-bit word.

| [Incidence](A38-B38/s38-sites-incidence.tsv) | Supports admitting a midpoint | Selections at these supports | Possible midpoint conditions |
|---|---:|---:|---:|
| d2 | 55 | 209 | 252 |
| d6 | 160 | 4,008 | 5,402 |
| d10 | 22 | 96 | 110 |

Expand each [physical d10 address](A38-B38/s38-sites-addresses.tsv) into equalities on the four representatives. There are 108 distinct conditions. The [original continuous relaxation](A38-B38/s38-sites-packing.tsv) already excludes 41, covering 43 of the physical occurrences. Each of the remaining 67 has a rational feasible allocation.

**A price with one or two terms left.** Fix the charges of a candidate midpoint. Pick three of them and a new site, or two and two new sites. Let $F$ be the selected fixed sites and $J$ the new ones. Use a valid four-site lower price $p$ with minimum $M$, coefficients between zero and four and a common positive coefficient $q$ on $J$. Then

$$
\sum_{j\in J} x_j \ \ge\
\left\lceil\frac{M-\sum_{i\in F}p_i c_i-q|J|}{q}\right\rceil .
$$

Retain the strongest resulting bound per new site or pair. A zero coefficient includes a proper projection. The [projection code](../tests/topology_family/a38_projection.py) verifies the four-site minima, the actual words and the rounding. For the last pass only pairs improving the two single bounds and the incompatible-pair charge need to be added.

| [Comparison](A38-B38/s38-sites-conditional.tsv) | Cases tried | Excluded in this comparison | Remaining |
|---|---:|---:|---:|
| One new site, unit prices on subsets | 67 | 25 | 42 |
| One new site, weighted, no rounding | 67 | 38 | 29 |
| One new site, weighted, rounded | 67 | 62 | 5 |
| Keep the rounded prices and add pairs on the five survivors | 5 | 3 | **2** |

The first three rows start from the same 67 conditions. The last three exclusions concern sites 328, 420, 452, 458 and 591 in different combinations. For instance, fixing charges of two at 328, 420, 452 and 591 gives a one-site relaxation at roughly 252.89737 excess. The pair calculation proves at least 253.16675. All five final conditions have explicit pricing records. The two that remain have the integer witnesses above.

**Verification.** Store a rational feasible vector and a nonnegative packing for each relaxation. For a fixed set of excesses $x_F=f$, let $y\ge0$ be the numerators of the packing and $l=A^\top y$. Choose $D$ so $l_i\le Dm_i$ on every free coordinate. Then
$$
D\sum_i m_i x_i \ \ge\ b^\top y+\sum_{i\in F}(Dm_i-l_i)f_i .
$$
A right side above $253D$ eliminates the condition. The verifier checks all primal inequalities, unrestricted-precision integer loads, the denominator and a primal–dual gap at most $10^{-4}$. It also reconstructs the [additional rows used with positive multipliers](A38-B38/s38-sites-condition-prices.tsv). The raw primal and dual certificates live in `scores/s38-midpoint-{base,conditioning,extra}.tsv`. The [damage checks](A38-B38/s38-sites-damage.tsv) alter targets, denominators, charges and packing rows on both sides of the decision. All ten must fail for their stated reasons. Optimizer termination status earns no credit.

**A weaker alternative.** Six [seed allocations](A38-B38/s38-sites-allocations.tsv) at 628 reach a midpoint but also have 9,594 other rejected selections. Pricing these yields [104 distinct projected inequalities](A38-B38/s38-sites-separators.tsv) after restoring representative addresses. Installing all 104 on the original relaxation takes the [excluded conditions](A38-B38/s38-sites-extended.tsv) from 41 to 43. The stronger conditional calculation above starts from the original 6,007 rows independently of these additional inequalities.

## A shorter replay

A repeated binary pattern contributes no new four-site condition when its copies have the same budget. One feasible labeling can be copied to every occurrence on the same local tree. Enumerate the two-, three- and four-element subsets of the 129 representatives once. Keep only the positive facets on each support. Zero coefficients were handled at smaller subsets.

| [Price work](A38-B38/s38-sites-sparse-cost.tsv) | Subsets visited during setup | Prices per allocation |
|---|---:|---:|
| Pairs | 8,256 | 857 |
| Triples | 349,504 | 11,484 |
| Quartets | 11,009,376 | 184,386 |
| Total | 11,367,136 | **196,727** |

The [native comparison](../tests/topology_family/a38_screen.cpp) streams the supports over all plans in one batch. The [reader](../tests/topology_family/a38_screen.py) applies the two disjunctions and verifies equivalence to the full binary scan. Without collapsing repeats, 228,675 d10 physical quartets carry 240,100 [positive four-site facets](A38-B38/s38-sites-linear.tsv). These counts measure different operations. Computing the support and looking up the full joint result are costs of the direct method. Constructing the price list, checking the unconditional bank, reading prices and testing disjunctions also cost work.

Both methods agree on [all 156 allocations at 628](A38-B38/s38-sites-sparse.tsv). The prices reject 25 of the original 148 offers and all six new seeds. The disjunctions alone reject the final two examples. The other 123 historical offers pass. Each still needs joint evidence across larger regions. No parent is retired or counted twice on this basis.

Run [the campaign driver](A38-B38.md#replay) for the complete check. The small suite verifies the universal price geometry without the d10 archive. The full check includes the conditional certificates and both physical comparisons.
