# A25 · Which integer cuts survive repricing on d10?

**At the cap of 628, historical conflicts priced on their new domains excluded 183 of the first 768 A24 addresses. Integer cuts added nine exclusions on the first 96, and adaptive rounds added five more.** These 197 addresses account for 17.246% of A24 effective mass before overlap with the other A25 searches. This is a local exclusion ledger. The [campaign assembly](A25-B25.md) owns the joint result. There is no global bound increase from this experiment alone.

The hardest newly closed example was rank 70. All 827 sampled cuts of derivation depth at most two admit an exact feasible LP point at or below 628. The 864 sampled cuts of depth at most three give an integer-checked price of

\[
 6{,}280{,}001{,}419{,}087/10{,}000{,}000{,}002>628.
\]

The original strict receipt used a depth-four cut. Removing those deepest cuts and refitting still works. This measures the value of depth **within the sampled family**. It leaves open whether a different shallow cut could suffice.

## Population and authority

The address order is decreasing effective size with ties broken by `(box, piece, path)`. The [input driver](../tests/topology_family/a25_modes_base.py) pins A24 `leaves-16.tsv`, `origins-16.tsv` and `filters.tsv`. It prices the first 768 regions against the signed d10 projection bank and 1,705 pair or triple offers previously bought in A23 and A24. The 768-address transfer screen is a bounded prefix. The primary panel was fixed at the first 96.

Each offer must pass the destination support test. A separate exact join over the surviving clade options checks every used conflict, including every conflict used as a lift premise. A simplex basis may persist across roots. No root inherits another root’s price or signs. The integer checker reconstructs site multiplicities, required zero coordinates, conditional row upgrades and unary floors. It rejects any dual overspend. A strict exclusion requires an integer numerator greater than 628 times its denominator. On the weak side the checker validates a feasible point on a grid of denominator \(10^9\), including all enabled zero-price inequalities. Such a point establishes feasibility in the stated relaxation only.

There were nine transfer exclusions in the first 96. Two other addresses had no candidate in this bounded search. All remaining 85 had violated lifts. The [seal](A25-B25/d10-modes-seal.sha256) binds the population receipts, proposed rows, ranking code and purchase orders before any new lift prices. Historical offers and current LP points are visible to every arm. The subsequent repeated rounds and removal controls are exploratory.

## From unequal supports to checked integer lifts

The [pair and two triples](A24-modes.md) were the motivating case. Write a signed relaxation as \(a_j x\ge b_j\), with integral coefficients and integral site excesses. The [generator](../tests/topology_family/a25_lift.py) searches nearly tight rows modulo \(p=2,3\). For multipliers \(0<t_j<p\), it verifies that \(\sum_j t_j a_j\) is componentwise divisible by \(p\) and \(\sum_j t_j b_j\) has nonzero residue. The new inequality is

\[
 \left(\frac{\sum_j t_j a_j}{p}\right)x
     \ge \left\lceil\frac{\sum_j t_j b_j}{p}\right\rceil .
\]

Signed modular elimination supplies proposals. The proof always uses **nonnegative** integer multipliers, including the representative 2 for minus one modulo 3. Coordinates at their current unary floor can be omitted from pivoting and restored by adding enough copies of the corresponding floor row. One cannot simply fix them at the observed value. All rows are checked by fresh integer summation.

Three pivot orders prioritize price, slack with support size, or deterministically perturbed slack. The search caps intermediate pivot supports at 12 before unary completion, tests both nonzero ternary scalings and retains each distinct violated coefficient vector and right side once. The [first menus](A25-B25/d10-modes-faces.tsv) contained 9,858 binary and 9,546 ternary lifts. Of these 19,318 used at least two support sizes among the source rows, excluding the added unary floors. The small exhaustive control recovers the A24 unequal-support construction and tests ternary multiplication, divisibility and invalid proofs.

## Forecasting reoptimized prices

All arms buy up to one or eight rows from the same local offers. Small menus saturate. The common full-menu control buys every offer. The fitter translates by unary floors, removes fixed zeros, drops dominated duplicates and maps prices back to the original indices. Identical subsets share a solve. Warm pivots depend on order. This experiment compares purchase counts and reports total work, without claiming equal running times.

