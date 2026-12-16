# Separating site conflicts in the global proof

## A diagnostic before adding rows

Write `x_s` for the nonnegative integer excess over the singleton cost at original site s, and `y` for the nonnegative integer occurrence variables. The objective in the covering problem is the full singleton sum plus the sum of the x coordinates. Each row, including a bridge or a rounded cut, is a lower bound on a linear form in these coordinates.

On a fixed set of rows, a feasible **integer** point of value B imposes a ceiling B on any proof obtained by nonnegative combination, integral rounding and repetition of those operations. Every such inequality remains true at that point. This is stronger than observing that the LP has stalled. A point satisfying the relaxation can lack a realization by any tree. It supplies no feasible phylogeny and no upper bound on the actual minimum score.

An initial MILP search on the historical C3 rows plus the [previous projected batch](../../../ogi-phylo-results/atg-response.ipIBLdJA/records-pool) found exactly such obstructions on all three hard panels. Reusing the occurrence coordinates and reoptimizing the site coordinates also gave tight points on two of the five-pass adaptive banks. All coordinates were rounded to integers and substituted into every inequality using exact arithmetic. Only substitution is needed to reproduce the diagnostic.

| Pool | d1 | d3 | d4 |
|---|---:|---:|---:|
| Previous lower bound | 10,999 | 7,931 | 11,039 |
| Previous bank size | 12,940 | 7,005 | 5,391 |
| Integer point with previous projected rows | 10,999 | 7,931 | 11,039 |
| Five-pass bank size | 18,483 | 8,784 | 10,364 |
| Integer point with five-pass projected rows | 11,580 | 7,931 | 11,039 |

The loose d1 point leaves the integer question open for the five-pass bank. The old and five-pass projected pools are separate treatments. The new search starts from the latter. It must introduce new primitives to pass the tight d3 and d4 obstructions.

## A constructive separator

1. On the original sites, index the leaves supporting each state, with one more bit for the fixed reference. For each of two sites, pick two states. A nonempty intersection in each cell of the resulting two-by-two table certifies a conflict. State pairs may come from multistate sites.
2. Keep the lowest named rank in each cell. If one cell needs the reference, use three named representatives plus any fourth distinct named rank. The fixed reference is already present in native scoring. This makes a four-rank `q` primitive on the two original sites, each with factor one.
3. Its right hand side is exactly one. The four cells preclude two convex characters on one tree. If the two state subtrees at the first site were disjoint, the path between them would have to belong to both state subtrees at the second site. For the reverse inequality, choose a tree convex for one character. On five observations including the reference, assigning the most frequent state to internal nodes costs at most one above the second character's singleton. With k states and largest count m, this follows from m + k ≥ 5. The native checker and the independent Python Sankoff pass recompute each retained debit.
4. For three pairwise conflicts, add their three inequalities and divide by two. Each coefficient of a site becomes one, and rounding 3/2 up proves a debit of two. The three pairs can have different witnessing rank sets. The proof uses the existing version 5 rounded-cut format, with zero primitive mass allowed for ingredients. Direct pair masses, cuts, weighted rows and bridges share the same capacities.
5. Seek violated pairs and triangles using the latest covering prices. Four fixed-seed greedy triangle sweeps use a 180-site lookahead, at most 24 retained neighbors and up to 1,200 triangles per pass. The extended runs also use two greedy matchings of violated pairs. After the first pass, the existing mixed-cut search at divisors 2, 3, 5 and 7 runs on the expanded bank. Reoptimize after each pass. Numerical pricing identifies proposals only.

The [constructive test](adapt_pack_test.py) first checks a multistate pair whose fourth cell requires the reference. Its second fixture gives two isolated triangles on six sites. Half mass on all six edges proves 9 and the half-price covering point prevents a stronger fractional packing of those same edges. The two rounded cuts prove 10, attained by direct enumeration of all 945 rooted binary trees. Both receipts pass native replay. The structural premise already gives 10 on this toy, so the 9 to 10 contrast isolates the hybrid component.

## Exact results

The prior is the strongest verified global lower bound in [the frozen intervals](diverge_intervals.tsv). A smaller structural premise inside a version 5 receipt supplies no credit toward the gain.

| Panel | Prior | Pair and triangle recipe | Passes | Exact objective | Bound | Directly paid q / q in receipt | Cuts using q |
|---|---:|---|---:|---:|---:|---:|---:|
| d1 | 10,999 | [long-d1](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/long-d1/d1/checked.json) | 12 | 187089/17 | 11,006 | 58 / 125 | 23 |
| d3 | 7,931 | [checkpoint3](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/checkpoint3/d3/checked.json) | 3 | 626708623/79020 | 7,932 | 11 / 14 | 1 |
| d3 | 7,931 | [long-d3](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/long-d3/d3/checked.json) | 15 | 1748958453/220450 | 7,934 | 24 / 71 | 17 |
| d4 | 11,039 | [long-d4](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/long-d4/d4/checked.json) | 18 | 3113695/282 | 11,042 | 3 / 31 | 12 |

