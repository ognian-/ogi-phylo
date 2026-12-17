# Buying just enough proof at the next integer

The signed minimax dual can **supply the packing itself**. On the [expanded d10 catalog](bundles_connect.md), its 622-target game selected 76 additions. Dividing the dual by its price of score, clipping to exact capacities and replaying proved **623** without a hard LP refit. A different route using full hard LP support and deletion reached the same bound with **41 additions**. Every one of those 41 is needed for that particular LP certificate family. These are two independent packings on the same expanded catalog, sharing the 623 endpoint with the expansion study. They do not further raise it.

## Price an integer threshold

Use [the signed row game](foundry_face.md) on the old paid set \(I\) and all available dormant rows \(J\). Site excesses cost one, occurrences cost zero, and \(B\) is the distinct-state floor. If the current minimum including \(B\) is \(v\), aim for \(Z=\lceil v\rceil\). At an integer optimum the first target is that same integer. Any strict exclusion then increases the rounded floor.

For each dormant row take \(s_j=\max(1,\lVert A_j\rVert_\infty)\). Minimize common shortfall \(t\ge0\) over nonnegative \(x\), subject to

\[
 A_I x\ge b_I,\quad A_J x+s_J t\ge b_J,\quad c^Tx\le Z-B.
\]

Let \(m\) be the optimum, \(y\) the nonnegative row payments and \(k\) the price of the score cap. Dual feasibility gives \(A^Ty\le kc\) and \(b^Ty-k(Z-B)=m\). When \(m>0\), feasibility of the hard catalog implies \(k>0\). Consequently

\[
 A^T(y/k)\le c,\qquad B+b^T(y/k)= Z+m/k .
\]

This is an immediately usable packing. The objective prediction lower-bounds the numerical hard refit on the same support. It is also a supporting line extrapolation to zero margin. For instance, targeting 612 in the early d10 catalog predicts 614.724 and leaves room for a hard refit to 615.656. When the game returns zero, the adversary has found a common assignment under the requested cap. We halve the distance from \(Z\) to \(v\) up to eight times, with the old optimum as the final fallback. Any positive payment from a backed-off target must still be compared with the original integer threshold before claiming progress.

The [driver](bundles_cap.py) solves each game with constraint generation. Each iteration scans the whole eligible matrix and inserts up to 256 most violated omitted rows in scaled units, carrying the simplex basis between insertions. It stops only after a complete residual scan and primal and dual checks in original coordinates. The old-face control sets \(Z=v\). The hard control removes both the cap and soft column and extracts positive support after the same complete pricing procedure. A separate hard LP validates each positive addition set alongside the original active rows. Discovery permits \(10^{-7}\) numerical slack in the cap, uses the same tolerance for strict improvement, retains prices above \(10^{-10}\), and checks residuals to \(3\times10^{-6}\). All evidence beyond this numerical study is explicitly identified below.

## Eight saved starting states

Entries give number of added inequalities and hard-refit score. The prediction uses the successful game before hard refit. CPU figures include the extra validating refit and unsuccessful target probes. They exclude loading and the common first fit, both charged in the [full measurements](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/cap/summary.tsv). All LPs ran single-threaded on a shared host with substantial contention.

| State | Start | Old game | Target and backoff | Prediction | Hard control | CPU s, target / hard |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 11014.08334 | 1 / 11014.08355 | 17 / 11014.10513 | 11014.10510 | 17 / 11014.10513 | 2.95 / 0.37 |
| d3 | 7928.37500 | 1 / 7928.55839 | 10 / 7930.20284 | 7930.02027 | 99 / 7937.05806 | 0.79 / 1.03 |
| d4 | 11037.53472 | 2 / 11039.00847 | 5 / 11039.48305 | 11039.48305 | 44 / 11043.33524 | 0.55 / 0.41 |
| d7 | 4246.00000 | 3 / 4246.00347 | 3 / 4246.00347 | 4246.00346 | 113 / 4246.01668 | 1.64 / 1.23 |
| d10 early | 611.24574 | 1 / 611.28218 | 24 / 615.65579 | 614.72379 | 96 / 619.41755 | 0.19 / 0.61 |
| d10 pooled | 620.67023 | 1 / 620.67331 | 61 / 621.44957 | 621.43615 | 112 / 621.72623 | 1.56 / 2.61 |
| d10 late | 621.70485 | 1 / 621.70680 | 32 / 621.72616 | 621.72603 | 55 / 621.72623 | 7.41 / 1.38 |
| d10 expanded | 621.72623 | 1 / 621.72646 | 76 / 622.02062 | 622.02031 | 89 / 622.02404 | 3.54 / 3.54 |

