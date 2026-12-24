# A27 · Which response should survive a failed price?

**All 32 remaining addresses in boxes 35, 52, 82, 96 and 100 close at the d10 cap of 628.** The most useful search memory was the gain in the integer price on each side of a previous split. It also helped at the two largest addresses that survived the initial signed LP.

The temporal forecast did predict severity on new addresses. Its mean regret was **10.45% lower** than signed margin. At the six-row ceiling, buying a predicted dormant row alongside the leading violation closed ten addresses. Direct sequential append closed eleven.

The [disjoint ledger](A27-B27/d10-modes-closures.tsv) removes **89 of 127 attempted addresses**, representing **37.6631%** of the incoming A26 effective count. [By box](A27-B27/d10-modes-boxes.tsv), 31 closed at baseline, 13 on the first-wave pool and 45 on reserve work. The last group includes two additional pooled prices and 43 integer branch proofs. These are exclusions of entire signed regions before overlap with other A27 work. The campaign assembly accounts for overlap. This experiment alone leaves 3,116 wave 19 addresses and makes no claim of an improved unrestricted bound.

## A prospective test on the new frontier

The [input driver](../tests/topology_family/a27_modes_base.py) pins the A26 wave 19 leaves, origins and filters. Rank by decreasing effective count and then full address. Among the first 97, rank 41 repeats a set of required and forbidden clades from the A26 initial price panel. Retain it for proof only. The other 96 define the prospective panel. Add all addresses of any box with at most nine survivors to the proof study, bringing the union to 127. The comparisons are within one alignment. Addresses can share ancestors, cuts and much of their support.

The baseline uses signed site inequalities and the 1,705 historical conflict offers described in [A26](A26-modes.md). Every conflict used directly or as a premise must fail its entire local option join. Reconstruct the modulus-two and modulus-three integer cuts on the recipient, including actual unary floors and fixed zeros. The historical template bank comes from A25 outside the original box. A transferred recipe gets no credit without a new integer proof. Across all targets, 19,307 local and 23,771 additional imported offers survived these checks and positive violation at the initial point.

The [protocol](A27-B27/d10-modes-protocol.txt) and [seal](A27-B27/d10-modes-seal.sha256) bind the panel, baseline points, code and offers before collecting any new responses. Fifteen of the 96 prospective addresses closed at baseline. Ranks 65 and 77 had no local cuts. All 79 others entered every schedule. These policies see only local offers and their own response history. Each starts from a cleared LP basis. Each step retains previous purchases and stops upon a strict price, missing checked point, no positive violation or budget exhaustion.

### Predicting the next newly violated row

For each signed inequality \(a_i^T x\ge b_i\), use the observed fractional point \(x_t\) and the signed margin

\[
 s_{it}=(b_i-a_i^T x_t)/\lVert a_i\rVert_2,
 \qquad h_{it}=\max(0,s_{it}).
\]

A dormant row is an unpurchased row with \(s_{it}\le 0\). For each past step \(u=1,\ldots,t\), the [temporal operator](../tests/topology_family/a27_cover.py) uses the column \(2^{-(t-u)/2}(h_u-h_{u-1})\). Residualize the columns against an intercept, log row norm and initial efficacy to get \(R\). If \(B\) consists of all previous purchases and the leading new active row, predict the signed next violation by

\[
 \widehat s_{t+1}=s_t-R R_B^T(R_B R_B^T+10^{-4} I)^{-1} h_{B,t}.
\]

The response uses just the observed temporal changes at this address. There is no donor-motion component. The site control substitutes normalized coefficient rows for \(R\). Trend extrapolates the last signed change. Peak adds the maximum past positive violation to the current signed margin.

Freeze predictions on the direct one-row append path before the next solve. An arrival occurs when some currently dormant row becomes strictly violated at the next checked point. Measure regret as the largest positive normalized violation among those candidates less the positive part captured by the first prediction. Ties in scores rounded to \(10^{-9}\) favor smaller named IDs. Sign tests use exact integers.

The first six calls yielded 365 transitions, 354 checked next points, 280 with eligible dormant candidates and 141 with arrivals. The other 139 eligible cases all have zero regret. The primary metric conditions on arrivals across 54 addresses. The [full table](A27-B27/d10-modes-forecast.tsv) includes controls and a twelve-call sensitivity analysis.

| Predictor | Top one | Top eight | Mean regret | Mean by address | Addresses beating / losing to margin |
|---|---:|---:|---:|---:|---:|
| Signed margin | 17 | 46 | 0.02257 | 0.02044 | 0 / 0 |
| Temporal | 19 | 60 | 0.02021 | 0.01805 | 18 / 7 |
| Trend | 24 | 50 | 0.02208 | 0.02016 | 13 / 11 |
| Site | 24 | 61 | 0.02094 | 0.01896 | 17 / 8 |
| Peak | 12 | 52 | 0.02248 | 0.02025 | 10 / 10 |

