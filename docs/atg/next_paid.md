# Forecasting paid releases after pure refinement

The expensive part of selecting a pair of grammar interventions is
predicting when their ordering will reverse. The paid producer gave us a
simplification. After the first four pure jobs, every topology in these
panels was binary. On these biallelic observations, every possible
one-edge release then has a three-number price description. We can
evaluate it once per distinct arrival topology and share the result
across actions and donor scenarios.

## What was held out

Two historical mixed panels contributed 32 and 48 founders to fitting.
Each new panel has 64 disjoint founders and 12 branches per founder,
including hold. Every prediction uses the same weighted 50 arrival
scenarios, profile-order tie handling and four pure steps. No realized
arrival is supplied to the forecaster. The continuation runs eight jobs
with two per slice. The first four are pure. The last four can include
paid, pure or repair jobs. The change in response measures all remaining
work, so it cannot identify the effect of one paid job in isolation.

The [first lock](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/paid/freeze.json)
preceded native evaluation on seed 7719310. It specified two comparisons
with three endpoints each. The quartet rule was developed on the two
historical panels while the first new panel was running. We froze it
[separately](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/paid/quartet/freeze.json)
before accessing its outcomes. We treat that result as exploratory.
The [confirmation lock](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/paid/freeze.json)
on seed 7719311 fixed the unchanged quartet predictor, all seven
comparators and the primary comparison to direct before launch. The
first 64 never entered the fit.

For costs \(C_t(a)\), define improvement \(g_t(a)=C_t(hold)-C_t(a)\).
Our three endpoints are

1. Mean squared error of the predicted increment \(g_8-g_4\) over eleven
   offers, then averaged across founders.
2. Brier loss of the predicted probability that job 4 and job 8 place two
   actions in strictly opposite orders. All 66 unordered pairs count.
   A tie at either stage is a negative example.
3. Verified terminal sum when buying the two distinct actions minimizing
   \(\mathbb E_s\min(C_{8,s}(a),C_{8,s}(b))\) under the **same** arrival.
   This is a fixed pair. Both branches pay full measured work. Single
   choices minimize expected cost and prefer hold on a tie.

We resample whole founders 5,000 times with seed 491635. Positive
differences favor the challenger. We use 99⅙% two-sided percentile
intervals on both panels, conservative for the three confirmation
endpoints. Summed costs weight each founder once. Forecast quality,
verified savings and work are separate. No global proof improvement is
inferred.

## Predictors

* **Law** continues pure refinement to step eight. **Release** removes
  one of the groups added by pure refinement, then tries two more pure
  steps, retaining the best improvement over all such deletions.
* **Trajectory** learns paid gains from each distinct word's five pure
  prices, slopes, final gap and stall. **Direct** adds subtree offsets,
  counts, release debits and improvement distributions. Both fit common
  drift and pairwise contrasts separately by ridge regression, weighting
  each contributing founder equally. The reversal model uses absolute
  differences and differences oriented by the current margin, so swapping
  action names leaves the answer unchanged. Predictions are clipped to
  [0,1] and constrained to zero for tied pure prices.
* **Raw** adds readouts of two Gram matrices over words, from weighted
  word frequencies by action and from action frequencies by common
  donor. Readouts use diagonals, mass, hold, trajectory and release
  probes. **Spectral** adds the same readouts after applying the
  eigenvalue response λ/(1+λ). **Shuffle** replaces this last block with
  the filtered response after equal-mass permutations of complete paths.
  The null preserves marginal distributions and exact aliases.

## How the quartet predictor works

For an internal edge, call the incident subtrees A, B, C and D. D carries
the exterior message, including the reference attachment. Write a pair
of site bitsets for each arm, one for sites forcing the reference state
and another for sites forcing the alternate state. An ambiguous site
sets neither bit. The count supporting the current split is

\[
d_{AB}=\operatorname{popcount}((A_0\cap B_0\cap C_1\cap D_1)
 \cup(A_1\cap B_1\cap C_0\cap D_0)).
\]

A flat four-arm star costs one more than a resolved edge exactly on
these sites. If any arm is free, or fewer than two arms force one of
the states, the site has the same price across binary resolutions.
Thus releasing AB costs \(d_{AB}\). Changing to AC saves
\(d_{AC}-d_{AB}\), and analogously for BC. This local calculation
already includes the rest of the tree through D. The test suite checks
all 81 combinations of biallelic arm masks.

