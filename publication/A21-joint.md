# A21 d2 · Two marks on the same refinement

The supplemental upper bound on the number of named rooted binary optima falls from **3.183065 × 10¹⁵¹** to **1.089886 × 10¹⁴⁹**, a factor of **292**. The certified parsimony score remains **493**. This experiment counts labeled refinements. It uses Python integer arithmetic over the [A19 hierarchy](A19-d2.md) and [A20 single-credit calculation](A20-d2.md). Native results and the constructive lower count remain separate.

The new calculation replaces only the contributions of boxes 3 and 5 in the 97-box comparison. It retains box 99. The [exact upper counts](A21-B21/joint-upper.tsv) separate the effects of conditioning, score coverage and fractional prices.

| Experiment | Upper over all 97 |
|---|---:|
| A20 single credit with prior exclusions | 3.183065 × 10¹⁵¹ |
| Require the exact prior high threshold in the second branch | 3.183065 × 10¹⁵¹ |
| Reprice the first two low branches together and reoptimize thresholds | 4.013838 × 10¹⁴⁹ |
| Stratify by credit and use five separate mark distributions | 2.565962 × 10¹⁵¹ |
| Keep the first two scores jointly through three changes | 4.012357 × 10¹⁴⁹ |
| Extend the first score to four in box 3 | 1.263149 × 10¹⁴⁹ |
| Include fractional prices | 1.262821 × 10¹⁴⁹ |
| Add the complementary two-by-four chart in box 3 | **1.089886 × 10¹⁴⁹** |

The proposed earlier exclusion was a useful control. It removes only about 3.2 × 10⁻¹¹ of the previous bound. The large improvement comes from imposing the *other* mark's affordable score even on the first branch. In box 3 at exactly 13 credits, a single mark permits 1.883 × 10¹⁵¹ weighted refinements. Requiring both first marks to have at most two changes permits only 1.664 × 10¹⁴². At 14 credits the two marks can spend just one additional change between them. The 3 × 3 calculation leaves **97%** of the box 3 bound at credits 15 and 16.

## What a tree must pay

Fix an A19 box and its compulsory hierarchy. Work with the same relaxed menus of child and exterior responses. Every local binary resolution has distinct named terminals, with child order ignored. Weight the resulting tuples of resolutions by A19's common multiplicity factor. Ignoring further bans and response restrictions gives an upper bound.

Let $C$ be the number of **distinct sites** for which at least one candidate split is displayed. The [single-credit transform](../tests/topology_family/a20_d2_once.py) verifies the common outgroup and the ownership of each site's alternatives. Its signed inclusion and subtraction terms track the union of pending site bits. Disjoint selected subtrees cannot share a bit because all reoriented alternative cuts for one site intersect. The final scalar counts each credited site once.

Let $T$ equal 13 in box 3 and 8 in box 5. The A17 floor and the blanket two-change charges give the necessary condition $C\ge T$. The five marked groups use disjoint sites. Write $m_g$ for the number of sites in group $g$, $s_g$ for its induced binary Fitch score and $p(s)=\max(0,s-2)$. The stronger necessary condition is

$$
\sum_{g=1}^5 m_g p(s_g) \le C-T.
$$

For each marked site the [input checks](../tests/topology_family/a21_joint_run.py) find a binary coloring of the four letters and a representative terminal forced to the appropriate side on every colored branch, including the exterior. Taking one such representative per branch, deleting other tips and grouping letters cannot increase the connecting score. Each group can therefore debit any excess over two once per site. Every credited cut at that group separates the two sets of anchors, hence forces an induced score of one. No debit duplicates a previously removed credit. This is a joint lower bound on site costs even though different sites can use different representatives.

## Counting two scores exactly

The leading two marks are sites 121 and 23 in box 3 and the reverse in box 5. Each pair belongs to one junction. After swapping binary labels when needed, the terminal pairs lie in the closed six-state alphabet `**`, `*B`, `B*`, `AB`, `BA`, `BB`, where `*` allows both letters. [The profile calculation](../tests/topology_family/a21_joint_profiles.py) rejects inputs outside this domain. Each contraction propagates the **joint** Fitch root masks and both accumulated scores. Multiplying two separate single-site root histograms would lose the shared topology.

