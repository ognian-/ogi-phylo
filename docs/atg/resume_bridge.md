# Shared-topology prices across two, three and four sites

The prior verified floors were 11,007 on d1, 4,208 on d7 and 2,213 on d8.
These all-topology receipts reach **11,014 on d1** and **4,217 on d7**.
Merging a subset of the d1 four-site pass with complementary rounded
constraints gave a further verified **11,015** in `points/merged/d1`.
At fixed tree scores 11,870 and 4,247 this leaves 855 and 30 points open.
On d8, adding every possible weighted projection onto at most seven
sampled tips still leaves the frozen expanded bank capped at 2,213.
A short integer witness explains why.

## What reached the verifier

The archive is `atg-resume.GAZBbePV/bridge` under the results repository.
Each line starts from the same case-specific bank. The counts refer to
the new submitted rows only. A violation or equality is with respect to the
single old full-bank integer assignment. A paid row may have slack at that
assignment because a different assignment becomes active during refitting.

| Case and receipt directory | Pairs | Triples | Four sites | Violating | Tight | Verified floor |
|---|---:|---:|---:|---:|---:|---:|
| d1 `d1first` | 25 | 1 | 0 | 15 | 9 | 11,008 |
| d1 `rational/d1plus` | 252 | 170 | 0 | 355 | 18 | 11,012 |
| d1 `rational/d1star` | 244 | 153 | 22 | 342 | 23 | **11,014** |
| d7 `d7` | 132 | 115 | 0 | 188 | 21 | 4,212 |
| d7 `d7star` | 203 | 193 | 49 | 356 | 22 | **4,217** |

The initial banks came from `atg-shift.vh99z6DD`, d1
`points/refresh/round-2` and d7/d8 `records/dN/expanded`.
The d1 input receipt at 11,006 is weaker than the historical 11,007.
The old bank assignments have values 11,007, 4,206 and 2,208, respectively.
These assignments only bound this representation. The old d7 and d8
certificates already exceed the corresponding assignment values.

The native zero-round `joint --widen-counter` replay imported each proposal
pool. It published both d7 proofs directly. In particular the d7star charge
is exactly 421600036724/100000000 with zero modular credit. Rounding the
strict excess above 4,216 is justified by integer parsimony. The second
and third d1 banks reached the configured pivot limits (16,384 and 4,096).
Their native runs exported validated banks but retained the old receipt.
`construct_records_pack.pack` refitted those banks with an exact rational
basis. On d1star the base charge was 1063727795545/96585756 and the
additional modular charge 436217/96585756. Each reported result requires
both native verification on the original source and independent Python
proof auditing. None of the discovery floats below carry proof credit.

## Why these prices work

For nonnegative local weights, a valid cost is the minimum weighted sum
of per-site excesses over *one* tree on the chosen terminals. Convexifying
the profile vectors and adding the nonnegative orthant preserves this
minimum. A separating normal can involve more sites than any conflicting
pair. This uses the shared-index idea without assuming any transferred
spectral prediction. Stored internal labels never enter the proof.

1. For a pair of sites, represent each occupied state pair by an edge in
   the bipartite graph of states. Include the fixed-reference pair. A
   table over 16-bit masks selects a subset with at most eight occupied
   cells and greatest cycle rank. With E edges, V incident vertices and C
   connected components the exact joint excess is E − V + C. Within each
   component the occupied profiles connect by unit Hamming moves, and C − 1
   bridges cost two each. For the reverse inequality subdivide changes to
   unit moves. The visited profiles form a connected incidence graph, so
   at least C − 1 extra profiles must join the components. Subtract V − 2
   compulsory changes. Empty states do not count.
2. For each triple select the reference state and one alternate per site.
   Exclude other states from the candidate panel. A packed intersection
   search on wedges of conflicting splits finds an occupied subset of the
   binary cube including 000. The 128 such masks have 35 positive facets
   in the tested primitive coefficient range 1 through 3. Their normals
   are (1,1,1) with debit 2, 3 or 4 and permutations of (2,1,1) with
   debit 3. `resume_bridge_verify.py` independently enumerates the joint
   Sankoff vectors and tests the supporting faces. The exploratory table
   underpriced mask 249 as equal-weight debit 2. The checked table uses
   (1,1,2) with debit 3. Every submitted row was separately repriced on
   its actual terminals, including any padding required for four tips.
3. For a target and three guard splits, find four distinct guard words
   including 000 that each occur with both target states. The eight
   profiles require at least seven changes. Removing the four compulsory
   changes leaves at least three. Reprice the selected seven tips and
   reference before import. This reduces a four-way search to intersecting
   low-price neighbors of one target. The Python pilot retained many such
   rows. The C++ version keeps a largest deficit per incident split.

