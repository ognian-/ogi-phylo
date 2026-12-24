# A29 · Three prices on the signed d10 frontier

[A28 starting ledger](A28-cuts.md) · [Planned study](A29-B29/d10-stages.tsv) · [Extension](A29-B29/d10-extension-stages.tsv) · [Remaining priorities](A29-B29/d10-extension-priorities.tsv)

The target is a **named rooted binary topology with score at most 628**, on 297 distinct tips, with unordered children and the reference edge charged. All candidate counts below are upper bounds. The known construction scores 629. The candidate set at 628 could still be empty.

**The final upper is about $1.41078246\times10^{505}$, down 79.70% from A28.** Six parent addresses received new caps. Their combined upper fell by 97.23%. All six remain open. Across all 2,092 inherited addresses, 1,467 have positive caps. The first three now hold 41.17% of the total, at ranks 1,451, 1,211 and 100.

## Results on the three planned addresses

All three parent caps improve. **The planned study reduces their combined upper by 96.59%** and the all-parent upper by 61.45%, from about $6.950448\times10^{505}$ to $2.679530\times10^{505}$. The comparison keeps all other addresses fixed. The [exact stages](A29-B29/d10-stages.tsv) and [action ledger](A29-B29/d10-actions.tsv) give their separate contributions. Counts in the table are approximate.

| A26 rank | A28 cap | With joint prices, bans relaxed | After signing | After conditional follow-ups |
|---:|---:|---:|---:|---:|
| 586 | $2.3400\times10^{505}$ | $5.5921\times10^{502}$ | $9.0718\times10^{501}$ | $9.0718\times10^{501}$ |
| 1,632 | $1.2712\times10^{505}$ | $6.8492\times10^{504}$ | $1.6843\times10^{504}$ | $4.2642\times10^{503}$ |
| 100 | $8.1045\times10^{504}$ | $2.2006\times10^{504}$ | $1.0716\times10^{504}$ | $1.0716\times10^{504}$ |

The new third price alone brings rank 586 down to $2.8787\times10^{504}$. The joint requirement at scale 8 and the signed terms extend the reduction to **2,579-fold**. At rank 100 the joint signed reading gives bounds of about $2.11\times10^{492}$, $5.31\times10^{469}$, $1.17\times10^{468}$ and $1.07\times10^{504}$ on the four children in path order. Conditioning closes the first three. Only the child ending in +111 contributes to the final parent bound.

The [cost comparison](A29-B29/d10-match.tsv) uses the combined A28 cap of the same three addresses as denominator. Each arm keeps the best completed result of its own two scales. All planned readings fit their individual budgets.

| Reading | Calls | Products | CPU seconds | Target reduction |
|---|---:|---:|---:|---:|
| Sum, bans relaxed | 6 | 1,477,835 | 1.19 | 64.31% |
| Joint, bans relaxed | 6 | 1,901,200 | 6.57 | 79.41% |
| Sum, signed | 12 | 40,641,571 | 47.25 | 79.10% |
| Joint, signed | 12 | 41,676,771 | 163.65 | 93.75% |

The choice depends on the limiting resource. Under the scalar product bill alone, the signed joint prefix keeps all its gain in eight calls. Under simultaneous product, scan, storage and CPU ceilings, **the first joint call does not fit** in either panel. A retrospective reorder by increasing number of distinct priced clades, then original rank order and increasing scale, fits ten signed joint calls. Their 40.85% reduction falls short of the scalar arm's 79.10%. A large early joint gain can be expensive to acquire. The reordered accounting reuses observed costs.

## Capped extension on three more addresses

After the first study, ranks 502, 1,546 and 2,106 led the [intermediate priority list](A29-B29/d10-priorities.tsv). They hold one physical child apiece and 100 signed terms in total. The extension used scale 8 alone and repeated the same three-price and scalar controls. The 15 local groups received five million products, 24 million scans and two million slots per call. The [action ledger](A29-B29/d10-extension-actions.tsv) includes failures at cost.

