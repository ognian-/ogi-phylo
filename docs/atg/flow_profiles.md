# Which responses survive as the grammar grows?

[Feature extractor](flow_profiles.py) · [Independent checks](flow_profiles_test.py) · [Panel](flow_panel.py) · [Historical counts](../../../ogi-phylo-results/atg-flow.32u9r9gL/profiles/checks.json)

**An attractive pair at a losing root can disappear from the envelope.** In 8,580 historical stage and offer comparisons, 807 pairs beat their separate singletons at a losing root. In 351 of those the advantage vanished when the cheapest root could bypass the pair. Keeping those answers separate gives a predictor access to the distinction. The counts measure available signals. They do not measure subsequent search success.

## Observation protocol

The [earlier frozen panels](../../../ogi-phylo-results/atg-geometry.ymScrxGV/panel/manifest.json) have three successive menus on two, three and four trees. At the final decision there are eleven physical offers and a hold. Hold supplies the common baseline. For each stage we replay **the same current offer** hypothetically against just that stage's source trees. These are historical comparisons available at the final decision. They cannot be treated as forecasts that were available at the earlier stages.

The function **series(row, x, prefix, offers)** takes the [decoded prefix](geo_panel.py) and returns three arrays in [the fixed offer order](survive_predict.py). Time runs first, offer second, feature last. Column names are in **NAMES**. Separate A and B blocks retain the two named root partitions. No future donor, continuation, action outcome, seed or founder identifier enters the extractor.

| View | Dimensions | Principal measurements |
|---|---|---|
| Site | 3 × 11 × 24 | Signed changes on original columns of coherent trees, angles, support retention |
| Grammar | 3 × 11 × 56 | Availability, root prices, pair agreement and breadth, common partner responses, envelope |
| Physical | 3 × 11 × 44 | Compatible sibling products, matching parent genomes, conditional gains under common parent states |

## What survives in each view

**Site.** One tree fixes a named root and all eight triplet choices. Optimize each site's ancestral assignments with four-state unit-cost Sankoff and the fixed reference edge. Form a vector of **baseline cost minus offer cost** on original positions for the physical optimum within each root. On a tie keep the current optimum, so a change of arbitrary representative cannot create movement. Save the number and mass of positive and negative entries, Euclidean norm, overlap of nonzero sites with the preceding stage and angle to the preceding vector. The difference of positive and negative masses equals the physical within-root gain.

To measure agreement between the two nominated endpoints, grant each currently available contact separately in the folded root product. Compare their complete site response vectors by angle and the numbers of common equal and opposite signs. This exercise concerns whole parses. Picking each site's cheapest sibling tuple separately would relax the requirement that a tree has one topology. All angles use radians and the ordinary signed dot product. If either vector is zero the angle field is zero, accompanied by signal flags or norms.

**Grammar.** Write $C_r(S)$ for the optional folded price at root $r$, $B_r=C_r(\varnothing)$, $d_r=B_r-\min_s B_s$, $G_r(S)=B_r-C_r(S)$. The recorded singleton and pair prices are those of that stage. Only named endpoints measured in that root can enter $S$. Availability and installation have separate flags. An unavailable endpoint contributes no right. A one-contact offer has no partner, and a cross-root pair can supply a singleton at each root but cannot vote for a strict pair in either one.

The [natural donor study](geo_natural.md) motivates keeping the root mask before taking a minimum. Define

$$
J_r(x,y)=G_r(xy)-\max(G_r(x),G_r(y)).
$$

Record the sign and size of $J_r$, positive votes at losing roots, the absolute position $G_r(xy)-d_r$ relative to the old envelope and the mixed gain $G_r(xy)-G_r(x)-G_r(y)$. The field **hidden** means a positive vote at a losing root. Compare **global_joint** to zero to establish whether that advantage actually disappears in the envelope.

Each endpoint has a set of other named partners $z$ with $J_r(x,z)>0$ or $J_r(y,z)>0$ respectively. Breadth counts their union. Agreement counts their intersection. The field **thirds** also requires $J_r(x,y)>0$. Three separate positive pair responses need not be simultaneously attainable. The retention count intersects consecutive breadth sets by exact partner identity. For angular comparisons, the partner coordinates carry signed mixed gains. The within-stage angle compares endpoints on other available partners. The lagged angle compares the concatenated responses restricted to the same **endpoint, partner and root** at both stages. Report the matched size and nonzero flags. Arrival and disappearance cannot masquerade as measured zero prices.

