# Do conditional response matrices predict donor combinations?

[Independent checker](rank_oracle.py) · [Manifest](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/oracle/plan.json) · [Pinned inputs](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/oracle/sources.tsv) · [Results](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/oracle/summary.tsv)

**The measured prices and spectra matched exhaustive enumeration.** The third predicted increment can still fail, and the strongest gains can sit outside the measured panel. The main opportunity in this sample was to find better contacts before building the matrix.

## What was measured

We selected 52 previously generated pools for a diagnostic covering several matrix sizes and signs. They include 32 [random and noisy pools](expand_generated.md), eight each with five or seven deliberately profitable alternatives and four [pure triple controls](route_oracle.md). Selection used earlier prices to find diverse ranks. Results measure correctness and failure modes on these pools. They do not measure transfer to unseen data.

For each pool and hub policy we ran the shared controller through its first decision with one or two donors. We followed the candidate index in that decision to the exact owner TREE, verified the committed DAG and witness file digests, and collected each remaining distinct donor under the controller's duplicate rule. We checked incoming edge labels, the fixed reference and the terminal observations, then expanded the physical alternatives of the committed DAG. Three snapshots contained five or eight distinct named trees even though each run began with at most three inputs.

For every resulting pool we enumerated all trees from the union of partitions on identical named covers. A contact allows a child partition absent from the observed alternatives for that parent slot. We scored each tree with independent unit-cost Sankoff recursion, including the reference edge, and grouped the minima by exact contact set. This gave 30,581 named trees across the 52 pools. A second native process read the reconstructed basis directly. Its measured chart, work and matrix agreed with the shared probe for all 104 decisions.

The checker also counted distinct rooted subtrees before pruning at contact allowances zero, two, four and unrestricted. All structural product, width and root bit counts matched. The reduced native chart retained 1,763 root replies in one pass over the 52 pools. The raw degree-two enumeration had 6,865 derivations. At least 1,139 replies were necessary because within each root partition every support strictly cheaper than all its proper subsets needs a surviving representative, including the empty support. We checked the resulting lower and upper limits for widths and score thresholds separately per pool. This checks bounds on retained counts without reproducing the native pruning order.

## Exact prices and spectra

Write $C(U)$ for the minimum TOTAL over supports contained in $U$, and $B=C(\varnothing)$. The hub $h$ is optional. For every other contact $i$ define $g_i=C(h)-C(h,i)$. The votes policy maximizes the number of positive $g_i$, then their sum, then favors the lowest contact ID. The interaction policy first maximizes

$$\sum_i \max(0,g_i-(B-C(i))).$$

Keep up to eight positive voters by decreasing gain and ascending ID. Recompute the signed symmetric matrix

$$R_{ii}=g_i, \qquad R_{ij}=C(h,i,j)-C(h,i)-C(h,j)+C(h).$$

A positive off-diagonal entry measures overlapping savings. A negative entry measures additional joint savings. For each policy 43 pools yielded at least two voters, three yielded one and six yielded none. The six include all four pure triple controls. Among voting panels only prior-063 was truncated. The interaction panels all fit.

| Hub policy | Positive / negative / zero off-diagonal pairs | Indefinite matrices | Nonempty singular matrices | Work, millions |
|---|---:|---:|---:|---:|
| Votes | 252 / 50 / 267 | 30 | 10 | 14.81 |
| Interaction | 247 / 34 / 201 | 30 | 10 | 15.23 |

Numerical ranks spanned one through eight among nonempty matrices and agreed with exact rational elimination and the native modular result throughout. NumPy's symmetric eigensolver reproduced the inertia, participation ratio, stable rank and largest squared-eigenvalue fraction to the native integer precision. The matrix need not be positive semidefinite even if every entry is nonnegative. In [prior-000](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/oracle/prior-000/votes.json), the principal submatrix on contacts 1, 9 and 0 is

$$\begin{pmatrix}2&2&1\\2&2&0\\1&0&1\end{pmatrix}.$$

Its determinant is $-2$. The full matrix has one negative eigenvalue, approximately $-1.1572$.

## Choosing a third voter

For up to three voters $S$, the native greedy method adds the largest remaining positive increment of

$$Q(S)=\sum_{i\in S}g_i-\sum_{i<j\in S}R_{ij}.$$

We checked its choices, including ties by contact ID, against the independently reconstructed matrix. The true saving $G(S)=C(h)-C(\{h\}\cup S)$ agrees with $Q(S)$ through size two by construction. We then repriced every subset through size three by exhaustive lookup. The comparison below uses the **true** savings from each proposed set. Regret is the extra TOTAL relative to the best such set on the same panel and hub. Hits count zero regret among 46 nonempty pools per policy.

