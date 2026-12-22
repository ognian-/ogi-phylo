# B22 · Testing alternate realizations before buying new splits

22 December 2026 · [B21 baseline](B21-enrichment.md) · [Archive](../../ogi-phylo-results/larch3-A22-B22.UlN4aieW/enrichment/)

**The enlarged d10 menu contains 7.0741912778 × 10¹²⁵ trees at 629, 5.76 times the B21 count.** The independent product found zero prior losses. The grammar uses the fixed reference and 297 named tips. Children are unordered. Counts refer to distinct rooted binary trees. The unrestricted optimum and a complete list of all globally optimal topologies remain open.

## A prospective test

B21 found joint winners for 10 of 12 distinct uphill offers when both of the uphill exchange's output rules had already appeared together in a neutral exchange. The discovery and test draws came from one stream, and selection used the flag. Here the [protocol](../tests/topology_family/b22_enrich_protocol.txt) specifies separate streams. We start from B21 wave. All purchases from its input menu stay available, including ones absent from its accepting chart.

1. Draw 6,000,000 single rooted exchanges on the old accepting states. Each legal rotation replaces $((x,y),z)$ by $((x,z),y)$. Fix every unchanged interior through the first child pair in state order and follow the first encountered incoming edge in descending parent order for the exterior. Reconstruct the selected old and changed paths explicitly. Each old path must cost 629. The [bank generator](../tests/topology_family/b22_enrich_freeze.cpp) retained 5,211,523 neutral observations and the first example of each of [4,441,411 distinct keys](A22-B22/b22-freeze.tsv). A key is the sorted pair of named spans $x,z$ plus the named span $y$. It identifies both output rules.
2. [Seal the bank](A22-B22/b22-lock.sha256) before drawing paired offers. The key excludes physical state IDs. A match can involve a different realization inside an unchanged span, a different exterior or both.
3. Draw 9,000,000 candidate pairs with a different seed. On every [legal proposal](A22-B22/b22-prices.tsv) price the original, either endpoint alone and the pair using the same physical background. For each endpoint at least one of its two new rules must be missing from the old menu. Assign the neutral endpoint to A. Prices in the mixed comparison are 629 for A, 630 for B and 630 jointly. The neutral control has all three prices at 629.
4. Greedily avoid repeated purchases within each arm and match fresh split counts separately on A and B. Among eligible controls the [sampler](../tests/topology_family/b22_enrich_pairs.cpp) prefers the same lower and upper rule roles, orientation and fork status, then nearby multiplicity and path length. These are observational matches. The broad unflagged comparison reuses the first 20,000 disjoint mixed purchases without a bank match. It may overlap the matched controls.

Of 8,984,359 legal draws, 148,806 met the mixed criteria. Only **five** had a bank match, and four survived the disjointness rule. There were 78,537 eligible neutral alternatives. Each matched arm buys three offers with one new split per endpoint and one with two new splits per endpoint, for [ten new splits in total](A22-B22/b22-selection.tsv). This sample is too small to estimate transfer to other grammars.

All matched proposals passed [independent physical checks](../tests/topology_family/b22_enrich_physical.py). The two exchanges remove disjoint pairs of splits and add disjoint pairs. Applying both produces exactly the union of those edits. In the four flagged cases the neutral bank route and the held uphill route produce identical output splits. Their original trees differ in [26, 34, 51 and 55 pre-existing splits](A22-B22/b22-literal.tsv). A neutral bank observation proves the uphill endpoint can occur in isolation after its purchase if the optimum stays 629. Joint occurrence with the paired anchor is a separate question.

| Matched arm | Offers with all new splits together at 629 | Growth in named trees |
|---|---:|---:|
| P, neutral and uphill with an alternate neutral realization | 4 / 4 | 1.04131 × 10¹²² |
| U, neutral and uphill without that realization in the bank | 0 / 4 | 2.83123 × 10¹¹⁸ |
| N, both neutral | 4 / 4 | 5.14424 × 10¹²⁰ |

The [omission counts](A22-B22/b22-pairs.tsv) explain how the gain arises. In P, **99.986% of growth** used new splits on the originally uphill side alone. There were 1.20777 × 10¹¹⁵ additional trees requiring something from both endpoint pools. The first matched package alone had 2.31866 × 10¹¹² winners containing both its new splits. In U, none of the five new uphill rules occurred in a winner. Bank membership is evidence for a new use of the uphill exchange. It gives little reason to pay for its original neutral partner just to unlock it.

