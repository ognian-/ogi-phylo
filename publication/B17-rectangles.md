# B17 · A minimum disjoint product representation at fixed responses

[Native measurements](A17-B17/b17-rectangles.tsv) · [Independent support audit](A17-B17/b17-audit.tsv) · [Rank certificate](A17-B17/b17-rank.tsv) · [The exceptional orientation](A17-B17/b17-orientation.tsv) · [B16](B16-context.md)

**The 121-founder d10 grammar needs exactly 3,776,325 disjoint rectangles when the response states and named splits are fixed.** The source lists 39,624,968 child pairs. The [native compiler](../src/topology_family_rectangles.cpp) builds an exact cover. An independent binary rank calculation gives a matching lower bound. The shared representation also cuts the arithmetic circuit by 90.7% and the serialized grammar by 80.7%.

This is a compression theorem for one [score-629 grammar](A16-pool.md). Its 473,555 response states, three accepting roots and approximately $1.277 \times 10^{122}$ named trees survive intact. The proof concerns the number of products in this representation. It gives no global score bound, no completeness claim about score-629 trees and no minimum-circuit claim. A whole-context quotient can change the state alphabet.

## Native interface

Use the original named source and a canonical expansion table such as `wave-1.tsv`, `splice.tsv`, `reprice.tsv` or `closure.tsv`. The grammar must have one rooted price and a unique response key per state on its span.

```bash
args=(--source "$tree" --rectangles "$grammar" --shared-sides \
      --memory-mib 4096 --work 120000000000 --seconds 3600)
larch3 symbolic-topologies "${args[@]}" --out new-result
larch3 verify-symbolic "${args[@]}" --result new-result
```

All modes emit exact clade support. Replace `--shared-sides` by `--singleton-boxes` to benchmark one product per source pair. Omit both modifiers to store the two child lists explicitly for each grouped product. The source supplies named tip ranks, the reference and observed sequences. A different input binding fails replay even if the topology count happens to agree.

## How to get the products

Fix an output response $p$ and a split of its tip span into $A,B$ in increasing numeric mask order. Rows are states of $A$ and columns states of $B$. The matrix $M_{ab}$ is one exactly when production $(a,b) \to p$ occurs in the supplied grammar. This distinction matters for restricted splices, where some price-compatible pairs are absent.

Group rows with identical nonempty neighbor sets. Each group yields the rectangle consisting of its row IDs times their common neighbor set. These rectangles are disjoint because each row belongs to one group. Do the same for columns. A commutative hash only nominates equal neighborhoods. The native code checks every member against the input relation and verifies cardinality. The choice is local to each named split of each response.

* With explicit lists the cost is the sum of both list lengths. This exactly minimizes the unshared gate count among the two orientations, breaking ties by product count.
* With sharing the cost is product count first, then list length. A singleton refers directly to its state. Repeated nontrivial sets of state IDs share an interned sum. Equality includes every member, regardless of input order. Sharing a sum leaves its individual alternatives available to other parents.

### A lower bound attained

An exact disjoint decomposition into $k$ rectangles satisfies

$$
M = \sum_{j=1}^k 1_{L_j}1_{R_j}^{\mathsf T}
$$

over the integers. Reduction modulo two preserves this identity. Each summand has rank one, hence $k \ge \operatorname{rank}_{\mathbb F_2} M$. The disjointness condition is essential. An overlapping Boolean cover could count a pair twice. Summing these bounds is valid because a product in this format has one output response and one named split.

| Binary rank | Response and split combinations | Necessary products |
|---:|---:|---:|
| 1 | 3,769,182 | 3,769,182 |
| 2 | 3,507 | 7,014 |
| 3 | 39 | 117 |
| 4 | 3 | 12 |
| **Total** | **3,772,731** | **3,776,325** |

The [rank check](../tests/topology_family/b17_rank.py) reconstructs the relation on every split requiring multiple explicit rectangles. A single verified nonempty rectangle has rank one. The explicit-list choice needs 3,776,326 products. Preferring fewer products recovers the exact lower bound here. Twin grouping has no general optimality guarantee.

**State 132741 is the sole disagreement.** The three rows admit four distinct column signatures.

| Left state | 132555 | 132556 | 132557 | 132558 | 132559 |
|---|---:|---:|---:|---:|---:|
| 46105 | 1 | 0 | 1 | 1 | 1 |
| 46106 | 1 | 1 | 1 | 1 | 0 |
| 46107 | 1 | 1 | 1 | 0 | 1 |

Grouping columns uses four rectangles and 14 child IDs. Grouping rows uses three rectangles and 15 child IDs. The rank is three. The second choice attains it and reuses sums already present elsewhere in the grammar.

## Exactness and replay

