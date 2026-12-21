# d10 · How many clades must a price test consider together?

**Exploratory result at score 628.** In [A13 broad](A13-d10.md) box 42,
five pair clauses leave a fraction of 3.39436 × 10⁻⁵. Another 23 clauses,
each involving three clades, reduce this to **7.52107 × 10⁻¹²**. No reweighting
of the tested relaxation can give a strict price on any proper subset of
those triples. All 23 retained historical outcomes scoring 629 still
display all eight candidate clades.

The score interval remains **628–629**. This offline experiment checks
additional conditional exclusions against the published A13 premises.
It supplies neither a tree scoring 628 nor a native continuation.

## What we transferred

The local Strassen study of joint avoidance (`composition/campaign29_audit.md`,
“Channels and budgets”, snapshot `4e79e3d`) asks when every proper subset
passes while the whole set fails. The complement example in the local
`poly_complex/hdag-higher-arity-joint-nerve.md` gives the same question for
shared witnesses. Here the common object is a named binary refinement of
one box. We test whether avoiding a set of clades simultaneously contradicts
the 628 ceiling.

Every surviving descendant already satisfies its original A13 disjunction
because the partition used the first present clade. Reapplying that
disjunction under the original box assumptions has no effect. Instead,
we collect **715 distinct constraint identifiers** used by the winning
packings in A13 broad `best.tsv` and `absence-best.tsv`. They refer to
selected inequalities, projected pairs and grid triangles. For each new
box and proposed absence set we reconstruct validity, floors, coefficients
and right-hand sides. We drop unusable rows. Neither a donor's price nor
a conclusion about a different box carries over.