## Looking beyond the exact key

A bank exchange can supply a missing rule with a different partner. The [supplemental diagnostic](../tests/topology_family/b22_enrich_coverage.txt) was specified after seeing the small number of flagged offers and before seeing their chart outcomes. It uses only the old menu and the locked bank. A rule has a certificate when a bank rotation produces it and its other output rule is already owned or supplied by the same uphill endpoint. Such a certificate is a real 629 tree after the endpoint is purchased. Two separate certificates need not identify the same tree. A weaker observation requires only that the rule appears in a neutral bank entry, which can require another unpaid rule.

Among the 20,000 broad unflagged controls, just six packages had all their individual rules in winners. Four co-occurred. [Testing the missing rules alone](A22-B22/b22-diagnostic.tsv) found three packages with certificates for every missing uphill rule. All three passed individual activation, and two co-occurred. Their uphill endpoints each introduced one new split. Another 135 offers had partial evidence. None of those passed even individual activation for the entire package. Two packages with no bank evidence still co-occurred. Absence from the bank cannot exclude a useful split.

### Switching partners across packages

Of the [39,010 fresh uphill rules](A22-B22/b22-broad-activation.tsv) in the broad arm, 266 appeared in winners. For 265, buying only the uphill side of the broad arm sufficed. Tracing the last one led to a 629 tree using just **two new rules from different packages**. The [source rows](A22-B22/b22-switch-source.tsv) identify their original probes. The neutral endpoint of package 12761 splits a 60-tip span into 5 and 55. The uphill endpoint of package 1916 joins those 60 tips to another 173. Neither output of that uphill endpoint appeared in the bank. Package numbers start at zero.

The [inventory](A22-B22/b22-switch-middle.tsv) across 31 menu inputs found no occurrences of the span in the old menu and only four incident rules in the new purchases. The original uphill offer already supplied a valid lower split into 2 and 58. Yet **every winner using its upper rule requires the alternate 5 and 55 split**, even after the much larger B22 expansion. The [four omissions per context](A22-B22/b22-switch-counts.tsv) give zero support for the upper rule without that alternate lower. [Support with both present](A22-B22/b22-switch-effects.tsv) rises from 1.31540 × 10¹¹⁵ when added to B21 alone to 1.33190 × 10¹¹⁵ in the broad menu and 8.57914 × 10¹¹⁵ in B22.

For the isolated purchase, either rule alone cannot complete a route through the span. A [fresh native build](A22-B22/b22-switch-pins.tsv) with just the two new rules above B21 gave exactly the projected count, adding one retained state and two products at the cost of five extra joins. This is a small, post hoc gain. A prospective test could index proposed interiors and exteriors separately by missing span, check the Fitch responses of crossed pairs and price those candidates before buying either source package.

## Forecasting which receiving spans to expand

The [receiver experiment](../tests/topology_family/b22_enrich_receiver.cpp) uses the frozen neutral bank itself as a separate source of expansion. It filters out exchanges with both output rules already owned. That leaves 3,123,087 opportunities across 337,345 proposed middle clades $m=x\cup z$. Of those clades 46,587 are absent from the B21 accepting grammar.

Write $L=I(x)I(z)$ and $U=O(p)I(y)$ for exposure through the proposed lower and upper rules at the sampled state $p$. Here $I$ and $O$ count inside and outside realizations in B21 wave. Let $I_m,O_m$ sum these counts over states at $m$. Let $l,u$ indicate purchases of the lower and upper rule. The B21 receiving-span ranking is
$$
R=LU+lLO_m+uUI_m.
$$
For each proposed middle clade, group the bank's unowned lower rules by their two children, and the unowned upper rules by the sibling. Within each group retain the largest sampled multiplicity. For the offer being priced let $I'_m,O'_m$ sum those proposed lower and upper multiplicities after excluding its own two rules. The prospective additional exposure is
$$
Q=lLO'_m+uUI'_m.
$$
This estimates where other purchases might supply a useful context or interior. It ignores competition, physical response incompatibility and the chance those proposals will be selected. The native chart determines actual winner counts.