| Selection within the panel | Votes hits | Votes regret | Interaction hits | Interaction regret |
|---|---:|---:|---:|---:|
| Native greedy | 37 | 28 | 40 | 13 |
| Singleton gains only | 27 | 103 | 32 | 41 |
| One leading signed mode | 27 | 44 | 30 | 36 |
| Two leading signed modes | 36 | 32 | 38 | 21 |
| Positive eigenspace | 40 | 23 | 44 | 4 |
| Full quadratic | 40 | 23 | 44 | 4 |

For the five offline controls we maximized the surrogate over at most 93 subsets, breaking ties within $10^{-8}$ by fewer contacts and then their sorted IDs. All kept the measured $g_i$ exactly. The spectral controls estimated only the off-diagonal terms from the indicated eigenmodes of $R$, ordering signed modes by absolute eigenvalue and keeping boundary ties together. Keeping all positive modes tied the full matrix on every realized score. This result gives no general equivalence or speedup. Truncating to one or two modes lost useful interactions.

The selected greedy forecast missed three times under votes and once under interaction. In [asym-000](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/oracle/asym-000/votes.json) the predicted increments were 8, 45 and 8. The third voter added zero. The other three misses underestimated savings by 4, 2 and 5.

### A free correction for unselected triples

For any triple replace its forecast by

$$Q^+(S)=\max\left(Q(S),\max_{T\subset S,\ |T|=2}Q(T)\right).$$

Every optional contact may be ignored. Each pair forecast is exact, so its saving is a lower bound on $G(S)$. Taking the maximum cannot increase the absolute error. All needed terms are already priced. This does not change a greedy third pick with a positive increment when its first two voters already form the best pair in the triple. In these runs none of the four selected forecast errors changed. The correction matters when scoring all the unselected subsets.

| Hub policy | Voter triples | Too low / too high | Errors after correction | Sum of absolute errors before → after |
|---|---:|---:|---:|---:|
| Votes | 820 | 443 / 7 | 55 | 635 → 220 |
| Interaction | 631 | 388 / 20 | 39 | 508 → 138 |

These counts include different subsets of the same pools. They should not be treated as independent trials. Maximizing $Q^+$ over all sizes through three with smaller-set tie preference yields the same winner as maximizing $Q$, since every newly assigned score is already attained by a pair.

### Where to spend more search work

Changing to interaction changed the hub in 17 pools. The true optional score for the greedy choice improved in 15, tied in one and worsened by 19 in one. The net 86 changes saved came entirely from the two planted seed groups. For the 46 nonempty pools, the extra cost over unrestricted use of up to four contacts separates into three nested restrictions.

| Hub policy | Require the menu to include the hub | Restrict remaining slots to positive voters in the panel | Choose greedily within the panel |
|---|---:|---:|---:|
| Votes | 90 | 220 | 28 |
| Interaction | 1 | 238 | 13 |

In the first column the optional hub consumes one of four slots, even if the optimizer omits it from the winning tree. The second column restricts the other three slots, and the final column measures the remaining choice error. Only one pool exceeded the panel width. Zero conditional gain is therefore a more promising reason to revisit a contact than its position just below the cutoff. The four designed triple controls make this explicit. None has a useful pair, yet [control-000](../../../ogi-phylo-results/atg-rank.Q7xS7tXe/oracle/control-000/votes.json) drops from 545 to 533 in the unrestricted grammar.

A useful next experiment would compare the current positive-voter panel with one reserving two seats for individually flat partners, selected from distinct parent slots. Give both the same total pricing allowance and score the resulting trees exactly. When all pairs are flat, include an independent triple probe. No matrix from this experiment certifies a global lower bound.

## Reproduction

The archived primary binary was run with 12 million routing units and 3 million rank units per first decision. All probes completed. The largest cost was 1,184,141 units. We used one shared round, one slice job, no proof candidates and 5,000 proof units to exercise the first decision before a tiny proof could close the run. The controller used `--route abstain`. Reported counterfactual prices come from exhaustive enumeration, independent of later searches. The direct diagnostics emitted no witnesses.

With the sibling results checkout, Python and NumPy available, run from the project root. The archived run used NumPy 2.5.5. The first command checks the archived evidence offline. The last two create and check a new run.

```sh
Q=../ogi-phylo-results/atg-rank.Q7xS7tXe
export OPENBLAS_NUM_THREADS=1
taskset -c 10,12 python3 -B docs/atg/rank_oracle.py "$Q/oracle" --check
out=$(mktemp -d)
taskset -c 10,12 python3 -B docs/atg/rank_oracle.py "$out" --binary "$Q/primary/install/bin/larch3"
taskset -c 10,12 python3 -B docs/atg/rank_oracle.py "$out" --check
```
