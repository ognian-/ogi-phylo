# A16 · Identifying surviving d6 attachment prices

[Native experiment](../src/topology_family_stems.hpp) · [Joint recurrence](../src/topology_family_events.cpp) · [Totals](A16-B16/d6-stems.tsv) · [Every live box](A16-B16/d6-stem-boxes.tsv)

**One named 95-tip tree separates all surviving price functions in each of 154 boxes. Three more boxes need no question.** Both regional filters give these exact minima. A question evaluates one fixed unknown exterior against a specified legal interior and returns its integer attachment price. The identification target is the price function on that box's retained interiors. The experiment leaves the certified score of 853, the set of named exterior alternatives and the prior count bounds unchanged.

| Distinct prices as functions | Live boxes | Minimum questions per box |
|---:|---:|---:|
| 1 | 3 | 0 |
| 2 | 4 | 1 |
| 3 | 134 | 1 |
| 4 | 16 | 1 |

In each filter the prior proof leaves **552 box and class occurrences in 157 boxes**. The 796 comparisons within those menus give 78 equal pairs and 718 separated pairs, accounting for 477 distinct functions when counted separately by box. Once two possible functions remain, zero answers cannot distinguish them. One separating witness per menu supplies the matching upper bound even for a fixed strategy.

## Keep the comparison domain explicit

Apply the [A15](A15-B15.md) pooled rival tests first. The new comparison takes its menus from the surviving rows of `refined.tsv`, before any A16 marked-split refinement. Competitors from other boxes still take part in the earlier substitution tests. In box 125 the 18 pooled IDs give 12 functions in the Strassen XXXII experiment. Only six IDs survive the rival tests here. They induce the three groups {1,2}, {3,4} and {9,10}. Native trial 7 names a legal tree whose prices on those groups are 301, 300 and 302. A question that distinguishes the survivors can miss distinctions in the original pool.

For a fixed box let $T$ range over legal resolutions after the retained regional charts are substituted into the required cut hierarchy, with the original bans. Each interior has positive weight. Represent its price against an exterior $i$ by its base cost plus the sum of Fitch disjointness charges against its root masks. Fold all constant terms of the price difference into $c$. The remaining terms $d_g$ use the same named resolution across every canonical observation pattern $g$.

$$
 D(T) = c + \sum_g d_g(T), \qquad
 M_1 = \sum_T w_T D(T), \qquad M_2 = \sum_T w_T D(T)^2.
$$

A nonzero first moment proves disagreement somewhere. Zero first moment alone leaves open cancellation. With positive weights, zero second moment proves pointwise equality on this domain. The implementation uses exact integers, with separate positive and negative accumulators. It checks $M_1^2 \le (\sum_T w_T) M_2$ whenever the second moment is computed.

* Site 636 has root support G in every live box. In box 8 the root support at site 166 is C or CT. Thus IDs 1–4 agree throughout that box. Boxes 4 and 7 each have only one surviving ID. Every equality here already follows from the one-site supports. A single observed tie alone cannot certify this.
* Each one-site histogram resolves every legal split with the previous regional multiplicities. For the cross terms of $M_2$, a single retained regional root contributes both masks with its multiplicity **once**. The two coordinates use the same binary split and the same resolution of each banned-clade inclusion–exclusion term. The two marginals of each joint table must agree exactly with their independent single-site histograms.
* After contracting regional children, some tip letters disappear. The native recurrence uses up to 21 product states on a ternary and binary site. Palette filtering exposes a third base at both sites 279 and 1170, requiring the larger 49-state product there. Only labels actually entering the free multiset polynomial receive key digits, with at most 21 active labels and 63 children. Excess capacity stops the computation. Alphabets larger than the implemented pair model leave the second moment unreported.
* Compute a square whenever at most one term varies, when the first moment cancels, or for the whole box-125 pool as an audit. Each run computes 2,227 marginals, 45 joint tables and 450 squared differences including all 153 pooled comparisons in box 125. Of those pooled comparisons, 138 fall outside its six survivors. Both runs match the independent Strassen XXXII first and second moments for all 153. No additional equality required a two-site test.

