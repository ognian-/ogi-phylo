# Adaptive prices over the optimal face

A new shape inequality can disagree with every price vector seen so far and leave the best certifiable score unchanged. This experiment separates two questions. Can a weighted combination survive an unseen choice of prices? Can it force a stronger global proof?

## What was held fixed

Start with the three largest outstanding gaps and the strongest replayed lower endpoints in [the reference ledger](diverge_intervals.tsv). [The frozen packing comparison](response_records.md) supplies the initial 3,224 shape rows. Rebuild the same historical banks, including prior integer cuts, and check their exact primal and dual certificates. The d1 bank uses `control`, d3 and d4 use `cuts`. All work here uses original site identities and the same score with a fixed reference and freely assigned internal states. Grammar optima and observed internal labels never enter a global proof.

Let the old pricing LP have value $D$ above its constant base. Its optimal face is

$$
X = \{x\ge0 : Ax\ge b,\quad c^T x\le D\}.
$$

Site prices carry unit objective cost. Auxiliary occurrence prices have zero objective cost but still obey the historical inequalities. For a finite set of new rows $q$ with site coefficients $a_q$ and right sides $h_q$, the robust margin is

$$
g_q(x)=\frac{h_q-a_q^Tx}{\max_i a_{qi}},\qquad
\rho=\min_{x\in X}\max_q g_q(x)
    =\max_{w\in\Delta}\min_{x\in X}\sum_q w_q g_q(x).
$$

The last equality follows from LP duality. One free scalar bounds all the gaps from above. Its dual constraint makes the normalized multipliers sum to one. The normalization compares rows at equal maximum consumption of a site. Every proof uses the original coefficients. Allowing a *negative* scalar matters when some old optimum satisfies all new rows with room to spare.

Positive $\rho$ excludes **every** old optimum, so the expanded finite LP must increase. A common satisfying price vector certifies the opposite. Neither outcome alone changes the integer endpoint. Publication requires an exact packing and native replay, and a record must strictly exceed the historical endpoint.

## Adaptive search and exact checks

At each stage [the face LP](adapt_face_lp.py) returns the most favorable old price vector for the accumulated inequalities and the opposing mixture. [The driver](adapt_face.py) reprices at that vector for five further rounds. Each round proposes up to 256, 192, 96 and 48 panels of sizes four through seven, respectively. The old residual capacities stay fixed as hints. The panel order changes deterministically with the round. We retain all unique rows. Nothing enforces agreement between solutions of successive LPs.

| Case | Old rows | Initial → final shapes | Numerical full-face margin, stages 0 through 5 | Exact LP before and after | Native LB |
|---|---:|---:|---|---:|---:|
| d1 | 11,810 | 1,130 → 6,673 | −12, −12, −9.396, −7.289, −4, −3 | 10,999 | 10,999 |
| d3 | 6,037 | 968 → 2,747 | −2, 0, 0, 0, 0, 0 | 6,846,785,237 / 863,361 | 7,931 |
| d4 | 4,265 | 1,126 → 6,099 | −66.552, −34, 0, 0, 0, 0 | 1,556,401 / 141 | 11,039 |

Every final expanded LP has a rational feasible price vector at the old exact value. This also establishes equality for every prefix by inclusion. [The checker](adapt_face_check.py) first tries a rational grid. When necessary it solves the near-binding equalities and objective with exact elimination, rounds free coordinates and checks every inequality again. The old packing supplies the matching lower side and replays natively. A ceiling here constrains only the specified finite packing LP. Additional integer cuts, other shape panels and alternative banks can improve on it.

## Do learned mixtures generalize?

For each of 18 nested stages, fit the same game on the initial prices and **previous** adversarial responses. Hold out both the next adverse response and four alternate LP solutions obtained by permuting solver order. The latter are feasible rational vectors within $10^{-7}$ of the old objective, with exact equality on d1 and d4. [The comparison](adapt_face_mix.py) gives each ranking the same number of rows as that stage's fitted mixture, from one to five. Ranking controls average their selected rows with equal weights. A win requires a normalized gap above $10^{-8}$ on every point of the indicated group.

| Selection | Training | Four held prices | Next adverse response |
|---|---:|---:|---:|
| Largest initial gap | 3/18 | 0/18 | 0/18 |
| Largest latest gap | 4/18 | 3/18 | 0/18 |
| Largest average gap | 13/18 | 5/18 | 0/18 |
| Largest minimum gap | 18/18 | 5/18 | 0/18 |
| Fitted mixture | 18/18 | 6/18 | 0/18 |

