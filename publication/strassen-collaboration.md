# Proposed joint problems for Strassen and Larch3

21 December 2026 · [Larch3 experimental plan](strassen-A14-A15.md) · [Local Strassen campaign index](../../strassen/composition/campaign30.md)

The common question is how much information a computation must retain before it knows the continuation. We have three concrete problems, in priority order. A proof, a smaller algorithm with a checkable certificate, or a counterexample to the proposed shortcut would each be useful.

## 1. Can we prove a small continuation table without constructing the large chart?

A branch exposes a cost $c$ and one nonempty base set $X_s$ per site. An exterior exposes $(d,Y)$. The complete cost is $c+d+\sum_s[X_s\cap Y_s=\varnothing]$. At a known optimum $b$ keep a row for each branch that ties somewhere. Two rows can share a deterministic acceptance state exactly when their sets of tying **legal** exteriors agree. A differing column witnesses the distinction. All choices of site sets on one side must come from the same tree.

**What Larch3 can offer.** [Two nested interfaces](strassen/d10-interfaces.tsv) have these excess tables after deleting dead profiles. Entries give complete cost minus $b$. Each row and column occurs in an optimal tree.

```text
5 tips        70 tips
0 0           0 1 0 0
0 0           0 1 0 0
1 0           0 1 0 0
              0 1 0 0
              1 0 0 0
```

Count a zero cell by multiplying its inside and outside counts once. Sum zero cells in **either** table to obtain 2,756,148,702,220,415,328,583,680,000. Each cut needs one bit to distinguish live rows. The cuts are nested, so their two totals cannot be multiplied. An all-zero matrix after deleting dead profiles licenses unrestricted exchange. This splits a [real optimum language](strassen-exchange.md) into a product of 36 nontrivial factors, largest 58,230. The [state table](strassen/d10-states.tsv) and [rules](strassen/d10-rules.tsv) give a deterministic grammar using just named leaf masks. A bottom-up product and sum reconstructs its size without sequence data.

**What to investigate.** A [local sibling test](strassen-exchange.md#a-shortcut-that-avoids-the-exterior-chart) already eliminates the need for the full exterior table once the inside states exist. Can we certify exchangeability before enumerating those inside states? Develop bounds or a separation oracle for the number of distinct zero sets using local factors, shared site patterns, laminar required clades and forbidden unions. Give sufficient conditions for composing these checks through nested cuts. Include a lower-bound example where proving equality requires many probes. The useful output would be a checkable cover of all continuations or a concrete distinguishing pair. A sample agreement is insufficient.

Larch3 will test these on [d2's 12-tip reversals](strassen-d2.md), [d6's weighted placements](strassen-d6.md) and the two tables above. The main obstacle is constructing the exterior relation within the available memory. This develops [Campaign XXIX's observer question](../../strassen/composition/campaign29_piecewise.md) and the placement distinction in `poly_complex/operation-fold-geometry.md` section 2.

## 2. When is a compressed witness relation enough for exact counting?

At a physical parent, all slots need a **single** witness. The three allowed-parent sets $ab,bc,ac$ intersect pairwise but have empty triple intersection. Summing compatible routes instead of distinct endpoints introduces a second error. [Larch3 controls](../docs/topology-count/strassen-moments.md) separate both effects.

* Parent $i$ requires a star in child slot $i$ and accepts either shape elsewhere. With a common incoming address two prefix labels suffice. Add a sibling probe identifying $i$. For a nonempty set $S$ of star positions the answer is now $[i\in S]$. At eight slots there are 255 distinct rows of rank eight. This gives a family of lower bounds for deterministic messages with no reread, even in a small linear space.
* Route multiplicities $(3,3)$ and $(4,1,1)$ agree on the first two power sums, yet display two and three trees respectively. If the third falling factorial sum vanishes, multiplicity is at most two and the distinct count is exactly $M_1-(M_2-M_1)/2$.
* For unambiguous proposed grammar $H$ with a constructive lift into $G$, the synchronized product $K(G,H)=\sum_T m_G(T)m_H(T)$ equals $M_1(G)$ exactly when $H$ covers the original display. An extra disjoint tree violates the lift while passing the scalar equality.

**What to investigate.** Characterize inexpensive exact minimization of unions of products of allowed suffixes and incoming addresses. Can a short disjoint cover or a local ambiguity bound replace global tuple enumeration? Include a witness of strict noncontainment when a fold fails. Compare cost models for a single question before a deadline and the sum of all branches required to count, sharing paid computations once. Larch3 can return real widths, support counts and adversarial examples after edge insertions. This extends [Campaign XXX's attachment model](../../strassen/composition/campaign30_joins.md) and the [fibre Gram calculation](../../strassen/poly_complex_atg.md) section 4.

## 3. Which temporal distinctions change an optimal action?

[Campaign XXXI](../../strassen/composition/campaign31_persistence.md) compares common-witness complexes and their flag completions over time. In [ten Larch3 histories](strassen-windows.md), missing triangles increase from 2,238 to 4,265 while independent kernel dimension falls from 30 to 12. All 12 survive from the first window. In the separate seven-winner test, the [69 matched exceptions](strassen/d10-collisions.tsv) span 25 support classes. Every pair is feasible at the optimum. The joint outcomes are a tie, an extra point, or impossibility. The exception and its control share all three historical incidence columns.

**What to investigate.** Add a witness identity or response label to the window maps. Test whether local representatives can distinguish future resolution by production recombination, a price change, or a persistent obstruction. Require invariance to duplicated routes and relabelling. Include a negative control where identical ranks and all pairwise observations hide disjoint optimal actions.

A finite target from [Campaign XVII](../../strassen/composition/campaign17.md) is the smallest collection of histories with the same observations and empty intersection of all best first actions under a common work budget. Find a low-cost adaptive observation separating it, or a lower bound on worst regret if no such question is available. The [ternary price witness](strassen-d10.md#a-specific-three-clade-test) is an analogous failure of pair tests in one fixed relaxation. Larch3 can evaluate action predictions on held-out founders and return the smallest new counterexamples.

## Exchange format

Keep example IDs, tip masks or abstract labels, legal input sets, observation order, budget, witness and exact expected answer. State explicitly whether the claim concerns equality of scores, equality of optimal continuations, existence of a physical witness, or multiplicity. Start with the small tables and generated controls. The large archives are needed only to rebuild the Larch3 experiments. This is a draft brief for discussion.