1. **Check the response grammar.** The native reader recomputes packed Fitch masks and costs for every listed pair, validates named coverage and canonical order, and checks the reference charge at every root. It rejects duplicate states with the same span, profile and cost. The two child trees determine their state keys and the parent response. Distinct named splits are disjoint. Thus each displayed named tree has exactly one derivation.
2. **Check language equality.** For each output state, the reader indexes the original child pairs. It expands the actual stored factors and marks every pair once. A missing input key detects a forbidden crossing. An already visited key detects overlap. Exhausting the table proves coverage. Starting from the named leaves, the identity on state IDs therefore lifts in both directions. The verifier regenerates all artifacts from the input, including factor choices.
3. **Check arithmetic.** For rectangle $L \times R$, let $x=\sum_{a\in L} I_a$ and $y=\sum_{b\in R} I_b$. Add $xy$ to the parent count and check every state total against the original decimal count. During the reverse pass send $O_p y$ to the left sum and $O_p x$ to the right sum. All consumers of a factor have strictly larger spans. Its accumulated exterior can therefore be broadcast once at the beginning of its own span. A clade numerator is $\sum_p I_p O_p$ over its states. All states must be reachable and the roots and tips must each recover the family total.
4. **Independently audit the result.** The [research driver](../tests/topology_family/b17_rectangles.py) removes every explicit rectangle pair from the original per-state set and checks that none remain. It decodes the shared dictionary, checking changed orientations by re-expansion. A separate reverse calculation uses just the original 39.6 million pairs and Python integers. All 257,855 proper-clade numerators agree across the three modes and with the independent whole-context calculation. The native producer and verifier have no Python dependency.

## Costs

| Mode | Products | Arithmetic gates | Grammar bytes | Metered work | Peak managed bytes |
|---|---:|---:|---:|---:|---:|
| Singleton | 39,624,968 | 78,776,680 | 570,094,252 | 11,445,185,733 | 2,338,581,303 |
| Explicit lists | 3,776,326 | 24,204,174 | 216,421,420 | 7,007,612,223 | 915,467,087 |
| Shared sides | 3,776,325 | 7,306,796 | 110,122,877 | 6,215,000,720 | 787,915,147 |

Gate counts charge binary sums and one multiplication per rectangle, including unit operands. Explicit lists use one fewer sum than members on each shore. A shared dictionary pays that sum cost once per distinct multi-state factor. The shared run stores 91,962 such factors with 319,364 state references. The 48,596,849-byte support file is identical in each run and excluded from grammar size. The packed tape size counts the 32-bit IDs and list lengths. Managed peak memory also includes input bytes, response vectors, indices and arbitrary-precision workspaces. Reverse arithmetic periodically copies the remaining live integer handles into a second arena so repeated additions do not accumulate indefinitely.

The table reports full producer work, including validating every input pair, proving the cover and emitting all supports. The shared run saves **45.7% of producer work, 47.2% of verifier work and 66.3% of peak memory** against singletons. The first two modes were timed before adding the shared dictionary. The final executable reproduced their checks on the two-founder control. The [measurements](A17-B17/b17-rectangles.tsv) include single-run elapsed times under varying machine contention. Work and memory are the useful comparisons here.

The separate [whole-context quotient](A17-acceptance.md) has 3,741,422 ungrouped child-pair rules for 258,188 accepting classes. Preserving all 473,555 response states costs only 34,903 additional products compared with that representation. The distinction matters for subsequent search. A shared sum can be expanded back into its exact Fitch alternatives when a new exterior changes the price. A class defined by today's accepting contexts may need to split first.

## Files and reproduction

* `rectangles.tsv` preserves the first three input columns. A terminal has `-`. A production row has semicolon-separated products with a slash between the two sides. In explicit mode a side is a comma-separated list of state IDs.
* With `--shared-sides`, each side is one ID. IDs below the state count denote singleton states. Higher IDs refer to `rectangle-factors.tsv`, whose rows contain a factor ID and its comma-separated member states. Members always share a span.
* `rectangles-support.tsv` contains increasing hexadecimal masks and decimal numerators separated by tabs, one proper nontrivial clade per line. The denominator is `named_count` in `RESULT.json`.

```bash
python3 -B tests/topology_family/b17_rectangles.py /path/to/larch3 new-work \
  ../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ
```

The driver also tests the 25,064-rule two-founder wave, reordered inputs, malformed masks, duplicate or forward pairs, changed factor references, proof replay with a different source, and work, limb and memory stops. The [native fixture](../tests/topology_family/b17_rectangles.cmake) checks all ten nontrivial clade supports of the 15 four-tip binary trees. [Archived outputs](../../ogi-phylo-results/larch3-A17-B17.qrfvZtIE/rectangles/).
