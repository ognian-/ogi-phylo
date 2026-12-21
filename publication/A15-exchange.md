# A15 · Passing one bit through each of two nested cuts

[Native grammar](../src/topology_family_exchange.cpp) · [Message algorithm](../src/topology_family_factor_exchange.hpp) · [A14 full chart](A14-exchange.md) · [Benchmarks](A15-B15/d10-exchange.tsv)

**The compact d10 calculation reproduced all 1,115 optimum states and 980 rules without constructing exterior Fitch profiles.** It counted the same 2,756,148,702,220,415,328,583,680,000 optima at 629 in the seven-founder grammar. The grammar run used 6,024,700 metered work units and 2,324,656 peak owned bytes. The full A14 path used 47,594,327 units and 6,217,792 bytes on the same inputs. The unrestricted score interval remains 628–629.

## Native interface

Use the research build and one to eight resolved founders with matching named observations and reference. Replay uses the same arguments in the same order. Add `--locality` to both commands to run the [historical triple tests](strassen-windows.md).

```bash
larch3 symbolic-topologies --exchange --compact --source first.pb --union second.pb --out compact
larch3 verify-symbolic --exchange --compact --source first.pb --union second.pb --result compact
```

`--compact` selects the new implementation. The ordinary `--exchange` path still computes the full comparison chart. The compact arm preserves `states.tsv`, `rules.tsv` and optional `locality.tsv` exactly. Its [messages](A15-B15/d10-exchange-messages.tsv), [swap counts](A15-B15/d10-exchange-swaps.tsv) and [ranked witnesses](A15-B15/d10-exchange-witnesses.tsv) replace the tables indexed by raw exterior profiles. `RESULT.json` explicitly identifies the compact schema, founder hashes, tip order and finite scope.

## The largest factor has a two-step explanation

Of 137 common internal clades, only the nested 5-tip and 70-tip cuts need two distinct live states. Look at the largest of the 36 independent factors. Its rows in `messages.tsv` give the following exact calculation after factoring out lower independent pieces.

* At five tips, states 195 and 196 have counts $v=(2,1)^\mathsf{T}$.
* At 70 tips, states 951 and 952 receive the two messages through
  $T=\left(\begin{smallmatrix}190&90\\8&0\end{smallmatrix}\right)$.
  The result is $Tv=(470,16)^\mathsf{T}$.
* The enclosing single state 1012 accepts these through coefficients 121 and 85. Its count is $121\cdot470 + 85\cdot16 = \mathbf{58{,}230}$.

The zero in $T$ matters. No accepted derivation with state 952 uses state 196 below it. Each state separately occurs in an optimum. Treating the two cuts as independent would admit an invalid combination.

## Why these are exact messages