The best of three counts alone does not reproduce the producer. The
[native search](../../src/larch3_plateau_pairs.cpp) limits first-depth
debit to 1 through 3 and examines the first eight site pairs. In this
binary specialization the highest priority pairs both support alternatives.
Next come pairs with one vote for the current edge. For incompatible
votes, the native product backtrace resolves a tie by the ordering of
the two possible two-state products. The first vote wins if its exterior
nucleotide ranks higher than its other nucleotide in A,C,G,T order.
Otherwise the second wins. To see the tie, let the exterior be (a,c)
and the three interior states be (a,d), (b,c) and (b,d). The singleton
exterior costs four. A connected pair containing the exterior costs three
by adding either (a,d) or (b,c). The native traversal compares the masks
of these two-state subsets in numerical order, so (b,c) wins exactly
when b < a. A larger state set cannot beat price three on four distinct
states. The tests check all 144 such ordered nucleotide choices against
the 16-state product calculation. This lets us reconstruct eligible moves
without building product states or writing candidate trees.

The order of tied moves matters again. A new clade precedes existing
children in the pure producer, with new clades ordered by member count
and child order. The [packed implementation](next_paid_quartet.py)
tracks this order across rounds, traverses carriers in native order,
prices all tied best moves and advances through the first. It estimates a
second release at the same depth. Price each topology word once, then
gather the corresponding entries for every action and scenario. The
method is deliberately limited to the two-root, eight-slot biallelic
benchmark and checks for a binary pure endpoint. Depth escalation,
repair, richer labels and alternative native ordering require separate
treatment. These calculations are forecasts, never certificates.

## Discovery panel

[Native and forecast results](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/paid/grade/summary.tsv)
cover 768 checked branches. The 150 reversals occurred in 20 founders.
Hold scored 20,623 and the best of every menu scored 20,337.
The last row is exploratory.

| Model | Increment MSE | Reversal Brier | AUC | Single | Pair | Pair work, millions |
|---|---:|---:|---:|---:|---:|---:|
| Law | 6.909 | .03551 | .500 | 20,371 | 20,364 | 1,010.93 |
| Release | 6.016 | .04720 | .600 | 20,370 | 20,357 | 1,013.75 |
| Trajectory | 6.507 | .03137 | .885 | 20,371 | 20,356 | 1,014.66 |
| Direct | 5.851 | .03150 | .885 | 20,371 | 20,356 | 1,012.99 |
| Raw | 5.718 | .03157 | .888 | 20,370 | 20,357 | 1,012.63 |
| Spectral | 5.797 | .03168 | .889 | 20,370 | 20,356 | 1,013.22 |
| Shuffle | 5.815 | .03194 | .886 | 20,370 | 20,356 | 1,013.22 |
| Quartet | 2.708 | .01905 | .979 | 20,353 | 20,345 | 1,011.88 |

In the [six primary comparisons](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/paid/grade/paired.tsv)
direct saved 0.656 [−0.348, 1.853] increment MSE and −0.00013
[−0.00085, 0.00049] Brier against trajectory. Pair scores tied on each
founder. Spectral saved −0.079 [−0.221, 0.045] MSE and −0.00012
[−0.00069, 0.00052] Brier against raw. Its pair improved on one founder
by one point [0, 4], with the same score and work as the shuffle.

The exploratory quartet won five pairs, lost one and tied 58 against
direct, saving 11 [−4, 31.17] points. Revealing the true donor *after*
grading, it matched all 768 prices through job 6 and 766 through job 8.
The two errors were on test-023, 0-graft and 1-split. After an unsuccessful
first-depth pass and repair, native depth 1 accepted a debit of 4 and 5,
respectively. Both branches improved by two. The frozen model retained
their job 6 prices. These misses remain in all results. Among 69 realized
branches, tied first moves had different projected second prices.
The full [branch audit](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/paid/grade/audit.tsv)
records the donor and all stages.

The 64-founder quartet pass took about one Python CPU second once
topology words had been computed, including all 38,400 action-scenario
entries but only 672 distinct within-founder words. This timing excludes
prefix construction, donor projection, native execution and proof replay.

[The depth extension](next_paid_depth.py) is a retrospective diagnostic
on the three initial branches where the first projected release stalled.
It checks whether letting debit rise to five and admitting both crossed
resolutions within the first 24 pairs explains the two misses. This
corrects both on that panel. It was never used to change either policy.
The sample is too small to establish generality.

