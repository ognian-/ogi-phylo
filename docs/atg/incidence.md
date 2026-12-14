# Packing incidence constraints by genotype

**The test raised three historical unrestricted floors.** On d1 the new interval is 10,988–11,870. On d3 it is 7,826–9,364 and on d4 it is 10,607–14,229. The new lower endpoints come from offline exact certificates extending previously verified native block floors and clauses. They have no new attainment claim and require a new receipt type before native `topology_verify` can verify them directly. [Prior panel and proof scope](bound-history.md) · [Packed certificates](incidence-cuts.json) · [Replayer and discovery](incidence.py)

The prompt from [Arithmetic tensor geometry, introduction and planar example](https://github.com/openai/math/blob/main/preprints/Arithmetic-tensor-geometry-December-11-2026/build/main.tex) is that pair cuts can lose information about a shared index. Here a tip's tuple of observed block labels carries a simultaneous constraint across **all** selected blocks. A finite incidence argument proves the parsimony inequality below independently of the preprint. The matrices are one-hot encodings of the support of a multiway table. No asymptotic tensor lower bound or spectral norm enters the score.

## Why the charge is valid

Let the original coordinates be partitioned into blocks $B$. Fix any candidate tree with all states assigned, including the fixed reference at the unary ancestor. Let $c_B$ be its cost in block $B$, and $L_B$ a verified **unconditional** lower bound for that projection over all trees. Write $x_B=c_B-L_B$.

For each observed projected genotype $g$, let $e_{B,g}$ count its connected occurrences in the tree beyond the first. Then

$$
   x_B\ \geq\ \sum_{g} e_{B,g}.
$$

Indeed, contract each connected region of constant projected genotype. The remaining edges cost at least one apiece. Identify equal observed genotypes, saving $\sum_g e_{B,g}$ vertices. The resulting connected multigraph has a spanning tree which drops that many positive edges. Reattach the named observations and UA as zero-cost copies. Extra unlabeled leaves may be removed, degree-two vertices suppressed by the triangle inequality and high-degree vertices refined at zero cost. This realizes an unrestricted projected tree at the reduced cost. A conditional scaffold floor could fail after these transformations. For example, take UA 00 and tips 01, 10, 11 under required clade {10,11}. The scoped single-site minima 1 and 2 are jointly attainable. Adding the pair cycle debit 1 on top of them would incorrectly give 4.

Now select two or more blocks and any subset $J$ of **distinct** observed tuples on them, including the UA in the observation basis. Form $A_J$ with one column per selected tuple and one row per incident pair $(B,g)$. A column has a one at each of its labels. Over any field,

$$
   |J|-\operatorname{rank}(A_J)\ \leq\ \sum_{(B,g)\in R(J)}e_{B,g}.
$$

To see this, contract the edges that are constant on the union of the chosen blocks. Give every remaining vertex a column, with separate rows for connected occurrences of each block label. In parent-first order the root has a nonzero column. Each new vertex crosses an edge changing at least one block. The new occurrence of that block lies entirely below that edge, so its row is fresh. Thus all the lifted columns are independent. Retain one representative per selected tuple. Merging occurrence rows to their observed labels loses at most one dimension per merge. Only rows incident on those columns need be charged. With two blocks the nullity is precisely the bipartite graph cycle rank. With three or more blocks the same proof checks simultaneous consistency.

**Packing.** Use nonnegative rational masses with total load at most one for every $(B,g)$. A legacy clause $x_B\ge a$ or $x_C\ge b$ pays $\min(a,b)$ and loads every observed row in both blocks. To check coexistence, decompose $x_B=\sum_g e_{B,g}+s_B$ with $s_B\ge0$. A clause consumes its mass on every occurrence variable and on $s_B$. The row capacities automatically bound the sum of clause masses on $s_B$ by one. Summing the weighted inequalities and rounding up once therefore supplies a valid lower bound on top of $\sum_B L_B$. Prior global lower bounds compete by maximum. They cannot be used as the additive base.

## What the archive shows

We used the structural partitions in `topology-native-port.XbBPZMJT/panel-private-qualified`. Every archived positive rank pair was tested. Blocks were then ordered by decreasing incident rank sum, decreasing distinct genotypes, then ID. Each dataset contributed all 4,060 triples among the first 30 blocks and 4,845 quadruples among the first 20. The columns in lexicographic order give a binary elimination basis. For each dependency found, collect its incident rows. Also offer the union of those supports at the full nullity. For the control, instead charge every block touched at its full capacity. Reuse the same legacy clauses in each comparison.

| Input | Intrinsic | Whole blocks through triples | By genotype, pairs | By genotype, through triples | Through quadruples | Native global | Gain over native |
|---|---:|---:|---:|---:|---:|---:|---:|
| d1 | 10,810 | 10,961 | 10,987 | **10,988** | 10,988 | 10,962 | 26 |
| d2 | 485 | 488 | 488 | 488 | 488 | 490 | 0 |
| d3 | 7,580 | 7,807 | 7,795 | **7,826** | 7,826 | 7,771 | 55 |
| d4 | 10,257 | 10,581 | 10,585 | **10,607** | 10,607 | 10,565 | 42 |
| d6 | 833 | 838 | 838 | 838 | 838 | 839 | 0 |
| d7 | 4,159 | 4,196 | 4,196 | 4,196 | 4,196 | 4,205 | 0 |
| d8 | 2,195 | 2,206 | 2,206 | 2,206 | 2,206 | 2,212 | 0 |
| d10 | 601 | 602 | 602 | 602 | 602 | 604 | 0 |

d5 and d9 closed before structural partitioning. The Startmat complement path uses a different ledger. d7's historical rank census was incomplete. A zero gain means only that the tested packing did not beat the native proof. The [full comparison](incidence.tsv) gives exact checked charges and how often the new full-support term alone invalidated the archived structural allocation. At arity three, this happened 2, 336 and 147 times on d1, d3 and d4. Rejecting that allocation alone would not have excluded all alternatives.

The selected sums were 10,988, 391291/50 and 42425/4, using 148, 151 and 80 terms. The latter two round up. Quadruples increased d3's rational value from 7,825.82 to 7,826, with no change after rounding. **The gains came from localization and multiway consistency.** The mod-3 control also supports every selected higher-order debit. These results supply no evidence of an advantage unique to characteristic two.

## Reproduction and limits

From the repository root with the sibling results archive, replay only the selected evidence using Python and the repository's existing observation decoder. A separate discovery pass uses SciPy's LP solver to propose masses, reconstructs exact fractions and checks capacity and score. Use a fresh output filename.

```sh
python3 -B docs/atg/incidence.py
python3 -B docs/atg/incidence_audit.py
OPENBLAS_NUM_THREADS=1 python3 -B docs/atg/incidence.py --search /tmp/new-incidence.json
python3 -B docs/atg/incidence.py --cuts /tmp/new-incidence.json
```

The checker pins the original panel summary, input bytes and receipt hashes. It verifies observation identities and the disjoint coordinate census. The JSON stores a numerator, denominator, debit and evidence per term. Evidence is a native structural clause ordinal or per-block lists of label representatives (smallest tip index in bytewise name order with UA last). The checker reconstructs **all** distinct tuples induced by the selected labels. Additional columns can only increase nullity. It verifies each selected charge independently of the search ordering. The LP selection need not be optimal for soundness.

The underlying unconditional floors and clauses are dependencies. We rechecked the three original native receipts using the archived binary (SHA-256 `7fdf260da3d87e74702f7ced561ac21c41fce3090cd184c8f01a0ca312aae93c`). The commands below reproduce that prior-evidence check. A [separate dense decoder and sparse elimination audit](incidence_audit.py) also agreed on all eight packed certificates.

```sh
archive="$HOME/github/ogi-phylo-results"
binary="$archive/topology-certify.lD1gEaw1/release/larch3"
for dataset in d1 d3 d4
do
  (cd "$archive/topology-native-port.XbBPZMJT/panel-private-qualified/$dataset" &&
   "$binary" --workers 1 --script-mode submission --script verify.l3)
done
```

**Native integration.** Start in [grouped rank discovery](../../src/topology_certify_structure.cpp#L397). Keep the existing fast cycle counter. Only reconstruct circuits for promising pairs and selected triples. Emit the sparse labels, debit and rational mass into a separately metered bank and check it in [bank replay](../../src/topology_certify_verify_banks.cpp). Seal the maximum with the existing structural and weighted proofs. A partial bank with checked terms is useful. A partial elimination granting unproved rank loss is unsafe. For faster screening, provide independent null vectors and verify that each multiplies to zero, plus exact independence of the supplied vectors. Try asymmetric clauses by pricing every row in the two blocks at $1/a$ and $1/b$ respectively for unit debit. For sparse-rank d2, d6 and d10, test a **virtual partition** by the cells of proved required cuts. Those cells are connected under the current scope and have zero occurrence excess. Keep real block floors unconditional and rebuild the virtual partition at every cutoff.
