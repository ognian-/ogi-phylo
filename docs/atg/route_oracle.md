# When does a costly contact improve a donor tree?

[Driver](route_oracle.py) · [Earlier grammars](expand_generated.md) · [Exact prices](../../../ogi-phylo-results/atg-route.tAtovJ2i/oracle/exact.tsv) · [Run manifest](../../../ogi-phylo-results/atg-route.tAtovJ2i/oracle/native/plan.json)

**The costly contact search found improvements unreachable by widening ordinary repair on all 24 designed controls.** No uphill order beat ordinary repair on the 288 earlier pools. Unrestricted exchange solved all 312 finite grammars.

## What the exhaustive comparison tests

The [retention oracle](retention_oracle.md) assigns each named tree in the pooled grammar its exact set of new contacts. A contact adds a child partition to a compatible existing parent slot. Write $E(S)$ for the minimum TOTAL over trees using exactly $S$, $C(V)$ for the minimum over subsets of $V$ and $B=E(\varnothing)$. Prices include the fixed reference edge. The main panel uses all available contacts, at most 32 per pool.

An eligible anchor $a$ costs one extra change when forced alone. Give it a row with one column per partner set $V$ of size one or two. Record the positive part of

$$M_{a,V}=C(V)-E(V\cup\{a\}).$$

For two partners, require $C(\{a,b\})=C(\{b\})$ separately for each $b$ in $V$. Treat unreachable entries as zero. Each positive entry now beats every proper subset of its joint support. Any subset omitting the anchor costs at least $C(V)$. With the anchor, every smaller subset can do no better than dropping the anchor. The reported gain measures the marginal value of the anchor. Savings from the baseline can be larger.

The oracle reconstructs these rows from enumeration. The five limited orders nominate up to three rows, then minimize TOTAL across their positive entries. `sum` uses row mass, `dedup` also skips identical weighted rows and `greedy` counts newly covered partner sets. `shuffle` repeats greedy after independently permuting active partner labels within each row and each arity. We measure its coverage on the original labels. `residual` maximizes squared distance from the span of earlier rows. The checker uses rational orthogonal projection independently of the native determinant computation. Ties in row priority favor the smaller local ID.

All the required prices already exist when ranking begins. The `best` order chooses the cheapest qualifying joint support directly, breaking ties by size, sorted contacts and anchor ID. It logs one row. We check the resulting witnesses, including actual contact identities, TOTAL, UA and strict improvement over all proper subsets. The private chart row number is range checked. All results concern these finite grammars and make no universal lower-bound claim.

## Earlier 288 pools

**Ordinary repair beat or tied every uphill choice.** We checked all 180,554 trees. In the first 96 pools, 449 anchors met the debit condition. Only 80 had a positive entry, spread across 35 pools with 72 directed pair gains and 53 directed triple gains. Only seven pools had more than three active rows, and six had more than three distinct active rows. The other 192 pools were designed for profitable lower-order seeds and had no debit-one anchor.

All five three-row orders matched `best` in the 35 active pools. Among those, the unrestricted exchange optimum was reached nine times. Ordinary repair with three additions tied 11 times and won 24. With a single nomination the residual order hit the cheapest uphill price 35 times, sum and dedup 34 times, greedy and shuffle 33 times. The three-row orders covered 89, 84, 84, 91 and 80 of 96 distinct partner sets respectively, counting each set once per pool.

For example, in [prior-057](../../../ogi-phylo-results/atg-route.tAtovJ2i/oracle/native/prior-057/best/trace.json) contact 18 alone costs 55 against baseline 54. Together with 0 and 11 it produces a checked tree of 53, including two changes on the reference edge. This gain required all three contacts.

Changing the panel of contacts mattered more than reordering rows. With only seven slots, seeding from strict singleton and pair improvements at individual roots then filling with hashed contacts recovered the full uphill optimum on 33 of the 35 active pools. Hashing alone recovered nine. Over all 96 this pilot plus pricing cost 4.08 million work units, versus 2.33 million for hash alone and 8.81 million for full pricing. Raising the full-panel debit ceiling to two produced 42 improved trees and 53 changes saved, still no wins over ordinary repair.

## Can orthogonal projection expose a missed improvement?

We added [24 designed controls](../../../ogi-phylo-results/atg-route.tAtovJ2i/oracle/fixtures.json), each with 729 named trees. These deliberately create strong competition for three nominations. They test mechanisms and cannot estimate prevalence. Every pool has 22 names, three input trees and five groups of three names with all three resolutions available. A repeated marker makes the first root cheapest. Two alternatives in each of the first three groups create six anchor rows. The last two groups give four partner pairs. One column penalizes departure from the original resolution in each anchor group. For every intended positive entry $g$, another $g+1$ columns save one change each only when all three corresponding resolutions occur. This uses the change in a root vote from a strict majority to a tie within each selected group. We shuffle labels, resolutions, rows, columns and nucleotide identities using seeds 714508521 through 714508544.