## Prospective confirmation

The [confirmation scores](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/paid/grade/summary.tsv)
cover another 768 branches. The quartet pair contained a verified
winner on all 64 menus, at a total of 20,540 versus 20,757 for hold.
This optimum refers only to the 12 tested alternatives per founder.
All models used the same 80 historical training founders.

| Model | Increment MSE | Reversal Brier | AUC | Single | Pair | Pair work, millions |
|---|---:|---:|---:|---:|---:|---:|
| Law | 5.831 | .01563 | .500 | 20,580 | 20,545 | 985.21 |
| Release | 5.463 | .02432 | .592 | 20,592 | 20,555 | 983.91 |
| Trajectory | 6.070 | .01700 | .871 | 20,572 | 20,546 | 986.80 |
| Direct | 5.315 | .01691 | .879 | 20,594 | 20,552 | 985.49 |
| Raw | 5.804 | .01722 | .881 | 20,593 | 20,552 | 986.36 |
| Spectral | 5.682 | .01766 | .874 | 20,593 | 20,552 | 984.95 |
| Shuffle | 5.655 | .01783 | .872 | 20,592 | 20,552 | 984.95 |
| Quartet | 1.779 | .01542 | .960 | 20,572 | 20,540 | 985.10 |

[Paired comparisons](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/paid/grade/paired.tsv)
show that the quartet predictor improved increment MSE by 3.536
[0.444, 8.751] over direct. Its Brier improvement was 0.00149
[−0.00747, 0.01033]. Just 66 of 4,224 comparisons reversed, across 11
founders. A high ranking AUC coexisted with uncertain probability
calibration and a competitive zero-reversal baseline.

The primary pair comparison saved 12 [1.66, 27.17] points. The bootstrap
can overstate confidence here. The paired outcomes include five wins,
59 ties and zero losses. An exploratory exact two-sided sign test on the
five differences gives 0.0625. Against the simpler pure law, the pair
saved five [0, 16] points across three wins and 61 ties. Work savings
against direct were inconclusive. The clearest evidence is for predicting
the gain increment. The allocation result needs a larger replication.

With the actual donor revealed, the frozen path matched all 768 job 6
prices and 760 job 8 prices. There were 123 branches with tied first
moves leading to different second prices. The eight price misses were
concentrated in two words, seven instances in test-028 and one in
test-063. The [retrospective depth check](../../../ogi-phylo-results/atg-native-adapt.VO62Qkr5/confirm/paid/depth/stalled.tsv)
matched all 20 stalled branches, covering only three distinct words.
This diagnostic does not change the reported predictions.

## Implications

Keep the common donor and physical word indices through pricing. The
four-arm calculation shows how storing site identity changes the forecast.
Aggregating sites into three counts suffices to price the local alternatives,
but two additional pieces of history determine which alternative is
proposed and retained, namely site order and insertion order of clades.
Preserving those choices avoids spuriously averaging distinct futures.
For larger panels, cache the three packed supports for each binary edge,
update them along changed paths and fall back to the full chart outside the
validated binary case. Evaluate native quote equivalence before using
these forecasts to prune anything.

A stronger spectral experiment would target unresolved alternatives,
such as how a newly released edge affects distant exterior messages and
when a higher-depth repair changes subsequent ordering. Condition on
the priced binary forecast, compare against path-local mask differences
and repeat the matched shuffle. The present spectral features added
little beyond the unfiltered operator on this family.

## Verification

Run the following with the evidence in the adjacent results repository.
The launch records contain absolute path pins. The reader checks each
paid branch against its external all-topologies receipt, the selected
donor bytes and the sealed prefix. A missing proof floor ranks below a
reported floor for the ancillary floor comparison only.

```sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-native-adapt.VO62Qkr5
python3 -B -m unittest discover -s docs/atg -p 'next_paid_test.py'
python3 -B docs/atg/next_paid_menu.py "$Q" --history --verify
for name in next_paid_menu next_paid next_paid_probe next_paid_grade next_paid_depth
do
    python3 -B "docs/atg/$name.py" "$Q" --verify || exit 1
done
python3 -B docs/atg/next_confirm_forecast.py "$Q/confirm" --verify
python3 -B docs/atg/next_paid_confirm_grade.py "$Q/confirm" --verify
python3 -B docs/atg/next_paid_depth.py "$Q/confirm" --verify
```