These equalities authorize sharing this particular price evaluation within the tested domain. They preserve no claim of interchangeable named trees, multiplicities or later relaxed count bounds. The probe experiment never removes a tree or lowers an optimum-count ceiling.

## Pay for construction and replay

The search selects a retained grammar root for each contracted block, follows its backpointers and resolves the remaining hierarchy. A seeded mixture of untargeted trials and resolutions biased toward rare observations searches for a simultaneous separator. Banned clades reject a trial. The native code checks the full prices of a successful tree against the compressed differences. A cap of 4,096 attempts in a menu leaves any failure unresolved. Both panels finish without an unresolved menu.

| Filter | Trials | Rejected | Probe work | Whole producer work | Whole verifier work |
|---|---:|---:|---:|---:|---:|
| Palette | 14,768 | 1,261 | 1,497,496,981 | 11,060,519,482 | 11,118,505,933 |
| Rerooted | 22,781 | 1,846 | 1,510,272,915 | 11,596,057,184 | 11,655,129,618 |

**A specific construction shortcut remains open.** Just 16 four-function menus consumed 12,358 of 14,768 palette trials (83.7%) and 20,167 of 22,781 rerooted trials (88.5%). Every such menu contains either IDs 1 and 3, or IDs 2 and 4. In both pairs the exterior base prices agree and the only differing masks are C versus CT at site 166. Its retained support is C, T or CT, so any simultaneous separator must realize **T alone at 166**. A follow-up search could backtrack through the exact 166 histogram conditional on T, then test the other four-way distinctions. It would have to preserve the ban restrictions when constructing the conditional tree. Signed inclusion–exclusion contributions cannot be sampled as probabilities.

These standalone costs include the A15 comparison and the new pooled audit. The one-question result applies **after construction**. Its practical value depends on how often a fixed menu and interior domain can be reused. A useful next test would cache separating trees under exact domain signatures and measure how often they survive added requirements, bans and regional changes.

## Reproduce

Use the verified A13 continuation, R21 witnesses and pinned Strassen XXXII replay below the sibling `ogi-phylo-results` archive. The native producer and verifier require no Python. Run the independent Python checks separately or through the wrapper.

```bash
set -eu
out=$(mktemp -d)
tests/topology_family/a16_stems.sh /path/to/larch3 "$out"
for file in d6-stems.tsv d6-stem-boxes.tsv; do
  cmp "$out/$file" "publication/A16-B16/$file"
done
```

The wrapper uses `--regions --overlaps --distinguish --witnesses` with and without `--reroot`. The joint A16 experiment can additionally pass `--exact-marks`. Its stem tables agree with the standalone runs. The [independent audit](../tests/topology_family/a16_stems.py) checks the A15 premises, reconstructs the regional grammars, verifies every named resolution and its retained regional profiles, recomputes scalar prices, counts support at sites 636 and 166, and checks box 125 against the pinned independent moments. The wrapper includes the slower `--full` pass to recount the remaining first moments and one-variable squares. Set `A16_AUDIT_WORKERS` to change the default of four audit workers.

The [native unit test](../tests/topology_family/a16_stems.cpp) compares 512 six-tip cases to literal tree insertion, including weighted cherry replacements, overlapping and nested bans, and both larger product alphabets. A separate capacity control rejects 22 free product labels.

In `stem-probes.tsv` the support of a set of raw masks $S$ is encoded as $\sum_{m\in S}2^m$. Clades are hexadecimal tip sets and prices follow the ID order. In `stem-moments.tsv` the signed first moment is `positive - negative`. A dash in `square` means uncomputed. Changing one recorded price in a private copy caused the native verifier to reject it.
