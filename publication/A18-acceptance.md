# A18/B18 · which neutral contacts should we buy?

**Counting old accepting exteriors together with local subtrees beat the direct witness ranking at all 20 matched comparisons.** With 16 purchases on J, the joint ranking captured 85.65% of the gain available from the full proposal menu. Direct captured 83.08%. On four new seven-founder menus, the joint share ranged from 24.27% to 63.07%. Recomputing the ranking after purchases changed very few choices even though every remaining marginal changed.

This predicts **distinct named trees added at price 629**. We condition on a neutral one-move witness, so the experiment cannot test how well a policy predicts a strict improvement, the cost of finding a feasible offer, or transfer to a different alignment. The d10 global interval remains 628–629. All five panels use the same observations. Their budgets are nested.

[Protocol](../tests/topology_family/a18_accept_protocol.txt) · [Decision lock](A18-B18/d10-accept-lock.sha256) · [Candidate counts](A18-B18/d10-accept-panels.tsv) · [Primary results](A18-B18/d10-accept-ranking.tsv) · [Exact counts](A18-B18/d10-accept-steps.tsv)

## What was held out

J is the [A17 joint family](A17-acceptance.md). N1 through N4 are new combinations of seven distinct founder files each from the archived pool of 121. Their founder indices are disjoint from one another. J's history includes both source pools. New means the founder combinations and the proposed contacts were held out. The underlying data and earlier research on these founders were known.

The [nomination program](../tests/topology_family/a18_accept_nominate.cpp) draws an internal parent state, an admitted rule, an internal child, a child rule and a direction for a rooted NNI. The exterior is a coherent path to the reference, fixed for each parent. Retain the first neutral proposed pair for each absent middle clade. Require that the new clade was neither selected during A17 calibration nor used in a preceding A18 panel. The paired split purchase creates exactly one incoming and one outgoing split at that clade. The other four boundaries were already present. Either split alone has zero gain.

We froze all **41,098** packages and five static rankings before revealing any enlarged language. J yielded 24,714 packages in two million draws. Each smaller panel reached the 4,096 cap. The SHA-256 of the decision lock is `e40a3d7a95a575a5901054b70a83506eaa3c86657e4439587da1131b0c8f257b`. This is a local staged experiment with a reproducible lock. It has no third-party registration or blinding to earlier d10 work.

## Forecasts and controls

