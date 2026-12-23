# A26 · What should survive a failed price?

**At the d10 cap of 628, 16 A25 regions closed through integer lifts and another 13 through integer branching.** Together they represent 15.6045% of the incoming A25 effective count before overlap with other searches. This is a local exclusion result. Use the campaign assembly for the shared frontier and the unrestricted score bound.

Three observations matter for the next search.

* Retain a checked weak point. It rules out every purchase whose rows it satisfies. At rank 89, this gives a proof that at least three new inequalities are necessary in the sampled first-wave library.
* Retain prior purchases when chasing a strict price. Adding one newly violated row at a time closed 15 regions. Rebuilding a minimum cover of the observed weak points closed ten under the same six-trial ceiling.
* Reprice deeper rows inside integer branches. No second- or third-wave pooled solve crossed 628. At rank 56, including those rows made the difference between exhausting 63 branch nodes and completing the proof in 25.

## What was held out

The [input driver](../tests/topology_family/a26_modes_base.py) pins A25 leaves and origins at level 17 and their signed predicates. The panel is the first 96 addresses by decreasing effective count and then full address. Proofs apply to the physical signs, so they also exclude any inherited filtered subset. The [ledger](A26-B26/d10-modes-closures.tsv) uses the **current** box, piece and path for every exclusion.

The initial bank contains the signed d10 site projections and 1,705 transferable historical pair or triple offers. Each used conflict, including every lift premise, must pass a full option join after applying the local signs. All 96 addresses survived this baseline with checked fractional points at or below 628. A weak point is feasible in this relaxation. It makes no claim about the existence of a tree.

The [lift search](../tests/topology_family/a26_lift.py) repeats the [A25 modular construction](A25-modes.md) with a fresh pivot seed. Separately, it extracts the non-unary multipliers of old first-wave lifts, deduplicating the resulting 18,718 templates. A donor must belong to a **different original box**. The forecast also withholds every historical response from the target box. This is a cross-box comparison on one alignment, with the older stage supplying templates and motion examples. No predictor was fitted to the new outcomes.

For modulus 2 or 3, reconstruct every premise on the recipient. Remove coordinates proved zero there. Add nonnegative copies of recipient unary floors to clear coefficient residues. Check divisibility, a nonzero right-side residue, the integral ceiling and positive violation at the current point. No donor score or price is a certificate at its destination.

On the [seven boxes](A26-B26/d10-modes-donors.tsv) 1,300,175 template checks left 101,858 eligible supports. The final menus held 18,298 distinct local cuts and 18,862 distinct additional rows on 93 nonempty addresses. The three empty addresses remain eligible for the later waves. Direct and spectral transfer each nominate up to 32 missing rows per address. The lists overlap on 1,770 of 2,720 nominations each. The [protocol](A26-B26/d10-modes-protocol.txt) and [pre-price seal](A26-B26/d10-modes-seal.sha256) bind the menu, code and initial receipts before collecting reoptimized outcomes.

## Buying inequalities in response to weak points

For cut \(a_i x\ge b_i\) and checked point \(x_t\), define

\[
 V_{it}=\max(0,b_i-a_i x_t),\qquad h_{it}=V_{it}/\|a_i\|_2.
\]

The sign test uses exact integers. Any strict purchase has to hit the positive entries of every observed column. This follows because an unhit point survives the proposed rows at the old price. Hitting every column is only a necessary condition. A new point may appear after repricing.

The [cover solver](../tests/topology_family/a26_cover.py) optimizes the number of purchased rows by dynamic programming on covered-point masks. Equal signatures retain a best named representative for this decision. The next observation starts from the original names again. For a fixed minimum cardinality the direct tiebreak maximizes the sum of

\[
 u_i=\max_{s\le t} h_{is}+\tfrac14\sum_{s\le t}2^{s-t}h_{is}.
\]

The spectral tiebreak divides each \(u_i\) by \(\sqrt{0.01^2+\|R_i\|^2}\). Construct \(R\) from the response of the normalized cut normals to the leading 12 covariance modes of older within-address point displacements. The historical displacements are measured from each donor's initial point. Append consecutive changes in the current normalized violation columns, weighting squared changes by the same age discount. Regress out the constant, log normal length and initial efficacy over this arm's menu. A low residual variance favors directions that have been difficult to relieve. Transfer nominations use the initial score before any new response.

Each arm starts with a cleared LP basis. Within an arm the solver reuses its own basis. Only earlier weak points of that arm are available in a purchase decision. An arm stops on a strict price, an unavailable weak witness, exhaustion of its menu at a point or six attempts. A separate control activates each complete bank at once. All claimed prices use integer arithmetic on the original indices after reversing the numerical solver's translation and row compression.

