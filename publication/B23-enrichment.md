# B23 · Finding a partner for a missing clade

22 December 2026 · [B22 baseline](B22-enrichment.md) · [Research archive](../../ogi-phylo-results/larch3-A23-B23.7YViPMG3/enrichment/)

**The enlarged d10 menu has 2.7081752045 × 10¹²⁷ distinct trees at 629, 38.28 times B22.** Each stage passed native replay and preserved the preceding language by an independent synchronized product. The count is for rooted binary trees on 297 named tips with a fixed reference and unordered children. The unrestricted 628 question remains open. This is a lower bound on the number of constructible trees at 629.

Three findings have different implications for search.

* For a missing clade, combining a lower rule and an upper rule from different donors often beats keeping a donor's original pair. On nine clades **every** observed whole offer cost more than 629, yet crossing the donors gave a literal 629 tree.
* At the same split budget, ranking across the whole grammar by receiving-span exposure found over a thousand times as much growth as the missing-clade policy. The latter contributed additional winners even after the former.
* Refreshing the donors after expansion improved growth by 21.43% at 500,000 slots. The older source still supplied many winners unavailable to the refreshed source. Most of the final increase came from large purchases and recombination.

## Proposing a switch before buying either split

The [protocol](../tests/topology_family/b23_enrich_protocol.txt) and its [digest](A23-B23/b23-lock.sha256) preceded the [fresh draw](../tests/topology_family/b23_enrich_draw.cpp). The donor is B22. For each of 20 million probes we choose an accepting state with at least three tips, an admissible production and an internal child's production, using the seeded sampling rule from A19. In a rotation

$$
((x,y),z)\longrightarrow((x,z),y)
$$

the proposed middle clade is $m=x\cup z$. Each symbol denotes a named tip set with an actual state. Inside every unchanged state use its first stored production recursively. Above the chosen parent $p$ use the first incoming product encountered in descending parent order, including the reference at the root. The sampled source tree must cost 629. The [quote ledger](A23-B23/b23-prices.tsv) counts all draws, including repeats.

We exclude any middle already present anywhere in the 31 paid inputs, including dormant rules. A new clade needs both a lower production $m\to x,z$ and an upper production $p\to m,y$. There were 2,843,428 proposals at 1,541,693 missing clades. For each such clade, the [partner search](../tests/topology_family/b23_enrich_cross.cpp) independently indexes the lower pair of states and the upper pair of sibling and surrounding states. For repeated physical endpoints retain the first probe as origin. Forbid a crossed pair of **named** rules if that pair ever appeared as an intact rotation in any draw, at any cost. Preserve a list of the seen pairs before collapsing repeated endpoints.

For lower donor $i$ and upper donor $j$, let $L_i$ be the physical Fitch response joining $x_i,z_i$ and $U_j$ the response joining $y_j$ to the exterior of $p_j$. These responses include the accumulated costs. The two sides have complementary leaf sets. Joining them at the new edge prices one coherent graft. This check is performed in both rooting orders. A cost of 629 suffices for a witness. A higher price concerns this realization alone.

Let $I$ and $O$ count inside and outside derivations in the old accepting grammar. Rank legal pairs by

$$
B_{ij}= I(x_i)I(z_i) I(y_j)O(p_j).
$$

The rank uses a leading mantissa of the integer product, breaking ties by donor order. The compact chart can merge distinct responses. This exposure is a prediction of useful volume. It need not equal the exact number of new trees. The [forecast](A23-B23/b23-forecast.tsv) and all actual purchases were [sealed](A23-B23/b23-holdout.sha256) before computing the enlarged chart.

## Matched trials

There were 921,944 undrawn pairings in the tested matrices, of which 885,457 passed the 629 price check. At 47,442 clades we could compare one crossed neutral pair and one whole neutral pair. Each policy buys **94,884 distinct fresh splits**. C, W, F and A use exactly the same clades, one pair at each. L and R spend that capacity across all neutral two-rule opportunities in the same stream. The [controls](../tests/topology_family/b23_enrich_rank.cpp) preserve the whole donor offer and skip repeated splits.

| Policy | New trees at 629 | Meaning |
|---|---:|---|
| C | 5.41515 × 10¹²² | Largest exposure among coherent crossed pairs |
| W | 2.98028 × 10¹²² | Largest exposure among intact neutral offers |
| F | 4.86178 × 10¹²² | Largest exposure among crossed pairs, ignoring price |
| A | 5.91572 × 10¹²² | Choose between C and W by exposure |
| L | 4.28638 × 10¹²⁵ | Rank across the grammar by local exposure |
| R | 6.45315 × 10¹²⁵ | Rank across the grammar by B22 receiving-span exposure |

