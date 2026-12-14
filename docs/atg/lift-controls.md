# Four controls for production compatibility

[The fixture script](lift_controls.py) scores fixed topologies by a four-state unit-cost Sankoff pass with a fixed reference unary ancestor (UA). It verifies polynomial identities coefficient by coefficient, so they hold simultaneously at every temperature. Run `python3 -B docs/atg/lift_controls.py` from the repository root.

The first three controls realize an arbitrary binary compatibility table. Assign each pattern its own pair of leaves. It takes value 1 on that pair and 0 everywhere else, including the reference. Each column selects a tree below the UA. Group the selected pairs into cherries and attach every other leaf directly to the root. Keep the multifurcation fixed. With one change the derived pair must form a clade. Two terminal changes always suffice. Thus a selected pattern costs 1, any other costs 2, and the entries of $F$ are 1 and $t$ when every pattern is selected somewhere. In these controls the root choice specifies the entire tree.

## 1. The proposed example survives every temperature

List each column by its satisfied patterns. A has $13,12,23,\varnothing$ and B has $1,2,3,123$. Both $FF^\top$ have diagonal $2+2t^2$ and off-diagonal $(1+t)^2$. Yet the two values of $T_{123}$ are $3t+t^3$ and $1+3t^2$, differing by $(1-t)^3$. The full scores are **4 and 3**. Column degree or a direct intersection already distinguishes this case. Retain these controls before subtracting degree effects.

## 2. Matching degrees and even the lifted singleton spectrum

A has $123,145,246,356$ and B has $124,135,236,456$. Every pattern has two witnesses. Every column satisfies three patterns, and every pair of columns shares one. Both $FF^\top$ and $F^\top F$ coincide across menus.

Set $M=HF^\top$ with either all ordered pairs or just $i<j$, retaining all singleton columns $k$. The script checks that $M^\top M$ also coincides. Thus even the lifted singular values and singleton eigenspaces agree. In contrast $T_{123}$ differs by $(1-t)^3$. With pattern multiplicities $(2,2,2,1,1,1)$ the two whole scores are **12 and 13**. Multiplicities enter the objective here. The Gram comparisons use one row per distinct pattern. Preserve the association between each pair, the singleton and the actual production when extracting a witness.

## 3. Identical third moments with a fourth-order conflict

Index eight patterns by $(j,b)$ for $j=1,\ldots,4$ and $b=0,1$. For a four-bit word $x$, select the four patterns $(j,x_j)$. Use all even-parity words in A and all odd-parity words in B. Any assignment on at most three positions extends equally often to each parity. All moments through order three agree, including repeated indices. The fourth moment for the four zero choices differs by $(1-t)^4$. Giving each zero choice weight 2 and each one choice weight 1 yields **16 and 17**. With $k+1$ bits the same construction defeats any fixed order $k$. A direct scan of the weighted costs on the physical columns still solves these one-choice examples.

## 4. Every individual production looks perfect

A root has two four-leaf children L and R, one additional leaf fixed to 1, and its incoming edge from the UA fixed at 0. A physical alternative here is a single child choice in a typed OR group. Each child independently selects one of two layouts. Option 0 groups the last two leaves into a cherry and attaches the first two separately. Option 1 groups the first two instead. Write $x,y$ for the choices on L and R.

| Pattern | L | R | Extra leaf | Total |
|---|---|---|---:|---|
| P | 0011 | 0011 | 1 | $3+[x\ne y]$ |
| Q | 0011 | 1100 | 1 | $3+[x=y]$ |

Each child costs one internally. For P its minimizing state is its switch value. Q flips that state on R. The extra leaf and UA supply one unit together at either binary root state. Every feasible single production or bypass fixes at most one switch. Both patterns attain their minimum of three conditional on every such event, by choosing the other switch appropriately. All individual excesses are zero, yet the coherent minimum is **7** against an independent **6**.

This loss occurs when computing the min-marginals, before taking any moments. To detect it, retain the two decisions together or intersect the actual sets of optimal derivations. The four tests concern fixed grammar languages. They provide no all-topology lower bound.
