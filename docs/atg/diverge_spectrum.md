# E4.2. Which alternatives respond to the same partner?

**On 380 historical menus, 5,682 of 25,080 offer pairs had identical measured partner histories.** Both the spectral transform and the matched shuffle preserved all these ties. The count of newly available near-optimal assignments alone distinguished 19,058 pairs, close to the 19,398 distinguished by all five channels together. A forecast using these coordinates should be compared with the direct counts and raw prices.

This is a prefix-only coverage check. It gives no evidence yet of a difference in the eventual winning topology, a score gain or proof credit. The [operator](diverge_spectrum.py) uses no arrivals, later choices or outcomes.

## Specify the physical question before pricing

At one of the three snapshots a partner is an observed missing right together with a **particular** parent key already present in the prefix. The key consists of the root partition and its complete stored genome. Use every measured right on the corresponding root. The same key and right must exist in both snapshots to compare prices over time.

Evaluate every offer, including hold, hypothetically on that snapshot. Its donors can introduce new keys. Those keys participate in the offer's score but cannot serve as common partners unless the prefix already has them. At one key, unite sibling choices only under that label. Take the union of complete compatible tuples over all keys and price each tuple with the free ancestral assignments of the [two-root chart](realize_geometry.md), including the fixed reference edge. Activation of a right on an existing key can create a new tuple by allowing another choice at that slot. If the offer already supplies the right at that key, its further activation has a measured zero gain.

Write $C(a)$ for the best offer price and $C(a,p)$ for the best price after enabling partner $p$ on that key. Let $0$ denote hold. The five rectangular arrays have twelve action rows and one column per measured partner.

| Channel | Entry for offer $a$ and partner $p$ |
|---|---|
| Forward | $G=C(a)-C(a,p)$ |
| Reverse | $H=C(0,p)-C(a,p)$ |
| Lift | $I=G-G(0,p)=H-[C(0)-C(a)]$ |
| Hidden | The decrease on the specific parent key, less the whole-menu decrease $G$ |
| New near | $\log(1+n)$, with $n$ distinct newly available tuples priced at most $C(a,p)+1$ |

The lift identity is an exact check on both directions. In particular forward and lift differ by a common row translation. Raw squared distances between offers therefore agree up to the per-channel normalization. An uncentered spectral transform can react to that translation.

## Align the observed histories

Construct a separate matrix $M$ for each channel. Concatenate observed snapshots in chronological order, multiplying each block by $\sqrt{w/m}$ for its $m$ measured columns. The three weights are 1, 2 and 4. Append consecutive signed changes on the exact intersections with weights 1 and 2. Omit an empty intersection. A reappearing partner receives no comparison across its absence.

The `partners` block reports the final signed means, counts of previously flat partners gaining and previously useful partners becoming flat, absolute lift changes on matched columns and absolute lift mass on arriving and retired columns. It also includes direct versions of the following three readouts per channel.

## Filter and controls

Form $K=MM^\top$ and divide by the mean diagonal, leaving a zero matrix unchanged. The direct operator uses this normalized Gram matrix. The spectral operator uses
$$
F=K(I+K)^{-1}.
$$
Each eigenvalue $\lambda$ receives weight $\lambda/(1+\lambda)$. All modes are retained. The null spaces coincide, so exact equality of two measured rows survives filtering. Numeric distances below $10^{-11}$ in absolute value are cleared.

For each operator $A$, record its diagonal, the off-diagonal row applied to centered current offer improvements, and the effective number of other offers reached. For row $i$ the last statistic is
$$
\frac{(\sum_{j\ne i} A_{ij}^2)^2}{\sum_{j\ne i} A_{ij}^4}.
$$
An empty response returns zero. This counts alternatives sharing a signal, not independent samples. The pair outputs contain $A_{ii}+A_{jj}-2A_{ij}$ and the signed overlap $A_{ij}$, in the strict upper-triangular order of the twelve offers. Hold is last.

**Matched shuffle.** Group partner columns by parent key and their complete observation mask across the three snapshots. Permute names within each group using a digest of the observed integer response profile and partner identity. A particular action gets the same map at every time and for all channels. Identical full profiles share one map. Hold and all its aliases remain unchanged. This preserves within-action history and the norm of every row. It breaks which other offers share the same partner. Two offers equal only in a single channel can separate under this control. We adopted this stronger control after an initial shuffle by action ID split identical histories on the development menus.

## Coverage and checks

The [historical coverage table](../../../ogi-phylo-results/atg-diverge.J37CS3H5/spectrum/coverage.tsv) gives one row per founder from the earlier flow study. Each has 66 unordered comparisons. A pair is counted when its squared distance exceeds $10^{-8}$.

| Channel | Direct | Spectral | Shuffled spectral |
|---|---:|---:|---:|
| Lift | 14,509 | 14,509 | 15,339 |
| Forward | 14,509 | 14,509 | 18,058 |
| Reverse | 14,635 | 14,635 | 15,363 |
| Hidden | 14,835 | 14,835 | 19,151 |
| New near | 19,058 | 19,058 | 19,354 |
| Any | 19,398 | 19,398 | 19,398 |

There were offers enabling a previously flat partner in 379 action rows and offers suppressing a previously productive partner in 998. The [tests](diverge_spectrum_test.py) enumerate sibling products independently, check both marginal directions, ensure no comparison crosses an absent snapshot and verify aliases, role alignment, orthogonal invariance, the ridge identity and pair indexing. Coverage replay checks the union of nonzero pairs entry by entry.

~~~sh
export OPENBLAS_NUM_THREADS=1
python3 -B docs/atg/diverge_spectrum_test.py -v
PYTHONPATH=docs/atg python3 -B -c 'import sys,diverge_spectrum_test as t; sys.stdout.buffer.write(t.coverage(sys.argv[1]))' ../ogi-phylo-results/atg-flow.32u9r9gL | cmp - ../ogi-phylo-results/atg-diverge.J37CS3H5/spectrum/coverage.tsv
~~~