The first five states use [the historical indices](foundry_face.md). D7 rediscovers the same minimum triple 21, 20,691 and 21,203. Different valid LP bases can change which deficits are visible. Pooled and late both use the [251,741-row d10 system](foundry_parity.md), initialized respectively with the 142 rows paid before regrowth and 136 rows paid just before the final 250 rounded cuts. The [expanded state](bundles_cap_pool.py) starts from the 143 paid rows after rounding, remapping the cuts after 5,217 insertions and adding another 360 rounded rows to the menu. The score columns are exploratory fits, including earlier starts below the historical records. They reflect catalog recovery and cannot be interpreted as tree scores.

D1 needed six halvings and late d10 four. Neither full catalog can numerically cross its requested threshold. Solving the full hard control immediately would have been cheaper. On expanded d10 the threshold fit needed 21 scans, loading 4,768 of 257,318 rows. Its margin 0.00846347 and price 0.41662105 forecast 622.02031465. Of its 76 additions, 38 had no positive deficit at the cold initial assignment. This is a reason to keep the adversary available even when single-row scores look unpromising.

## Conditional interactions

The [singleton experiment](bundles_cap_singles.py) takes the union of additions from all three positive-support routes in each case. This is a retrospectively selected menu. Every member is tested alone against the old active set. If an old optimum satisfies the row, the same point witnesses no gain. Otherwise we refit with just that row added. We then price all individually improving rows together and all remaining rows together. Here “residual” refers to the latter set, independent of any learned model.

| State | Menu | Individually improving | Improving group | Residual group | Together |
|---|---:|---:|---:|---:|---:|
| d1 | 21 | 8 | 11014.09063 | 11014.08335 | 11014.10513 |
| d3 | 104 | 7 | 7930.14729 | 7936.04242 | 7937.05806 |
| d4 | 44 | 5 | 11039.03529 | 11041.66986 | 11043.33524 |
| d7 | 114 | 0 | 4246.00000 | 4246.01668 | 4246.01668 |
| d10 early | 120 | 87 | 616.50132 | 611.24992 | 619.41755 |
| d10 pooled | 163 | 81 | 621.26715 | 620.81060 | 621.72623 |
| d10 late | 79 | 7 | 621.70711 | 621.70485 | 621.72623 |
| d10 expanded | 130 | 54 | 621.82329 | 621.72702 | 622.02404 |

Residual rows dominate the separate group tests on d3, d4 and d7. Expanded d10 illustrates a different failure. The two separate gains total only 0.09786, leaving a further 0.19995 available when combined. Neither group can clear 622 on its own. The group sizes differ, so this is evidence for complementary coverage and does not establish an equal-quota ranking advantage.

[Repeated repricing](bundles_cap_closure.py) separates delayed singleton value from lasting complementarity. Add every current singleton winner, reconsider all remaining rows, and invoke joint old-face pricing only if the singleton pass stalls. Expanded d10 admits 54 then 49 rows, crossing 622 on the second batch. The last part of the fractional gain needs a pair once the score reaches 622.024026. D7 stalls immediately. Restricting the first game to its 114-row menu yields a four-row solution, followed by 54 profitable singletons. The full game chose three. This illustrates both path dependence and dual degeneracy.

## Checked d10 proofs

