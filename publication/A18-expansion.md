# A18 d10 · Which two-step edits help?

**A temporarily worse move led to particularly useful split menus.** In a matched comparison of 2,512 paths per arm starting at J, adding the final splits of paths through 630 increased the number of 629 trees by 7.19%. The matched paths through 629 increased it by 1.37%. Jointly repricing both intermediate and final offers from both arms gave **1.82003670887 × 10¹²²** named trees at 629, a 10.73% increase over J. No score of 628 was found.

J is [A17's joint d10 grammar](A17-expansion.md), containing 1.64369435984 × 10¹²² trees at 629. All scores include the reference edge. These are counts of distinct rooted binary trees on 297 named tips. Equal-cost internal labelings contribute no multiplicity. The price and completeness claims concern the supplied named splits. The unrestricted score remains open.

## Sampling adjacent edits

Choose a live raw state with at least four tips, an accepting production, one internal child and a child production. Expand the other child or an eligible grandchild. This exposes four disjoint subtrees at a balanced or chain-shaped binary resolution. The fifth port is the actual exterior, obtained by descending a chosen accepting path and joining the sibling at each step. The raw state response fixes the price of every inside substituted below it.

With five ports the current resolution has two cherries and a central singleton. Replacing a cherry member by the singleton performs a nearest-neighbor interchange (NNI). Swap at one cherry, then at the other. The two orders and binary choices give eight distinct two-step endpoints. Internal Fitch prices and stem masks at the five ports suffice to compute the new scores exactly. This includes changes at the root with the reference fixed.

For 1,500,000 deterministic draws, the [12 million paths](A18-B18/d10-expand-prices.tsv) included 7,510,676 going 629 → 629 → 629 and 6,924 going 629 → 630 → 629. Zero gave a strict final improvement. These are repeated draws with a state-first policy and one accepting exterior. They carry no uniform-tree interpretation.

We retained a path only when its final split set contained something absent from J and earlier retained endpoints. A split is the parent mask together with its unordered binary partition. A path can contribute up to two absent splits in the intermediate tree and three in the final tree. We call these its bridge and its endpoint. The original menu remains available throughout.

- **Novel clades.** The first neutral arm required two absent clades in the final topology and stopped at 8,192 retained paths. The uphill arm allowed any clade count and retained 2,512. Of all 6,924 uphill returns, none introduced two new clades. The first comparison therefore confounds price with novelty.
- **Matched control.** Replay the same draw stream. Select the earliest qualifying neutral paths to fill [the eight uphill strata](A18-B18/d10-expand-strata.tsv), matching balanced or chain shape, absent bridge split count, absent endpoint split count and number of absent endpoint clades. Both arms have 2,512 paths, 4,834 bridge split occurrences and 4,122 endpoint split occurrences. Repeated proposals differ. There are 3,648 distinct neutral endpoints' splits and 4,109 uphill endpoints' splits. This exploratory control matches the listed features only. It does not randomize which initial responses, clades or exterior contexts occur.

## What survives exact repricing?

| Added menus | New splits | Additional trees at 629 | Increase over J |
|---|---:|---:|---:|
| Two-new-clade neutral endpoints | 20,413 | 4.684519 × 10¹¹⁸ | 0.029% |
| Matched neutral endpoints | 3,648 | 2.251797 × 10¹²⁰ | 1.370% |
| Matched neutral bridges | 3,856 | 4.527013 × 10¹²⁰ | 2.754% |
| Matched neutral paths | 5,551 | 5.492065 × 10¹²⁰ | 3.341% |
| Uphill endpoints | 4,109 | 1.182292 × 10¹²¹ | 7.193% |
| Uphill bridges | 4,812 | 6.466539 × 10¹²⁰ | 3.934% |
| Uphill paths | 6,604 | 1.182292 × 10¹²¹ | 7.193% |
| Two-new-clade neutral and uphill paths | 32,810 | 1.235629 × 10¹²¹ | 7.517% |
| Matched neutral and uphill paths | 12,138 | 1.763423 × 10¹²¹ | 10.728% |

The uphill endpoints' gain is **5.25 times** the matched neutral endpoints' gain. Taken alone, bridge splits acquired from 630 trees already permit large numbers of 629 trees by recombination. Adding them after their own endpoints contributes zero further trees in that arm. The matched neutral bridges retain value after their endpoints are available.

Among the matched full-path arms the exact intersection contains 1.64409278272 × 10¹²² trees, the literal union 1.81644576406 × 10¹²². Repricing buys **3.590945 × 10¹¹⁹** additional trees outside both. The [exterior count](A18-B18/d10-expand-exterior.tsv) shows that 479,655 of J's 505,223 live raw states gain accepting exteriors and 340,560 gain interiors. Incidences across marked states overlap. All three original accepting root responses persist. The stronger coverage makes a good test of which rights retain their effect after a further change of grammar.

### Exact controls from one chart per study

Both studies use the native, metered A17 `--menus` producer and `verify-symbolic`. Each combines J and the four supplements in one chart. Since each subpanel contains J and the full chart still costs 629, every subpanel also has optimum 629. Every subpanel winner is a full-chart winner. Filtering the final grammar by named splits and performing an independent inside count therefore gives an exact reprice for every subpanel. This argument would fail if the full chart had beaten J.

The separate C++ audit checks the responses and arbitrary-precision counts of every production, reconstructs the original grammar's counts by omission, and checks reverse incidences. In the filtered intersection, a rule must be available in both arms. Deterministic decomposition and the same Fitch evaluation of a given named tree make this exact. The two new full charts retain **all** 41,249,271 old accepting productions. [Panel counts](A18-B18/d10-expand-panels.tsv) and [work, memory, and witness scores](A18-B18/d10-expand.tsv) include both studies. Elapsed times came from a shared host.

## Screening all adjacent windows

The [projection checker](../tests/topology_family/a18_expand_screen.cpp) separately examines adjacent pairs of internal edges in the **starting J grammar**. Each connected window has five ports and two possible rooted forms. For a state production p → x,y the balanced form expands one rule of x and one of y. The chain form expands a rule of x and follows an incoming rule w → p,d. It also examines x and y reversed. At a fixed window the outside of p or w is the exterior port. Different accepting trees may share an identical window.

For each state and site propagate all possible exterior Fitch masks from the reference down through live parent and sibling choices, as in A17. Let h(a,b,c,d,e) be the number of unions when joining cherries a,b and c,d into a central singleton e. The fixed costs within incident arms cancel. The score change of a given two-step orientation is at least the sum over sites of the smallest change in h over the projected exterior masks. Allowing different exteriors at different sites only weakens this test.

An improvement needs at least one site with a strict local saving. The checker tabulates all eight endpoint changes on all 15⁵ nonempty DNA-mask combinations. It first groups raw states into 1,467 complete inside mask vectors, ignoring their named spans and costs. Across the 102,267 ordered child profile pairs it marks any site allowing a saving with **any** sibling decomposition or exterior in those classes. This relaxation adds combinations. It cannot discard an improving tree because every actual state contributes its options. For marked sites a second pass matches the actual raw child rules and incoming rules. Only a window with a local saving requires all-site bounds. Multiple hits are charged at the first qualifying site. The lookup cache can be cleared without changing the set of checked windows.

[The complete screen](A18-B18/d10-expand-screen.tsv) covers **2,160,482,591,576 windows and 17,283,860,732,608 orientations**. The first projection retained 147,563,780,675 windows. The raw lookup stored 398,025,683 entries over successive cache fills. Only 16,970,291 windows needed all-site evaluations. Of their eight bounds each, 33,755,240 were zero in total and none negative. A zero lower bound can come from incompatible site choices. Every true exterior still has a nonnegative difference.

Thus **no two NNIs at adjacent internal edges improve any starting J tree**, including paths that pass through cost 630 or higher. Moving twice on the same edge also cannot help by [A17's single-step test](A17-expansion.md). The screen leaves separated edges, longer paths, and trees outside J open. The next target is a pair of separated changes that interact through a shared exterior site. Without such an interaction their nonnegative single-move deltas would add.

The first run reached a storage guard. Flushing the cache after 70 million entries allowed a complete run in about 103 seconds on the shared machine. A 50-million cap on full-window checks remains for future instances. Exceeding it invalidates a completeness claim. A small independent check enumerates all 15 rooted resolutions and both-edge neighborhoods and tests rerooting for all 3⁵ nonempty binary-mask inputs.

## Replay

The standalone discovery and independent checks use C++20 with GMP and the research Python fixtures. Larch3 itself uses the existing native menu interface. The replay needs the A17 J grammar plus the A15 source tree and A13/A4 observation inputs.

```bash
REPO=$PWD
tests/topology_family/a18_expand.sh "$TOOL" "$NEW/expansion" "$RESULTS_ROOT"
(cd "$NEW" && sha256sum --check "$REPO/publication/A18-B18/d10-expand.sha256")
```

See [the driver](../tests/topology_family/a18_expand.sh), [sampler](../tests/topology_family/a18_expand.cpp), [subpanel check](../tests/topology_family/a18_expand_audit.cpp) and [archive](../../ogi-phylo-results/larch3-A18-B18.gDtsiCTc/expansion/). The two studies ran in stages. The matched panel was added after the initial observation. Results warrant prospective comparisons on a fresh grammar.