For each terminal profile $q$ introduce a variable $x_q$. Let $F_{m,i,j}$ be the exponential generating function for rooted binary trees with root mask pair $m$ and score pair $(i,j)$. Labeled leaves contribute single variables. A binary root contributes half the ordered product of child functions with the two coordinate-wise Fitch joins and their cost increments. A completely indifferent terminal can be restored later. With $n>0$ active terminals and $f$ indifferent terminals, the insertion multiplier is $R(n+f)/R(n)$ for $R(n)=(2n-3)!!$.

Order masks by coordinate-wise inclusion. The zero-cost generating function summed over all root masks containing $m$ equals

$$
1-r_m,\qquad r_m=\sqrt{1-2\sum_{q\supseteq m}x_q}.
$$

Indeed every leaf must contain $m$, and the unordered rooted binary recurrence is $F=X+F^2/2$. Invert on this mask order to obtain the exact zero-score root functions. At positive total degree, a term containing $F_{m,i,j}$ unchanged must attach a zero-score child containing $m$. Moving those terms to the left leaves multiplier $r_m$. All other terms use lower score degree or strictly larger masks at the same degree. The functions therefore reduce to finite Laurent polynomials in the radicals $r_m$. The code scales by $2^{\max(i+j-1,0)}$ and verifies every division exactly.

Differentiate at zero to recover the count for the actual labeled profile multiset. The three crisp profile variables each enter only one radical. Differentiate them first. Only two ambiguous variables remain, each in its own power and a shared power. The remaining derivative is a two-dimensional binomial convolution. No floating point counts enter the proof.

The [signed chart](../tests/topology_family/a21_joint.py) uses these distributions inside every compatible contraction. It counts scores 1 through 3 jointly, with credit pooled at $T+6$. Single-mark charts keep scores 1 through 4 at each exact credit and compute the residual bin of at least five by subtraction. Every marginal must sum to the full relaxed hierarchy count. Summing over the credit coordinate must restore the unconditional single-mark histogram and the joint histogram computed at the original exterior without event corrections.

## Two ways of using the histogram

In the [ordered comparison](A21-B21/joint-plans.tsv) the original first threshold was three. The second branch already excludes first score one. Its extra correction removes intersections with first score two. The stronger experiment repeats all 243 threshold schedules in the selected order of each box. At a first low score $i$, if $C-T-p(i)$ is zero or one, the other score is at most two or three respectively. Sum just those joint cells. For larger slack keep the entire first marginal. At a second low score, apply the same test to the first mark and enforce its high threshold. When the remaining slack permits an unknown high score, subtract the exact disallowed low cells from the second marginal. The all-high continuation uses the original A20 transfers. Pooling at $T+6$ changes none of these tests.

The [credit-stratified comparison](A21-B21/joint-covers.tsv) uses all five marks. At each exact $C\ge T$, choose nonnegative integer thresholds $h_g$ summing to $C-T+1$. Every qualifying resolution satisfies $m_gp(s_g)<h_g$ at some group. The sum of the corresponding marginal capacities bounds the union. A finite knapsack minimizes this sum. The scalar tail bin is charged at the least possible penalty for the bin.

For the paired calculation, combine the first two groups into one with penalty $p(i)+p(j)$. At a candidate threshold, pay for every known joint cell below threshold once and subtract **all** known cells from the two marginal capacity vectors. Any remaining eligible pair must use an unknown cell. Buy a subset of rows and then every column incident to an eligible cell left uncovered. The cheapest such cover bounds the remaining count by a sum of marginal capacities. There are only 32 row subsets. The [integer audit](../tests/topology_family/a21_joint_report.py) checks that every allowed unknown cell has a purchased endpoint. At $C\ge T+6$ the pooled cells cannot be assigned to exact credit slices, so the cover ignores them. A dash in the policy records a slice where the full population was retained. Row and column masks use the low bit for score one.

## Extending one mark beyond three

The largest gains from extending the chart involve score four at one site and a low score at the other. The second transform in box 3 extends the leading score to four. It uses an exact pruning rule. If a partial profile already reaches the requested cap in a coordinate, every remaining Fitch join for that coordinate must be an intersection. The root masks of the selected components and all untouched terminals must then have a common color, including the exterior. Reject a term if these masks contain both conflicting singletons. This is safe even inside the signed expansion. Such a partial term contributes zero to every requested completed coefficient. The pruned chart must reproduce every earlier 3 × 3 cell at every credit.