Through twelve calls, temporal reduced mean regret by 11.67% on 203 arrivals and won 21 addresses to seven. The site control hit more often. Severity and hit rate therefore favor different choices. Multiple observations per address and shared ancestry make a claim about independent replications premature.

A [retrospective holdout check](A27-B27/d10-modes-holdout.tsv) found that 41 of the 96 signings had appeared in the older A25 baseline. Among the 55 outside both older panels, 38 had local offers. Temporal mean regret fell from 0.02534 to 0.02200 on 79 arrivals through six calls. It won seven addresses and lost three. All three of append, margin and temporal closed six at six rows.

### Paying for the forecast

Append buys the strongest positive normalized violation. Direct2 buys the next active row as well, falling back to signed margin. The margin and temporal policies instead add the highest-scoring dormant partner when available. The gated policy prefers a second active row unless the temporal forecast beats its current efficacy. The [schedule table](A27-B27/d10-modes-schedules.tsv) shows all row and call ceilings. Price gain uses the last audited lower price clipped at 628 less the initial lower price.

| Policy | Strict at 6 rows | Strict at 12 rows | Calls at 12 rows | Rows bought | Pivots | Mean capped gain |
|---|---:|---:|---:|---:|---:|---:|
| Append | 11 | 11 | 504 | 504 | 47,394 | 0.04459 |
| Direct2 | 11 | 11 | 338 | 676 | 45,679 | 0.04334 |
| Margin | 10 | 11 | 357 | 714 | 45,674 | 0.04132 |
| Temporal | 10 | 11 | 356 | 712 | 45,683 | 0.04163 |
| Gated | 11 | 11 | 338 | 676 | 45,672 | 0.04334 |

At rank 6 append needed four rows. Direct2 took six. Both dormant policies took eight. At six calls every schedule closed the same eleven addresses. Buying all local offers in one solve per address also closed eleven. The expanded pool added rank 66. Across the wider proof panel it added another closure at rank 2711. The scheduler has little headroom on this fixed local menu. A more promising use for the forecast is to prepare a missing row outside that menu or precompute its proof while waiting for the current response.

## From fractional prices to strict integer exclusions

The proof stage is exploratory. The [deeper search](../tests/topology_family/a27_lift_chain.py) applies three more waves of the A26 separator to the full pool, also allowing a fresh pivot order on empty menus. The [146 additional solves](A27-B27/d10-modes-chain.tsv) bought 15,282 more inequalities. Each new row can use previous waves as premises. A separate summation checks every coefficient and right-side rounding from scratch. Rank 34 closed in wave two. Rank 12 closed in wave three, with maximum positive dual premise depth two. The acquisition wave alone cannot establish that a particular depth is necessary.

The [integer search](../tests/topology_family/a27_lift_reserve.py) uses the signed affine box price and modular charges from A26. Every site starts with a proved floor and the cap-implied upper endpoint. The fitter temporarily removes columns fixed at zero, drops rows already paid by the floors and retains the strongest right side for each remaining body. Dual weights map back to the original row numbers. For site multiplicities \(c\), box endpoints \(l,u\) and nonnegative prices \(y\), replay the integer numerator of

\[
 375+b^T y + \sum_i\min\{l_i(c-A^Ty)_i,u_i(c-A^Ty)_i\}.
\]

The denominator is \(10^{10}\). Incompatible zero-slack equations modulo two or three can increase the price if their sparse dependencies check and the available multipliers cover the charge. A leaf must beat 628 strictly. A split at \(k\) needs both children \(x_i\le k\) and \(x_i\ge k+1\). Any exhausted budget, missing split or insufficient price leaves that subtree unresolved. A point satisfying the relaxation gives no tree witness.

### Remembering which splits paid

The seed search runs on 52 baseline survivors. Small boxes receive up to 255 nodes per surviving address. Elsewhere take ranks through 12 and addresses with baseline price within 1/8 of the cap. Allow 63 nodes within 1/20 and 31 otherwise. The initial split score is the distance to the nearest integer times site multiplicity. This arm closed 29 roots in 2,380 nodes. Some also closed by lifting.

