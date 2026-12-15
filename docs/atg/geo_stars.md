# E2. When neighboring contact stars share a price signal

**The shared solve changed five decisions beyond the independent solves and the consistency correction. Three finished worse and two tied.** Keep the direct prices and low-order controls for further experiments on these small menus. The measurements give no reason to put the dense shared solve into native search.

The [feature study](geo_stars.py) measures coverage before search. The [forecast comparison](geo_predict.py) tests whether the changes help choose an offer. Model inputs use optional grammar prices and known installation quotes. A graph response cannot certify a witness or a topology lower bound.

## Two different graphs for the same decision

[The implementation](geo_stars.py) uses the last two observed snapshots and the literal packages available at the second snapshot. Each snapshot supplies prices for singleton and pair activations. Write $B=C(\varnothing)$ and $s_i=B-C(i)$. We use the [two previous adjacency rules](frontier_geometry.py).

* The directed graph has a positive arrow $i\to j$ if $s_j=0$ and $C(i)-C(ij)>0$. The arrow is negative if $s_j>0$ and $C(i)=C(ij)$.
* The interaction graph has the sign of $C(i)+C(j)-B-C(ij)$ in both directions. Zero gives no edge.

The **physical** graph fixes the top partition and its exact stored genome. At each of the two snapshots the [coherent chart](realize_geometry.py) attaches the offered non-target siblings, withholds the requested rights and hypothetically enables each eligible singleton or pair on that same key. The incumbent is an available alternative. A feasible assembly must supply every slot. Complete assignments use original-site scores including the reference edge. We sum responses from distinct keys only after solving each one. The joint feature for two targets is zero unless the donor supplies both at one key. This treats a split package and the cross-root control consistently.

The **folded** graph uses the archived named menu across all parent labels. It gives the same answer for all three packages carrying the same named pair. We include it to measure the effect of pooling. We checked the physical installation and prefix quotes for all 2,860 active offers across 260 founders. Neither an arriving donor nor a search outcome enters these calculations.

## What changes in the solve

Make two copies of each vertex. Positive arcs preserve the sheet and negative arcs reverse it. Add forward temporal edges for persistent names. For each vertex with both incoming and outgoing edges, build the local path Laplacian from the [projected length-two boundaries](directed_geometry.py) at one representative sheet. This is the star of that vertex. Its radius-two neighborhood still determines which shortcuts and alternative paths exist.

Stack the local matrices into $H$. Give each represented directed edge $e$ one variable in the sheet of its source. In the restriction $R$ to a star, the outgoing copy has sign $+1$ and the incoming copy has the sign of the edge. Divide both by $\sqrt{m_e}$, where $m_e$ is the number of active stars containing it. This gives $R^\top R=I$. Only genuine shared edges tie two stars together.

For $\tau>0$ define
$$
C=R^\top HR,\quad Q=(I+\tau H)^{-1},\quad
L=R^\top Q R,\quad G=(I+\tau C)^{-1}.
$$
$L$ solves independently and averages the responses. $G$ solves with the shared edge variables. Put $F=(I-RR^\top)HR$. The discrepancy has an exact factorization
$$
D=F^\top F=R^\top H^2R-C^2,\qquad
L-G=\tau^2 G F^\top Q F G,\qquad
0\preceq L-G\preceq\tau^2 G D G.
$$
Indeed $(I+\tau H)R=R(I+\tau C)+\tau F$ implies $QR=RG-\tau QFG$. Substitute this identity and its transpose into $L$ and use $R^\top F=0$. Positive semidefiniteness follows from $0\prec Q\preceq I$. Consequently $D=0$ exactly when the two operators agree. For one input $b$ the criterion is $FGb=0$. The cheaper $Fb$ detects only the leading small-scale discrepancy. After diagonal removal and endpoint contraction the matrix inequality gives no ordering of individual signed responses.

The feature blocks use $\tau=1$ throughout. They receive the same endpoint readout.

| Block | Edge operator | Role |
|---|---|---|
| path | $-C$ | First nonconstant coefficient |
| first | $R^\top H^2R$ | Next independent coefficient |
| side | Compressed local side approximation below | Fan scaling with one return factor |
| local | $L$ | Exact independent solves |
| correction | $D$ | Leading coefficient of $L-G$ |
| shared | $G$ | Exact shared solve |

For each block remove its edge diagonal, sum from all edges leaving a source name to all edges reaching a current target, and apply the sign of each target edge. Retain only distinct source and target names still on the current menu. The sources are either prior or current. Read three quantities per graph and time choice, namely total outgoing response from the anchor, total incoming response to its partner, and their pair entry. The anchor-only package uses the anchor for both marginal roles. The resulting 24 columns are 12 physical followed by 12 folded. This readout includes propagation across different stars. It differs from the earlier contrast of paths through a single marked vertex.

### How much does a full local solve add?

For one local block $H_v=\begin{pmatrix}A&-W^\top\\-W&J\end{pmatrix}$ let $U=I+\tau A$, $V=I+\tau J$. The outgoing-by-incoming block of the inverse, divided by $\tau$, is
$$
K=(I-Y)^{-1}K_0,\qquad K_0=V^{-1}WU^{-1},\qquad Y=\tau^2 K_0W^\top .
$$
$K_0$ already gives $W$ and the complete first correction $-(JW+WA)$. To separate repeated cross-fan interactions from a scalar gain use
$$
\widehat K=K_0/(1-\rho),\qquad \rho=\operatorname{tr}(Y^2)/\operatorname{tr}(Y)
$$
with $\rho=0$ when $W=0$. The matrix $Y$ is similar to a positive semidefinite matrix with spectrum below one by the Schur complement. If it has just one distinct positive eigenvalue then $YK_0=\rho K_0$. This includes every rank-one $W$. In the full inverse use $\tau\widehat K$ and its transpose for the off-diagonal blocks. Use $U^{-1}+\tau^2 U^{-1}W^\top\widehat K$ and $V^{-1}+\tau^2\widehat K W^\top V^{-1}$ for the two diagonal blocks. This tests the information in the solve. Two dense side inverses and several products need not save CPU.

