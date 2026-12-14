# Does an empty triple intersection identify a useful missing body?

**The signal is real in the explicit menus. The simplest construction failed a stronger test than ranking.** Among 74 historical fixed-exterior menus, 9,796 triples of local pattern classes had a pairwise but no joint way to spend one change each. On those exact atoms and exterior, even a free choice of every other clade cannot give a strict whole-score improvement while achieving those three minima. This is a finite result about a particular target for construction. It leaves open proposals that sacrifice a target, use other costs, change the attachment or supply rights for later recombination.

[Read-only experiment](explicit_lift.py) · [Original protocol and scoring](../../../ogi-phylo-results/hierarchical-spectral-3h/coherence/REPORT.md) · [Frozen menus](../../../ogi-phylo-results/hierarchical-spectral-3h/coherence/DATA.json) · [Old structural supports](../../../ogi-phylo-results/hierarchical-spectral-3h/coherence/PREFLIGHT.json) · [Prior grades](../../../ogi-phylo-results/hierarchical-spectral-3h/coherence/GRADE.json)

## Which index is shared?

At one aperture the alternatives are complete local bodies, including the old body, with the same fixed intact atoms and the same coherent exterior. Each is a realizable choice under the frozen comparison. For each active local row $i$, let $S_i$ contain the body ordinals minimizing that row. The triple count at zero temperature is exactly the population count of $S_i\cap S_j\cap S_k$. This uses the proposed lifted statistic without truncation. It gives the complete answer about the finite menu because the index specifies a whole body. Conditioning on a single edge in a larger grammar can leave hidden disagreements elsewhere.

The script recomputed all 152,773 row-by-body costs with both Fitch and four-state conditional scoring. It reproduced every old finite menu optimum. The total is weighted by original multiplicity. The census counts triples of distinct local **rows**, once each, retaining the archived split between historically paid and held rows. Local rows in different scopes can share original sites. A triple in the table has three nonempty pair intersections. A missing triple additionally has an empty three-way intersection.

| Frozen owner | Menus | Strict menus | Triple tests | All pairs intersect | Missing triples | Menus with any missing | Missing with all three minima one |
|---|---:|---:|---:|---:|---:|---:|---:|
| d4 early 14,513 | 12 | 4 | 220,887 | 107,945 | 662 | 3 | 40 |
| d4 late 14,244 | 24 | 0 | 4,540,357 | 2,473,866 | 56,060 | 20 | 9,756 |
| Startmat early 59,930 | 24 | 9 | 1,807 | 877 | 0 | 0 | 0 |
| Startmat late 59,443 | 14 | 0 | 3,037 | 2,968 | 4 | 1 | 0 |
| Total | 74 | 13 | 4,766,088 | 2,585,656 | 56,726 | 24 | 9,796 |

Only one of the 13 menus already containing a strict winner had any missing triple. So did 23 of the 61 flat menus. Most missing triples come from a few wide late d4 menus. The two counts cannot be interpreted as independent statistical samples. A menu already containing a strict alternative also poses a different problem from discovering a new one.

The full census uses held grades as a diagnostic. Only 50 of the 56,726 missing triples had all three rows tagged paid. Only two of the 9,796 one-change triples did, and just one of these two could be constructed. A new search would have to acquire the required feature rows. Even at zero temperature 74,706 of the 152,773 entries were positive. Sparsity of the full lifted matrix should be measured before choosing its representation.

## Constructing genuinely absent bodies

For a single change orient the edge away from the exterior. Pick the state on the exterior side from the exterior mask and a distinct state for the other side. The descendants must include every atom forbidding the exterior state and may include only atoms accepting the other state. Enumerate the complete interval of subsets for every such state pair, including singleton and whole-atom clades. This covers all one-change realizations under the pinned unit-edge mask model. The [archived interval implementation](../../../ogi-phylo-results/masked-split-intervals/common/intervals.py) and the original menus agreed on every one-change support.

