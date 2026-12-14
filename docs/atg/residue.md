# Residue trellises and a missed packing opportunity

**Repricing existing rows improved three native bounds.** While looking for modular obstructions I found better rational packings in the private native receipts. With the new weights, explicit structural proposals and ordinary cutoff discovery, the unchanged native producer and a second native verifier established three stronger unrestricted TOTAL intervals. The residue DP itself recovered prior parity gains. It supplied no additional units to these three new native proofs.

## New planned runs

Each row uses the archived Source, one worker and the original per-command producer limits. D1 received 24B work, 1 GiB and 80 s. D8 received 12B, 4 GiB and 40 s. Other cases received 12B, 1 GiB and 40 s. Independent replay used 120B work, the same byte ceiling and 120 s. [Historical automatic runs](../../../ogi-phylo-results/topology-native-port.XbBPZMJT/REPORT.md) gave the first lower column. The third column shows the rational objective before rounding. Each final interval links to the independent verification. The UA contribution was zero throughout this table.

| Source | Automatic lower | Repacked | Structural lower in new run | Excluded cutoffs | Verified interval | Change |
|---|---:|---:|---:|---|---|---:|
| d1 | 10,962 | 10,961 | 10,961 | 10,961–10,964 | [10,965–11,870](../../../ogi-phylo-results/atg-residue.gleyu9KM/d1-discover/verify.stdout) | +3 |
| d3 | 7,771 | 7,775.5 | 7,772 | 7,776–7,777 | [7,778–9,364](../../../ogi-phylo-results/atg-residue.gleyu9KM/d3-discover/verify.stdout) | +7 |
| d4 | 10,565 | 10,563 | 10,564 | 10,564 | [10,565–14,229](../../../ogi-phylo-results/atg-residue.gleyu9KM/d4-discover/verify.stdout) | 0 |
| d7 | 4,205 | 4,199.5 | 4,198 | 4,200–4,206 | [4,207–4,247](../../../ogi-phylo-results/atg-residue.gleyu9KM/d7-discover/verify.stdout) | +2 |
| d8 | 2,212 | 2,206 | 2,206 | 2,206–2,211 | [2,212–2,217](../../../ogi-phylo-results/atg-residue.gleyu9KM/d8-discover/verify.stdout) | 0 |

These are **second passes with supplied plans**. Preparing the plans consumed the historical discovery output and an offline LP solve outside the new command's allowances. No speedup or automatic-discovery improvement follows. Every new interval remains open. D7 reached its work limit during refinement after sealing the improved bound. Verification accepted all five results. Without the `discover` directive, the current [cutoff loop](../../src/larch3_topology_certify.cpp#L635) stops after two attempts. Those plans verified [10,963 on d1](../../../ogi-phylo-results/atg-residue.gleyu9KM/d1/verify.stdout) and [7,778 on d3](../../../ogi-phylo-results/atg-residue.gleyu9KM/d3/verify.stdout).

To separate the benefits of reusing proposals and changing the weighted slate, I repeated the three positive runs with the same structural plan, `discover` and limits, substituting the original `weight_selection` rows. The [d1](../../../ogi-phylo-results/atg-residue.gleyu9KM/d1-selected/verify.stdout), [d3](../../../ogi-phylo-results/atg-residue.gleyu9KM/d3-selected/verify.stdout) and [d7](../../../ogi-phylo-results/atg-residue.gleyu9KM/d7-selected/verify.stdout) controls verified 10,962, 7,773 and 4,206. Repacking gained **3, 5 and 1** beyond these matched controls. D3's old parity banks were omitted from the control, as their score was already dominated by the structural floor. Add `--selected` to the plan command to repeat these controls.