| Adaptive policy | Strict after 1 / 3 / 6 attempts | Solves | Total activated rows across solves | Pivots |
|---|---:|---:|---:|---:|
| Append largest current efficacy | 5 / 12 / 15 | 392 | 1,176 | 51,952 |
| Direct minimum cover | 5 / 9 / 10 | 460 | 525 | 69,611 |
| Spectral minimum cover | 3 / 7 / 9 | 482 | 539 | 71,132 |
| Direct transfer and direct cover | 4 / 9 / 9 | 467 | 527 | 69,759 |
| Spectral transfer and direct cover | 5 / 9 / 9 | 467 | 533 | 69,811 |
| Spectral transfer and spectral cover | 3 / 7 / 9 | 483 | 538 | 71,190 |

The [full comparison](A26-B26/d10-modes-outcomes.tsv) counts stricter prices only when the best lower price exceeds the competing arm's largest feasible cost over the prefix. Overlapping price intervals remain undecided. The spectral singleton closes rank 37 one attempt earlier. The complete local bank closes 15 regions. Both 32-row expansions and the union of all nominated and unselected missing rows close the same 16. **No spectral policy adds a strict exclusion beyond the direct expansion.** The experimental ceilings equalize opportunities to call the solver, with different work per call. The [work totals](A26-B26/d10-modes-work.tsv) credit the first-wave union once.

## What became newly violated?

Before each adaptive solve, let \(B\) be the proposed row IDs. The [locked forecast](../tests/topology_family/a26_modes.py) predicts the remaining normalized violations by a ridge projection,

\[
 \widehat h=\left[h_t-R R_B^T(R_B R_B^T+0.01^2 I)^{-1}h_{B,t}\right]_+ .
\]

Only local unpurchased rows are scored against the next weak point. On [2,548 transitions](A26-B26/d10-modes-forecast.tsv) with at least one remaining positive violation, the first predicted row was positive 1,600 times versus 1,565 for current efficacy. The top-eight comparison reverses to 2,189 versus 2,227. Mean regret, measured against the largest normalized next violation, increases from 0.03807 to 0.04452. These observations repeat addresses and sometimes purchases across policies.

A [newly activated row](A26-B26/d10-modes-arrivals.tsv) is currently satisfied and becomes violated on the next weak point. On 1,792 transitions with such arrivals, the spectral forecast picked a new arrival first 312 times against 18 for current efficacy. The latter starts these rows at zero. This motivates a separate signed-margin diagnostic.

### Exploratory control on currently satisfied rows

In the [retrospective diagnostic](A26-B26/d10-modes-dormant.tsv), every predictor chooses only among the currently satisfied local rows outside the purchase. Retain the **signed** normalized margin \(s_i=(b_i-a_i x_t)/\|a_i\|_2\). The margin predictor selects the nearest row to violation. The projection predictors add the displacement term from the preceding equation to this signed margin, still driving the selected rows by their observed nonnegative violation. The site control uses normalized coefficient vectors as its response coordinates. The history control uses the twelve donor modes. The temporal-only control drops the donor coordinates and retains the discounted, residualized differences along this arm's own earlier responses. All orders are formed before reading the next point. The script first reproduces the stored top-eight forecast.

| Predictor on the 1,792 transitions with arrivals | Top-one hits | Top-eight hits | Mean regret | Mean with equal address weights |
|---|---:|---:|---:|---:|
| Signed margin | 1,286 | 1,548 | 0.03791 | 0.03605 |
| Site normals | 1,276 | 1,582 | 0.03682 | 0.03507 |
| Twelve donor modes | 1,127 | 1,527 | 0.04048 | 0.03772 |
| Donor modes plus temporal changes | 1,198 | 1,556 | 0.03488 | 0.03226 |
| Full donor covariance plus temporal changes | 1,246 | 1,562 | 0.03376 | 0.03125 |
| Temporal changes alone | 1,277 | 1,539 | 0.02939 | 0.02682 |

Regret is the largest normalized violation among new arrivals minus the chosen row’s next normalized violation. The chosen value is zero for a row that stays satisfied. The temporal-only projection reduces mean regret by 22.5% against signed margin. It improves 57 of the 82 contributing addresses and loses 24, with one tie. Signed margin still finds an arrival more often. This is evidence for estimating **severity conditional on an arrival**. The test reuses decisions taken by other policies, excludes transitions with no arrival and repeats some points across arms. It cannot establish the value of buying those forecasts or generalization to another alignment. A follow-up should freeze this estimator before new prices and decide when to spend a probe on a predicted reactivation.

## How many rows were necessary?

The [post-study audit](../tests/topology_family/a26_cover_min.py) pools checked weak points for each strict address and searches a minimum hitting set. A failed trial adds an entire column, and a strict trial retains its positive lift support. In this fixed library the number of required hits is a lower bound on purchase count, and a strict support supplies an upper bound. Premises must remain available for verification even when they receive zero LP price. A second minimum can be sought by blocking one row of the first optimum at a time. This is the [Strassen failed-subset idea](../../ogi-phylo-results/larch3-strassen-xlii-xliii.QQbBzDMh/cuts/README.md) applied to new addresses.

