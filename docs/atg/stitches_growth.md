# Joint site budgets on d10

[Projection search](stitches_growth.py) · [Graph kernel](stitches_growth.cpp) · [Signed targets](stitches_growth_signed.py) · [Native replay](../../src/topology_certify_hidden.cpp) · [Prior site responses](repairs_signal.md)

**One projected topology satisfies all ten common signed coordinates simultaneously.** The site budgets place no obstruction on this projection, even when we require the sitewise minimum across the known 629 tree and all 60 historical assignments of score 628. On other supports, forcing sites to share a topology gives new inequalities. Nine two-level cuts alone exclude 294 of the 823 assignments in the 24-site study. This stream leaves the verified global interval at **628–629**.

## A constructive control

These one-based positions increase or decrease strictly in every member of the previous 60-vector panel relative to the 629 owner. The entries are absolute costs, including the minimum per site. The common cap takes the smaller of the two preceding rows.

| Position | 69 | 318 | 372 | 385 | 411 | 495 | 588 | 612 | 621 | 624 | Sum |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Owner | 5 | 4 | 6 | 5 | 4 | 6 | 2 | 5 | 7 | 6 | 50 |
| Minimum over the 60 vectors | 6 | 3 | 7 | 4 | 6 | 7 | 3 | 4 | 6 | 5 | 51 |
| Common cap | 5 | 3 | 6 | 4 | 4 | 6 | 2 | 4 | 6 | 5 | 45 |
| Realized assignment | 3 | 3 | 6 | 3 | 4 | 6 | 2 | 4 | 6 | 5 | 42 |

Projecting 298 terminals including the fixed reference gives 42 distinct words. Their one-mutation graph has components of sizes 41 and one. Adding a single unseen word and selecting a color-constrained spanning tree attains 42 changes. This is optimal for the projection since its observed graph is disconnected. The `common` entry in `growth/signed.json` records all vertices and edges, labeled by local zero-based position. Attach a terminal of every name at its word, root at the reference and resolve multifurcations by copying labels. This produces a common allowed topology. Independent rescoring can only lower individual costs, and the total is already minimal. The construction imposes no conditions on the other 657 sites. In particular it does not establish a total score of 628. Future search should include the surrounding sites that restrict the placement of these changes.

## Exact feasibility on one projection

Color every unit Hamming edge by the site it changes. A forest obeying the caps is a common independent set of the graph matroid and the partition matroid on edge colors. The kernel augments along alternating paths starting at edges that join forest components and ending at edges with spare color capacity. It returns a spanning tree or a set of saturated colors. If removing those colors from the graph leaves more than one plus their total budget in components, no spanning tree meets the caps. The kernel checks that obstruction directly. The [small-graph tests](stitches_growth_test.py) compare against exhaustive spanning tree enumeration under 192 capacity vectors and edge permutations.

Let a checked unit projection on sites \(P\) have absolute lower bound \(L\), projection excess bound \(b\) and \(n\) distinct observed words. At equality there are exactly \(H=L+1-n\) hidden words after subdividing transitions into unit changes, contracting identical adjacent labels and identifying repeated words. Indeed the result is connected. Dropping even one positive edge by taking a spanning tree would give a cheaper realization of the projected data, contradicting \(L\).

For \(H=0\) only the observed graph is available. For \(H=1\) a new word must touch every component, so enumerate all single-letter substitutions of every word in a smallest component and keep all connected completions. Discovery tests each graph separately. A failure at every completion rejects the caps even if the contradicting color sets differ. This is where a common price over completions matters.

## A certificate with two price levels

The v5 and v6 primitive `kind=h` requires a previously verified unambiguous unit projection of width at most 32 with positive integral debit. The `terms` list repeats its zero-based weight row ID paired with nondecreasing one-based site IDs from the support. A site may occur once or twice. Write \(p_i\in\{0,1,2\}\) for its multiplicity. For a fixed connected completion let \(k_j\) be the number of components after removing edges of colors with \(p_i\ge j\). Every spanning tree spends at least \(k_j-1\) edges at that level. Take the smaller charge over completions **after** adding the two levels for each graph. With singleton floors \(a_i\), verify the positive integer index \(W\) by

\[
 W+\sum_i p_i a_i \ \le\ \min_G \big((k_1(G)-1)+(k_2(G)-1)\big).
\]

If there is no connected completion, equality at the projection bound is impossible. The rule also enforces \(1\le W\le 2n\), \(W<2^{63}-2\), and rejects a connected observed graph with a purported positive hidden requirement. For nonnegative integral site excesses the resulting row is

\[
 W\sum_{i\in P}x_i+\sum_i p_i x_i \ \ge\ W(b+1).
\]

