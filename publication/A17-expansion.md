# A17 d10 named menus and the one-move boundary

Pooling the **named choices** of the two independently grown A16 grammars recovers the entire historical-rights part of the pooled 121-start result. A further 65,536 draws on this smaller menu give a different set of choices. Repricing those with the 121-start grammar grows its 629 language by **28.54%**. The independent single-neighbor test below explains why a policy requiring immediate gains is a poor match here.

All counts are distinct rooted binary trees on 297 named tips, with the original reference edge charged. They describe the minimum within each supplied menu. No experiment here proves a global minimum or demonstrates a score of 628.

## Interventions

H and F are the separate historical 105 and fresh 16 closures from A16. P is the direct pooled 121-start closure. A named split is one parent mask with its unordered binary partition. A raw state consists of a mask, its Fitch response and cost. U, T and C below reprice all child products from the combined named menus, allowing new states and recombinations.

| Panel | Named splits priced | Child products | Live states | Live rules | Trees at 629 |
|---|---:|---:|---:|---:|---:|
| U from H and F | 3,560,686 | 46,998,888 | 456,691 | 37,020,277 | 5.87344281692e121 |
| U plus first batch | 3,568,010 | 48,414,561 | 460,710 | 37,746,020 | 9.24342135744e121 |
| U plus first two batches | 3,707,164 | 50,746,297 | 465,659 | 39,416,154 | 1.24102882812e122 |
| U plus all three, reproduces P | 3,734,908 | 51,126,488 | 473,555 | 39,624,968 | 1.27699882252e122 |
| T from sampled U contacts | 3,592,546 | 64,291,154 | 480,744 | 38,544,781 | 7.70924260645e121 |
| C from P and T | 3,760,316 | 53,329,904 | 497,191 | 41,159,091 | 1.64148405327e122 |

The U count equals the A16 count obtained by restricting P to H and F splits. The third cumulative batch reproduces the full P grammar **byte for byte**. At the same score, adding splits preserves all earlier accepting trees, including their deterministic root responses. All panels have just three live root responses. Thus the growth U → P, U → T and P,T → C leaves their accepting root signatures unchanged.

### Retrospective cost of recovering P

Charge 1 on each P rule whose named split is absent from both H and F. An inside minimum counts charges under a state. An outside minimum counts charges above it, including siblings. Minimize their sum plus the charge of a chosen rule across all occurrences of its named split. This gives the fewest unfamiliar splits required by a P tree using that choice. A named clade occurs at most once in a tree. The outside and child multiplicities give the number of supporting P trees, summed over occurrences. Supports of different splits overlap.

Of 174,222 missing splits, the minima 1, 2, 3 and 4 have respectively 146,478, 23,570, 3,575 and 599 splits. Every threshold set is self-supporting in the presence of the historical splits. Each witness to cost at most k also witnesses cost at most k for every unfamiliar split it needs.

The first batch buys the top 7,324 single-purchase splits by supporting P trees, breaking ties by mask. This recovers 48.86% of the U-to-P count difference. Buying the remaining 139,154 of cost one reaches 94.78%. The final 27,744 cost two or more. This experiment uses P as an oracle. These fractions measure concentration and complementarity, with no prospective forecasting claim.

### Acquiring choices from U alone

T uses only H and F as input. For each accepting raw state, descend from an accepting root to choose one actual exterior, joining the sibling at each step. Draw an eligible parent state, its rule, an internal child, a child rule and a swap. Draws use a deterministic SplitMix64 sequence with replacement. This spreads probes over states even when a few parent-child combinations have enormous degree.

Of 65,536 draws, 30,904 gain support at some site. The chosen exterior accepts 29,997 within one unit of the incumbent, including 26,417 ties and zero strict gains. A total of 22,255 draws add 31,860 unique named splits. Of these splits, 6,706 are first acquired at a quoted score of 630. The full reprice keeps 629 and grows U by 31.26%. The experiment does not isolate the causal contribution of the 630 draws. Sampling and repricing are separate operations. The exact menu optimum is valid regardless of the quality of the sampler.

C combines live split projections of P and T. The latter contributes 25,408 new splits. The independent P/T intersection in the acceptance experiment gives a literal union of 1.44785442976e122. Repricing produces another 1.93629623506e121 trees outside both inputs, 11.80% of C. See [the transition counts](A17-B17/d10-accept-transitions.tsv).

## Why no single rooted NNI can improve these families

The standalone checker rebuilds every raw state from the observations and checks every rule, distinctness, reachability, exact integer counts and all reference prices. For each parent rule with an internal child, try both swaps for each child rule. These orientations cover the rooted binary nearest-neighbor interchanges, including those directly below the root. The reference stays fixed. Many individual trees can realize a single orientation.

Consider a change from ((x,y),s) to ((x,s),y). With the three incident subtrees held fixed, the total optimal cost inside this tripod is invariant. Suppressing the free degree-two root gives the same three-armed tree. The checker also verifies the identity directly for all 15³ nonempty DNA-mask triples. Only the response at the stem may change.