We take the [seven planned inputs](A13-d10.md#where-to-continue) and
box 42 as a historical control. The questions follow A13's eight priorities,
skipping clades without both possible answers. In each box we test the
unmodified case, then singles, pairs and triples. We skip supersets of
an established clause, except to complete the comparison with the first
two priorities. A strict price on joint absence gives a necessary positive
disjunction. We retain all such clauses, partition by disjoint decisions
and [count legal refinements](../tests/topology_family/pair_residual.py).

## Results

The entries below are **fractions of each row's original count**. The first
comparison stops on the first successful prefix of length one or two.
The next three columns retain all successful clauses through the indicated
width. The [counts and chart estimates](strassen/d10-counts.tsv) include
the full integers for the initial and final families.

| A13 box | First prefix | Singles | Through pairs | Through triples |
|---|---:|---:|---:|---:|
| 65 | 1.0700e−5 | 1 | 1.3981e−16 | 1.3981e−16 |
| 202 | 1.0619e−5 | 1.5420e−21 | 1.5420e−21 | 1.5420e−21 |
| 150 | 1.0619e−5 | 1.7338e−26 | 1.7338e−26 | 1.7338e−26 |
| 146 | 1.0619e−5 | 1.7338e−26 | 1.7338e−26 | 1.7338e−26 |
| 12 | 2.1219e−5 | 0.001876 | 4.0111e−8 | 4.0111e−8 |
| 30 | 1.0056e−7 | 1.2004e−17 | 1.2004e−17 | 1.2004e−17 |
| 35 | 1.0700e−5 | 1.0599e−5 | 1.1514e−10 | 1.1514e−10 |
| 42 | 1 | 1 | 3.3944e−5 | 7.5211e−12 |
| Eight selected | 1.0646e−5 | 0.315057 | 1.2104e−10 | 1.2104e−10 |
| Whole panel | 0.0606593 | 0.356598 | 0.0606493 | 0.0606493 |

These eight inputs contain 93.9351% of broad. They become 30 disjoint
pieces and their largest chart estimate falls from 2.869 × 10⁷⁴ to
4.781 × 10⁷³ cells. Including the 126 untouched boxes leaves 156 pieces
with a largest estimate of 2.152 × 10⁷⁴. The untouched boxes dominate
the final count. Triples matter enormously in 42 and have little effect
on the panel total. This is a retrospective comparison of proof strength.
The policies do different amounts of work.

### A specific three-clade test

Take the first three eligible questions on 42. A feasible point gives
an upper bound on the strongest possible packing in that context. A
checked packing gives a lower bound on tree score there.

| Clades assumed absent | Evidence | Value |
|---|---|---:|
| None | Feasible LP point | 627.00010225 |
| `654/8` | Feasible LP point | 627.49940344 |
| `628/4` | Feasible LP point | 627.17392833 |
| `376/2` | Feasible LP point | 627.31397779 |
| `654/8,628/4` | Feasible LP point | 627.77658184 |
| `654/8,376/2` | Feasible LP point | 627.85299766 |
| `628/4,376/2` | Feasible LP point | 627.52443174 |
| `654/8,628/4,376/2` | Packed score floor | **628.21927868** |

Thus a 628 tree in box 42 must display at least one of these three clades.
The arity result concerns the specified pricing relaxation. A feasible
point need not correspond to a tree. Other valid inequalities could
still force a smaller disjunction.

### Historical control

The [historical check](strassen/d10-labels.tsv) rehashes and rescores
the archived A4 trees marked 629 against the same observations. In box 42
it finds nine starts and 23 outcomes, with 21 distinct displayed-clade
sets among the outcomes. Every label displays all eight priorities.
The corresponding presence pattern occupies only **4.29244 × 10⁻³¹** of
the incoming box's named binary resolutions. The historical labels include
displayed clades on polytomies. This is a founder-selection signal, with
no proof that all eight clades must occur at 628.

## Verification

The [checker](../tests/topology_family/strassen_transfer.py) verifies the
published A7 and A13 input digests, the R21 observations and certificate,
and [140 receipts](strassen/d10-transfer.tsv). After grouping equivalent
columns, let each site's additional excess be $x_s$, its multiplicity
be $m_s$, and the shifted constraints be $Ax \ge b$. With baseline $B$,
the checker uses the following integer tests with scale $D=10^8$.

* **76 dual witnesses** have nonnegative row weights $y$ with
  $A^T y \le Dm$ and $DB + b^T y > 628D$. The independent A13 checker
  reconstructs the packing and verifies every site budget.
* **One direct price** exceeds 628 by the original R21 arithmetic.
* **63 primal witnesses** give nonnegative integer vectors $z$ with
  $Az \ge Db$ and $DB + m^T z \le 628D$. The direct price also stays
  at or below 628. Weak duality rules out any strict packing using this
  bank under the tested conditions.

Five strict prices on the forced pair comparisons were redundant, leaving
25 singleton, 24 pair and 23 triple clauses. The checker recomputes all
counts. From the repository root, the default path uses only Python's
standard library and the existing verification scripts.

```sh
data=../ogi-phylo-results
args=("$data/larch3-r21.e5SIe8JE" "$data/larch3-A7-B7.0SleUZVm/run"
      "$data/larch3-A13-B13.Qmik1IPg/run" --a4 "$data/larch3-A4-B4.VoyOAP9S/run")
python3 -B tests/topology_family/strassen_transfer.py "${args[@]}"
```

Omit `--a4` and its path to skip historical labels. To repeat the optional
search, append `--search NEW_DIR` with SciPy available (tested with
1.17.1 and HiGHS). The floating point solve proposes weights. The code clips
dual weights to capacity or rounds primal coordinates up, and accepts only
an exact integer check. A different LP implementation can choose different
witnesses. Verify a fresh directory with `--receipts NEW_DIR`.

For A14, compare accumulating independent singleton and pair clauses with
first-prefix stopping under metered native replay. For A15, price triples
on the residual menu where every proper subset has a primal witness.
Track the cost of constructing that menu separately and test the priority
order on untouched boxes before tuning it.
