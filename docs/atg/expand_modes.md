# Which seed weights help find missing supports?

[Independent replay](expand_modes.py) · [Initial rankings](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/modes/sealed.json) · [Complete curves](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/modes/curves.tsv) · [Native checks](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/modes/checked/native.tsv)

**All 39 missed supports became available after 15 additional contacts** when the ranker removed pairwise effects from recorded triple weights and shared each seed's remaining energy separately across its alternative slots and children. Native repair recovered all 39 at that prefix. With direct incidence and the native ID tie break it took 25 contacts. The first-pass tree already scored 59,412 including UA 1. None of these 39 supports improved that score.

This is a retrospective result on one F,H,B grammar. The 39 misses and the incidence rule were known during method design. The first scoring script saved 20 rankings before its grading step opened the missed supports. We chose the residual rule after comparing them. The subsequent native replay checks implementation and attainability on those same donors. It provides no independent evidence of generalization or a global lower bound.

## Compare the same 47 proposals

The [earlier run](root_qualification.md) measured 415 improving supports across 30 contacts. Each contact permits one missing link from a named parent through a particular slot to a child partition. Pivot 10572 had the largest degree in positive pair interactions. The conditional chart makes it optional and free in its three-contact budget. Each new mark shares a parent and slot or a child with at least one of the 30 seeds. Every ranking uses this same pool. Of the 39 missed quartets, 16 need one new mark, 17 need two and six need three. In total they need 11 distinct new marks. At each budget we count quartets whose entire support is enabled, once each.

Each entry below is the **expected** number covered, breaking equal scores and equal direct degrees uniformly. The uniform control ignores degree too. The last column is the mean prefix length needed to cover a missed support, averaged over all 39 and all ties. Lower is better there. The prefix of 15 was chosen after seeing the results. The [full table](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/modes/summary.tsv) includes ID tie breaks and the other controls.

| Priority | 4 additions | 8 | 15 | 24 | Mean prefix |
|---|---:|---:|---:|---:|---:|
| Uniform | 1.46 | 3.18 | 6.93 | 13.26 | 29.33 |
| Direct incident seeds | 4.34 | 14.63 | 21.32 | 26.29 | 18.23 |
| Incident seeds sharing the child | 4.80 | 16.50 | 20.14 | 23.67 | 19.33 |
| Weighted triple degree | 6 | 15 | 15 | 22 | 21.42 |
| Pair power iteration | 6 | 15 | 15 | 22 | 20.31 |
| Lifted power iteration | 8 | 15 | 15 | 15 | 22.08 |
| Binary triple availability, lifted | 6 | 15 | 15 | 18 | 21.62 |
| Symmetric normalization, leading direction | 6 | 17 | 17 | 22 | 20.94 |
| Residual energy | 6 | 17 | 17 | 23 | 17.54 |
| Residual sixth-power diagonal | 6 | 6 | 12 | 24.33 | 19.49 |
| Direct with weights shared by role | 3.70 | 6.50 | 16.47 | 39 | 14.36 |
| Pair with weights shared by role | 4 | 10 | 22 | 39 | 14.23 |
| Lift with weights shared by role | 4 | 10 | 21 | 21 | 18.97 |
| Residual energy shared by role | 2 | 10 | 39 | 39 | 11.49 |

At four additions the lifted iteration had an early advantage. Its native ID order yielded 12, compared with two for direct. At eight additions, direct yielded 17 and the lift 15. At 16, direct yielded 38 but its expectation was only 21.87. The last 38 candidates all tied in direct degree. At 15 the residual rule with sharing already covers every miss for **every** order inside its ties.

For exact tie averaging, suppose a support's last required tie group starts after $b$ entries and contains $g$ entries, of which $r$ are needed. At budget $k$ its success probability is $\binom{\min(g,\max(0,k-b))}{r}/\binom{g}{r}$. Its expected first complete prefix is $b+r(g+1)/(r+1)$. The replay checks this against the exact sum of tail probabilities. Shared contacts make the supports highly dependent.

## Where the lift adds information

For a paid support $A$ let $g_A=59{,}416-\mathrm{TOTAL}(A)$. For distinct seeds define

$$
T_{ijk}=\sum_{A\supseteq\{i,j,k\}}g_A,\qquad
M_{i,\{j,k\}}=T_{ijk},\qquad
P_{ij}=\sum_{k\ne i,j}T_{ijk}.
$$

Repeated indices have weight zero. Each of the 93 triples contributes once, each of the 300 quartets contributes four triples. Aggregation leaves 510 distinct triples. These are measured contact co-occurrences. Unobserved triples get zero recorded mass and may still be realizable. The observations here are already filtered by the first producer. They carry neither the user's complete site min-marginals nor exact parse multiplicities.

The contraction $h=M\mathbf1$ and the pair projection have matched degrees, $P\mathbf1=2h$. The native lift starts from $h$ and alternates $M^\top$ and $M$ six times. The control does the same with $P^\top$ and $P$. Both use the native integer scaling after each multiplication. The binary control replaces each positive $T$ by one. For symmetric row and column degree normalization the direction $\sqrt{h}$ is already a leading left singular vector on the nonempty rows, with singular value one. It need not be unique. This normalization can simply return a transformed degree score.

**A small counterexample.** Use unit-weight triples $123,145,246,356$ in one menu and $124,135,236,456$ in another. Every pair occurs equally often, a Pasch trade. Both lifted Gram matrices are $2I$ as well, since no pair occurs twice within either menu. Now append $127$ to both. The pair matrices remain identical, but the pair $12$ links mark 7 to 3 in the first lift and to 4 in the second. One lifted iteration gives scores $(5,4)$ versus $(4,5)$ on marks 3 and 4. The example also shows why reducing a lift to its Gram matrix can still lose information.