The exhaustive check recovered every prescribed entry and verified zero possible improvement with at most two contacts. There were 402 positive directed triples. Ordinary repair has no improving seed to widen in these cases. We report how many times each ranking found the cheapest qualifying joint move, out of six per design.

| Order | Copies | Dense | Shadow | Sparse | Savings over 24 | Partner sets covered of 96 |
|---|---:|---:|---:|---:|---:|---:|
| Sum | 0 | 0 | 0 | 6 | 108 | 96 |
| Dedup | 6 | 0 | 0 | 6 | 138 | 96 |
| Greedy | 0 | 0 | 0 | 5 | 86 | 96 |
| Shuffle | 0 | 0 | 0 | 5 | 86 | 94 |
| Residual | 6 | 6 | 0 | 6 | 168 | 96 |
| Best | 6 | 6 | 6 | 6 | 174 | 36 |

In the copies design, three identical rows of four twos outrank a single seven by mass. Dedup recovers the seven. The dense design uses three distinct permutations of $(4,2,2,2)$ to obscure a single nine. The nine has the largest squared norm and is picked first by residual. The sparse design uses independently sampled integers with an empty-row guard.

The shadow design gives a counterexample to the residual heuristic. Its first row is $(7,7,7,7)$. After projection, $(7,7,0,0)$ and $(7,0,7,0)$ have mutually orthogonal residuals of squared norm 49. The best entry in the matrix belongs to $(8,0,0,0)$, whose residual has squared norm 48. Both competing rows take priority, excluding the eight. In [control-002](../../../ogi-phylo-results/atg-route.tAtovJ2i/oracle/native/control-002/best/trace.json), direct minimization recovers TOTAL 798 from 806 with marks 15, 17 and 18.

## Costs and scope

Each native invocation had 100 million work units, 1 GiB and 30 seconds available. The [summaries](../../../ogi-phylo-results/atg-route.tAtovJ2i/oracle/native/summary.tsv) use actual native work. Counts below are sums in millions of work units. Savings are summed from $B$ with zero assigned to abstentions. This accounting retains the original tree on an abstention. The CLI writes no witness in that case.

| Search | Earlier savings | Earlier work | Designed savings | Designed work |
|---|---:|---:|---:|---:|
| Uphill best | 39 | 350.31 | 174 | 59.54 |
| Repair, 3 additions | 4,941 | 165.81 | 0 | 21.20 |
| Repair, 4 additions | 5,097 | 169.83 | 0 | 21.20 |
| Repair, 65,536 allowed | 6,486 | 192.53 | 0 | 21.20 |
| Unrestricted exchange | 7,460 | 38.04 | 352 | 60.12 |

Across the 59 active pools, selecting up to eight rows by sum matched direct minimization, including the winning contact set. Explicitly offering just that set in reverse order reproduced every gain. Dropping the anchor from the menu erased all 59. With seven slots the pilot found one gain on the designed controls and hash alone found three. Neither recovered any full-panel optimum there. Evidence from profitable pairs cannot reliably identify a pure three-way interaction.

**Use unrestricted exchange when it fits.** It attained every enumerated grammar minimum, including improvements requiring more contacts than the uphill chart admits. When only a bounded panel fits, minimize TOTAL directly over the already priced entries. The ranking step is cheap here. For example, on the 24 controls the residual order used 7,393 units to rank out of 59,545,068 total. A promising next test would reserve some slots before pricing for rows diverse in cheaper response features, then measure how often they expose a lower joint price. Full coverage of partner sets alone gives no such guarantee.

## Reproduction

The [call ledger](../../../ogi-phylo-results/atg-route.tAtovJ2i/oracle/native/calls.tsv) covers 3,928 fresh processes and 198,050 enumerated trees across 312 pools. There were 856 uphill witnesses and 1,248 control witnesses. No residual arithmetic fallback occurred. The summary column `hits` compares a score with the full debit-one optimum on pools where that optimum improves on baseline. `best3` compares with the minimum over any support of size at most three. `best` as a summary column compares with the unrestricted donor optimum.

Run from the repository root with the archived results in the sibling checkout. The first command using the driver generates the new controls and reads the earlier pinned trees. The second runs the native comparisons. The last checks the archived results offline.

```sh
Q=../ogi-phylo-results/atg-route.tAtovJ2i
out=$(mktemp -d)
taskset -c 8,10 python3 -B docs/atg/route_oracle.py "$out"
taskset -c 8,10 python3 -B docs/atg/route_oracle.py "$out" --binary "$Q/install/bin/larch3"
taskset -c 8,10 python3 -B docs/atg/route_oracle.py "$Q/oracle" --check
```
