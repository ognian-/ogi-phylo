# Replacement-aware paired pricing on d10

[Prior projection study](turns_growth.md) · [Square recovery](repairs_growth.py) · [Paid scan](repairs_growth_paid.py) · [Joint exchanges](repairs_growth_edit.py) · [Exact panel arithmetic](repairs_growth_check.py)

The reference interval stays **628–629** in this stream. We attack excess assignments of score 628 in the finite relaxation. A hit rules out an assignment if its supporting inequality is valid. Neither the assignments nor their exclusion demonstrates how a new tree scores.

## Why admit positive slack

For projections on supports \(X,Y\), write \(g_X=\sum_{j\in X}x_j-b_X\) for the residual at assignment \(x\). Distinct observed pairs of projected words form a bipartite graph. Its cycle rank is \(r=|E|-|V|+c\), with \(c\) the component count. The joint deficit is \(r-g_X-g_Y\). Sites in both supports have coefficient two. A square on two tight projections suffices to refute the assignment. Multiple independent cycles permit one or both arms to have positive slack. For example, a complete two-by-three graph still gives a strict deficit when the residuals are zero and one.

The 24 previous score-627 origins and 45 common one-unit repairs give 1,080 labeled combinations. There are 1,038 distinct members of this family in the 1,226-point historical panel. The fixed menu here uses site-only positive unit rows of width 2–32 from the first 876,707 rows in the previous bank. All IDs are zero-based. The 667-site arithmetic is exact on these projections. The independent [branch driver](repairs_branch.py) checks all 1,441 coordinates against its bank.

* An exhaustive tight square search on that menu reaches only origins 18 and 22. Of 33,336 oriented corner candidates on the union of 326,003 tight supports, each of those two origins has 3,202 realizations. Recovering the cheapest eligible arms per corner and point gives three distinct inequalities. These hit 76 historical points and 58 labeled repairs. The square absence transfers monotonically to the other origins' nonnegative one-unit extensions. Longer cycles and new projections remain possible.
* Charging full rank against 139 paid pivots and 375,056 eligible arms gives 52,123,054 comparisons. Of 874 returned rows, 762 violate the numerical LP and 112 hit the sampled assignments. All 112 assignment hits use positive residual and rank two. This scan excludes 927 historical points and 888 labeled repairs. The union with the three square rows excludes **941 of 1,226**. The mixed LP reaches 626.46331756. These are targeted, in-sample results.
* For every origin the same eight repair sites mask all its paid responses, namely 65, 141, 166, 323, 419, 442, 494, 590. A one-unit addition at a shared site can remove two units of deficit. Removing a common site on both arms before restoring projected diversity preserves the correct multiplicities. Proposals can introduce a distinct replacement on each arm.

## Exchanges and refitting

Each of the 32 distinct winning operands contributes its deletion variants and optional reinsertions from 180 canonical informative patterns. We retain shortlists per arm using the minimum and mean residual across origins and a fractional penalty from the LP. The deeper run adds one more optional deletion and includes the initial fresh assignment in this score. The full Cartesian product of the retained arms is priced by [two rank calculations](repairs_growth_rank.cpp), which must agree on every positive answer. This is a joint search over truncated menus. Arm truncation can lose globally valuable pairs.

| Run | Supports priced | Pairs priced | Candidates before response deduplication | Historical response masks | Panel hits | Labeled repairs hit |
|---|---:|---:|---:|---:|---:|---:|
| edit, 120 per arm | 32,446 | 4,831,758 | 767,397 | 426 | 975 | 936 |
| second, 35 per arm | 740,006 | 378,174 | 82,827 | 26 | 999 | 960 |

Both runs have zero LP violations at their pricing inputs. Every one of the 164 remaining historical assignments in the stronger mixed `core` bank survives both sets of edits. Thus a large, diverse menu and improved marginal coverage on the initial panel have little predictive value for incremental cuts here. Only sites 65, 494 and 590 remain among surviving members of the 24-by-45 family at this point.

After refitting `core`, use the operands of *all* positively paid rows, including triples and center rows, and the 26 deeper mask representatives. Reprice 193 pivots in a menu of 664,829 against a deterministic farthest-first 61-vector sample of the 164 survivors and a new branch assignment. The new scan finds 7,294 numerical violations, with largest deficit 0.16418818. Of the 18,986 retained offers, 701 rank-one and three rank-two rows attack at least one of the 164. They jointly remove 27. Combining this step with other teams' additional rows leaves 113 and raises the mixed LP to 626.48502658. Attribution of that full gain to one menu would be unjustified.

Separate square recovery on two independent fresh assignments (`initial.point`, `alt.point`) finds 154 and 115 cuts respectively. None of these 269 cuts hit the original 1,226 points. On the second panel of 49 survivors from `revisit` it recovers 170 rows for five targets. On the subsequent 62-point `beam` bank it recovers 110 rows for nine targets. The latter panels overlap. Their hit counts cannot be added.

## Independent geometry checks

At the exact minimum of a unit projection all occurrences of each observed word must be connected on the projected tree. Otherwise identifying equal labels and extracting a spanning tree connects all terminal words at strictly smaller cost, contradicting the premise. Thus two different observed classes force vertex-disjoint terminal paths. These diagnostics assume the unit support lower bounds and check consequences. They do not issue proof rows.