The exploratory five-pass search used the triangle sweep without the extra pair sweeps. It verified [11,002 on d1](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/t1/d1/checked.json), [7,931 on d3](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/t1/d3/checked.json) and [11,041 on d4](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/t1/d4/checked.json). The triangle ingredients remained eligible for direct payment.

In the extended runs, d1 started at the LP prices. The d3 separation used the tight integer obstruction. The d4 separation used the first 35-second exploratory MILP incumbent of 11,044. Starting prices influenced only the first pass. All subsequent prices came from LP solves. On d1 the first candidate above 11,005 appeared on pass 11. On d4 the first candidate above 11,041 appeared on pass 10. On d3, passes 3 through 6 rounded to 7,932. The search crossed 7,932 on pass 7 and 7,933 on pass 10. The final d3 proof leaves a gap of 1,430 to the verified tree at 9,364. All three runs would have stopped early under a rule that ended the search after two consecutive passes with unchanged rounded bounds.

### Recombining discoveries

A separate experiment reloaded the ordinary rows, the five-pass adaptive proposals and projected batches from the independent separator. It added only the supports and ingredients in the archived packing candidates, solved again, added one mixed-cut pass and replayed the result. The manifest in each output directory specifies the exact saved rounds. The controls were captured during the live searches.

For d3, both five-pass histories contributed to the [merged receipt](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/union/d3/checked.json). The exact objective 4959945544073/625239435 proves **7,933**, two above the prior and 1,431 below the verified tree at 9,364. It pays 11 of 37 q rows directly and uses 10 cuts with q ingredients. Among these 37 primitives, 6 appeared only in the first five-pass history, 14 only in the second and 9 in both. The other 8 came from outside those saved supports. Neither five-pass trajectory alone produced a candidate above 7,932. The overlaps establish reuse. Causal attribution requires matched ablations.

The [d1 merge](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/union/d1/checked.json) gave 121061/11, still 11,006 after rounding. The [d4 merge](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack/union-d4/d4/checked.json) preserved 3113695/282. The respective gaps to the frozen trees are 864 and 3,187. See the [independent projection batches](adapt_separate.md) for the other inputs.

## Reproduction

The [archive](../../../ogi-phylo-results/atg-adapt.WyorJsxv/pack) retains candidate recipes as `round-I.json` with zero-based I, exact initial points, the checked receipts and the verifier logs. The `*-int.json` and `*-fix.json` files are the integer vectors for the two pools. Numerical MILP search times vary. Use the saved starts for controlled reruns. The programs require the existing ATG Python environment and archived historical banks.

```bash
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
A=../ogi-phylo-results/atg-adapt.WyorJsxv
P="$A/pack"
B=../ogi-phylo-results/atg-response.ipIBLdJA/build2/larch3
D=$(mktemp -d)
python -B docs/atg/adapt_pack_test.py "$B"
python -B docs/atg/adapt_pack_check.py "$A"
python -B docs/atg/adapt_pack_replay.py "$P/long-d3/d3/round-2.json" "$D/checkpoint" --binary "$B"

run_pack() {
    python -B docs/atg/adapt_pack.py "$A/face" "$A/separate/runner" "$B" "$@"
}
run_pack "$D/t1" --cases d4 d3 d1 --seconds 0 --start "$P/t1"
run_pack "$D/d1" --cases d1 --rounds 12 --seconds 0 --pairs
run_pack "$D/d3" --cases d3 --rounds 15 --seconds 0 --pairs --start "$P/integers"
run_pack "$D/d4" --cases d4 --rounds 18 --seconds 0 --pairs --start "$P/t1"
python -B docs/atg/adapt_pack_union.py "$A" "$D/union" --cases d3 d1 --sources "$P/union"
python -B docs/atg/adapt_pack_union.py "$A" "$D/union-d4" --cases d4 --steps 4 --sources "$P/union-d4"
```

All displayed comparisons measure proof strength. They are exploratory searches with different numbers of passes and initial prices. They do not establish an equal-work advantage. For each published recipe the native verifier checks the entire pinned premise and proof. The independent Python audit reconstructs the projected states, costs, occurrence rows, cuts and rational arithmetic, taking ordinary weighted and structural premises from native replay.