The [split prior](../tests/topology_family/a27_lift_reprice.py) takes the affine child price less the parent price on all 2,328 traversed seed edges. Clip each increase to the interval from zero to 0.1. For each of 91 observed sites and each direction, shrink its mean toward the pooled mean with four pseudo-observations. Use the pooled mean on unseen edges. For a fractional site value \(k+f\), estimate \(a=f\bar g_{i,L}\) and \(b=(1-f)\bar g_{i,R}\). Maximize \(10\min(a,b)+\max(a,b)\) with deterministic integer rounding. Only split decisions use these averages. Every new child must earn its own fresh price.

After the seed attempts, four small-box addresses remained. Each had spent all 255 nodes. Repeating the same LP with the split prior and a 511-node ceiling closed ranks 2452, 1818, 1765 and 2333 in **21, 35, 137 and 55** nodes. Each fit inside the original allowance. Both the failed search and the retry count toward work.

The [paired follow-up](../tests/topology_family/a27_lift_deep.py) considered remaining roots within 1/8 of the final pooled cap plus survivors through rank 12. Rank 62 received the larger budget because of its residual mass in a separate study. Compare identical banks through four waves, with both split rules allowed 127 nodes on ranks through 12, rank 62 and roots within 1/20, otherwise 63.

| Split rule on the same 30 roots | Nodes | Pivots | Strict roots |
|---|---:|---:|---:|
| Most fractional, weighted by multiplicity | 1,876 | 150,959 | 13 |
| Historical left and right gains | 875 | 96,875 | 23 |

The [work ledger](A27-B27/d10-modes-branches.tsv) includes partial attempts. The prior closed all thirteen direct wins plus ranks 1, 3, 32, 56, 57, 71, 81, 82, 92 and 95, an extra 7.5117% of the incoming effective count in this comparison. Ranks 1 and 3 took eleven and thirteen nodes after the direct rule exhausted 127 on each. At rank 53 direct took three nodes and the prior took seven. The two arms have the same menu and node ceilings. The prior also has access to the already purchased seed history, which cost 161,057 pivots.

The empirical prior can include earlier edges from the very address being retried. These [per-address results](A27-B27/d10-modes-integer.tsv) measure reuse of a paid search history. To measure transfer to genuinely new addresses, next freeze the prior before opening a fresh panel and compare with a version withholding each entire target box. Retain the identity of the signed restrictions with every training edge so near-duplicate descendants can be separated.

## Six expensive survivors and a site bound triggered by tight blocks

A later moment calculation highlighted six different wave 19 addresses. This follow-up is separate from the sealed experiment. [Four closed](A27-B27/d10-modes-follow.tsv) by applying the existing seed split prior directly to the signed relaxation. Ranks 1528, 862, 1739 and 768 needed 11, 19, 13 and 45 nodes. Allow 255 nodes under the prior, then a 127-node fallback using the original split score on failures.

At ranks 264 and 1970, the search found [integral excess vectors](A27-B27/d10-modes-follow-vectors.tsv) costing exactly 628. Each belongs to the corresponding recorded weak branch, meets every signed site inequality and satisfies every active historical offer. Any valid integer rounding of just those rows must retain the vector. In fact, a simultaneous choice of clades exists for **every tight event** in each projection bank. The [support table](A27-B27/d10-modes-follow-supports.tsv) records those choices and the smaller sets forced before making any choice. These clades are compatible with each other and the signed premises. They do not assert existence of a tree realizing the claimed site costs.

| Rank | Tight events | Distinct live option families | Clades forced / selected | Sites whose claimed excess is too low under forced clades |
|---|---:|---:|---:|---|
| 264 | 345 | 256 | 66 / 73 | 432, 443, 546, 588 |
| 1970 | 320 | 239 | 64 / 69 | 7, 305, 336, 411, 459 |

The [per-site check](A27-B27/d10-modes-follow-sites.tsv) found no positive excess with a complete perfect option already displayed. A stronger test asks how cheaply each site can be realized by **any** binary refinement of the mandatory hierarchy. Let \(F_v(a)\) include the stem from the outside state \(a\) to a mandatory clade \(v\). A leaf pays zero or one for matching its observation. At an unresolved node use

\[
 F_v(a)=\min_{S\ni a}\left[|S|-1+\sum_{u\text{ child of }v}\min_{b\in S}F_u(b)\right].
\]

Take the fixed reference as the outside root state. Every refinement joins the outside state and the states at the child attachment points, spending at least one change per additional distinct state. Conversely, group attachments by state, connect those groups with one edge per change and resolve same-state branches freely. Suppressing any unary vertices cannot increase cost. This gives the [single-site minimum](../tests/topology_family/a27_lift_follow.py) when ignoring prohibited clades. Different sites may prefer different refinements. A failure on one chosen support eliminates that choice. Failure on clades forced across all choices eliminates the particular excess vector.