* [Rooted triples](repairs_growth_aho.py) use the [compressed class index](repairs_growth_aho.cpp). For a pivot in class D and another terminal z in D, any two members x and y of a different class C force xy|z. Pooling D only for the same C and pivot preserves the full implication. Recursively splitting the Aho graph detects connected obstructions. All 298 choices of pivot pass on `revisit.points` index zero using 275,660 tight rows plus 191 zero-excess nonconstant sites, with 128,216 distinct repeated classes and 4,866,164 ordered class pairs. Later indices were stopped to keep the shared CPU budget. Compatibility separately for each root does not imply a common tree.
* [Path packing](repairs_growth_paths.py) tries to force more changes at a single site than its charge. A clique consists of terminal pairs disagreeing at that site with pairwise disjoint paths forced by potentially different projections. On `beam.points` indices 0, 1, 36, 50, sample 4,096 tight projections and add the zero-excess informative or singleton sites. Inspect up to 96 short paths per positive-excess site, at most 30,000 search nodes per site. No contradiction emerged over 490 site tests. Eight hit the search cap, and the finite samples leave other paths unexplored.

## Replay

The sibling archive `atg-repairs.F9LZ0XcE/growth` contains the results. The historical `sample.points` selects 24 rows at the start of `next.points`, the first 27 of `next.18.points` and the last ten of `next.19.points`. Use a scratch directory with the original input archives and their Linux x86-64 helper libraries, or rebuild helpers as described in the linked studies. Negative ordinals in new offers are transient IDs within a single file. Reconstruct from the explicit site arrays, debit and rank. Every charged projection requires independent validation before admission to a global bound.

```sh
export PYTHONPATH=$PWD/docs/atg OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
export PATH=/tmp/larch-atg/env/bin:$PATH
F=$PWD/../ogi-phylo-results
D=$F/atg-turns.jvVVmx1v
W=$F/atg-cursors.dIplKHsI
R=$F/atg-repairs.F9LZ0XcE
G=$(mktemp -d)
P=$D/branch/pass6
A=$W/dual/base.npz
B=$R/branch
L=$D/release/install/bin/larch3
python -B docs/atg/repairs_growth_test.py
for code in rank aho
do
  g++ -O3 -march=native -std=c++20 -fPIC -shared docs/atg/repairs_growth_$code.cpp -o "$G/$code.so"
done
squares() {
  python -B docs/atg/repairs_growth.py "$P" "$A" "$D/growth/index.so" "$D/growth/respond.so" "$@"
}
squares "$G/initial" "$D/branch/final.points" --score 627
squares "$G/fresh" "$B/initial.point"
squares "$G/alternate" "$B/alt.point"
squares "$G/remaining" "$B/revisit.1.points"
squares "$G/beams" "$B/beam.points"
python -B docs/atg/turns_growth_slack.py "$P" "$A" "$R/growth/sample.points" "$W/branch/fast.so" "$G/paid" --window .85
python -B docs/atg/repairs_growth_edit.py "$D/branch" "$A" "$P.npz" "$G/paid.extra" "$W/growth" "$G/rank.so" "$G/edit" --limit 120
python -B docs/atg/repairs_growth_edit.py "$D/branch" "$A" "$B/pair.npz" "$G/paid.extra" "$W/growth" "$G/rank.so" "$G/second" --limit 35 --depth 2 --points "$B/initial.point"
python -B docs/atg/repairs_growth_paid.py "$D/branch" "$B/core" "$A" "$W/branch/fast.so" "$G/revisit" --points "$B/alt.point" --menus "$G/second.extra"
python -B docs/atg/repairs_growth_aho.py "$P" "$A" "$G/aho.so" "$G/roots" "$B/revisit.points" --indices 0
python -B docs/atg/repairs_growth_paths.py "$P" "$A" "$B/beam.points" "$G/paths" --indices 0 1 36 50
check_pairs() {
  python -B docs/atg/repairs_growth_check.py "$D/branch" "$@" --binary "$L" --source "$W/growth/deeper-627"
}
check_pairs "$G/first-proof" "$G/initial.extra" "$G/paid.extra"
check_pairs "$G/edit-proof" "$G/edit.panel" "$G/second.panel"
check_pairs "$G/revisit-proof" "$G/initial.extra" "$G/paid.extra" "$G/fresh.extra" "$G/alternate.extra" "$G/revisit.extra" "$G/remaining.extra" "$G/beams.extra"
```

The check inserts one representative per nonempty response on the combined panel and labeled grid at zero price into an older v5 receipt. The first eight representatives and the 434 edited representatives replay at 2,205,323,772 and 2,668,227,157 work units respectively. This tests legality and the assigned incidence responses. The underlying receipt remains at 627. The stronger historical 628 certificate is separate.

The combined initial, fresh and repriced runs have 24 nonempty historical response representatives, verified at 2,239,893,955 work units. Their union reaches 993 of the 1,226 historical assignments. The two late square searches each cover the same 22 historical vectors. None of the twelve survivors of the mixed `cross` bank is affected by the subsequent `beams.extra` replay. Further work should concentrate on configurations with no tight square. In particular, retain cycles whose gain equals their residual when pricing local mutations. Restoring one extra unit of hidden cost on one of those operands would convert equality into an exclusion.
