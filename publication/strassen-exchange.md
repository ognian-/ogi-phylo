# An exact optimum DAG for the d10 founder grammar

[Inputs and counts](strassen-founders.md) · [Temporal experiment](strassen-windows.md) · [States](strassen/d10-states.tsv) · [Binary productions](strassen/d10-rules.tsv) · [Pilot](../tests/topology_family/strassen_exchange.py)

**Only five named clades need a second live state.** An unambiguous grammar with 1,115 states and 980 productions generates exactly the 2,756,148,702,220,415,328,583,680,000 trees attaining 629 in the grammar of seven founders. This is a finite demonstration for A14. It establishes neither the unrestricted optimum nor the display language of a physical input DAG.

## Preserve the continuations

Pool the founders' observed binary splits only at identical named clades. This gives a context-free choice at a clade. Each displayed tree determines its unordered split recursively. Every tree has one parse. A state at a clade records the vector of all Fitch sets and the internal score. Count distinct realizations of each state by summing products over unordered splits.

Run a second chart from root to tips. Initialize with the reference and cost zero. For each split send the parent's exterior joined with the opposite child to each child. Use the same Fitch operation with the edge oriented toward the cut. For a clade $C$, every recorded exterior context has a hole accepting any subtree at $C$. Compute

$$
 M_C(x,y)=c_x+c_y+\sum_s [x_s\cap y_s=\varnothing]-629
$$

for inside and exterior profiles $x,y$. The reference is included once. The set $L_C(x)=\{y:M_C(x,y)=0\}$ answers exactly which outside contexts accept $x$.

1. Delete empty rows. Merge live rows at **one clade** iff their acceptance sets agree. A differing column supplies an explicit distinguishing context. This proves minimality among deterministic live summaries keyed by named clade which recognize optimal membership against all these contexts. Other queries can need more information.
2. Equal rows can replace each other under a parent production. Fix the sibling and the context above the parent. Together they are a context at the child. Replace one child at a time. This proves the parent row is independent of representatives, including rejection. The script checks this for every combination.
3. Deduplicate identical transitions after merging. Each named tree still chooses its split and obtains a unique state from its children. The read-back check expands the stored rules into full cost profiles, checks every split against the input grammar, checks determinism and verifies all final scores and the total against the original uncompressed [founder chart](strassen-founders.md).

| Stage including 297 tips | States |
|---|---:|
| Raw clade, score and profile | 1,678 |
| Live on at least one optimum | 1,277 |
| Distinct nonempty continuation rows | **1,115** |

Of 1,110 clades, 1,105 have a single live row. The others have 5, 5, 30, 60 and 70 tips. Each has two rows. At a fixed such clade, one bit is necessary and sufficient **after dead combinations are rejected**. The state table uses bit masks in the archive's named tip order. A singleton is a leaf. The sole all-tips state is the start. The reference charge is already part of acceptance.

## A shortcut that avoids the exterior chart

Give all accepted root profiles one label. Omit rejected profiles. Visit named clades in descending inclusion order. For an inside profile, try every incoming production and every raw sibling profile. Record the production, sibling profile and resulting parent label whenever that label is live. An empty set means rejection. Equal sets get the same label within the clade.

Every exterior starts with one such sibling choice followed by a parent continuation. If the signatures agree, the parent accepts the same continuations by induction. If they differ, take that sibling and a distinguishing parent context. It exists by the same induction, including when one parent is dead. The argument requires that the sibling is freely usable under the named production.

On the seven-founder grammar, **4,800 directed sibling checks** recovered exactly the live states and partition from **9,908 inside–exterior profile pairs**. These are counts of different operations. No speed ratio follows. This second route avoids materializing complete exterior profiles for minimization. It still needs the inside profiles. The pilot runs both routes so it can also report the exchange matrices below.

## Which parts factor?

All 136 proper clades common to the founders and the root remain universal after recombination. A split observed above a required descendant cannot cross it. Induction down the tree forces its occurrence. For every such cut the pilot checks that the product of total inside and outside counts equals the full grammar count. The sum of products on zero entries must equal the optimum count.

Restrict $M_C$ to rows and columns touching some zero. A fully zero rectangle means **any optimal interior can be paired with any optimal exterior**. There are 135 such boundaries including the root. The [two exceptions](strassen/d10-interfaces.tsv) are nested. Their *excess* matrices over the live raw profiles are

$$
 M_{5}=\begin{pmatrix}0&0\\0&0\\1&0\end{pmatrix},\qquad
 M_{70}=\begin{pmatrix}0&1&0&0\\0&1&0&0\\0&1&0&0\\0&1&0&0\\1&0&0&0\end{pmatrix}.
$$

Their rows each separate into two classes. Subtrees that occur in an optimum can lose a point when swapped. The [interface table](strassen/d10-interfaces.tsv) includes exact named multiplicities on both sides, so these two examples can be studied without the original datasets.

Assign each production to the smallest fully exchangeable common clade containing its parent. This cuts the derivation into components. All choices of locally occurring optimal pieces combine. Start at the top and install a whole optimal witness for the desired piece at each boundary. Continue into its children. Each exchange preserves the price and the pieces already fixed above it. Conversely the decomposition of a named tree is unique, so the counts multiply.

Freeze all other components to one founder and vary only the component under test. Count its choices at 629. Repeat for a different founder. Both yield the [same factors](strassen/d10-exchange.tsv). Of 135 factors, 36 exceed one, the largest is 58,230, and the product equals the full optimum count. The calculation first solves the small full chart to establish exchangeability. A scalable approach must certify enough exchanges before building a large chart.

## A locality test for higher-order proposals

Assign each queried clade to its component as for productions. For [the missing triples](strassen-windows.md), every pair occurs together in an optimal founder. A triple spread across two or three components therefore has witnesses for the requirements in each piece. Splicing proves a joint optimum. For structural reachability one can cut at **every** common clade, since the raw grammar admits any subtree there.

| Query to decide | All triples | Still need a within-component check | Exceptions |
|---|---:|---:|---:|
| Structural reachability | 123,379 | 398 | 50 impossible |
| Reachability at 629 | 123,379 | 1,438 | 50 impossible and 19 first at 630 |

The [joint breakdown](strassen/d10-locality.tsv) shows that in this panel all 69 exceptions actually lie in one structural component per query. Structural locality alone has no general guarantee for optimality. A second calculation freezes the rest of the grammar for each of the 1,438 candidates. It agrees with the full query DP about existence and membership at 629. The price 630 comes from the unrestricted query **within the founder grammar**.

## Reproduce

After [the window calculation](strassen-windows.md), from the repository root.

```bash
set -eu
out=$(mktemp -d)
python3 -B tests/topology_family/strassen_exchange.py ../ogi-phylo-results "$out"
for f in d10-{exchange,interfaces,locality,states,rules}.tsv; do
  cmp "$out/$f" "publication/strassen/$f"
done
```

The query comparison reads the archived [69 exceptions](strassen/d10-collisions.tsv) as an oracle. Grammar construction and factorization do not use those answers. The proof of free exchange relies on the clade grammar's context-free choices. A physical DAG requires a shared physical parent witness. A conditional box requires its restrictions to be respected. Those are separate interfaces.