## Measurements

The [archived windows](../../../ogi-phylo-results/atg-geometry.ymScrxGV/stars/windows/summary.json) cover both successive windows for 80 previous test founders. A cross-star entry connects two edges that belong to no common active star. Energy fractions pool squared Frobenius norms over all windows. The $K$ errors use the local off-diagonal blocks before contracting endpoints.

| Quantity | Directed | Interaction |
|---|---:|---:|
| Windows with any active star out of 160 | 145 | 145 |
| Windows with duplicated edge, nonzero $D$ and changed solve | 138 | 145 |
| Windows with any cross-star entry | 130 | 139 |
| Largest shared system, edges | 82 | 157 |
| Squared difference over shared energy | 3.30% | 7.02% |
| Cross-star entries as share of shared energy | 1.03% | 1.41% |
| Rank-one stars | 954 / 1,435 | 821 / 1,750 |
| Relative squared error of $K_0$ | 10.73% | 15.52% |
| Relative squared error of $\widehat K$ | 0.79% | 1.44% |

The offer comparison uses [80](../../../ogi-phylo-results/atg-geometry.ymScrxGV/stars/realize-train/summary.json) and [60](../../../ogi-phylo-results/atg-geometry.ymScrxGV/stars/realize-test/summary.json) founders from seed 7719301 plus [60](../../../ogi-phylo-results/atg-geometry.ymScrxGV/stars/survive/summary.json) from 7719302 for development. The [new sample](../../../ogi-phylo-results/atg-geometry.ymScrxGV/stars/fresh/summary.json) has 60 founders from 7719303. A change requires norm above $10^{-10}$. A new coordinate is nonzero for the shared readout and zero for the local one after clearing magnitudes below $10^{-12}$. Count each offer once per column. Several offers can come from the same founder.

| Sample and immediate result | Offers | Changed physical | New coordinate physical | Changed folded | New coordinate folded |
|---|---:|---:|---:|---:|---:|
| Development, flat | 1,658 | 526 | 35 | 1,111 | 396 |
| Development, gain | 542 | 447 | 73 | 516 | 237 |
| New, flat | 450 | 134 | 8 | 299 | 99 |
| New, gain | 210 | 169 | 34 | 193 | 104 |

On the new physical offers, changes occurred in 34 founders with flat offers and 37 with gains. No previously silent physical offer became active. The scalar side approximation left 0.348% and 0.356% relative squared error respectively against the independent readout. The extra responses on the folded graph include paths that a single physical donor cannot realize. Across all 260 founders the [joint panel](../../../ogi-phylo-results/atg-geometry.ymScrxGV/panel/stars-time.tsv) spent 9.16 CPU seconds deriving all six blocks after decoding. It includes repricing the physical menus. It does not isolate a marginal solver time.

## What happened after four searches

The [paired comparisons](../../../ogi-phylo-results/atg-geometry.ymScrxGV/grades/paired.tsv) are secondary analyses of the same 60 new founders. All forecasts include the direct price inputs and the two polynomial blocks. Each row compares two refitted predictors. Positive savings mean a lower checked final total. The intervals are 95% percentiles from 4,000 paired founder resamples.

| Challenger versus control | Changed decisions | Wins / ties / losses | Points saved |
|---|---:|---:|---:|
| Local inverse versus scalar side | 0 | 0 / 60 / 0 | 0 |
| Shared inverse versus local inverse | 8 | 1 / 56 / 3 | −11 [−30, 2] |
| All six blocks versus the first five, including correction | 5 | 0 / 57 / 3 | −11 [−28, 0] |

Two [individual decisions](../../../ogi-phylo-results/atg-geometry.ymScrxGV/grades/decisions.tsv) explain ten points of loss in both shared comparisons. On `test-046`, the shared model chose the cross-root donor. It saved four points immediately and ten after four searches relative to holding. The control graft saved two immediately and seventeen at the end. On `test-052`, choosing a graft instead of holding saved two initially and lost three at the end. These reversals make the continuation a more useful test of a proposed change than the size of its path response.

## Reproduction

Run from the checkout with NumPy and SciPy. Use a new destination to keep the archived receipts intact.

~~~sh
export OPENBLAS_NUM_THREADS=1
r=../ogi-phylo-results
out=$(mktemp -d)
p=docs/atg/geo_stars.py
python3 -B docs/atg/geo_stars_test.py -v
python3 -B "$p" windows "$r/atg-frontier.hFN694A2/temporal/series.jsonl" "$out/windows"
for split in train test
do
  python3 -B "$p" offers "$r/atg-realize.tKbsBRi2/physical/$split.jsonl" "$out/realize-$split" --seed 7719301
done
python3 -B "$p" offers "$r/atg-survive.CYM2Q0qV/physical/test.jsonl" "$out/survive" --seed 7719302
python3 -B "$p" offers "$r/atg-geometry.ymScrxGV/fresh/physical/test.jsonl" "$out/fresh" --seed 7719303
~~~

[The tests](geo_stars_test.py) assemble both sheets explicitly and project length-two boundaries before any identification. They compare the compressed calculation with the odd part of the full solve on all 81 signed two-contact histories at three scales and on larger changing menus. They also check the discrepancy identity, invariance under consistent sheet changes, a path through two adjacent stars, exact scalar special cases, package controls, price mismatch rejection and independence from continuation metadata.