For parent clade p and the three original components x, y and z, let I count old accepted subtrees at a clade and H its marked support. The [A17 forecast](A17-acceptance.md#an-old-menu-prediction-for-a-new-package) multiplies the child counts by the mean number of accepting exteriors per old subtree.

$$
G(p,x,y,z) = \frac{H(p)}{I(p)} I(x) I(y) I(z).
$$

The direct score multiplies the three raw child-state inside counts by the old parent-state outside count of the actual nomination. It preserves the specific witness responses. It is a forecast because the rotation can change which exteriors accept it. Inside sums all active states at each child and omits the exterior factor. First encounter and a seeded shuffle are additional controls. Ties use encounter order.

Updated recomputes G on the accepted menu after 16, 64 and 256 purchases. The oracle computes **exact individual current marginal gains**, ranking them anew at each batch. This reference sees the full enlarged grammar. It has no guarantee of finding the jointly best set of k offers. All policies preserve old splits and buy the same number of two-split offers. The implementation evaluates all policies on the same restricted counting circuit with the same sweeps. Production costs for hypothetical separate online policies are not matched by wall time.

### Fraction of available added trees after 16 purchases

| Panel | First | Shuffle | Inside | Direct | Joint and updated | Marginal oracle |
|---|---:|---:|---:|---:|---:|---:|
| J | 0.001% | <0.001% | 0.25% | 83.08% | **85.65%** | 88.22% |
| N1 | 0.33% | 0.18% | 1.98% | 29.56% | **34.36%** | 34.63% |
| N2 | 0.42% | 0.60% | 4.69% | 13.43% | **24.27%** | 24.27% |
| N3 | 0.49% | 0.16% | 2.22% | 26.00% | **31.49%** | 32.71% |
| N4 | 0.11% | 0.08% | 1.77% | 4.13% | **63.07%** | 63.53% |

The denominator for each panel is its enlarged count minus its protected starting count. On J, admitting every package grows the language by only **1.114%**, from 1.643694360 × 10¹²² to **1.661999149 × 10¹²²**. Growth on the four smaller menus ranges from 15.07% to 20.97%. Between 5.55% and 8.73% of incremental volume across panels requires more than one purchase. See [whole-menu counts](A18-B18/d10-accept-summary.tsv).

The starting joint forecast was exactly right for **39,125 of 41,098** standalone gains. All 38,393 offers with a single live class at each boundary in the enlarged quotient restricted to the old menu had exact predictions. This class check uses hindsight. It cannot certify stability from the old grammar alone. The [synchronization](A18-B18/d10-accept-evolution.tsv) identifies one old class split in J, N1, N2 and N4, and two in N3. The old clade count by itself does not reveal these refinements.

## Why updating changed little

Under the updated policy **every** as-yet-unbought package gained additional accepting trees at all 15 intermediate comparisons. The ranking remained nearly stable. At 1,024 purchases the updated lists replaced only 2, 8, 8, 7 and 13 offers from the frozen lists, respectively. Across all cuts the largest absolute difference in captured share was 0.026 percentage points. At the final cut the update gained on J, N1 and N4 and lost on N2 and N3. A changed derivative supplies little guidance about whether a reordering will pay. A better trigger would estimate rank changes near the purchase cutoff.

The direct policy still finds exclusive volume. At 16 purchases on J, the direct and joint policies share eight offers. Relative to the full-menu gain, **80.00%** of added trees occur under both, 5.66% only under joint and 3.09% only under direct. Combining the two menus buys another 0.00184% through recombination beyond their literal union. On N4 only three offers overlap, and recombination adds 0.255%. The [intersection and union ledger](A18-B18/d10-accept-overlap.tsv) gives unrounded counts for every policy against direct.

## Exact batch evaluation

The [native reprice](../tests/topology_family/a18_accept_full.py) contains the entire incumbent plus all nominated pairs. It returns 629 on each panel. Every intermediate sub-menu therefore has optimum exactly 629 by inclusion. All its winners are present in the full winner language. Conversely any full winner using only its authorized offers is a winner in that sub-menu. This argument depends on unchanged optimum and complete named-split repricing. A restricted splice or a full run reaching 628 would invalidate the shortcut.

The [A17 checker](../tests/topology_family/a17_accept.cpp) independently recounts every raw product, validates the Fitch response and reference price, and verifies the acceptance quotient and all supports [before and after](A18-B18/d10-accept-graphs.tsv). The [acquisition evaluator](../tests/topology_family/a18_accept.cpp) places a Boolean gate on each new middle clade. A named tree uses such a clade at most once, so the generating polynomial is multilinear. A forward and reverse sweep at the authorized gates recovers the exact marginal of every disabled offer. At the empty purchase set their sum equals the independently computed coefficient for exactly two new splits. At all 140 cuts we check that the batch increment is at least the sum of its individual marginal gains and that the previous language survives.

An old and new subtree at a fixed state share the same accepting exterior language in the full quotient. Gate restrictions factor independently across that boundary. For each previously live state, multiply its old inside count by its increase in accepting exteriors. Summing over proper internal states marks old subtrees gaining new exteriors. Remaining marks concern newly accepted local trees. Together they account for 295 marks per added tree. At the first joint cut the exterior share ranges from 92.41% to 94.81%. These are occurrence counts, so the decomposition assigns no unique cause to a whole tree.

Two policies' literal intersection consists exactly of winners using their common offers. Inclusion-exclusion gives their literal union. Enabling either policy's offers together additionally permits mixed trees. Replaying the same product graph takes 85 forward restrictions and 29 reverse sweeps per panel. The [work ledger](A18-B18/d10-accept-meter.tsv) distinguishes full-grammar native work from independent restricted evaluator product visits. The analysis retains the conditional Fitch data separately for proposing new edits.

The [native checks](A18-B18/d10-accept-native.tsv) reprice 43 requested restrictions from purchased splits alone. Forty distinct input sets required independent production and verification. Three identical purchases reuse their receipts. This covers all 28 N1 policy cuts, its eight joint-versus-direct intersections and menu unions, two updated cuts on each of N2–N4, and the 16-purchase joint cut on J. Every count agrees. A [separate online calculation](A18-B18/d10-accept-online.tsv) recomputes inside and outside counts from six purchased native grammars without access to any unbought rules. It recovers exactly the next 3,312 adaptive selections in order.

## Exploratory follow-up · stop at a known response

A new local calculation after the locked comparison gives a **constructive lower bound** on the number of trees enabled by one neutral package. It does not bound the parsimony score. The [implementation](../tests/topology_family/a18_accept_lift.cpp) reads the old grammar, tip observations and offer boundaries.

For each triple of old component response states, evaluate the proposed grouping with Fitch. If the resulting conditional sets and internal price match an old response at p, multiply the three inside counts by that state's outside count. Otherwise follow a named parent split, join an old sibling response and try again. A root arrival checks the reference edge directly. Stop each branch at the first response match. The choices below that match and its old exterior describe an explicit accepted tree. No two counted paths yield the same tree because the purchased clade is unique, a named subtree has a deterministic response, and the named exterior has one sequence of siblings. Deduplicating named parent splits before choosing sibling states is essential.

The search tests at most 256 triples per offer and 256 further joins per triple, in deterministic depth-first order with up to two ancestor steps. The [measured lower bounds](A18-B18/d10-accept-lift.tsv) are monotone in the recorded matching depth. J needs 684,228 component trials and 8,500,723 extensions. Direct matches at the parent account for only **8.57%** of J's standalone mass. One additional ancestor recovers **75.38%**. The second gains little at this budget.

All **40,131** offers that finished without hitting either numerical cap matched their true standalone counts. This equality is empirical. Deeper exteriors and previously inactive components can still be missed. The 967 capped offers contain disproportionate volume. Using the joint score whenever a numerical cap was hit improves exact predictions to **40,289 of 41,098**. This fallback is a predictor, with no lower-bound guarantee. In the [exploratory standalone comparison](A18-B18/d10-accept-screen.tsv) it improved captured mass at 18 of 20 cuts, tied once and lost at J's first cut, where its 84.51% trails the joint ranking's 84.95%. These shares exclude mixtures and are distinct from the main table's fully repriced gains.

A useful next experiment would spend extra work on branches whose unresolved outside mass could change the cutoff, caching repeated conditional responses. Freeze that policy on another menu before any batch replay. The most informative failures here arose in the relatively few large searches that ran out of budget.

## Replay

The [research driver](../tests/topology_family/a18_accept.sh) needs the pinned A15–A17 archives and a native Larch3 tool. Python and GMP with C++ headers are confined to the independent harness. Use a fresh directory and allow several GB of temporary storage. The checks were run in stages on a shared host. A second full invocation of the assembled script has not been run.

~~~bash
tests/topology_family/a18_accept.sh /path/to/larch3 new-acceptance ../ogi-phylo-results
~~~

[Decision lock](A18-B18/d10-accept-lock.sha256) · [Outcome hashes](A18-B18/d10-accept-results.sha256) · [Archive](../../ogi-phylo-results/larch3-A18-B18.gDtsiCTc/acceptance/)
