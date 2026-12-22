# A18 · reprice the enriched d10 grammar

[Inputs and counts](A18-B18/d10-pool.tsv) · [Measured histories](A18-B18/d10-pool-history.tsv) · [Independent counts](A18-B18/d10-pool-graphs.tsv) · [Overlap and exterior changes](A18-B18/d10-pool-transitions.tsv) · [Driver](../tests/topology_family/a18_pool.sh)

**M contains 3.3530639144 × 10¹²² distinct named trees of score 629, 2.040 times the starting family J.** The one-move check and the adjacent two-move check both exclude a strict improvement anywhere in M. Separated edits, broader rearrangements and the unrestricted score-628 problem remain open.

## Combining the proposals

Each menu lists binary partitions of named spans. The native solver recomputes feasible responses across all combinations of these partitions and charges the reference at the root. All comparisons use the same 297 d10 tips. The [input builder](../tests/topology_family/a18_pool.py) verifies the historical witnesses independently by Sankoff before importing any of their splits. This pooling experiment uses the data after grading and makes no held-out claims.

| Family | Input | Priced splits | Live rules | Distinct minimum trees |
|---|---|---:|---:|---:|
| J | A17 joint output, starting live splits | 3,776,534 | 41,249,271 | 1.64369436 × 10¹²² |
| K | Add paired moves, ranking panels and score-629 observations | 3,862,074 | 43,326,928 | 2.26460204 × 10¹²² |
| L | Also import observations scoring 630–640 | 3,862,753 | 43,328,071 | 2.26899636 × 10¹²² |
| M | Reopen L with 131,072 further contact draws | 3,924,517 | 46,005,507 | 3.35306391 × 10¹²² |

K uses both intermediate and endpoint offers from the original [two-step search](A18-expansion.md), the 24,714 J packages and four new seven-founder panels of [the sealed ranking study](A18-acceptance.md), and 515 distinct score-629 observations. The latter contribute 203 additional splits after merging the other inputs. The later matched neutral control and follow-up archive replication are separate experiments. No ranking output is required for this inclusive union.

The historical observation pool combines the two T17 sets, the primary T18 founder traces and the first T18 walk study. Score bands 630, 631–632 and 633–640 contribute 171, 370 and 960 distinct trees respectively. After deduplication against K and earlier bands, **679** new productions remain. Of these, **24** appear in L winners. All 24 can contribute individually. Their combined effect is modest but measurable, adding 4.39432108 × 10¹¹⁹ winners. No whole-context class split or merged, yet 263,137 classes acquired accepting exteriors.

The native expansion of L considers contacts with replacement. It tests 60,418 eligible proposals and admits 57,968, adding 61,764 distinct splits. M has 48,300 additional live splits. Of its newly accepted trees, 79.62% use one, 17.27% use two and 3.11% use at least three. This wave alone adds 47.78% to L. Its size does not measure the causal benefit of the losing trajectories. A matched wave launched directly from K would be needed for that attribution.

## Verification boundary

Both [native panels](../../ogi-phylo-results/larch3-A18-B18.gDtsiCTc/pool/) passed `verify-symbolic`. The [separate checker](../tests/topology_family/a18_pool_audit.py) reconstructed the Fitch responses, exact multiplicities and support counts, then intersected the acceptance quotients. The intersections J ∩ K, K ∩ L, L ∩ M reproduce the whole smaller language in each case with zero lost trees. M's 615,561 live states reduce to 298,947 whole-context classes. The standalone projection oracles then checked the final family.

| Scope on M | Oriented cases | Result |
|---|---:|---|
| [One rooted NNI](A18-B18/d10-pool-last-screen.tsv) | 17,559,334,520 | 3,471 projected checks after filtering, no negative bound |
| [Two adjacent rooted NNIs](A18-B18/d10-pool-last-adjacent.tsv) | 24,395,207,746,456 | 3,049,400,968,307 four-subtree windows, 21,594,265 fully evaluated, no negative bound |

The [adjacent screen](A18-expansion.md#screening-all-adjacent-windows) takes minima over possible exterior responses separately at each site. This can only lower the true price difference. A nonnegative result therefore covers every realizable exterior. A zero lower bound permits equality and does not establish a realizable tie. These counts describe oriented transitions in the response grammar. They are neither distinct neighboring trees nor iterations of a local optimizer.
