# E3. Which contact loops have a joint witness?

Three grants can work together in pairs while a cheaper bypass always wins under all three. [This extractor](flow_witness.py) separates those cases by asking whether a **single complete assignment** can be optimal while using all three grants. The resulting triangles define which circulations the local chart can explain.

## Geometry paid for at each prefix

Use the three observed stages of the [common panel](flow_panel.py). Keep each named root partition separate. At one stage and root, the vertices are the panel's named missing grants. The known slot choices under this partition are pooled across physical aliases. This is the folded grammar of the binary triplet experiment. A simplex witnesses a price in that grammar. It does not certify availability under one physical parent or in an arbitrary DAG.

[The small exact scorer](frontier_trials.py#L190) prices both roots and all 256 slot assignments per root once per founder. Each price optimizes internal states and includes the reference edge. At each stage, sort assignments by the **exact** set $S$ of missing grants they use. Let $F(S)$ be the minimum cost in that bucket. Ignore sets of size above three and those requiring a grant outside the measured menu. Verify the panel's baseline, optional singleton prices $C_a$ and optional pair prices $C_{ab}$ against these costs, including bypasses.

* A measured pair contributes an edge if $F(\{a,b\})=C_{ab}$.
* A triple contributes a face if all three pairs were priced and $F(\{a,b,c\})\le\min(C_{ab},C_{ac},C_{bc})$. The right side covers every proper bypass. Ties count.
* Add all boundary edges of qualifying faces. Two grants can be jointly optimal only in the presence of the third. Keep isolated contacts.

These cells test optimal use. [The zigzag experiment](flow_zigzag.md) uses a separate interaction threshold and tests persistence over the prefix. Neither construction gives an unconditional parsimony bound.

## How a candidate probes the complex

Orient edges by sorted contact name. The edge boundary is $[b]-[a]$, and the face boundary is $[bc]-[ac]+[ab]$. Write $B_1,B_2$ for the resulting incidence matrices. Check $B_1B_2=0$. Compute real orthogonal projectors onto the gradient space $\operatorname{im} B_1^T$ and curl space $\operatorname{im} B_2$ by SVD. The harmonic projector is the identity minus these two projectors. For the smooth comparison use

$$
L=B_1^TB_1+B_2B_2^T,\qquad R=(I+L/m)^{-1}
$$

with $m$ the median positive eigenvalue or one if there is none. This comparison fixes $\tau=1$ and uses the complete spectrum.

For candidate $i$, let $u_i(a)$ indicate that its named installed bundle includes $a$. Form

$$
j_i(ab)=u_i(a)(1+C_a-C_{ab})-u_i(b)(1+C_b-C_{ab}).
$$

Rescale each nonzero column to unit Euclidean norm. Its support is contained in the near set of all edges incident to the bundle. A missing or canceling response contributes zero. The additive one keeps a flat conditional price visible. Reversing an edge reverses the response. The two directions have their own measured conditional gains.

For selected standardized view row $x_i$, the actual probe is $j_i\otimes x_i$. For each edge operator $A$, cache $J^TAJ$ once. The exact action response matrix for this view follows without forming a Kronecker matrix,

$$
Q_{ik}=(j_i^TAj_k)(x_i^Tx_k).
$$

The resulting fields follow the common 11-action order. A joint permutation of actions and probes permutes the results. Orientation changes and orthogonal changes of the view basis leave every scalar unchanged.

| Operator and readout | Width | Scalars per action |
|---|---:|---|
| Hodge local | 3 | $Q_{ii}$ for the gradient, curl and harmonic projectors |
| Resolvent local | 2 | $Q_{ii}$ and $\|Rj_i\|^2\|x_i\|^2$ |
| Hodge transfer | 9 | For each projector, sum and sum of squares of the off-diagonal entries in row $i$, then far energy |
| Resolvent transfer | 3 | The same three summaries for $R$ |

Far energy is $\|x_i\|^2$ times the squared norm of $Aj_i$ outside the near set. Transfer compares the current menu's other actions. The local view enters only through magnitude, whereas the transfer readout also distinguishes fingerprint directions. Actions with the same grants have the same edge probes. Physical packaging can distinguish their fingerprints. No branch outcome enters the geometry.

## Controls and observed support

`skeleton(cache)` sets every view to one and retains conditional gains. `skeleton(prepare(records, unweighted=True))` also removes the conditional gain factors. In that case the signal is a potential difference, so its curl and harmonic components vanish, up to rounding. Both controls still encode which cells passed the optimum tests. `prepare(records, flag=True)` fills every triangle of the retained graph, keeping its edges and probe weights unchanged.

Across [380 prefix records](../../../ogi-phylo-results/atg-flow.32u9r9gL/witness/summary.json), the 1,140 panels contained 32,680 priced pairs. Exactly 9,432 had an optimal full-use pair witness. Downward closure yielded 16,435 edges. The **7,074** qualifying faces left 967 independent harmonic dimensions summed over panels. Filling all 10,138 cliques added 3,064 faces without this optimality evidence and reduced the summed harmonic dimension to 109. The change affected 568 of the 625 panels with a nonzero harmonic space.

With unit views, 10,996 of 12,540 action probes were nonzero. Curl energy exceeded $10^{-10}$ in 7,544 cases and harmonic energy did so in 4,086. These are geometry diagnostics only. Building the cache took 3.52 CPU seconds including assignment pricing, and 15 repeated extractions on synthetic 32-channel views took 0.19 CPU seconds.

[Five unit tests](../../../ogi-phylo-results/atg-flow.32u9r9gL/witness/tests.log) check closure under ties, missing measurements, circulation and filling, independent orientation changes, action permutations, the full lifted matrix and isolated contacts. The prefix audit reverses the candidate, root, contact and pair orders and drops all other prices, then compares every cached field. It reads only the prefix and its manifest.

~~~sh
export OPENBLAS_NUM_THREADS=1
python3 -B docs/atg/flow_witness_test.py -v
python3 -B docs/atg/flow_witness_test.py \
  --panel ../ogi-phylo-results/atg-flow.32u9r9gL/panel --out /tmp/witness-audit
~~~