C increased growth by **81.70% over W** and 11.38% over F. Of the 5,856 choices where F quoted an uphill route, 66 still had isolated winners in other contexts. C and W each activated all 47,442 purchases. Choosing the better forecast at each clade gave 44,812 correct choices among 45,453 strict isolated comparisons, with [1,989 ties](A23-B23/b23-prediction.tsv). A reached 98.63% of the growth of a hindsight selector O that bought the higher measured isolated volume at each clade. O is a diagnostic. It has no claim to maximize pooled growth.

R adds $I(x)I(z)O(m)+I(y)O(p)I(m)$ to the local score for two fresh rules, with the old receiving-clade counts summed across states. On a missing clade both terms vanish. At matched slot count R produced 1,192 times the standalone growth of C. The [conditional comparisons](A23-B23/b23-marginal.tsv) separate discovery outside R from the effect of a larger menu.

| Second purchase | Added to R | Added to R plus E |
|---|---:|---:|
| C | 1.05483 × 10¹²³ | 1.41102 × 10¹²⁴ |
| W | 5.39322 × 10¹²² | 9.55486 × 10¹²³ |
| A | 1.12766 × 10¹²³ | 1.45983 × 10¹²⁴ |

C gives 1.956 times the incremental gain of W after R. Of the added C volume after R, 5.3571 × 10¹²² admit C alone and 5.1912 × 10¹²² need both policies. The entire increment is 0.1635% of R's gain. With E also present the increment grows to 26.057 times standalone C, but still only 0.1400% of the receiving menu's gain. These are additions by union. Overlap allows reusing a rule at no extra charge. The experiment matches gross slots for the proposed second purchases and does not refill them after overlap.

### Uphill donors and reciprocal grafts

In a stricter cohort D chooses the highest exposure compatible pair whose upper rule **never appeared in a neutral donor** in the fresh stream. H buys the original whole offer of that very upper donor. Every one of the 2,979 D purchases worked in isolation. Just 48 H purchases did. Growth was 3.86466 × 10¹²¹ versus 8.11816 × 10¹¹⁹, a factor of 47.6. Another [negative control](A23-B23/b23-activation.tsv) I deliberately selected the highest exposure uphill cross where one existed. Only 134 of its 9,336 purchases activated in isolation. T uses the highest exposure compatible crosses on those same clades and gives 112.2 times the growth. A higher local price is useful for ranking but cannot justify exclusion from the global search.

The [independent origin check](../tests/topology_family/b23_enrich_physical.py) re-read all selected source IDs and verified every [claimed novel pair](A23-B23/b23-origins.tsv) against the entire draw stream. It also checked 24 example grafts, the inheritance of every interior and exterior rule, and 91 distinct trees by Sankoff. The [literal records](A23-B23/b23-literal.tsv) include the probes, donor differences and physical prices.

X extends C to the [nine clades](A23-B23/b23-orphans.tsv) without any sampled neutral whole. Z contains these nine purchases alone. In every case only two named whole pairs had appeared. A [separate reconstruction](../tests/topology_family/b23_enrich_orphans.py) recovered both original donors, both whole offers and both reciprocal grafts directly from the old chart, then checked all 54 trees by Sankoff. The price matrix on each pair of donors was

$$
\begin{pmatrix}630&629\\631&630\end{pmatrix}.
$$

Z adds 8.61312 × 10¹¹⁸ trees to B22. The same price pattern holds for [all 85 tested crossings](A23-B23/b23-reciprocal.tsv) with two uphill origins and a neutral graft. This establishes that a bank containing neutral rotations alone would miss useful combinations in this stream. It does not exclude other whole proposals outside the sample.

## Why these prices separate

A [post hoc test](../tests/topology_family/b23_enrich_factor.cpp) decomposed every price of every matrix with at least two physical choices on each axis. At site $s$ let $d_s(i,j)$ be one when the two response masks are disjoint and zero otherwise. With anchors $a,b$ chosen by first physical IDs,

$$
P_{ij}=P_{ib}+P_{aj}-P_{ab}
+\sum_s\left(d_s(i,j)-d_s(i,b)-d_s(a,j)+d_s(a,b)\right).
$$

The identity follows because the interior and exterior costs are already additive. At each site, test the residual on the Cartesian product of observed lower and upper masks. Where it vanishes throughout, discard that site from the correction. Group each axis by its anchored price and the retained masks. The resulting block prices are exact. All physical origins and exclusions still matter within a block. For an admissible block inspect upper members in descending exposure order, skipping observed partners and retaining tied top exposures.