| Route | Exact charge | Primitive / rounded rows | Native verification work |
|---|---:|---:|---:|
| [Rescaled target dual](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/cap/fresh/rescaled/verify.log) | 6220203142439 / 10000000000 | 259 / 9 | 1,693,279,720 |
| [Pruned hard support](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/cap/fresh/certificate/verify.log) | 6220000675079 / 10000000000 | 191 / 4 | 1,676,862,750 |

The [packing driver](bundles_cap_prune.py) uses the rescaled game dual before the hard refit. It also tests deleting each additional row in order of increasing hard payment. Keep the deletion when the next LP still exceeds 622.00001. This leaves 43 additions from target support or 41 from full hard support. The smaller set includes 17 new projections, two new cuts and 22 older dormant rows. Only 18 of the 41 improve the old objective individually. The verifier counts stored derivation ingredients, including unpaid primitives. These counts therefore differ from active or paid rows.

[Exact substitution](bundles_cap_delete.py) checks 41 rational assignments with denominator \(10^8\). Each satisfies the 143 old rows and all but one of the chosen additions, at scores from 621.89801111 to 621.99948472. Rounding nonnegative demands upward and then repairing signed bridge deficits on sites sufficed. The [saved witnesses](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/cap/fresh/deletions.json) prove inclusion-minimality in this LP with these 143 rows fixed. Other bundles can be smaller. The witnesses have fractional coordinates and provide no phylogenetic tree or integer-feasibility claim. Both receipts replay independently against the original source. External discovery and deletion time are outside the native verification work.

## Further checks and implementation direction

On the historical pooled bank, [additional primitive parity cuts](bundles_cap_parity.py) reached 621.78032 after 16 batches of 512, and 621.79106 after 30 batches of 384 in a separate run. A [split-guided probe](bundles_cap_branch.py) varied the integer objective on five branching sites from the [branching study](bundles_integer.md). Four of the first 51 objectives produced violated rank-one recipes at the first run's final point. The longer exploratory attempts stopped once expanded-catalog proof recovery took priority. Neither probe supplies a new verified endpoint.

In a native implementation, preserve a complete hard pricing fallback. A target-aware pass is most attractive when a small, reusable support is valuable or a previous working set is already close to the next integer. When the target fails, a hard solve gives the best attainable fractional score before spending more probes. When it succeeds, independently recheck the divided dual immediately. Use further refits to seek larger margins or fewer rows only if that buys useful retention or verification savings.

## Reproduction

Use the original sibling archives, including the expanded bank under `connect/a-r0`. Nine unit tests cover scaling, delayed row activation, signed occurrence capacity, column grouping, threshold backoff, singleton controls, deletion and exact substitution. Both proof paths are regenerated, compared byte for byte and verified by the prior installed Larch3 build.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
R=$(realpath ../ogi-phylo-results/atg-bundles.I7Sm4FPE)
K=$R/cap
python -B -m unittest discover -s docs/atg -p 'bundles_cap*test.py'
python -B docs/atg/bundles_cap_summary.py "$K" --check
python -B docs/atg/bundles_cap_prune.py "$K" --check
python -B docs/atg/bundles_cap_delete.py "$K" --check
~~~

For fresh numerical and receipt outputs, use an empty folder. The two optional exploratory probes require the archived integer study matrix and retained row indices alongside that folder.

~~~sh
K=$(mktemp -d "$R/cap-repeat.XXXXXXXX")
cases="d1 d3 d4 d7 d10 pooled late fresh"
python -B docs/atg/bundles_cap.py "$K" $cases
python -B docs/atg/bundles_cap_singles.py "$K" $cases
python -B docs/atg/bundles_cap_closure.py "$K" $cases
python -B docs/atg/bundles_cap_summary.py "$K"
python -B docs/atg/bundles_cap_prune.py "$K"
python -B docs/atg/bundles_cap_delete.py "$K"
python -B docs/atg/bundles_cap_parity.py "$K" union --steps 16 --batch 512
python -B docs/atg/bundles_cap_parity.py "$K" union-long --steps 30 --batch 384
python -B docs/atg/bundles_cap_branch.py "$K" branch --limit 51
~~~