| Rank | Incoming cap | After parent and child readings | After signed groups | After fallback |
|---:|---:|---:|---:|---:|
| 502 | $4.6722\times10^{504}$ | $4.6722\times10^{504}$ | $4.6722\times10^{504}$ | $5.7246\times10^{502}$ |
| 1,546 | $4.4033\times10^{504}$ | $7.8024\times10^{503}$ | $7.8024\times10^{503}$ | $8.3645\times10^{501}$ |
| 2,106 | $3.6837\times10^{504}$ | $8.4735\times10^{503}$ | $6.0617\times10^{501}$ | $6.0617\times10^{501}$ |

All three signed joint readings at the original addresses hit a resource limit. The signed scalar reading completed only on rank 2,106. Within matched aggregate ceilings neither signed arm gained anything in the original order. In the [width-first comparison](A29-B29/d10-extension-match.tsv), the relaxed joint arm captured 35.57% against the scalar arm's 11.40%. With bans included the scalar arm captured 22.23% and the joint arm zero.

The gains came from narrowing the address first. Eleven [groups](A29-B29/d10-extension-groups.tsv) closed with local prices. Five of the 30 signed group readings exhausted a budget. A follow-up retried only those five by [keeping the common required clades and dropping every prohibition](../tests/topology_family/a29_fallback.py). Each retry received the relaxed parent budget. Every feasible tree in the group passes its conditional price and extends those requirements. Counting all such hits can only add trees, even if the price is unlicensed on some added trees.

Four retries completed. Rank 502's second group exhausted its slot limit on the joint retry and retained a signed single-price cap of about $1.66\times10^{494}$. The first group dominated the remaining cap. At rank 1,546 the only open group was the third. The [child bounds](A29-B29/d10-extension-children.tsv) reproduce a 99.44% reduction on this panel and a further 47.35% overall. The original signed arithmetic remains separate. These prices do not depend on any U29 probes.

## A third price at the same physical address

Take the three largest A28 positive caps, at stable ranks 586 and 1,632 in box 43 and rank 100 in box 53. They hold 63.62% of the starting upper. Preserve both [previous licences](A28-proof.md), including the exact row multipliers, and reuse the same clade display indicators. The [third proposal](../tests/topology_family/a29_price.py) begins with the licensed projected block and conditional site rows. Double the objective coefficient on clades with zero fee in both previous proposals. This changes where the solver looks. Its objective value carries no proof weight.

For a pair of compatible clades $x,y$, compute a lower bound on each site’s excess under four choices of additional mandatory clades. Take the larger of the site minimum with those clades required and any previously certified site floor. Let $b,u,v,h$ be its floors under the original requirements, with $x$, with $y$ and with both. If $h>u+v-b$ then add

$$e_i \ge u+v-h+(h-v)z_x+(h-u)z_y.$$

At displays $(1,0),(0,1),(1,1)$ the right side equals $u,v,h$ respectively. At $(0,0)$ it lies below $b$. Recompute the paid pairs by a separate single-site Sankoff evaluator. The three parent fits introduced 1,513 such rows. **None received a positive multiplier at the original parent.** Their introduction cannot explain the numerical gain on its own. The [licence table](A29-B29/d10-licences.tsv) separates these proposals from the later conditional fits. Exactly one pair row received a positive multiplier in group three at rank 1,632. No pair row received one in the [extension fits](A29-B29/d10-extension-licences.tsv).