The [fractional prices](A21-d2.md#fractional-prices-across-the-marks) then replace unit coverage with a demand $d$ from one through four. Thresholds now sum to $C-T+d$. A group with penalty $p$ contributes $h-p$ clipped to $[0,d]$. Every qualifying tuple pays at least $d$ after clipping. Use exact cell prices on the known rectangle and integer row and column prices on the remaining cells. The [checker](../tests/topology_family/a21_d2_prices.py) independently verifies the selected prices against all feasible score combinations among the $5^5$ clipped tuples before taking the integer quotient.

The last experiment uses a 2 × 4 chart to collect just two more cells per credit in box 3. The 4 × 3 chart already contains every pair with $p(i)+p(j)\le2$ except $(1,4)$ and $(2,4)$. Check agreement on the common cells, combine the two histograms and price only unobserved cells via the residual row and column capacities. The ledger records the 4 × 3 prices in `prices` and the combined prices in `corner_prices`. This extra work changes only the credit-15 bound, from 1.729349 × 10¹⁴⁸ to **4.580463 × 10¹⁴²**. The final value in that slice matches the exact sum of all affordable leading-score pairs. Other marks and further constraints can still exclude many trees.

## Work and next tests

| Box and score caps | Products tested | Terms at the root | Chart seconds |
|---|---:|---:|---:|
| 5, 3 × 3 | 6,634,226 | 923,843 | 176 |
| 3, 3 × 3 | 57,279,559 | 3,017,951 | 693 |
| 3, 4 × 3 with pruning | 47,044,543 | 2,198,426 | 315 |
| 3, 2 × 4 with pruning | 30,332,522 | 969,612 | 82 |

These are single observations of the paired junction on a shared host with changing CPU frequency. The product counts and table sizes are more informative than timing differences. Peak resident memory observed in the unpruned box 3 Python process was about 5.3 GiB. See the [experiment logs](../../ogi-phylo-results/larch3-A21-B21.zMYXFzug/joint/). The larger pruned chart needs fewer terms than the smaller unpruned chart. A native implementation could retain exact global closure tests, pack the six profile frequencies and cache radical derivatives across repeated box shapes.

The new box 3 bound is 2.630125 × 10¹⁴⁸. Credits 16 and 17 now contribute over 99% of it. One next test would compute only score pairs in the band $p(i)+p(j)\le3$ by giving the two coordinates a common budget. But the [95 untouched boxes](A20-B20/d2-cover.tsv) already account for 8.268508 × 10¹⁴⁸ of the final result. Boxes 53, 52 and 91 contribute 6.00287 × 10¹⁴⁸, 1.44598 × 10¹⁴⁸ and 7.69910 × 10¹⁴⁷ respectively. A preliminary check on the A19 inputs found that boxes 53 and 52 also admit the six-state closure for 23 and 121. In box 91 the first two marks require another alphabet, while the second and third admit this one. Test these boxes before pushing further into the tail of box 3.

## Checks and replay

The [small controls](../tests/topology_family/a21_joint_small.py) compare all 3,002 nonempty multisets through eight terminals with a separate labeled binary split recursion. A second fixture enumerates 10,395 literal trees, including 45 displaying both nested explanations for the same site. The separate marginal bound is 1,819. The joint bound exactly matches all 1,583 trees passing the fixture's credit and score test. The tests reject an unsupported four-combination palette and an inconsistent joint cell. A [separate mutation run](../../ogi-phylo-results/larch3-A21-B21.zMYXFzug/joint/tamper.log) bypassed the digest checks and added one unit to a coefficient in each of four copies. The overlap, unconditional projection and marginal total checks rejected all four.

The [driver](../tests/topology_family/a21_joint.sh) uses the sibling results repository containing the pinned A19 and A20 inputs. Run it from the repository root with a fresh output directory. The first command regenerates the signed charts. The second uses the archived histograms, validates their hashes and repeats the controls and integer checks.

~~~bash
tests/topology_family/a21_joint.sh ../ogi-phylo-results /tmp/d2-joint-full
tests/topology_family/a21_joint.sh ../ogi-phylo-results /tmp/d2-joint-audit \
    ../ogi-phylo-results/larch3-A21-B21.zMYXFzug/joint
~~~

Hashes cover [archived inputs](A21-B21/joint-sources.sha256), [published controls](A21-B21/joint-references.sha256), [histograms](A21-B21/joint-histograms.sha256) and [outputs](A21-B21/joint-tables.sha256). The experiment inherits the frozen prior proof premises. The fast replay checks the histogram projections and every subsequent inequality. Recomputing each signed cell requires the full run.