The six held wins came from d3 (four) and d4 (two). The comparison measures sensitivity to price selection on three banks. Nested stages share observations and candidate rows. A one-win difference cannot establish a predictive advantage. The exact witnesses above explain why even the held successes fail to force a new bound.

This points to two changes in search. First, choose alternate optima that reward broad coverage by maximizing $\sum_i\min(1,x_i)$, before proposing shapes. The adversarial point can concentrate prices on a few sites and invite repeated proposals elsewhere. Second, actively seek overlapping conflict rows for integer cuts. A point satisfying the individual rows can violate a rounded sum. The [alternate pricing experiment](adapt_separate.md) and [conflict experiment](adapt_pack.md) change the candidate family in these ways. Gains in those experiments belong to those expanded banks.

## A positive example with exact margin

[Separate repricing](adapt_separate.md) pools seven nomination methods before repeated clipped-price maximization. [Exact dual reconstruction](adapt_face_union.py) closes all 11 finite LP intervals for these runs. The [saved rational prices](../../../ogi-phylo-results/atg-adapt.WyorJsxv/face/sibling/) remove the tiny upward repairs that could otherwise give a misleading extra integer at d1.

| Case | Initial union | After first extra pass | After second extra pass | Last pass |
|---|---:|---:|---:|---:|
| d1 | 10,999 | 10,999 | 11,000 | 2 |
| d3 | 6,846,785,237 / 863,361 | unchanged | 12,169,674,319 / 1,534,560 | 2 |
| d4 | 1,556,401 / 141 | unchanged | unchanged | 4, unchanged |

The d1 proof in this pricing experiment uses three new shapes at unit mass. Their site sets are disjoint, and all three panels contain named rank 228. The [omit-one witnesses](../../../ogi-phylo-results/atg-adapt.WyorJsxv/separate/ablate/) show that adding any proper subset of these three to the historical bank permits a common old optimum. With all three, **the exact full-face minimax margin is $1/3$**.

To see the lower side, add the three new inequalities to the old rows used in the 11,000 packing. At any old optimum, all the old inequalities hold, and total resource use of this packing is within capacity. The sum of the three new violations must therefore be at least $11000-10999=1$. All three row normalizers are one, so uniform weights guarantee at least $1/3$. For the reverse inequality, [one rational point](../../../ogi-phylo-results/atg-adapt.WyorJsxv/face/bundle.json) satisfies every old row at the old objective and all three new rows with their right sides reduced by $1/3$. [The calculation](adapt_face_bundle.py) checks both sides exactly.

This retrospective example shows how common pricing can detect genuinely complementary rows. A prospective test would propose disjoint site bundles sharing one named rank and compare their full-face margins against bundles matched on panel size, individual gap and site degree. The common rank is a discovery hypothesis. The proof itself only needs the original budgets and the verified shape costs.

## Reproduction

The [archived evidence](../../../ogi-phylo-results/atg-adapt.WyorJsxv/face/) includes each `shapes.json`, `steps.json`, `points.json`, exact `dual.json`, `proof.txt`, `source.pb`, replay logs and [the 90 comparison rows](../../../ogi-phylo-results/atg-adapt.WyorJsxv/face/mix/mixtures.tsv). From the repository root with the ATG Python environment and sibling archives available, run

```sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
P=../ogi-phylo-results/atg-adapt.WyorJsxv
D=$(mktemp -d)
python -B docs/atg/adapt_face.py "$D" "$P/separate/runner" d1 d3 d4
python -B docs/atg/adapt_face_check.py "$D" d1 d3 d4
python -B docs/atg/adapt_face_mix.py "$D" "$P/separate/points" "$D/mix"
python -B docs/atg/adapt_face_audit.py "$P/face" "$D/audit"
python -B docs/atg/adapt_face_union.py "$P/separate" "$D/sibling" d1 d3 d4
python -B docs/atg/adapt_face_bundle.py "$P/separate" "$D/bundle"
python -B -m unittest discover -s docs/atg -p 'adapt_face*test.py'
```

The check and audit commands default to the archived native v5 verifier with shape support. Use `--binary` to substitute another compatible build. The [independent audit](../../../ogi-phylo-results/atg-adapt.WyorJsxv/face/audit/) checked the saved dual inequalities directly, replayed all three proofs and reproduced all 15,519 shape excesses by independent Sankoff enumeration. Solver tie choices may change numerical response histories across environments.