For a raw state v and site k, propagate the set D(v,k) of possible accepting exterior Fitch masks. Initialize each accepting root with the reference mask. For every live production, join each parent exterior mask to the sibling's inside mask and union the results into the child. This top-down pass is exact at one site because any inside derivation at the same state is interchangeable in every accepting exterior. The implementation stores one complete exterior and sparse deviations from it.

Write a and b for the old and new stem masks, varying by site. Every actual score difference is at least

$$
\sum_k \min_{d\in D(v,k)}
\left([b_k\cap d=\varnothing]-[a_k\cap d=\varnothing]\right).
$$

Each site can select a different exterior in this relaxation. A nonnegative sum therefore discharges the orientation for **every** coherent exterior. A negative result would require further verification. A zero lower bound need not be a realized tie.

A strict gain needs a site where an exterior mask disjoint from the old stem intersects the new stem. At each site form the union of such disjoint exterior masks. Empty unions require no work. Cache hits for each internal child state, site, union and sibling mask. Evaluate the full sum only once per orientation with a hit. For C, 76,130,492 one-site tests suffice and only 2,756 orientations need the full comparison.

| Grammar | Raw orientations covered | Full comparisons | Zero lower bounds among these | Negative bounds |
|---|---:|---:|---:|---:|
| U | 10,173,095,598 | 2,524 | 2,460 | 0 |
| T | 11,278,170,122 | 2,706 | 2,642 | 0 |
| C | 12,891,154,626 | 2,756 | 2,692 | 0 |
| J | 13,026,360,596 | 2,756 | 2,692 | 0 |

J is the acceptance experiment's joint extension of C with the unseen-clade scout. Its 1.64369435984e122 trees have the same neighborhood guarantee. This separate scan used 76,476,054 one-site tests. Of 505,223 raw states, 289,292 have more than one exterior mask at some site. [U, T and C screen details](A17-B17/d10-expand-screen.tsv) include the control using only one chosen exterior. [J pins](A17-B17/d10-expand-joint.sha256) cover its standalone scan.

This rules out a strict single rooted NNI from **any** represented 629 tree in these grammars. It says nothing about a second move after a neutral or uphill step, an SPR, or an arbitrary tree outside the families. A useful next test would retain complementary zero- and one-loss moves with changed exterior availability and search coherent two-move paths.

## Native interface and verification

`symbolic-topologies --source TREE.pb --menus LIST --out DIR` uses the A16 response chart. The source supplies named tip ordering, observations and reference. LIST has one LF-delimited path per line, absolute or relative to the working directory. Supply the A16 grammar TSV with columns `state mask named_count children`, states in increasing mask groups and canonical smaller child first. After a grammar, optional supplement TSVs have columns `parent left right`. Use lowercase, unpadded hexadecimal masks in the same source order. The loader checks child partitions, complete roots and productive child spans. It discards incoming multiplicities and deduplicates named splits. Input hashes are recorded in `menu-inputs.tsv`. Supplied labels are proposals, so match their mask order before interpreting results across runs.

The default prices the assembled menu once. With `--iterations K`, further rounds each sample `--second N` orientations (default 65,536), append named choices and rebuild the exact chart. Initial grammar and witness are `repriced.tsv` and `repriced.pb`. Multi-round runs also write `acquired.tsv`, `closure.tsv` and `closure.pb`. Replay via `verify-symbolic` with the same arguments and `--result DIR` in place of `--out DIR`. The native path adds no Python or GMP dependency.

Run from the repository root with the pinned A16, A15, A13 and A4 archives present. The separate research checks use Python and a standalone C++20 checker linked with GMP. The joint extension follows the [acceptance experiment](A17-acceptance.md).

```sh
REPO=$PWD
tests/topology_family/a17_expand.sh "$TOOL" "$NEW/expansion" "$RESULTS_ROOT"
tests/topology_family/a17_accept.sh "$TOOL" "$RESULTS_ROOT" "$NEW/expansion" "$NEW/acceptance"
tests/topology_family/a17_expand_joint.sh "$NEW/expansion" "$NEW/acceptance/joint-result"
(cd "$NEW" && sha256sum --check "$REPO/publication/A17-B17/d10-expand.sha256")
(cd "$NEW" && sha256sum --check "$REPO/publication/A17-B17/d10-expand-joint.sha256")
```

[Exact counts and resource measurements](A17-B17/d10-expand.tsv) include producer and verifier. T includes both chart solves in its work and time, while the table shows the last chart's joins. The static U and batch panels used the earlier static build. T and C used the extended sampling build. Elapsed times reflect varying machine load. The response and witness checks use [the replay driver](../tests/topology_family/a17_expand.sh), [the standalone scan](../tests/topology_family/a17_expand_scan.cpp), and [the retrospective interventions](../tests/topology_family/a17_expand_acquire.py). The archived outputs are under `larch3-A17-B17.qrfvZtIE/expansion`.
