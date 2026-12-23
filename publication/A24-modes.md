# A24 · Four-way compatibility on the 80 d10 witnesses

**All 80 archived d10 points satisfy every one-unit empty-join quartet inequality on the 2,578-event atlas.** This is a limit of the available debit. It does not imply a tree of score 628. The sparse scan covered 72,407,666,604 address/quartet pairs with enough slack to matter and found zero missing four-way realizations. No forecast, including the exact oracle at full budget, could recover a positive in this task.

The same points did violate stronger charges. Of the 80 points, 70 had a violated two-unit triangle, 50 had a violated three-unit quartet and 78 had a violated two-unit quartet. These are counts of violated inequalities at relaxation points. A signed exclusion still requires a new integer proof.

The stronger rows yielded **four exact signed exclusions at 628**. Three needed only clique inequalities. One required the nonclique mechanism against the tested clique bank. Address counts here refer to the wave-14 panel, before any subsequent intersection or overlap removal.

## Forecast design

[A23's complete triple search](A23-modes.md) stopped with 80 signed addresses whose feasible points satisfy the base rows, all indexed pair charges and every one-unit empty triple join. This is the premise for a held compatibility experiment. The [forecast plan](../tests/topology_family/a24_modes_protocol.txt) specifies the filters, ordering and evaluation before seeing four-way outcomes. The witnesses are historical. The unknown labels are the four-way failures on those witnesses, so this experiment does not measure transfer to an unseen dataset or to a later optimizer trajectory.

Let \(g_i\) be event \(i\)'s slack above its floor, measured in changes. A new one-unit charge matters only for a quartet \(Q\) with \(\sum_{i\in Q}g_i<1\). Each of its triples must admit a realization, since the nonnegative slacks of any such triple sum to less than one. The new charge is justified precisely when no four options, one per event, are mutually compatible. A signed option here is a recorded clade set still allowed by the branch. Each of the 2,578 event names has the same meaning as in A23.

The [common sparse screen](../tests/topology_family/a24_modes.hpp) uses only small projections and inexpensive witnesses.

* Within one event, discard an option when another option forbids a subset of its incompatible choices. Replacement cannot destroy a joint realization.
* If one option is compatible with every option of all three neighbors, append it to any realization of the other triple. This proves the quartet is feasible. A bit index locates possible fourth vertices by tracking which remaining options must encounter some incompatibility. Testing only the first 64 options on a large vertex weakens this pruning safely.
* Intersect each center's three sets of compatible choices. An empty intersection already proves failure. Record these direct discoveries separately. A compatible quartet of the first remaining options proves feasibility. The remaining cases form the common forecast pool.

### A constant plus one centered direction

Write \(R_{ij}(x,y)\) for the binary option compatibility matrix on edge \(ij\), and let \(n_i\) be the number of options at vertex \(i\). For each vertex, the [operator](../tests/topology_family/a24_modes_predict.cpp) sums the centered Grams of its incident matrices over all potentially co-occurring neighbors.

\[
 G_i=\sum_{j:g_i+g_j<1,\ j\ne i}
  H_i R_{ij}R_{ij}^{\mathsf T}H_i/n_j,
 \qquad H_i=I-\mathbf1\mathbf1^{\mathsf T}/n_i.
\]

Twenty deterministic power iterations supply one approximate principal direction \(u_i\) with mean zero and variance one under the uniform option measure. A singleton uses only the constant. With \(U=u_i(x)\), \(V=u_j(y)\), approximate the edge by

\[
 \widehat R_{ij}=E[R_{ij}]+E[U R_{ij}]U+E[V R_{ij}]V+E[UV R_{ij}]UV.
\]

The sought compatibility fraction is the expectation of the product of six edge factors. Its approximation is a polynomial of degree at most three in each independent coordinate. The mean-zero, variance-one coordinate with third moment \(s\) can be replaced by two nodes at the roots of \(z^2-sz-1\), weighted to give zero mean. The quadratic identity then gives the same second and third moments. At most sixteen assignments integrate the compressed product exactly. We rank by the magnitude of the result, smallest first. It need not be a probability on larger alphabets. If every vertex has at most two choices, the edge bases span the entire function spaces, so this spectral score already determines the true join probability up to floating point. The separate **larger** test reranks the candidates having at least one vertex with three or more choices.

### Controls and budgets

The deficit control favors the largest violation if the row were valid. A density control assumes independent edges and multiplies their compatible fractions \(p_{ij}=E[R_{ij}]\). The stronger marginal control preserves all one-vertex responses by approximating each edge by \(E[R_{ij}\mid x]E[R_{ij}\mid y]/p_{ij}\), then integrating the resulting product exactly. Fifteen controls permute the spectral-to-marginal score ratio within successive blocks of 128 in marginal order. Scores use integer rounding on a scale of \(10^{12}\), with a half-unit continuity correction for ratios. Ties use higher deficit followed by ascending event names.

All methods share the same pool. Primary budgets are 32 and 256 tests per address, with 8 and 1,024 as additional probes. When fewer candidates exist, each method takes them all. A stable cutoff replaces repeated full sorts while preserving all ties. The early timing pass was stopped for this optimization before any full four-way labels were computed.

### Held outcomes and work

The [orders were locked](A24-B24/d10-modes-seal.sha256) before any exact full-join labels were produced. Candidate generation removed 113,324 of the original 189,793 option occurrences by dominance. The bit index enumerated 528,617,580 three-vertex prefixes and reduced the 72.4 billion eligible quartets to 92,596,795 that needed the next filter. Compatible first choices resolved 67,164,401. No center had immediately disjoint supports. The remaining 25,432,394 went to the exact oracle. Of these, 25,354,464 had at least one vertex with three or more choices. Thus the absence of a positive extends beyond the binary stratum.

A ranking-only benchmark would miss nearly all of the work. On top of candidate generation, the compressed operator used 411,675,428 Gram formation and iteration products and 312,719,492 weighted two-node assignments. The complete sparse exact pass used 673,775,978 individual option visits in its depth-first search. These are different operation units. Spectral arithmetic and exact visits are reported separately.

| Method | Exact option visits at 32 | Exact option visits at 256 |
|---|---:|---:|
| Deficit | 17,653 | 150,963 |
| Density | 47,441 | 319,117 |
| Marginal | 52,487 | 647,479 |
| Spectral | 51,101 | 351,033 |

These budgets amount to 2,560 and 20,480 acquired tests across the panel per method. Spending more option visits can reflect hard compatible instances. AUC is undefined without positives. The tied controls and sign counts are retained for audit only. An informative spectral continuation could target the more useful question of whether an observed incompatibility persists after a relaxation is strengthened, or rank a candidate by the number of its mutually inconsistent triples.

[Address costs](A24-B24/d10-modes-work.tsv) · [All budgets](A24-B24/d10-modes-forecast.tsv) · [Shuffles](A24-B24/d10-modes-comparison.tsv)

## Stronger charges

If at most \(m-d\) events can attain their floors simultaneously, add \(d\) to the sum of those floors. All site coefficients retain their multiplicities. In particular every incompatible triangle permits a two-unit charge, every quartet with four infeasible triples permits two units, and a four-vertex clique of pair conflicts permits three.

For a profitable two-unit quartet, every slack must be below one. Otherwise the remaining triple costs less than one and cannot be infeasible. In ascending slack order the first three slacks must sum to at least one. These necessary inequalities bound the [exact scan](../tests/topology_family/a24_modes_exact.cpp). A profitable two-unit triangle also has every slack below one because its other two vertices form an incompatible pair. We scan three-unit quartets in this same low-slack universe. If any vertex has slack at least one, a violated pairwise-incompatible quartet already contains a violated two-unit triangle. This last reduction refers to violation at the input point and does not make the larger row redundant at different LP points.

The [pricing stage](../tests/topology_family/a24_modes_prices.py) starts from the original 6,007 rows and the active clauses of the corresponding archived fit. It adds up to 768 of the largest remaining violations per round, together with newly violated pair conflicts. Every positive dual weight is checked on the actual signed region. For new paid rows, an independent Python search verifies the necessary empty joins and confirms all four triple premises for a one-unit charge. Integer reconstruction validates the load, objective and strict comparison to 628. A weak-side receipt satisfies all rows in the offered bank and every indexed pair at the resulting point. The quartet bank is tied to the original point. Other triples or quartets might become violated after repricing.

### Which stronger rows matter?

| Verified input violations | Rows | Addresses |
|---|---:|---:|
| Pairwise-incompatible triple, debit two | 11,677 | 70 |
| Quartet with all four triples impossible, debit two | 3,424,300 | 78 |
| Pairwise-incompatible quartet, debit three | 22,057 | 50 |

Of the violated debit-two quartets, 3,271,205 contain a conflicting triangle. Its own debit of two already implies the quartet row because the fourth event slack is nonnegative. Exactly 153,095 quartets (4.47%) on 72 of 80 addresses lack such a triangle. This is a structural screen, without a claim that every remaining row is necessary.

Debit three is exactly a four-vertex clique inequality. At most one event of a clique can attain its floor. A cover by two disjoint conflicting pairs would only give debit two. We tested the violated triangle and four-clique inequalities together before opening the additional debit-two quartets.

The clique pass used 70 models and 37,474 simplex pivots and excluded three addresses. On remaining addresses with new rows, 75 combined models used 41,425 pivots and excluded one further address. Across these latter fits, including weak-side fits, 365 distinct address/row pairs of debit-two quartets received a positive multiplier. Of these, 123 contain an incompatible triangle, 234 have one or more incompatible pairs but no triangle and eight admit every pair. A positive multiplier in one basis does not establish necessity.

[Verified prices](A24-B24/d10-modes-closures.tsv) · [Wave-14 keys](A24-B24/d10-modes-excluded.tsv) · [Clique subset counts](A24-B24/d10-modes-kinds.tsv)

### A two-unit cut from one conflicting pair

On representative 89, box 44, piece 1, path `0.1.2.0.0.0.0`, the archived point survived all one-unit triple tests. It also survived a fresh fit of the 129 proposed clique rows against the retained bank and all pairs. The combined fit used two new debit-two quartets. The [four extra fits](A24-B24/d10-modes-compact.tsv) tested them separately.

* The quartet \((23,4779,5215,5987)\) sufficed by itself with the retained clauses and pair separation. Its strict integer receipt was \(6{,}280{,}054{,}806{,}113/10{,}000{,}000{,}002>628\).
* The quartet \((5209,5972,5987,6005)\) failed by itself and with the clique bank. Its input deficit was 0.467614983. The successful quartet's deficit was 0.467614982. A larger initial violation alone would select the wrong one.

The successful quartet has just one conflicting pair, \((4779,5215)\). Let \(x_i\) denote the **integer** cost above the event floor on a realized topology. Write \(a=4779,b=5215,c=23,d=5987\). The pair and two missing triples give

\[
 x_a+x_b\ge1,\qquad x_a+x_c+x_d\ge1,\qquad x_b+x_c+x_d\ge1.
\]

Summing gives \(2(x_a+x_b+x_c+x_d)\ge3\). Integer rounding yields the new two-unit charge. This is a rank-one Chvátal–Gomory cut. The measured point can satisfy every constituent inequality while violating the rounded one.

More generally, suppose each one-vertex deletion of an \(m\)-event family requires debit \(d\), with \(1\le d<m\). Each event appears in exactly \(m-1\) deletions. Divide their sum by \(m-1\) and round up to obtain \(\lceil md/(m-1)\rceil=d+1\). This also derives the four-clique charge from its four triangle charges. At a point satisfying those child rows, a violated lift requires the sum of child slack excesses to be below \(m-1-d\). That gives a candidate screen for the next study. A graph of almost-tight subsets can nominate larger families. The number of faces and their joint slack can be compared with the improvement that survives a new price.

## Replay

All 51 direct-product controls and the tie-order checks passed. Replaying all 145 main models from archived proposals reproduced the price, exclusion and per-case tables byte for byte. The full forecast acquisition was run once.

The [driver](../tests/topology_family/a24_modes.sh) is an offline research harness. The production library and CLI are unchanged. It uses C++20 and Python with NumPy 2.5.5. The A23 archive and its validated inputs are prerequisites. The default price replay reads recorded proposals and checks them by integer arithmetic. Set `A24_REFIT=1` and supply a Python with SciPy 1.17.1 via `A24_FIT_PYTHON` to generate new proposals. Keep the ranking interpreter in `PYTHON`. Compiler, compression library and numerical build differences can affect exact byte reproduction.

```bash
data=$(realpath ../ogi-phylo-results)
out=$(mktemp -d)
for stage in inputs seal check exact prices report compact; do
    A24_WORKERS=2 tests/topology_family/a24_modes.sh "$stage" "$data" "$out" || exit 1
done
cmp "$out/seal.sha256" publication/A24-B24/d10-modes-seal.sha256
cmp "$out/report.sha256" publication/A24-B24/d10-modes-report.sha256
```

[Archive](../../ogi-phylo-results/larch3-A24-B24.zSsgzIxi/modes/) · [Pre-label seal](A24-B24/d10-modes-seal.sha256) · [Results and proposal pins](A24-B24/d10-modes-report.sha256) · [Supplement pins](A24-B24/d10-modes-compact.sha256)