Every accepted subtree has a named clade and an internal Fitch profile. Start with one accepting root class. For each lower clade, compare all inside profiles against the same ordered list of possible first steps to a parent. A step specifies the parent split and a complete sibling profile. Two profiles can share a state exactly when each such step reaches the same parent class, counting rejection as a separate outcome. Every exterior begins with one of these steps. Induction therefore gives the [same equivalence as explicit acceptance rows](strassen-exchange.md#a-shortcut-that-avoids-the-exterior-chart).

Terminate a component at the first lower common clade on each branch. Each named tree has a unique decomposition into this local piece and its subtrees. For a state $p$, let $m_p(A)$ count local choices yielding $p$ with tuple $A$ of child boundary states. While enumerating local rules, combine disjoint child tuples in canonical order and add coefficients for equal tuples. Evaluate the message

$$
N_p=\sum_A m_p(A)\prod_{s\in A}N_s .
$$

The native code checks each result against the complete named count at that state. It also recomputes each independent factor by passing a unit after a single-state boundary and the conditional counts after a multiple-state boundary. These agree with counting directly over the optimum grammar. In d10, 141 nonzero terms describe the 137 common boundaries. This calculation preserves correlations across nested cuts without multiplying marginal reductions.

## Price every swap

One live state licenses arbitrary swaps of participating interiors and exteriors. The number of accepting contexts at that state comes from reversing the sum-product recurrence. At a failed cut we additionally want the **cost of rejected swaps**. A live-state label alone need not preserve that price.

Only ancestors of these failed boundaries need cost messages. Start with the excess above optimum for each root profile including the reference charge. For a parent response $f$, a production $k$ and fixed sibling profile $y$, send the vector $x\mapsto f(\operatorname{join}_k(x,y))$ over all raw profiles of the target child. Keep a context if some child profile ties. Keep the entries for all profiles, including losing ones, because swapping at a deeper cut can pass through a rejected combination above it. Identical vectors share their multiplicities. Only siblings used in some optimal parse can occur in an accepting context.

This took 140 vectors with 581 scalar entries on 136 clades. The two failed boundaries gave 21 cells, including six positive prices. At 70 tips two of the four original exterior profiles give identical cost responses. They combine into one column. The five-tip cut retains two exterior columns.

| Cut | Named combinations scoring 629 | Named combinations scoring 630 | Share at 630 |
|---|---:|---:|---:|
| 5 tips | 2,756,148,702,220,415,328,583,680,000 | 604,904,351,955,639,840,276,480,000 | 18.00% |
| 70 tips | 2,756,148,702,220,415,328,583,680,000 | 303,304,153,938,320,821,321,728,000 | 9.91% |

The population in each row is the Cartesian product of distinct interiors and distinct exteriors that participate in some optimum. These are separate experiments. No counts are added across cuts.

Each coupled cell carries a witness rank in the original, unfiltered recombination grammar. Order splits by the mask of the child containing the least named tip. Within a split, the right child varies fastest. The zero-based rank is the sum of the sizes of earlier split families plus the left rank times the right count plus the right rank. The [independent audit](../tests/topology_family/a15_exchange.py) decodes every witness, checks that a row uses one fixed subtree and a column one fixed exterior, and rescores the reconstructed named tree by Sankoff.

## Validation and costs

Run from the checkout with the same sibling archives as A14. Omit both archive arguments for the synthetic suite.

```bash
out=$(mktemp -d)
python3 -B tests/topology_family/a15_exchange.py /path/to/larch3 "$out/audit" \
  --archive ../ogi-phylo-results \
  --a14 ../ogi-phylo-results/larch3-A14-B14.nva7PCJK/replay
```

The suite enumerated 1,933 trees and priced 2,247 literal swaps across 60 panels with 2–10 tips. Fourteen boundaries failed free exchange. All message counts, optimum grammars, swap costs and witness checks passed. It also checks tampered tables, founder reordering, work and memory limits, and bounded integer capacity. The historical test compares both modes with the pinned A14 replay, including all 123,379 optional queries.

| Mode | Producer work | Replay work | Peak owned bytes, producer | Artifact bytes |
|---|---:|---:|---:|---:|
| Full | 47,594,327 | 47,596,341 | 6,217,792 | 98,613 |
| Compact | 6,024,700 | 6,045,816 | 2,324,656 | 117,714 |
| Full plus locality | 63,589,206 | 63,591,373 | 6,217,792 | 98,765 |
| Compact plus locality | 22,019,579 | 22,040,848 | 2,355,712 | 117,866 |

The [isolated run archive](../../ogi-phylo-results/larch3-A15-B15.PsYgo0iE/exchange/) retains all checks. The 7.90-fold reduction in grammar work includes exact mask indexing, propagation of component ownership along productions and the replacement of repeated frozen-founder scans with nested counts. Compact proof output grows by 19.4%. Work units measure charged operations. Single observed wall times are in the [benchmark table](A15-B15/d10-exchange.tsv). The compact path still constructs all raw inside states. High-dimensional boundary tuples and many distinct cost responses can still exhaust the configured budgets.