For each missing triple with minima one, choose one clade per row. A legal tree exists exactly when the selected clades are pairwise nested or disjoint. Of 9,796 triples, 138 have no such choice, leaving 9,658 with realizations in 17 d4 scopes. Many choices coincide. They give only **490 distinct sets of required clades** after deduplication within scopes.

Using the [archived constructor](../../../ogi-phylo-results/pattern-directed-closures/startmat-blind/closure.py), preserve all compatible old clades and complete each remaining multifurcation by combining its smallest children. The 490 sets produced **336 distinct scoped bodies**, all outside their respective menus. Each realizes all three requested prices. Each costs at least two more changes than the old witness when all rows are charged. No proposal ties or improves. This outcome could reflect an unfavorable tie choice in the constructor. The next check removes that dependence.

## Excluding all other completions

Fix a required clade set. Join every clade to its least proper superset after adding the full set and the singletons. This gives a skeleton with freely refinable multifurcations. For each local row separately, compute the minimum over refinements. A subtree supplies its baseline and the mask of states achieving it at the root. When attached to parent state $x$ its contribution is the baseline plus one if the mask excludes $x$. Unit edge cost and integrality give this identity even if the minimizing subtree varies with the state.

At a freely refinable node, let $q$ be the smallest number of states hitting all child masks. The additional cost is $q-1$. The minimizing root mask is the union of all minimum hitting sets.

* In any refinement the distinct states on the connecting tree cost at least their number minus one. For each child mask missed by these states, the child edge or its subtree must spend an additional unit. Adding one state per missed mask yields a hitting set. Equality requires the root state to belong to a minimum hitting set.
* Conversely take any minimum hitting set. Attach each child to a state it accepts and connect the states by a tree of $q-1$ changes. Minimality guarantees a child requiring each selected state among those in the set. This permits any selected root state. Equal-state branching can resolve higher degrees for free.

Close against the exterior mask once and sum the weighted minima. This permits a separate refinement per row, hence gives a lower bound for a common one. For rows with a remaining price of one, filter the original intervals to clades compatible with the skeleton. Whenever two rows have no mutually compatible clade choices left, charge at least the smaller weight as extra cost. Pack only disjoint row pairs.

| Stage | Newly excluded required sets | Still open for a strict win |
|---|---:|---:|
| Independent refinement minima | 443 | 47 |
| Disjoint conflict pairs | 31 | 16 |
| Branch on sibling pairs | 16 | 0 |

For the last cases, choose the unresolved node of smallest arity. Every binary resolution makes two of its children siblings somewhere in the resolution. Branch on every such pair by adding their union to the requirements and repeat both bounds. A multifurcating improvement has a binary refinement of no greater score by copying states. Thus the branches cover every possible strict win. Memoization visited **1,108** distinct scoped clade sets including the initial 490. Ties remain possible when a lower bound merely reaches the incumbent.

## Research consequence

Use actual improvements as the target of an acquisition study. For each nominated structure keep the incumbent's signed per-original margin and compute the all-row refinement bound before committing to a backtrace. When strict full agreement fails, allow a controlled extra change on one target while releasing a crossing old clade or changing the exterior. Compare that construction with direct signed selection given precisely the same compiler and proposal budget. Compare neutral enabling bundles with and without the later complementary rights. A low-rank ordering cannot rescue a family with a verified absence of strict winners in its current scope.

The result concerns the 9,796 one-change cases. There is no exclusion for the other missing triples, for implicit grammar-wide min-marginals, or for general changes of topology. No native admission, speedup, new retained optimum or unrestricted global bound follows.

## Reproduction

Run from the repository root with the original sibling archive and Python 3.11 or later. No numerical packages are needed.

```sh
python3 -B docs/atg/explicit_lift.py
```

The script pins the three archived inputs and the three historical score, interval and construction utilities by SHA-256. It accepts their fixed atom masks, exterior masks, omitted-constant guarantees and multiplicities as premises. Each emitted line reports counts for a panel or for their sum. Running on fresh owners would require new inputs, their own omission checks and fresh scope identities.