For each family we refit the old bank plus candidate inequalities, feed the
fractional site costs back to the search, then materialize a small positive
mass subset on actual tip ranks. Pair pricing alone stayed at 11,007, 4,206
and 2,208 in the exploratory LPs. The d1 triple pass started from pair round
25, d7 from round 8 and d8 from round 4. Seven, nine and seven triple
rounds respectively reached about 11,011.42, 4,211.5 and 2,209.5. Two
four-site rounds on d7 reached 4,216.000368, three on d8 reached 2,211.
Repricing pairs together with sparse four-site proposals on the retained
support gave d1 11,013.30 and a further d7 plateau at 4,216.5 through
ten rounds. These are exploratory trajectories with different supports.
The endpoints alone do not isolate the causal contribution of each family.
The large d1 guard search becomes expensive when many guards are free.
Stop after the first useful sparse pass or block by target and bound the
number of zero-price combinations.

## A ceiling for every small-panel extension of a bank

Choose a single full observed tree T. Let e_i(T) be the Fitch excess of
character i over its compulsory number of changes, counting the reference
as a fixed terminal. Restricting T to a common subset cannot increase
any e_i. In an optimal labeling, recolor each connected region of an
entirely omitted state to an adjacent state. This saves at least one
edge per omitted state before pruning and suppressing unused vertices.
The saving covers the change in the compulsory score.

For n retained terminals including the reference and k observed states,
a constant internal labeling by the most frequent state costs at most
n − ceil(n/k). Thus the excess is at most n − ceil(n/k) − k + 1,
which is at most three for n ≤ 8 and a DNA alphabet. Both upper bounds
apply coordinatewise on the *same restricted topology*. Consequently
every allowed projected debit is at most the corresponding weighted sum
of min(3, e_i(T)). Any integer point satisfying the full previous bank
and dominating this clipped vector satisfies all such additional
projections simultaneously, including weighted ones and every valid
integer consequence. No enumeration of proposed panels is necessary.

| Case | Tree | Compulsory plus clipped excess | Checked feasible ceiling |
|---|---:|---:|---:|
| d1 | 11,870 | 10,296 | 11,188 |
| d7 | 4,247 | 4,174 | 4,218 |
| d8 | 2,217 | 2,205 | 2,213 |

`resume_bridge_cap.py` verifies source identity and completes polytomies
in stored order on the archived natural witness, checking its score.
A MIP proposed the extra assignment coordinates, including occurrence
columns. Exact integer substitution validates all rows. This is a ceiling
on proofs from each specified bank plus these projections. It makes no
claim about the true optimum, other primitive banks or larger panels.
For d7 at most one more point is available here. For d8 direct future
effort to nine or more terminals, cross-panel occurrence constraints or
a stronger starting bank. A useful steering criterion for these cases is
whether a new primitive violates the saved clipped assignment.

## Rechecking

From the repository root with the usual ATG Python environment active,

```sh
Q=../ogi-phylo-results/atg-resume.GAZBbePV
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 MKL_NUM_THREADS=1
g++ -std=c++20 -O3 -Wall -Wextra -Werror -fPIC -shared \
  docs/atg/resume_bridge.cpp -o /tmp/resume-bridge.so
python -B docs/atg/resume_bridge_verify.py "$Q" --library /tmp/resume-bridge.so --check
python -B docs/atg/resume_bridge_cap.py "$Q" --check
```

The checkers need the sibling historical archives. The receipt checker
recomputes every panel price from the pinned observations and integer
slack from the old full-bank point, then runs the archived public verifier
and independent arithmetic audit. See `bridge/verified.tsv` and
`bridge/caps.tsv` for hashes. To repeat a native import, copy the five
inputs `source.pb`, `prior.txt`, `base.txt`, `point.txt` and `pool.txt`
to a scratch directory and run the argument vector in `args.json` there
with the archived binary. The proposal folders for the rational proofs
are `bridge/d1plus` and `bridge/d1star`. Numerical search can choose
different supports. The portable evidence is the pinned proposal pools,
bank inputs, explicit integer witnesses and final proofs.

To search again with the checked facet table and sparse C++ guard pricing,
start from the same historical archive and use a new output file.

```sh
python -B docs/atg/resume_bridge_discover.py "$Q" /tmp/resume-bridge.so \
  d8 /tmp/d8-proposals.txt --rounds 4 7 1
```

The three counts select pair, triple and mixed rounds. This smoke test
produced 118 repriced rows on d8. The sparse guard search differs from
the larger d7 and d8 exploratory pools. The checker also compares every
three-by-three pair occupancy mask with three through seven non-reference
cells against direct joint Sankoff scores.