As in A28, reconstruct all inequalities with exact integer multipliers. Eliminate non-display terms with certified variable bounds, then release negative display fees. At scales 4 and 8 use the maximum compatible downward [rounding loss](A28-cuts.md#recovering-large-histogram-refusals) on the required hierarchy. Each accepted tree must satisfy all three resulting integer inequalities $W_j(T)\ge h_j$. The scalar comparator uses $\sum_j W_j\ge\sum_j h_j$ **after** this same rounding. Thus scalar and joint runs have identical fees, thresholds and rounding charges.

## The signed calculation

The [input loader](../tests/topology_family/a29_data.py) checks the A28 parent and domain files and the A27 wave-20 requirements, prohibitions, owners and signed filters. The first six target children contain 66 terms. A signed term has a set of required marks, a set of forbidden marks and an integer coefficient. Every term's zero-price count must reproduce its archived mass. For a common hit predicate $H$, its count in a child with signed indicator $\sum_i c_i 1_{S_i}$ is exactly

$$\sum_i c_i\,|S_i\cap H|.$$

Never combine different predicates across the positive and negative terms of the same expression. If a term exceeds a budget, discard the whole reading on that child. On every comparable completed call, check that the joint count is bounded by the sum and marginal counts both before and after signing. To rejoin siblings, retain the best complete bound per child, **sum those bounds, then cap once at the original parent**. Keep the 1,811 inherited physical domains and their old arithmetic values identifiable separately from the numerical prices.

[Conditioning](../tests/topology_family/a29_condition.py) first pays for mandatory marks. A forbidden mark or one crossing a requirement cannot contribute. For each nonempty subset of price axes, maximize its summed fees over the remaining crossing-free sets. These maxima are upper bounds on what a tree can still display and can have different witnesses. If omitting $x$ makes a required threshold unreachable, force $x$ and remove its crossing alternatives. If displaying $x$ cannot hit the thresholds, delete its fee. No old hit used it and all fees are nonnegative. Release a prohibition only if the corresponding clade has already been made impossible on a hit. Each operation preserves the accepted trees of that term.

The [polynomial recurrence](../tests/topology_family/a29_tail.py) extends the [compatible-maxima calculation](A28-proof.md#exact-tails-from-compatible-maxima) to three coordinates and forbidden clades. In a required node, write the displayed-price monomial using the factors $1+(t^{w_x}-1)z_x$ for positively priced marks. A prohibition contributes $1-z_x$. Expand only compatible subsets, contracting a selected maximal clade covering $k$ children by $k-1$ places. A prohibited clade selected in this expansion has zero fee and coefficient $-1$. Reversing prices around the coordinate maxima makes every subsequent deficit shift nonnegative, including both terms of the signed difference. A digit guard prevents carries between coordinates.

A full final histogram is unnecessary. The [terminal join](../tests/topology_family/a29_join.py) keeps the exterior contraction degree and splits disconnected factors. If a connected component has more than twelve charged marks, expose a maximal mark before the last multiplication. In the take branch its interior and exterior become independent regions. Evaluate one and keep the other open. Sweep the first deficit in reverse order on one side and forward on the other. The admissible partners form a prefix in the second coordinate or a rectangle from the origin in the last two. A Fenwick tree sums that prefix or rectangle, including signed coefficients. Contracting $d$ places in a node of size $n$ gives $(2(n-d)-3)!!$ exterior resolutions. Sum over the degrees only after this factor has been charged.

## Conditioning a price inside a signed sum

For each set of terms with identical requirements, [split on disputed prohibitions](../tests/topology_family/a29_signed.py). The absent branch removes that prohibition from each residual test. The present branch drops every term forbidding it and releases prohibitions crossing the new requirement. Merge equal terms and recurse. Both branches retain all common conditions. This proves an identity pointwise, independently of any tree counts.

Every surviving terminal piece here has coefficient $+1$. That proves each resulting group indicator nonnegative. A group can now retain its own best reading, and a [new third price](../tests/topology_family/a29_groups.py) can use its shared requirements and common prohibitions. Recheck all inherited projection licences at that restricted address. The free displays must be a subset of the original parent's. Keep one common predicate across every term of a group. The resulting caps are added by child and then by parent.

These follow-ups were chosen after inspecting the signed readings. They are separate from the matched comparison. Twelve of fifteen grouped third prices give zero. Rank 1,632 retains a single group, number six. Its joint cap is about $6.977\times10^{503}$. [Splitting that group](../tests/topology_family/a29_leaves.py) into its three positive terminal pieces and relicensing the third reading separately excludes the first two. The last piece retains the earlier grouped joint bound applied to that piece. The [group ledger](A29-B29/d10-groups.tsv) and [child ledger](A29-B29/d10-children.tsv) preserve the distinction.

## Charging work

The [pricing experiment](../tests/topology_family/a29_measure.py) gives each relaxed parent call three million coefficient products, sixteen million candidate scans and one million cumulative slots. A signed child call shares 25 million products, 120 million scans and eight million slots across all its signed terms. Each sum and joint pair receives the same limits. The product bill counts actual coefficient pairs multiplied, including the aggregated partners at a terminal query. Scans count admitted candidates and terminal sweep entries. Individual Fenwick updates enter the timing only. Slots count admitted polynomial dictionaries and auxiliary records. Clock readings include Python overhead and the extra indexing. Slot counts serve as a storage proxy. The action tables report query work. They exclude fitting, building the rounded fees and auditing the original signed masses. A candidate in a signed stage is the sum of the best complete child bounds available by then. Group and positive stages also retain earlier choices. A refused relaxed reading carries the incumbent.

The [prefix comparison](A29-B29/d10-match.tsv) starts each arm at the A28 bounds, keeping all other parents fixed. It walks the same three ranks and the same two scales for both arms. The product-only and matched rows stop before the first call exceeding a shared ceiling. Use the smaller of the two complete bills in each resource, including recorded CPU nanoseconds in the matched rows. An unattempted suffix keeps its incumbent. CPU comparisons are retrospective and machine-specific. The complete proof can keep all successful readings regardless of timing.

## Verification

The separate [accountant](../tests/topology_family/a29_audit.py) starts from signed term values, rearranges the group and child minima and checks every parent against the incoming ledger. Seven damaged records are rejected in each panel, including a sign change and an incorrect child bound in each, a damaged positive partition in the first and a misdirected fallback in the second. The [literal checks](../tests/topology_family/a29_literal.py) compare enumeration with two recursions on all 945 six-tip named trees. They agree on 384 signed tails, including 151 strict prohibition gains, 48 pressure reductions and 128 signed partitions. All 128 relaxed fallback bounds dominate their groups, including 28 positive cases. The literal test also checks 456 pair rows against direct site scores conditional on at least one unit of excess. Without that condition these toy sites gave no strict pair rows. Forced product, scan and storage refusals exercise the fallback paths.

## Replay

Run from the research checkout with Bash, Python 3.11 or later, NumPy and the earlier local archives in place. The driver accepts the interpreter via the PYTHON environment variable.

~~~bash
data=$(realpath ../ogi-phylo-results)
out="$data/larch3-A29-B29.mhdFDpuN/proof"
bash tests/topology_family/a29_proof.sh --ledger "$out" "$data"
bash tests/topology_family/a29_proof.sh --check "$out" "$data"
~~~

The [driver](../tests/topology_family/a29_proof.sh) first checks the [primary](A29-B29/d10-proof.sha256) and [extension](A29-B29/d10-extension.sha256) receipts and their published tables for the archived run. Both manifests include CPU timings. The two sets of timings remain separate. The combined endpoint is in `proof/extension/limits.tsv` with the primary cap as `incoming` and the combined cap as `effective`. Its `domains.tsv` retains all inherited arithmetic, including children with new zero caps, so the [planned](A29-B29/d10-children.tsv) and [extension](A29-B29/d10-extension-children.tsv) child ledgers should be consulted before further work. The ledger command repeats the accounting, mutations and literal controls. The full check additionally replays the new price licences and deficit queries using integer arithmetic, with no numerical solver. A28 price coefficients and earlier signed inputs are pinned by digest. Use a fresh output directory and omit the mode to rerun measurements with the archived multipliers. Set A29_REFIT=1 and A29_FIT_PYTHON to a Python with the SciPy HiGHS interface for new proposals.
