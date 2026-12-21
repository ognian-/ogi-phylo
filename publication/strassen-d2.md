# D2 · Which local alternatives can still tie after attachment?

**At most 5.107456 × 10¹⁹² of the 6.308098 × 10²⁰² [A13 candidates](A13-d2.md) can be optimal.** The [Python pilot](../tests/topology_family/strassen_d2.py) retains 8.096665 × 10⁻¹¹ of the ledger. It takes the verified A13 coverage as a premise. The certified score stays 493. The exact count and native replay remain open.

The [box counts](strassen/d2-boxes.tsv) exclude every candidate in 8, 88, 95 and 109 from global optimality. Box 107 now contributes 92.61% of the upper bound and 99 contributes 7.30%. The [eight additional requirements](strassen/d2-required.tsv) include `451/4`, `590/8`, `821/8` and five clades outside the question menu. Each has opposing A13 candidates and is present in the R21 witness. Imposing them in surviving boxes reduces the maximum estimated chart from 6.8852 × 10²⁴ to 4.3033 × 10²⁴ cells, still in 107.

## What justifies multiplying the counts

Intersect the explicit required clades across all 101 boxes. Take the [ten disjoint root children](strassen/d2-blocks.tsv) with at least four tips, ranging from four to fourteen. Inside each, enumerate named binary splits once by orienting them by the larger child mask. Save the internal cost, joint vector of Fitch sets, multiplicity and clades present in every tie. Columns constant inside the cut contribute equally to every alternative.

Reroot on the stem, keeping the fixed reference as an exterior tip. Compute possible exterior Fitch sets per site on the common hierarchy. Ignore exterior bans. For a binary character, count children returning each singleton, saturating at two. Ambiguous sets are neutral against either singleton. Opposing singletons can tie by grouping each side. A sole copy cannot beat an opposing singleton, whereas two copies can flank the entire opposing group. Test all child choices, including the all-ambiguous case. For wider alphabets allow all nonempty subsets of observed states.

Each proposed elimination has a **single cheaper rival**. If the target and rival responses are $(c,A)$ and $(d,B)$ and $D_s$ contains all possible exterior masks at site $s$, test

$$
d + \sum_s \max_{M\in D_s}
\big[\mathbf1(M\cap B_s=\varnothing)-\mathbf1(M\cap A_s=\varnothing)\big] < c.
$$

The outside tree is unchanged. The rival may violate box-specific constraints because the objective is unrestricted global optimality. A separate joint search over the product of domains gives the same surviving vectors here. This product can include impossible combinations. It supplies upper bounds only.

In each box a ban either lies inside one cut, crosses a required cut and is impossible, or concerns entire units in the contracted exterior. This partitions the constraints. Recount that exterior with one tip per cut and count each local family with its own bans and requirements. Their product reproduces each original box size exactly. For the upper bound keep the same exterior count and multiply by the local counts surviving the substitution tests. Sum across disjoint boxes. This uses no probabilistic independence assumption.

## Two failures of simple summaries in 107

The distinction between local content and placement in `poly_complex/operation-fold-geometry.md` §2 and the separating continuations in `strassen/composition/campaign29_geometry.md` suggest keeping a concrete counterexample for each proposed merge.

At the 169-tip junction, 88 child units have 76 types on 78 local sites with 23 effective bans. Dropping every ban leaves 75 types and 5.164 × 10²⁴ cells. It also permits a false merge. Tips `JX1331501` and `JX1331531` agree on the signature. Only the former can pair with the six-tip unit `0x148800008001000000000000000000000000`. The pilot constructs both placements and checks the distinguishing ban.

The required 12-tip child has ten units and 34,459,425 legal named shapes. Compare [response functions](strassen/d2-responses.tsv) by subtracting each site's minimum stem penalty and adding that minimum to the internal cost. Keep every tie at the cheapest offset for an identical function.

| Exterior interface | Functions | Winning functions | Shapes eligible for a tie |
|---|---:|---:|---:|
| Arbitrary parent bases | 27 | 23 | 89,775 |
| Observed exterior bases | 10 | 9 | 59,535 |
| Rerooted box 107 | 4 | 3 | 31,185 |

All three surviving functions tie in one legal exterior. Thus exactly 31,185 local shapes can be cheapest replacements somewhere in 107. Two representatives score 17 internally and 19 against the reference on the 17 varying sites. Changing the neighboring branches reverses their full 195-tip scores from 791 versus 792 to 804 versus 803. These witnesses distinguish continuations far above the optimum. They give no evidence that either shape occurs at 493.

**Next test.** Extend the [native response grammar](../src/topology_family_incoming.cpp) across the disjoint cuts, replay every strict rival and count named ties before sharing numerical evaluations. Target 107 first for the optimum bound. Keep the [frozen pair forecasts](A13-B13/d2-next.tsv) separate for the original candidate-count experiment.

## Reproduce

Run from the research checkout after [A13 verification](A13-B13.md).

```bash
set -eu
out=$(mktemp -d)
python3 -B tests/topology_family/strassen_d2.py \
  ../ogi-phylo-results/larch3-r21.e5SIe8JE \
  ../ogi-phylo-results/larch3-A13-B13.Qmik1IPg/run "$out"
for f in d2-{blocks,boxes,required,responses}.tsv; do
  cmp "$out/$f" "publication/strassen/$f"
done
```