As a perturbation control, add one independent standard Gaussian per root, using the same two shifts for the pair and the singleton envelope. For two deterministic offsets $a,b$ and $d=|a-b|$ the exact expected maximum is

$$
M(a,b)=\max(a,b)+e^{-d^2/4}/\sqrt{\pi}
       -\tfrac{d}{2}\operatorname{erfc}(d/2).
$$

This follows by integrating the positive part of the difference of the two normals, whose variance is two. Apply $M$ to the two offsets $G_r(xy)-d_r$ and subtract $M$ applied to the two offsets $\max(G_r(x),G_r(y))-d_r$. This avoids Monte Carlo tie breaking and preserves the same root cost perturbation for both decisions.

**Physical.** At each root retain exact stored parent genomes as distinct labels. Only choices available together at one label form a sibling product. Compare the union before and after the hypothetical offer. Track physical gain, old and new margin to the best root, reused and opened keys, keys supporting both target contacts, newly available labelled tuples and newly available distinct tuples. Match new labelled tuples across stages by **root, genome and tuple**. Match the set of all winning physical labels by the same root and genome. Ties are retained in these label counts. The reported switch of the single selected root breaks ties toward A.

For the conditional responses use [the physical hull identity](geo_hull.md). At each stage collect distinct parent state words from the reference, the stored and freely optimized prefix trees, and the two physical and two folded root winners. The same words are used for every offer and hold at that stage. For each word, permit the best compatible tuple given the fixed parent states, paying both anchor messages and the reference edge once. Measure mean gains, positive fraction, and the loss relative to folded pricing within each root. Match positive probes between stages by the full state word at the same root. Also report the mean and positive fraction of the gain when the root can switch. Stored labels constrain recombination, whereas the fixed words in these probes constrain numerical scoring.

## Checks and limitations

The [checker](flow_profiles_test.py) independently enumerates the words accessible at every exact key. It checks physical optima, installed key and volume effects, temporal retention, site accounting, root votes, third-partner intersections and bypass prices. A synthetic case makes a losing root's strict triangle disappear from the envelope. A separate control replaces the last prefix tree and reverses the order of the current proposal files. Earlier rows must stay unchanged with the same final offers. Only the original prefix file and its manifest are needed.

| Earlier seed | Founders | Stage × offer | Strict pair | At losing root | Erased by envelope | Three pair votes | Physical root switch |
|---|---:|---:|---:|---:|---:|---:|---:|
| 7719301 | 140 | 4,620 | 702 | 381 | 141 | 147 | 721 |
| 7719302 | 60 | 1,980 | 336 | 258 | 138 | 84 | 351 |
| 7719303 | 60 | 1,980 | 303 | 168 | 72 | 54 | 322 |

There were 363 observations without an available anchor and 626 without an available nominated partner, excluding partnerless actions from the latter. These counts repeat the same pair across packaging options. There are only 260 founder histories. The generated pair contacts name a specific top partition. Therefore at most one root can vote for any one pair. This panel cannot assess the benefit of three or more independent supporting roots observed in the historical Startmat menus. A measured role here is not a universal constraint on the topology search.

Feature extraction used [13.63 process seconds](../../../ogi-phylo-results/atg-flow.32u9r9gL/profiles/cpu.txt) on the first run, excluding decoding and independent checks. No fitting or outcome comparison enters this timing. From the repository root with the archived Python dependencies installed, run

~~~sh
export OPENBLAS_NUM_THREADS=1
python3 -B docs/atg/flow_profiles_test.py
python3 -B docs/atg/flow_profiles_test.py \
  --archives ../ogi-phylo-results/atg-geometry.ymScrxGV \
  --out ../ogi-phylo-results/atg-flow.32u9r9gL/profiles
~~~

The second command recomputes the counts and checks them against the saved file. A fresh destination writes a new count file and a timing observation.