In the [measured matrices](A23-B23/b23-mixed-sites.tsv), 48,980 of 48,981 needed no residual site. The one exception involved a 2-by-2 matrix and no undrawn pair. The [corrected calculation](A23-B23/b23-factor.tsv) used 423,737 anchored responses, 58,610 price blocks and four residual site terms. It checked the result against all 1,188,639 physical prices and recovered every selected cross. Even dropping the residual entirely made zero errors on the 921,944 undrawn pairs here. The exact test includes scanning the masks and checking membership in addition to the counts of prices. This is evidence for a compressed calculation, with no measured runtime advantage.

### Testing every physical response one site at a time

The [domain audit](../tests/topology_family/b23_enrich_domains.cpp) tests how robust this separation is to the choice of literal representative. At each old state propagate the set of attainable Fitch masks separately for each site. Terminals start at the observed mask. For each production take the Fitch merge on the Cartesian product of its children's sets, then take the union over productions. For an exterior use the parent exterior and sibling interior. Start at the reference. Each single-site projection is exact by independent substitution into an accepting product. Across sites the choices can remain coupled, so the method never interprets the product of those projections as a physical tree.

There were [293,079 states with variable interiors](A23-B23/b23-domains.tsv) and 259,789 with variable exteriors among 325,313 B22 states. We repeated the mixed-site test on all attainable lower and upper masks at each candidate middle. With donor states fixed **all 48,422 groups containing an undrawn pair** still separate on every site. Every pair of actual realizations in those groups satisfies the anchored sum without correction.

Next allow any old state at each of the four named endpoints. Those states can serve independently as physical components of a graft even when the old donor rotation would not use them together. [Ten groups containing 385 undrawn pairs](A23-B23/b23-domain-mixing.tsv) now require retaining a residual site. All [exceptions](A23-B23/b23-mixed-examples.tsv), including the one fully sampled block, concern the **same coordinate**. It is [site 57, one-based](A23-B23/b23-coordinates.tsv), in the 667-site input, with A in 281 and G in 17 observations including the reference. Mixed-site incidence means that the entire block cannot be priced by additive axes alone. It does not imply a pricing error on each of its 385 sampled pairs.

A practical next test would compute exposure histograms by anchored cost and the necessary residual masks. Use only physically realized signatures. Keep named partner exclusions and split identities separate. When the measured residual set is empty, the cost histogram of a rectangular product is a convolution of two scalar histograms up to the anchor offset. When it is small, condition on those masks and apply the residual correction. This is a candidate for exact pricing of isolated purchases where old product interiors and exteriors suffice. The full chart remains necessary for new interactions, including old dormant rules that can activate with a purchase. The observed one-site result is specific to these B22 donor groups.

## Growing the family and refreshing the source

The first large extension E filled 3,200,000 additional slots with neutral rotations, alternating R and L and skipping any previously offered fresh split. [First-stage totals](A23-B23/b23-counts.tsv) include the matched experiments and this larger arm. Their [overlap accounting](A23-B23/b23-bins.tsv) assigns 5.9973 × 10¹²⁶ winners to a combination of E and the other arms, 52.99% of growth. The pooled menu holds **1.2024767158 × 10¹²⁷ trees at 629**. This 17-fold enlargement is a high-capacity experiment.

We then fixed an [adaptive follow-up](../tests/topology_family/b23_enrich_wave.txt) retaining every first-stage input. To reduce parsing, the [second generator](../tests/topology_family/b23_enrich_wave.cpp) encodes the exact paid menu as the compact chart plus a supplement. It checks every input split against the accepting grammar or the supplement, checks the first historical grammar production by production and reconciles the union size against native output. The [inventory](A23-B23/b23-inventory.tsv) has 9,369,182 accepted named splits and 143,680 dormant ones, totaling 9,512,862 unique permissions.

The two [streams](A23-B23/b23-wave-selection.tsv) draw six million more physical rotations apiece with the same fresh seed but different source grammars. Both use the receiving-span score, select 350,000 one-rule offers and 75,000 two-rule offers and pay against the entire first-stage menu. S takes its donors and prices from B22. V recomputes everything from the first stage. For a secondary comparison on the V pool, call the contact new when the parent or child production of the original rotation was absent from the B22 accepting grammar. J restricts to new contacts. K restricts to inherited contacts. Each secondary arm buys 80,000 single and 20,000 double offers. The classification is local. The interior and exterior of an inherited contact can still change.