* **Direct** sorts by the current violated amount \(v=b-ax\). **Efficacy** divides it by \(\|a\|_2\).
* **Modular** uses the guaranteed exchange price. If the source dual prices are \(y_j\) in integer units, replace \(t_j h\) of each source by \(p h\) copies of the new row, with \(h=\min_j\lfloor y_j/t_j\rfloor\). The increase is \(h(p-r)\), with \(r\) the right-side residue. Unary prices are the unused column capacities. The tie score replaces the bottleneck by the ratio of summed prices to summed multipliers. Only 46 rows had a positive guaranteed exchange, and just two exceeded ten integer price units. The secondary score therefore dominates this comparison.
* **Spectral** uses near-tight normalized row normals \(u_j\), current relaxed slack \(s_j\) and checked price in objective units \(q_j\). It diagonalizes \(G=\sum_j(1+q_j)(1+16s_j)^{-2}u_j u_j^T\). The score \(v/\sqrt{a(G+I/64)^{-1}a^T}\) is the smallest local quadratic displacement needed to repair that violation, expressed as a norm. This is a forecast. Only the subsequent exact audit can certify a result.
* **Random** uses one deterministic shuffle per address. Ties use support count and canonical cut ID.

| Method | Strict at 1 | Strict at 8 | Beats / loses to direct at 1 | Beats / loses at 8 |
|---|---:|---:|---:|---:|
| Direct | 5 | 5 | — | — |
| Efficacy | 3 | 6 | 18 / 31 | 29 / 14 |
| Modular | 3 | 4 | 25 / 44 | 25 / 43 |
| Spectral | 4 | 5 | 26 / 12 | 22 / 22 |
| Random | 1 | 4 | 16 / 59 | 35 / 37 |
| All offers | 9 | 9 | — | — |

A [win](A25-B25/d10-modes-outcomes.tsv) requires one reoptimized lower price strictly above the other arm’s checked feasible cost. Overlapping intervals and two strict outcomes without a weak witness are unclassified. The spectral singleton improves the LP on more head-to-head comparisons than it loses, while missing a strict direct success and adding none. At eight rows its wins and losses balance. Efficacy adds rank 8. Ranks 48, 83 and 94 require the pool among the tested menus. Each pooled lower price exceeds the corresponding initial feasible cost. There are too few strict events here to infer a transferable policy ranking.

## Adaptive cuts and what was necessary

[Follow-up](../tests/topology_family/a25_lift_chain.py) starts with the 24 largest post-pool lower prices still admitting a weak witness. At each address re-separate at most four times. Previously checked lifts become eligible premises on that same address. Every dependency must point backward. A depth-one cut uses only the original signed bank, licensed offers and floors. Each additional level is one plus the maximum depth of its premises.

Two addresses offered no further cuts. The [57 additional solves](A25-B25/d10-modes-chain.tsv) tested 3,690 new cuts, including 3,118 derived from earlier lifts. They [closed five more addresses](A25-B25/d10-modes-closures.tsv). The [removal controls](A25-B25/d10-modes-ablation.tsv) refit with every discovered cut up to each tested depth, even if a shallow cut was discovered late.

* Rank 52 closed with depth one. Rank 60 also admits a depth-one receipt after refitting. Ranks 62 and 82 need depth two in these menus. Rank 70 needs depth three.
* Retaining only equal-sized non-unary premises on the nine strict first-wave addresses preserved three exclusions. The other six admit relaxed feasible points. Three of the six had no such uniform proposal at all. This ablation changes the size of the menu and does not isolate a causal benefit at equal budget.

The practical next comparison is sequential. Reprice the best direct row, then test whether the spectral displacement of the remaining rows predicts **additional** improvement after that move. Include efficacy and direct reseparation, and charge construction of the new Gram matrix. Rank 70 motivates keeping a short checked dependency history for all arms.

## Reproduction

The [offline driver](../tests/topology_family/a25_modes.sh) uses the [A25 archive](../../ogi-phylo-results/larch3-A25-B25.utnRMJaI/modes/) and its upstream inputs. The [main workload](A25-B25/d10-modes-work.tsv) was 1,646 solves and 283,245 pivots. The 16 removal controls added 6,820 pivots. The archive uses Python 3.11.15, NumPy 2.4.6 and SciPy 1.17.1. Exact replay needs no LP solver. The production library and tool are unchanged.

```bash
data=$(realpath ../ogi-phylo-results)
out=$(mktemp -d)
PYTHON="$data/larch3-A24-B24.zSsgzIxi/integration/fit" \
    tests/topology_family/a25_modes.sh replay "$data" "$out"
cmp "$out/report.sha256" publication/A25-B25/d10-modes-report.sha256
```

The replay reconstructs the source bank, validates the sealed menus and prices, recomputes the signed exclusion join and writes [result hashes](A25-B25/d10-modes-report.sha256). To regenerate proposals in a fresh directory, use stages `controls base seal prices chain ablate report` in order with `A25_REFIT=1`. For ranking alone use `A25_RERANK=1` at `seal` after `base`. Numerical builds can affect reproducibility. A separate integer replay reproduced all 17 report hashes, including the exclusion ledger. The small controls checked 660 satisfying assignments and rejected 12 malformed derivations. A repeated fit of the primary 96 initial prices matched byte for byte. The later fits were acquired once.