### Charging for losing the trigger

For a tight-event premise \(j\), write \(g_j(x)\ge 0\) for its integral slack. On the conjunction of zero slacks in \(J\), intersect each event's still available clade options, add every common clade and repeat incompatibility filtering to a fixed point. Compute the resulting site floor above its unconstrained minimum, \(D_i(J)\). The [first separator](../tests/topology_family/a27_lift_trigger.py) shortens the clade requirements by deletion, traces them to named events and derives

\[
 x_i+\sum_{j\in J}\lambda_j g_j(x)\ \ge\ D_i(J).
\]

A lost premise costs at least one integer unit of slack. Start with price \(D_i(J)-D_i(\varnothing)\), then lower the individual prices sequentially. Check every possible set \(A\) of lost premises by verifying \(D_i(J\setminus A)+\sum_{j\in A}\lambda_j\ge D_i(J)\). All acquired cuts have at most four premises. For instance, at rank 264 the perfect singleton events for sites 656 and 549 force excess at least four on site 443. Their checked inequality is \(x_{443}+x_{549}+x_{656}\ge4\).

The [first repricing](A27-B27/d10-modes-follow-trigger.tsv) closed 1970 in eleven nodes after reducing its pooled gap from 0.135192 to 0.039069. At 264 the root gap barely moved and the search reached a different integer survivor after 416 nodes. This time the intersection alone gave no contradiction. The [second separator](../tests/topology_family/a27_lift_union.py) designates one event in a short trigger and takes the **minimum over every surviving option** of the site floor with that option's additional clades. Recompute that minimum for every subset retaining the event. Use the common-intersection floor if the event becomes slack. The inequality is valid under every permitted choice.

| Retry on rank 264 | Rows retained | Pooled gap to 628 | Nodes | Result |
|---|---:|---:|---:|---|
| Common clades | 26 | 0.173257 | 416 | Integral survivor |
| First option split | 42 | 0.171028 | 202 | Integral survivor |
| Further common clades | 43 | 0.171028 | 208 | Integral survivor |
| Further common clades | 45 | 0.171028 | 211 | Integral survivor |
| Second option split | 65 | 0.166767 | 131 | Strict |

The [last proof](A27-B27/d10-modes-follow-union.tsv) needed 66 strict terminals, two of them using modular charges. All four preceding failed searches remain in the cost record, along with the initial attempts. The small change in pooled price would have undervalued this approach. For future scheduling, retain which integral points a proposed support can invalidate and learn which combinations of site, event and clade option prevent recurrence. A useful next test would compare against equally expensive discovery using intersections alone on untouched addresses.

## Replay

The [driver](../tests/topology_family/a27_modes.sh) uses the [A27 archive](../../ogi-phylo-results/larch3-A27-B27.vrbzyRru/modes/) and its upstream dependencies. The campaign used Python 3.11.15 and NumPy 2.4.6, with SciPy 1.17.1 only for numerical proposals. These are offline research tools. No production dependencies changed.

~~~bash
data=$(realpath ../ogi-phylo-results)
out=$(mktemp -d)
export PYTHON="$data/larch3-A24-B24.zSsgzIxi/integration/fit"
tests/topology_family/a27_modes.sh controls
tests/topology_family/a27_modes.sh replay "$data" "$out"
tests/topology_family/a27_modes.sh holdout "$data" "$out"
tests/topology_family/a27_modes_follow.sh --check "$data" "$out/follow"
~~~

The controls compare 64 temporal projections with a second ridge formula and check partner purchases, exhausted menus, a weak child and six malformed branch receipts. Replay verifies the seal, regenerates decisions on the saved LP points, checks all raw prices and recursive branch partitions, rebuilds the disjoint address ledger and compares the [published hashes](A27-B27/d10-modes-report.sha256). It verifies actual integer splits without requiring a solver to recreate fractional split choices. Use `regenerate` to rediscover first-wave menus or `refit` to reacquire all numerical proposals. Exact byte reproduction can depend on the numerical libraries.

The [supplementary driver](../tests/topology_family/a27_modes_follow.sh) checks the six later addresses in a separate directory. It compares 972 soft costs against exhaustive binary split DP, verifies integral points inside their recorded boxes, regenerates every conditional price and checks both child proofs. The [follow-up manifest](A27-B27/d10-modes-follow.sha256) binds the vectors, supports, receipts and six exclusions. The acquisition mode is `--fit`. Both solver-free replays and the [holdout check](A27-B27/d10-modes-holdout.sha256) reproduced the published files. Numerical acquisition was staged. No independent full numerical refit was performed.