| Second-stage policy | Fresh slots | Additional trees at 629 |
|---|---:|---:|
| S, previous source | 500,000 | 5.70134 × 10¹²⁶ |
| V, refreshed source | 500,000 | 6.92325 × 10¹²⁶ |
| J, new local contact | 120,000 | 2.92241 × 10¹²⁶ |
| K, inherited local contact | 120,000 | 2.33972 × 10¹²⁶ |

Refreshing gains **21.43%** on the first comparison. New local contacts gain **24.90%** on the second. Both are comparisons on one expansion trajectory at equal draw and split budgets. The draws are dependent and do not establish an effect on novel datasets or in early optimization.

The [joint S and V purchase](A23-B23/b23-wave-bins.tsv) contributes 1.35897 × 10¹²⁷ trees, with 4.6120 × 10¹²⁶ available to S alone, 5.8339 × 10¹²⁶ to V alone, 1.0893 × 10¹²⁶ shared and 2.0544 × 10¹²⁶ requiring both. This pair explains 90.25% of the second-stage gain. M adds a further million slots from the refreshed neutral streams in alternating R and L order. The [full omission ledger](A23-B23/b23-wave-counts.tsv) illustrates the overlap. Dropping S costs 7.04776 × 10¹²⁶, compared with 1.88966 × 10¹²⁶ for V, because secondary arms also fund many V purchases. A future matched experiment should retain some older donors while assigning new slots according to the conditional gain of the refreshed source.

## Verification and reproduction

Both fully expanded optima are 629. Any intermediate menu obtained by adding a subset of its new splits to the preceding paid grammar consequently has optimum 629 too. Its winners are exactly the trees in the final accepting chart whose productions are all permitted. The [external auditor](../tests/topology_family/b23_enrich_audit.cpp) attaches a bit per offering policy to each named split. A split can be bought by several policies. For each control it counts products using permitted splits and sums over alternatives. For intersection it requires a license from each side. The [strict marginal ledgers](A23-B23/b23-wave-marginal.tsv) include trees available only after recombination.

For the matched missing spans, a package used on its own must supply one parent rule to enter the missing clade and one rule to resolve it. Compute inside and outside counts on old licenses alone. For each accepting product $p\to m,y$ and compatible product $m\to x,z$ carrying the package, accumulate

$$
O_{\rm old}(p)\,I_{\rm old}(y)\,I_{\rm old}(x)\,I_{\rm old}(z).
$$

Here the states come from the enlarged deterministic chart restricted to old permissions below and above the two products. In particular an exterior may still be reachable without an old interior at its hole. Every isolated new tree has one such decomposition. Within each matched arm the candidate clades were absent and every purchased package uses only previously existing endpoints around its new clade. Summing isolated gains counts exactly those winners using a single package. The difference to pooled gain measures combinations of at least two. This explains why the exact isolated score can differ from a forecast based on the sampled states of the earlier compact chart.

Independent [first](A23-B23/b23-product.tsv) and [second](A23-B23/b23-wave-product.tsv) language products report intersection, lost and gained trees in fields 16 through 18. Both loss fields are zero. The [native receipts](A23-B23/b23-meters.tsv) cover build and replay. The final chart has 11,460,115 paid splits, 13,532,037 evaluated joins, 377,808 retained states and 11,559,211 retained products. Production charged 24,614,256,672 work units and 1,407,262,733 peak bytes. Replay charged 24,806,578,561 work units and 1,482,315,816 peak bytes. These figures exclude research generators, reciprocal checks and independent audits. The host was thermally throttled at times, so elapsed times should not be used to compare methods.

The [driver](../tests/topology_family/b23_enrich.sh) expects the unchanged native executable, a fresh output directory and the results root. The research programs use a C++20 compiler, GMP and Python with assertions. They add no dependency to Larch3. The acquisition used the A22 integrated binary and ran stages separately on the shared machine. A fresh replay of the 20 million physical draws reproduced the missing, neutral and price files byte for byte. The [manifest](A23-B23/b23-pins.tsv) covers both chart witnesses, menus, donor receipts, outputs and the two selection digests. We did not perform a second complete campaign.

~~~bash
results="$HOME/github/ogi-phylo-results"
tests/topology_family/b23_enrich.sh "$results/larch3-A22-B22.UlN4aieW/integration/larch3" NEW_DIR "$results"
cmp NEW_DIR/pins.tsv publication/A23-B23/b23-pins.tsv
~~~
