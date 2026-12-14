# Mixing site and genotype charges on unrestricted trees

[Saved proofs](hybrid.json) · [Exact verifier](hybrid.py) · [Discovery](hybrid_search.py) · [Optional bounded separator](hybrid_separator.cpp) · [Modular integer cuts](hybrid_refine.py)

[Native version 5 replay](NATIVE-AB.md#b-unrestricted-lower-bounds) now checks these historical proposals and the stronger d4 proof. The tables here record the offline discovery experiments.

**The unrestricted lower endpoints rose to 10,996 on d1, 7,858 on d3 and 10,663 on d4.** These are offline extensions of verified native premises. The attained upper endpoints are unchanged. The gains over the [previous incidence calculation](incidence.md) are 8, 32 and 56. Most of the gain came from repricing individual genotype occurrences to find new rank inequalities. On d3, integer rounding of selected combinations of inequalities provably added one point beyond the optimum of the same continuous packing.

| Input | [Automatic native](bound-history.md) | By genotype | Initial mixed | Python passes | Wider passes | Pooled | With integer cuts | Upper |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| d1 | 10,962 | 10,988 | 10,990 | 10,991 | 10,996 | 10,996 | **10,996** | 11,870 |
| d3 | 7,771 | 7,826 | 7,831 | 7,846 | 7,857 | 7,857 | **7,858** | 9,364 |
| d4 | 10,565 | 10,607 | 10,607 | 10,661 | 10,654 | 10,663 | **10,663** | 14,229 |

The two searches start from the same initial bank. Pooling keeps localized rows with positive mass from the last Python pass and all wider checkpoints, then solves again. The narrower search supplied useful d4 rows even after seven wider passes. Width alone orders the searches poorly. The last column before the upper is the saved certificate, with exact objectives $10996$, $10773305/1371$ and $28713194/2693$ before rounding up.

The mixed and integer passes on d2, d6, d7, d8 and d10 yielded respectively 488, 838, 4,200, 2,206 and 602. Retain the stronger endpoints 490, 839, [4,207](residue.md), 2,212 and 604. We did not run the additional rank searches there. These are exploratory runs with different allowances.

The scope is every topology on the pinned original observations. TOTAL charges unit substitutions at original sites and includes the edge to a fixed reference unary ancestor. Internal labels are free. The runs use the eight archived d1–d10 Sources with structural partitions. The two exact cases d5 and d9 ended before that stage. Startmat uses the [separate shell and complement construction](shells.md).

## One shared capacity calculation

For original site $s$, let $b_s$ be the number of observed states including the reference, minus one. For any labeled tree write $y_s$ for changes above $b_s$. For a block $B$ of the archived disjoint partition, $L_B$ is its **unconditional** projected lower bound and $d_B=L_B-\sum_{s\in B}b_s$. Let $e_{Bg}$ count the connected occurrences of its observed genotype $g$ beyond the first. All $y$ and $e$ are nonnegative integers.

Use a single system of inequalities $Cz\ge h$ on $z=(y,e)$. Its four initial row types have separate justifications.

* **w.** The original native weighted bank supplies checked inequalities on $y$. Each row, including those absent from the archived winning selection, is independently checked in the [native bank verifier](../../src/topology_certify_verify_banks.cpp#L391).
* **c.** A verified structural clause on distinct blocks requires $x_B\ge a$ or $x_D\ge b$ for block excess $x_B=\sum_{s\in B}y_s-d_B$. Since both excesses are nonnegative, $x_B/a+x_D/b\ge1$. Expand it into site coefficients, including the constant terms on the right. This retains asymmetric costs.
* **b.** The [occurrence argument](incidence.md) gives $\sum_{s\in B} y_s-\sum_g e_{Bg}\ge d_B$. Identifying equal observed labels after contracting connected constant regions saves at least one unit per extra occurrence. A conditional scaffold floor could fail on the modified tree.
* **m.** For selected projected blocks and selected observed labels, reconstruct all distinct observed tuples using those labels. The one-hot incidence matrix has one row per block and label, and one column per distinct tuple. Each lost dimension when identifying occurrence rows costs at least one merge. Hence the sum of the incident $e_{Bg}$ is at least the nullity. The independent replayer uses sparse column elimination over $\mathbb F_2$.

Assign nonnegative rational masses $q$ to rows. Write $c=(\mathbf 1,\mathbf 0)$ for the objective coefficients on $(y,e)$. Verify **all** residual prices $r=c-C^\top q\ge0$. This includes the negative occurrence coefficients of the b rows. Equivalently a site can spend at most one unit in weighted, clause and block rows together. An occurrence can spend only the amount released by that block's b row. A proof may also supply other verified inequalities on $z$, with their actual signed coefficients included in the same capacity check.

For integer trees, with $D=\sum_s b_s+q^\top h$,

$$
\mathrm{TOTAL} \ \ge\ D + r^\top z + q^\top(Cz-h).
$$

Equality holds when no cost is spent on sites constant in the observations. Dropping such cost is safe. Thus $\lceil D\rceil$ is a lower bound. Pure site and pure incidence packings are special cases. In the latter, assign the block row the capacity remaining after all clause loads on that block. Combining a previously rounded whole lower endpoint additively with another proof would violate this accounting.

## Let observed prices direct the next rank calculation

The LP serves two purposes. Its packing proposes proof masses. Its opposite solution assigns tentative nonnegative costs to individual site and occurrence variables. A low current cost of many labels suggests a specific place to test a new rank inequality.

For each tested set of blocks, order distinct observed tuples by the sum of the proposed prices of their labels. Eliminate their one-hot columns over the binary field. Each dependent column gives a fundamental circuit. Every chosen subcollection of these circuits is independent as a collection of null vectors, since each has a different nonpivot column. Offer its combined cardinality as a debit on the **union** of touched labels. This can uncover a violated inequality even when each constituent circuit is already affordable in isolation. Prune a circuit when the labels exclusive to it cost more than one. The Python version additionally tests a union of individually cheap circuits. This is a separation heuristic. The replayer reconstructs the entire induced table for every selected term and never uses a floating price to assert a rank loss.

Initialize from [the previous selected incidence terms](incidence-cuts.json) and all available native weighted, block and structural clause rows. Include each archived positive rank pair. Order the additional pool by incident rank sum, distinct labels and ID. The wider C++ search used leading pools of 30, 40, 50, 62, 75, 90 and 105 blocks for triples. Starting on pass three it also tested quadruples among 20, 23, 26, 29 and 32 leading blocks. Reprice the enlarged bank between passes. The proposer is limited to 1,024 observations including UA and arity four. Its subprocess supplies candidates only.

## Turning modular disagreement into a reusable integer inequality

The [earlier residue DP](residue.md) charges unavoidable slack **after** choosing one rational packing. An alternative is to produce a new valid inequality and solve for all masses again.

Clear denominators in each candidate row separately. Choose a divisor $p>1$ and nonnegative integer multipliers $m_j$. If the combined inequality is $az\ge b$, then

$$
\sum_i\left\lceil a_i/p\right\rceil z_i\ \ge\ \left\lceil b/p\right\rceil.
$$

This is a Chvátal–Gomory cut. The left side is integral and dominates $az/p$ coordinatewise because every variable is nonnegative. Round **up even for negative coefficients**. The fifth proof type, **g**, supplies its divisor and ingredient rows. The checker recomputes all ingredients, clears their denominators, reconstructs the rounded inequality and charges its full capacity. One round of ingredients is sufficient for the examples here.

To find useful cuts, restrict nearly tight rows to positive coordinates of the current numerical minimizer and eliminate them modulo a small prime. A dependence canceling those columns with nonzero right side is promising. Normalize its right side to residue one. For an exact tight dependence the new left side does not rise at the current point, while the right side rises by $(p-1)/p$. Also try intermediate elimination steps if their estimated rounding cost is smaller than that gain. Recover nonnegative multipliers as least residues. Always reconstruct the **full** rows for replay, including coordinates that looked zero. We tested primes 2, 3, 5, 7, 11 and 13, with at most twelve ingredient rows in one proposed cut.

**A matched control separates the arithmetic gain on d3.** For the 5,131 pooled rows the [control file](hybrid-control.json) supplies both a rational packing and a nonnegative rational vector $z$ satisfying every row. The [checker](hybrid_control.py) verifies their objectives coincide at $12476899/1588$, which rounds to 7,857. The vector only witnesses feasibility in this relaxation. It makes no claim about trees. The checker also verifies that all ingredients of the final proof are present in this same bank with at least the claimed strength.

One pass adding 101 rounded rows reached $196446/25$, already above 7,857. The saved proof after three passes uses 113 native weighted rows, 114 block rows, 113 incidence rows and six rounded rows. Three rounded rows combine site inequalities modulo two. Two combine incidence inequalities modulo two. The last combines eight incidence inequalities modulo three. On d4 one rounded row combining twelve incidence rows improved the rational value without changing the integer floor. The d1 certificate used no rounded rows.

## What the remaining capacity implies

At target $T=\lceil D\rceil$ a variable priced above $T-D$ must be zero. After multiplying a row by its denominator its integral slack has price equal to the row mass divided by that denominator. Any slack above the same price threshold must also vanish. All these conditions must hold simultaneously. They expire at a higher cutoff. The [replay results](hybrid.txt) report counts for the active sites, occurrence variables and tight rows, respectively. Counts describe necessary conditions on trees at the displayed hybrid target. A previously stronger certificate can already have excluded such a target.

The replay also enforces the scaled equations on the same ledger modulo 2, 3 and 5, including the slack variables. Reduction can only lower residual cost. Take the maximum of those additional charges and round the adjusted total once. Never sum overlapping prime charges. A cap leaves the rounded rational bound usable. In this replay the only nonzero charge was $13/1371$ modulo three on d3 at a peak of three states. It fit inside the rounding margin. No integer endpoint increased. The next use for the forced zeros is to restrict omitted-split and joint placement tests at that cutoff.

## Replay and limits

From the checkout root, with the trusted sibling archive available, run

```sh
python3 -B docs/atg/hybrid.py --native
python3 -B docs/atg/hybrid_control.py
```

This checks input and receipt hashes, named observations, block membership, the archived verifier digest and both native endpoints in fresh processes. The new mixed proof is verified separately in Python. Omit `--native` to reuse the previously checked native premises. Neither mode requires SciPy. A native verifier needs new row support to accept these endpoints directly.

The script also enumerates 98,304 tiny tree assignments. It checks every rooted binary shape on three named tips, all binary observations on three sites and all internal binary words with fixed reference 000. It verifies site, block, mixed and occurrence inequalities on each assignment. A required-clade counterexample and rejection tests for overloaded site and occurrence capacities guard the main failure modes.

A short arithmetic rerun needs NumPy and SciPy (tested with 2.5.5 and 1.18.1 respectively). Starting from the frozen d3 pool, the first pass again returned $196446/25$. Different row order can change later rational choices.

```sh
out=$(mktemp -d)
python3 -B docs/atg/hybrid_refine.py --passes 1 --out "$out/cut.json" docs/atg/hybrid-control.json
python3 -B docs/atg/hybrid.py --proof "$out/cut.json" d3
```

To search again from earlier incidence results, also use a C++20 compiler. The example runs serially. The output directory must be fresh. The proposer uses HiGHS dual simplex and reconstructs rational masses from tight constraints or clips approximate masses to remaining capacities. Solver and tie choices can change the selected supports. The saved proofs above give deterministic replay without repeating discovery.

```sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 BLIS_NUM_THREADS=1 NUMEXPR_NUM_THREADS=1
out=$(mktemp -d)
mkdir "$out/fast"
g++ -std=c++20 -O3 -march=native docs/atg/hybrid_separator.cpp -o "$out/sep"
python3 -B docs/atg/hybrid_search.py --out "$out/other.json" d2 d6 d7 d8 d10 d1
python3 -B docs/atg/hybrid_search.py --out "$out/d3.json" --passes 6 d3
python3 -B docs/atg/hybrid_search.py --out "$out/d4.json" --passes 5 d4
python3 -B docs/atg/hybrid_search.py --out "$out/wide13.json" --helper "$out/sep" --checkpoint "$out/fast" --passes 6 d1 d3
python3 -B docs/atg/hybrid_search.py --out "$out/wide4.json" --helper "$out/sep" --checkpoint "$out/fast" --passes 7 d4
python3 -B docs/atg/hybrid_refine.py --out "$out/fresh.json" "$out"/fast/*.json "$out/other.json" "$out/d3.json" "$out/d4.json"
python3 -B docs/atg/hybrid.py --native --proof "$out/fresh.json"
```

The wider loops reported approximately 28, 55 and 161 CPU seconds respectively for d1, d3 and d4 through the last LP solve. These figures omit initial archive reading, the separate Python passes, final serialization, pooling, integer refinement and independent checking. No end-to-end speed comparison follows.