The [initial 24-trial audit](A26-B26/d10-modes-minimum.tsv) identifies two distinct minimum supports on 14 of 16 addresses. The [bounded follow-up](A26-B26/d10-modes-extra.tsv) retests deletions, prioritizes previously paid rows among observational ties and allows up to 128 more cover trials. Across both tests, nine addresses have minimum one, four have minimum two and two have minimum three. Rank 89 admits both \(\{50,162,284\}\) and \(\{51,162,284\}\). The purchase counts concern the frozen first-wave menus.

Rank 53 is the one additional transfer exclusion. Its 323 local rows together have a checked feasible point. With all those rows available, either missing ID 481 from box 44 or ID 640 from box 42 suffices alone at this box 46 recipient. Direct nomination found both and spectral nomination found 640. Across the complete menu of 645 rows the required total lies between three and six. The strict six are 104, 133, 157, 256, 287 and 640. The weak history still leaves 53,306 possible triples. None earns a strict claim from coverage alone.

## Where the deeper cuts paid

The [follow-up](../tests/topology_family/a26_lift_chain.py) applies two more separation waves to every surviving address. Earlier checked cuts can act as premises. A cut has depth one plus the maximum depth of its premises, with the original bank at zero. A second elimination order promotes earlier lifts and allows positive residuals up to 1/32 to leave the pivot set. Their coefficients are repaired by adding actual unary inequalities. Each wave retains at most 768 violated rows, preferring efficacy at the cutoff. The [109 pooled fits](A26-B26/d10-modes-depth.tsv) produced no additional exclusions. Of the 10,341 new rows tested, 9,229 used earlier lifts. A direct integer summation independent of the pivot machinery checks all levels on replay.

For the [paired integer reserve](../tests/topology_family/a26_lift_reserve.py) we selected the 31 remaining pooled models within 1/8 of 628 with a checked weak point. Use a ceiling of 63 nodes within 1/20, otherwise 31, following [A23](A23-forecast.md). Compare identical addresses and node allowances. Each arm chooses fractional branching sites from its own relaxation. Thus a stronger menu can change the split tree.

For nonnegative dual prices \(y\), site multiplicities \(c\), box \([l,u]\) and score offset \(B\), independently verify the lower price

\[
 B+b^T y+\sum_i\min\{l_i(c-A^Ty)_i, u_i(c-A^Ty)_i\}.
\]

The initial upper endpoints follow from the score cap and nonnegative site excesses. The node search can add valid charges for incompatible zero-slack equations modulo two or three. Their replay checks the signed dependencies and subtracts each charge from the available prices on every participating row. A branch splits one integral site at \(k\) into \(x_i\le k\) and \(x_i\ge k+1\). An address closes only when the root or both children recursively have strict integer receipts. A budget exit leaves the address open in that arm.

| Bank on the same 31 addresses | Nodes charged | Pivots | Strict roots |
|---|---:|---:|---:|
| Seed | 1,091 | 71,849 | 8 |
| Seed and local lifts | 839 | 60,357 | 12 |
| All first-wave offers | 875 | 64,344 | 11 |
| All offers through depth three | 857 | 65,115 | 13 |

The [reserve ledger](A26-B26/d10-modes-reserve.tsv) includes partial attempts. At rank 5 the seed ran out of nodes, local lifts closed in 43, expansion in 25 and the deep bank in three. At rank 66 those last three costs were five, 15 and 35. Rank 56 closed only with the deep bank. These comparisons concern the realized split policies and budgets. They leave the necessity of a particular depth open. The most useful change in this sample was to retain valid cuts for subsequent integer searches even when their pooled LP remained below the cap.

## Reproduction

The [research driver](../tests/topology_family/a26_modes.sh) reads the [A26 archive](../../ogi-phylo-results/larch3-A26-B26.aSa3Lwr5/modes/) and its upstream inputs. Python 3.11.15 and NumPy 2.4.6 were used, with SciPy 1.17.1 for numerical proposals. No production dependencies changed.

~~~bash
data=$(realpath ../ogi-phylo-results)
out=$(mktemp -d)
export PYTHON="$data/larch3-A24-B24.zSsgzIxi/integration/fit"
tests/topology_family/a26_modes.sh replay "$data" "$out"
tests/topology_family/a26_modes.sh dormant "$data" "$out"
~~~

The main integer replay checks the [29 result hashes](A26-B26/d10-modes-report.sha256) and the separate dormant-row analysis checks its [supplement pin](A26-B26/d10-modes-dormant.sha256). The first stage replays prices and weak points, recomputes policy decisions in chronological order, verifies every cut derivation and checks both sides of each credited integer split. The disjoint union is keyed by the original A25 address. The small controls enumerate 512 priced covers and 1,024 restricted or unrestricted cover tests and reject six malformed derivations. Use `regenerate` to rediscover the first-wave menus before replay, or `refit` to acquire all numerical proposals from scratch. Solver builds and floating-point libraries can change byte reproduction. A separate discovery run reproduced the first-wave seal. The full integer replay and dormant-row replay matched every published hash. Numerical acquisition was run once.
