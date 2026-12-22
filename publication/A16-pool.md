# A16 · where the additional d10 trees came from

22 December 2026 · [Campaign](A16-B16.md) · [Native expansion](A16-expansion.md) · [Directed acceptance](A16-acceptance.md) · [Shared-index study](T16-geometry.md)

**Pooling 105 historical starts with 16 fresh terminal founders produced 1.27699882252 × 10¹²² distinct named trees at 629.** The exact emitted grammar contains every tree in the two separate two-round grammars. About 96.40% of its trees are absent from both. The unrestricted interval is still 628–629. All figures below count finite, fully repriced grammars on d10. The experiment is retrospective and uses founders acquired at different costs.

| Two expansion rounds | Named splits priced in round two | Live states | Live productions | Trees at 629 |
|---|---:|---:|---:|---:|
| A15 starts | 1,279,015 | 246,093 | 10,880,887 | 3.005262386 × 10¹¹⁴ |
| Fresh terminals | 2,511,889 | 320,888 | 23,992,739 | 4.594495207 × 10¹²⁰ |
| Pooled | 3,734,908 | 473,555 | 39,624,968 | 1.276998823 × 10¹²² |

The [pooled acquisition](A16-B16/d10-pool-stages.tsv) reaches 629 before re-opening contacts. The [second round](A16-B16/d10-pool-round.tsv) tests 93,855,027 contacts, admits 2,818,575 and makes 51,126,488 chart joins. Peak metered memory is 2,751,908,273 bytes. Production and verification cost 20,379,612,810 and 21,006,047,488 units. The [native replay](../../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ/pool/) checks the construction. The separate [streaming recount](A16-B16/d10-pool-audit.tsv) checks every grammar row, distinct response keys, cardinalities, reachability, reference price, witness membership and independent Sankoff scoring. The separate [105 and 16 receipts](A16-B16/d10-expansion-audit.tsv) use the same tests. No fixed point or global completeness is asserted.

## Which kinds of novelty matter?

[Exact overlap table](A16-B16/d10-pool-overlap.tsv) · [Streaming intersection DP](../tests/topology_family/a16_pool_overlap.py)

Let $H,F,P$ denote the historical, fresh and pooled two-round languages. For a grammar $G$ let $S_G$ be the set of parent and unordered named child splits in its live productions. There are 1,048,797 historical-only splits, 2,281,671 fresh-only and 230,218 common. A split can carry several Fitch responses.

For these fully repriced grammars, a named tree of score 629 belongs to $G$ exactly when it uses only splits from $S_G$. Necessity is immediate. Every such split was available to the full chart. Since its reference-scored minimum is 629, a 629 tree using only those splits must follow minimizing rows. A cheaper realization at the identical response would yield a tree below the chart minimum, as would strictly dominating the response in every outside context. All tied productions are retained. The argument requires full repricing and all tied roots. It does **not** apply to a restricted splice or to an arbitrary input DAG with correlated production choices.

On each pooled production multiply eligible child counts and add across eligible productions. Do this for $S_H,S_F,S_H\cap S_F,S_H\cup S_F$. Distinct productions partition the named trees by split and deterministic child responses. Restricting $F$ to $S_H$ also recovers the historical/fresh intersection independently of $P$. The intersections with $P$ match the full sizes of $H$ and $F$, and their common part has 7.733275777 × 10¹⁰⁴ trees. This containment is measured here. Changing the founder set can generally change the contacts nominated in later rounds.

| Disjoint part of the pooled language | Named trees | Share |
|---|---:|---:|
| Already in at least one separate grammar | 4.594498212 × 10¹²⁰ | 3.598% |
| Only previously available splits, requiring a mixture from both menus | 5.413992996 × 10¹²¹ | 42.396% |
| At least one split absent from both separate menus | 6.896545408 × 10¹²¹ | 54.006% |

The middle row is the union-of-splits count inside $P$ minus $|P\cap(H\cup F)|$. The last is the complement of that union-of-splits count inside $P$. This distinguishes the origin of a split relative to two recorded menus. It does not show that a different single-founder search could never have found it.

**Next test.** Before spending another full contact wave, project distinct named splits from both menus and jointly reprice them. Use this cheaper chart as the comparator for new contacts. Then measure marginal exclusive tree volume, new split support and the acceptance classes split or merged by each admitted batch. Existing permissions alone explain a substantial share of the gain. The [temporal donor tables](T16-geometry.md) suggest testing early retention of small complementary sets before pruning.

The [driver](benchmark-a16-b16.sh) invokes [native pooling](../tests/topology_family/a16_pool.sh) after acquiring both manifests, then the overlap DP. The pooled run used `--iterations 2 --memory-mib 5120 --seconds 1200 --work 80000000000`. For a local recount use the archived paths below after verifying the [manifest](benchmark-a16-b16.sha256).

```bash
x=../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ
out=$(mktemp -d)
python3 -B tests/topology_family/a16_pool_overlap.py \
  "$x/expansion/run/iterated" "$x/acceptance/fresh-iterated" "$x/pool/both" "$out"
cmp "$out/overlap.tsv" publication/A16-B16/d10-pool-overlap.tsv
```