[Four rankings](A22-B22/b22-ranks.tsv) compare $LU$ (L), $R$ (R), $R+Q$ (J) and $16R+Q$ (D), at 32,768 single-rule and 32,768 two-rule purchases apiece. Scores use integer products, then a leading-mantissa ordering with a probe-ID tie break. Each arm spends 98,304 split slots. The larger exploratory extension E alternates between the R and J orders and admits another 600,000 rotations whose new splits were unspent in the four ranked arms. These bring 740,512 splits, some also purchased by the paired controls. E has its own budget.

| Score used to order purchases | Additional named trees | Loss when omitted from all four rankings |
|---|---:|---:|
| Local L | 1.18206 × 10¹²⁵ | 1.69373 × 10¹²⁴ |
| Historical R | 1.85628 × 10¹²⁵ | 2.85911 × 10¹²² |
| Prospective J | 1.86118 × 10¹²⁵ | 4.00380 × 10¹²³ |
| Discounted D | 1.85767 × 10¹²⁵ | 2.85621 × 10¹¹⁹ |

The [historical receiving-span score](A22-B22/b22-effects.tsv) increases growth by 57.04% over local ranking. Forecasting other purchases adds **0.264%** over R on this draw pool. The [combined R and J menu](A22-B22/b22-bins.tsv) gains 3.48% over R alone with additional capacity. Either policy by itself can reach 93.60% of their shared menu's growth. Only 0.074% strictly requires both policies. The local score is weakest on its own but costs the most to omit from all four rankings. Its contribution suggests deliberately combining complementary acquisition policies under a single slot cap.

All [ranked and paired purchases](A22-B22/b22-counts.tsv) together account for 2.13527 × 10¹²⁵ new trees before E. A further **2.48260 × 10¹²⁵** trees, 42.47% of all growth, require some offers exclusive to E and some exclusive to the smaller menus. The neutral rankings plus E without any paired purchases already achieve 98.61% of the total growth. This large-budget extension cannot be compared directly to a single arm.

## Verification and replay

Each omission is a sub-menu between B21 wave and the full B22 menu. Both endpoint optima are 629. The omitted menu consequently has optimum 629 too, and its winners are exactly the trees in the full accepting grammar using only its authorized named splits. An arm may independently buy a split that also belongs to another arm. The [auditor](../tests/topology_family/b22_enrich_audit.cpp) propagates the union of permissions at each named split. It restricts products and recounts the remaining trees, tracing reachability from the root before testing complete package obligations. A separate [synchronized product](A22-B22/b22-product.tsv) measures old and new language intersection.

For the comparison between R and J, count trees using either offer set, then distinguish shared growth, R-exclusive and J-exclusive growth, and contributions requiring both menus. At each product, record which of the two menus it requires, join this flag to both child flags by Boolean OR, multiply the child counts and add to the resulting bin. A split offered by both menus can be used without forcing either one. Repeat for the union of ranked offers and paired controls against E. The [physical report](../tests/topology_family/b22_enrich_report.py) checks examples of the resulting classes by Sankoff and literal tree export.

The full build evaluated 7,222,485 joins over 6,015,463 named splits and retained 325,313 states and 6,040,680 products. Native replay passed. The [meters](A22-B22/b22-meters.tsv) show 15,284,885,051 charged work units for production and 15,400,077,543 for verification, each with a peak of 904,618,565 charged bytes. Proposal generation, research audits and the isolated two-rule build are additional work. The phases ran separately on a shared host with substantial CPU frequency changes. No wall-time comparison follows from this test.

The [driver](../tests/topology_family/b22_enrich.sh) expects a native executable, a new output directory and the results root. The acquisition used the A21 integrated executable, with a C++20 compiler and GMP for the independent experiments and Python with assertions for the physical checks. The Larch3 build has no added dependencies.

```bash
results="$HOME/github/ogi-phylo-results"
tests/topology_family/b22_enrich.sh "$results/larch3-A21-B21.zMYXFzug/integration/larch3" NEW_DIR "$results"
cmp NEW_DIR/pins.tsv publication/A22-B22/b22-pins.tsv
cmp NEW_DIR/switch/pins.tsv publication/A22-B22/b22-switch-pins.tsv
```