At equality the conditional price pays \(W\). Otherwise the whole projection has at least one unit of slack and its multiplier pays \(W\). The native implementation meters the component census and hidden-word search independently of the numerical optimizer. No suggested hidden word or forest is trusted. The [CLI test](../../tests/topology_certify/hidden_cli.py) includes four possible completions with first-level excesses 2, 1, 2, 1 and second-level excesses 0, 1, 0, 1. Independent minimization loses a unit. The joint minimum is two. The test exercises malformed terms, overpricing, insufficient work, overcapacity and split replay.

The [discovery LP](stitches_growth_lift.py) maximizes a margin against the caps over nonnegative colors of price at most one. A Kruskal oracle for each completion adds violated tree inequalities. Twice the proposed price, rounded to integers, is only a nomination. The [independent component check](stitches_growth_cuts.py) and the minimum spanning tree cost must agree exactly before export. The two-level search is incomplete for arbitrary price vectors.

## Results and limitations

Discovery used the 167-vector base and `distant.point`, filtering positive unit rows from the first 876,707 rows of the earlier `cross` bank. Among 37,455 tight zero-hidden supports there were 43,747 distinct local cap tests. Of these supports 773 had at least one failure. Among 17,257 one-hidden supports there were 17,791 distinct tests and 160 supports with failures. A single price level converted 924 supports to cuts, leaving nine unresolved. Two price levels converted all nine. All 933 rows replay together as zero-price premises on the previous 627 control at 2,266,882,967 work and 20,971,340 peak bytes. This replay checks legality, without claiming an improvement to that control. Neither price batch had positive marginal mass on admission at the mixed root.

| Panel | Assignments | Excluded by 924 single-level cuts | Excluded by 9 two-level cuts | Union |
|---|---:|---:|---:|---:|
| Previous final | 60 | 0 | 4 | 4 |
| Base | 167 | 5 | 26 | 31 |
| Distant | 1 | 1 | 0 | 1 |
| 24-site extent | 823 | 36 | 294 | 330 |
| Hold | 223 | 0 | 75 | 75 |
| One-unit neighborhood | 19 | 0 | 0 | 0 |
| Left | 31 | 0 | 0 | 0 |

Panels overlap and were selected adaptively. These counts do not measure independent predictive accuracy. The 19 near-owner assignments also survived an exploratory scan of 215,897 inserted and deleted supports, including 17,016 with a zero-hidden budget and 21,010 with a one-hidden budget. This screen targets the minimum cost on each generated support. There was no new certified inequality.

An offline two-hidden extension examined 30,328 tight supports over the hold panel, 19 near-owner points and two additional probes. Any smallest observed component must reach another along a path with at most two hidden words. Enumerate first hidden neighbors within Hamming distance two of a different component, then complete each using one more word. One support out of 37,848 distinct cap tests had a failure, affecting four assignments on the hold panel. This exploratory result has no native proof credit. The current native rule accepts only zero or one hidden word.

## Reproduce

Run from the repository root. The sibling archive is `atg-stitches.OhN7cZKH/growth`. The scripts below use a fresh output directory and the fixed input snapshots.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
F=$PWD/../ogi-phylo-results
W=$F/atg-cursors.dIplKHsI
R=$F/atg-repairs.F9LZ0XcE
S=$F/atg-stitches.OhN7cZKH
G=$(mktemp -d)
P=$S/branch
A=$W/dual/base.npz
L=$S/release/install/bin/larch3
g++ -O3 -march=native -std=c++20 -fPIC -shared docs/atg/stitches_growth.cpp -o "$G/solve.so"
python -B docs/atg/stitches_growth_test.py
python -B tests/topology_certify/hidden_cli.py "$L"
python -B docs/atg/stitches_growth_signed.py "$A" "$R/branch/last.points" "$R/signal/site629.txt" "$G/solve.so" "$G/signed.json"
scan_projection() {
  python -B docs/atg/stitches_growth.py "$R/branch/cross" "$A" "$G/solve.so" "$@"
}
for h in 0 1
do
  scan_projection "$G/m$h" "$P"/base*.points "$P/distant.point" --mode "$h"
done
python -B docs/atg/stitches_growth_cuts.py "$A" "$G/early" "$G/m0.npz" "$G/m1.npz"
python -B docs/atg/stitches_growth_lift.py "$A" "$G/m1.npz" "$G/lift"
python -B docs/atg/stitches_growth_grade.py "$R/branch" "$P" "$G/early.cuts" "$G/lift.cuts"
python -B docs/atg/stitches_growth_replay.py "$L" "$W/growth/deeper-627" "$G/verified" "$G/early.cuts" "$G/lift.cuts"
scan_projection "$G/v0" "$P/one.points" "$P/nearest629.point" "$P/fixed.point" --mode 0
python -B docs/atg/stitches_growth_near.py "$A" "$G/v0.npz" "$P/one.points" "$R/signal/site629.txt" "$G/solve.so" "$G/edits"
scan_projection "$G/u2" "$P"/hold*.points "$P/one.points" "$P/nearest629.point" "$P/nearest.point" --mode 2
```