The [native polishing pass](../../src/topology_certify_weighted.cpp#L1741) limits a neighborhood to 144 variables, starting with at most 80 offers and 10M work. The five successful proposals used 179, 146, 39, 129 and 56 positive rows respectively. A support of 179 alone does not establish that the cap caused the shortfall, since the current code also fixes rows outside its neighborhood. The opportunity is to let distant exchanges compete for capacity. Use a sparse proposal solve per connected component, retaining exact [weighted checks](../../src/topology_certify_weighted.cpp#L551) and [bank replay](../../src/topology_certify_verify_banks.cpp#L391). When several slates tie, prefer those exposing more independently priceable split arms. Charge the solve and portfolio comparisons inside the native request for a future automatic trial.

## The arithmetic test

Let the distinct-state floor be $B$ and the nonnegative integer site excesses be $x$. For a selected bank of checked rows clear each row's denominators to get $Ax\ge b$, dividing its packing weight by the same scaling factor. For the resulting weights $\lambda\ge0$, check $c=\mathbf1-A^T\lambda\ge0$. With integer row slacks $u=Ax-b\ge0$, the exact identity is

$$
\mathrm{TOTAL}=B+\lambda^Tb+c^Tx+\lambda^Tu.
$$

For a prime $p$, minimize $(c,\lambda)^Tz$ over $z\in\{0,\ldots,p-1\}^{n+m}$ satisfying $[A\mid-I]z=b\pmod p$. Every actual tree gives a feasible residue vector by reducing $(x,u)$ coordinatewise. Its cost cannot increase because prices are nonnegative. Thus the optimum $d_p$ is a safe extra charge. Take $\lceil B+\lambda^Tb+\max_p d_p\rceil$. Adding different primes' charges could count the same unit twice. Averaging valid slates before this calculation is safe by linearity and makes rows from different slates participate simultaneously.

For the matrix $M=[A\mid-I]$, a prefix of columns $L$ can supply only syndromes in $\operatorname{im} M_L\cap (b-\operatorname{im} M_R)$, where $R$ is the suffix. This nonempty affine intersection has

$$
p^{\operatorname{rank} M_L+\operatorname{rank} M_R-\operatorname{rank}M}
$$

states by the dimension formula. Equivalently this is the flattening rank for the affine code in the [Gaussian cut formula appendix of Arithmetic tensor geometry](https://github.com/openai/math/blob/main/preprints/Arithmetic-tensor-geometry-December-11-2026/build/main.tex#L6991-L7048). ATG gives a geometric average of log ranks. Here the **peak** limits the DP. A future planner can minimize the peak across candidate orders using the rank formula directly. No conjecture about the asymptotic spectrum is needed for this finite result.

[residue.py](residue.py) eliminates free columns by quotienting their span, merges equal residual columns at the cheapest price, and splits the remaining incidence graph into components. To see the merge, the least residue of a sum never exceeds the sum of its least residues and one cheapest column can take the whole residual amount. Within each component the DP keeps the cheapest prefix for each remaining syndrome that the suffix can supply. It uses exact fractions, skips zero targets, and discards a prime's answer on exceeding 4,096 states. The [existing native parity search](../../src/topology_certify_weighted_congruence.cpp#L206) tests a tight integer face. The proposed DP also prices slack above a rational face. It certifies only a relaxation of the shared-tree problem. If a checked integer allocation already attains the proposed cutoff on these rows, add new scoped facts or switch to connector reasoning.

## Tests and scope

* On two disjoint copies of a complete graph on four sites, require $x_i+x_j\ge1$ for each edge with weight 1/3. The rational total is 4. Every binary coloring leaves at least two monochromatic edges per copy, each with odd slack. The mod-2 charge is 4/3 and rounding yields 6. Ordinary vertex cover also solves this control.
* In two disjoint four-variable groups, require every three-variable sum to be at least one, at weight 1/3. The rational total is 8/3. The four slacks per group sum to 2 mod 3, giving a charge of 4/3 and a result of 4. This is an algebraic control. No claim is made that these rows arise in a particular Source.
* All 120 seeded small rational models matched exhaustive residue enumeration. On [historical d3](../../../ogi-phylo-results/topology-certify.lD1gEaw1/native-multiblock/full-proof-cutoff-dec10/REPORT.md) the four-slate average gained 1/4 at prime 2, enough for 7,747 → 7,748. Three later native d3 parity slates gained 2/3 for 7,736 → 7,737. These reproduce previously known exclusions.
* [The full screen](../../../ogi-phylo-results/atg-residue.gleyu9KM/screen.txt) covers all 12 native inputs. D5, d9 and both Startmat receipts have no weighted bank. D2, d6 and d10 stayed at 488, 838 and 602 on both selected and repacked slates, below their existing final floors. The other five improved their rational objectives and were taken through new native runs. On d3 and d7 the mod-2 charge of 1/2 only matched ordinary ceiling. The mean of four LP proposals gave the same rounded objectives. Primes 3 and 5 produced zero gain on all tested archival slates. The next test should use fresh overlapping scoped rows, especially among surviving one-spend cases.

## Reproduction

Run from the repository root with the sibling results archive in place. The default tests and panel use Python's standard library. Historical replay also imports repository proof tools and follows absolute archived pins. Repacking used NumPy 2.5.5 and SciPy 1.18.1 with HiGHS dual simplex. Floating proposals are rationalized and clipped to exact remaining capacity before any comparison. The first unperturbed proposal feeds the native plan. Three small objective perturbations are used only for the average diagnostic. No LP optimality claim depends on them.

```sh
python3 -B docs/atg/residue.py --panel --historical
OPENBLAS_NUM_THREADS=1 python3 -B docs/atg/residue.py --repack --historical
out=$(mktemp -d)
for name in d1 d3 d4 d7 d8
do
  OPENBLAS_NUM_THREADS=1 python3 -B docs/atg/repack_plan.py "$name" "$out/$name" --discover --run
done
```

[repack_plan.py](repack_plan.py) emits private v2 plans and checks the input, receipt and executable hashes before launching the producer and a separate verifier. Omit `--run` for generation only. The five regenerated plans matched the saved plans byte for byte. To recheck the archived results without a solver, run the private binary from each [saved run directory](../../../ogi-phylo-results/atg-residue.gleyu9KM/) with `--workers 1 --script-mode submission --script verify.l3` on this machine. Only fresh native verification supplies endpoint authority.