## Separate pair effects and share the remaining signal

On all $\binom n3$ triples of the $n=30$ seeds, regress $T$ on arbitrary pair effects $\theta_{ij}+\theta_{ik}+\theta_{jk}$. This includes every additive singleton effect and the constant. With $d_i=\sum_j P_{ij}$, use the integer quantities

$$
c=(3n-6)(2n-6),\quad L=c(n-4),\quad
b_i=(3n-6)d_i-\sum_j d_j,\quad u_{ij}=cP_{ij}-b_i-b_j.
$$

Then $u_{ij}/L$ solves the normal equations. The scaled residual $R_{ijk}=L T_{ijk}-u_{ij}-u_{ik}-u_{jk}$ sums to zero over the completions of **each pair**, an exact check in the script. Its signed contraction therefore vanishes. Use the row energy $E_i=\sum_{j<k,\,j,k\ne i}R_{ijk}^2$. Both negative and positive deviations contribute. Concentrating on the strongest directions using the diagonal of $(R R^\top)^6$ after unfolding performed worse. Row energy alone is a statistic of the fitted recording process. The pair projection removes additive effects. Selection bias may remain.

For a new edge $e$ and matching endpoint type $r$ (parent-slot or child), let $f_{ir}$ count all new edges sharing seed $i$'s endpoint of that type. Score $e$ by $\sum_{i,r:\, e\sim_r i}E_i/f_{ir}$. The native implementation uses the common denominator 12 here. Compare with replacing $E_i$ by one or a spectral weight. Sharing helps several controls. It prevents a widely replicated choice from giving its full score to every sibling.

The [47 candidate incidence rows](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/modes/classes.tsv) form only 25 distinct untyped classes. No scoring method that sums neighboring seed weights alone can separate members of the same class. Distinguishing the two roles splits just one class. New marks 1831 and 2192 share seed 2011's child, while 2012 alone shares its slot. Sharing gives 2012 twice either other's weight. It occurs in **16** missed supports, the others in zero. Mark 2012 ranks 15th under shared residual energy, causing the jump from 23 to 39. This one asymmetry explains much of the apparent win. A stronger test should withhold entire donor families and compare against direct sharing and structural reachability at equal total work.

### Avoid materializing the absent triples

Put $s_i=\sum_{j\ne i}u_{ij}$, $q_i=\sum_{j\ne i}u_{ij}^2$ and $Q=\tfrac12\sum_i q_i$. The sum of squared fitted contributions at $i$, over all triples including those unrecorded, is

$$
Q+(n-6)q_i+s_i^2+2\sum_{j\ne i} u_{ij}s_j.
$$

Initialize $E_i$ to this value. For each distinct observed triple, set $x=LT_{ijk}$ and add $x(x-2(u_{ij}+u_{ik}+u_{jk}))$ to each of its three rows. Combining duplicate triples before squaring is essential. The [native code](../../src/larch3_root_modes.cpp) uses a quadratic pair array and bounded integers with a direct-order fallback. The Python check also computes these sums using only the nonzero pairs and the first two moments of $b$. It verifies exact equality against dense enumeration on F,H,B and 56 synthetic arrays of sizes 5 through 18. This checks the arithmetic. Predictive performance requires separate experiments.

## Native cost and verification

The [independent comparison](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/modes/checked/native.tsv) found exact agreement across 54 native F,H,B traces on all 47 ranked IDs, integer scores and direct counts per trace. It also checked 5,691 conditional frontier records against the independent full-vocabulary replay, restricted to each enabled prefix. This comparison included actual marks, root, TOTAL and UA. Some traces are repeats, so the observations are dependent.

| Native ordering | First complete prefix by ID | Ordering work alone | Entire request work |
|---|---:|---:|---:|
| Direct | 25 | 0 | 1,698,470,112 |
| Random, one fixed seed | 45 | 0 | 1,700,141,872 |
| Contraction | 38 | 15,368 | 1,699,810,509 |
| Lifted power iteration | 37 | 302,177 | 1,699,848,022 |
| Residual energy shared by role | 15 | 112,393 | 1,697,988,096 |

The [boundary runs](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/frozen/boundary/points.tsv) and [15-mark replay](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/frozen/residual/native/FHB/residual-15/run/RESULT.json) used these retrospective cutoffs. Direct still pays for catalog selection. The ordering column is its additional mode work, zero by definition. Residual saved 482,016 units or **0.028%** of whole-request work at full coverage. At 15 marks direct cost 511,841 units less and found 38. These comparisons establish neither a sizable speedup nor a better incumbent.

## Reproduce

From the checkout use Python 3.11+ and the sibling results archive. The first two commands need the previous D1 catalog and root history. The last compares against the archived expansion sweeps.

```bash
out=$(mktemp -d)
f=../ogi-phylo-results/atg-expand.Ys1Rjz5f/frozen
python3 -B docs/atg/expand_modes.py seal --out "$out"
python3 -B docs/atg/expand_modes.py grade --out "$out"
python3 -B docs/atg/expand_modes.py native --out "$out" --native \
  "$f/native/FHB" "$f/residual/native/FHB" "$f/boundary/native/FHB"
```

The [initial script](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/modes/expand_modes_initial.py) predates the native residual runs. The current version adds arithmetic checks and compares the full parser frontiers. Its [new seal](../../../ogi-phylo-results/atg-expand.Ys1Rjz5f/modes/checked/sealed.json) matches every initial field except the script digest. The curves and summary tables are byte-identical.
