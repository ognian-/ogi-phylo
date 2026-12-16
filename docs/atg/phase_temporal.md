# Forecasting paid moves from an ordered four-job tree

The [native forecaster](phase_forecast_cli.md) recovers the original packed
Python prices for **2,539 binary inputs** across 272 founder menus. Each
input represents a distinct word in its founder's grammar. One word
specifies the top partition and eight triplet choices. Multiple actions
and hypothetical donors can lead to the same word. Keeping physical
child order allows the forecaster to distinguish first moves with equal
gains that lead to different second prices.

## A fresh test of deeper search

We froze the [policy and predictions](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal/freeze.json)
for seed 7719312 before any of the new branches ran. The panel includes
64 founders, twelve actions each and a weighted law of 50 common arrivals.
The [forecaster](phase_temporal.py) reads only the prefix and proposed
actions. It retains the [earlier controls](next_paid.md) trained on 80
historical founders. Each action receives four two-job slices. Compare
the realized arrival and the prices after two, four, six and eight jobs.
The first four jobs use pure refinement.

A binary tree with no eligible first paid gain can admit a more expensive
release after a stall. The [deeper quote](next_paid_depth.py) raises the
debit cap from three to five, looks at up to 25 active sites and
considers both supported alternatives. It changes only the terminal
prediction. We first encoded this extension in Python and sealed its
outputs alongside the original rule. Subsequently we compared native
predictions to every binary input in that lock. The Python measurements
determine the prospective grade. Both versions use the same donor and
word identities.

This panel presented two previously unseen unresolved words after four
pure jobs, one each on founders 016 and 039. A ternary node remained.
We saw this during prefix processing and specified continued pure search
as the fallback before dispatch. It covers 368 of 38,400 hypothetical
rows. The native kernel requires binary input. The [separate refinement
diagnostic](phase_refine.py) examines other ways to handle those two words.

The [grade](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal/grade/groups.tsv)
revealed a limitation of the experiment. No **realized** binary branch
stalled at the first paid move. The two predictors both matched 759 of
768 conditional terminal prices, with mean absolute error 0.03906. All
nine misses came from the unresolved words. All 196 branches with tied
first choices matched, including 104 where ties led to different second
prices. The primary paired difference and its founder bootstrap interval
were zero because the fallback was never invoked. The primary comparison
therefore provides no evidence about the effect of deeper search on
eligible inputs.

In the pre-arrival [forecast comparison](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal/grade/summary.tsv)
each fixed pair buys two distinct actions. The objective is the expected
minimum under a shared donor. The best realized menu total was 20,296
and holding everywhere scored 20,549. The cohort had 196 strict order
reversals among 4,224 comparisons. Increment MSE measures the error in
the change of an action's advantage over hold between jobs four and eight.

| Forecast | Increment MSE | Reversal Brier | AUC | Single | Fixed pair |
|---|---:|---:|---:|---:|---:|
| Pure law | 5.139 | .04640 | .500 | 20,338 | 20,304 |
| Release | 5.126 | .04751 | .664 | 20,344 | 20,300 |
| Trajectory | 4.433 | .03944 | .880 | 20,337 | 20,306 |
| Direct | 4.228 | .03873 | .894 | 20,356 | 20,306 |
| Raw geometry | 4.322 | .03964 | .877 | 20,356 | 20,306 |
| Spectral | 4.358 | .03961 | .876 | 20,356 | 20,304 |
| Shuffled spectral | 4.378 | .03937 | .878 | 20,356 | 20,304 |
| Quartet | 1.680 | .01519 | .993 | 20,325 | 20,296 |
| Quartet with deeper search | 1.683 | .01521 | .993 | 20,325 | 20,296 |

The deeper version changed 110 hypothetical terminal predictions and no
single or pair choices. Both quartet policies reached the best checked
action on all 64 menus. The [paired difference](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal/grade/paired.tsv)
against direct came from six founders. All of these allocation comparisons
are descriptive. The benchmark concerns a particular producer on
28-tip biallelic observations. No global optimum follows from the menu
comparison.

## Native parity and cost

The [batch generator](phase_temporal_batch.py) reproduced all old and new
binary word prices. It constructed an ordered postorder list per tree
with each leaf indexed on the same named basis. Both command modes matched
the Python start, sixth and eighth prices, first tie count, terminal
range and sum across ties and deeper gain for every binary word. The
[CLI audit](phase_temporal_native.py) checks meter identities and scores
again under three layouts. Its [call ledger](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal/native/calls.tsv)
includes all setup and tree charges. Each row below uses deeper search.

| Layout | Invocations | Tree rows | Uncached joins | Work including setup | Peak charged bytes |
|---|---:|---:|---:|---:|---:|
| One word per process | 2,539 | 2,539 | 227,122 | 31,714,530 | 49,599 |
| One batch per founder | 272 | 2,539 | 175,487 | 8,750,312 | 352,014 |
| All aliases, batched by founder | 272 | 162,832 | 175,487 | 93,601,264 | 420,862 |

Reuse saved 51,635 join computations. Excluding setup, work fell from
6,336,267 to 5,376,524. Carrying every alias into the CLI still requires
parsing and checking every tree. Deduplicating before dispatch saves more
than internal caching alone. The higher peak matters for larger batches.

The [prefix-to-model run](phase_temporal_pipeline.py) reproduced all 64
frozen depth portfolio files byte for byte, using the native forecaster
on the 575 resolved words. Unresolved trees used the pure fallback.
The Python driver constructs the four-job tree, prices pure refinement,
reads the physical literals, computes donor scenarios and slots and
writes the model. The [paired variant](phase_temporal_shared.py) reuses
the same physical parent table and donor scenarios across calculations.
It also decodes identical file bytes once per founder. Each founder was
prepared twice, alternating order across founders. All 128 preparations
matched their original model bytes.

| Preparation stage, CPU seconds over 64 | Separate | Shared |
|---|---:|---:|
| Input and prefix checks | 6.860 | 5.442 |
| Common donor chart | 2.830 | 2.790 |
| Pure trajectories and ordered tree encoding | 1.488 | 1.441 |
| Native forecast | .100 | .097 |
| Dispatch and parsing | .054 | .050 |
| Physical slots | 6.846 | .322 |
| Writing scheduler inputs | .167 | .177 |
| **Total** | **18.346** | **10.320** |

The [shared run](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal/shared/timing.tsv)
reduced literal decodes from 2,432 to 959. It saved CPU time on all 64
founders during this run. The totals exclude reading the historical action
tariffs once (.009 seconds), interpreter imports, case generation and
downstream branch execution. CPU figures include child process startup
and reflect concurrent host load. The most expensive remaining components
are literal intake and computing the full menu of feasible words.

## Targeted test after the held grade

The absence of realized stalls motivated a separate intervention. The
[selection](phase_temporal_challenge.py) used every hypothetical
donor-action row on which deeper search predicted a different price.
We added the first occurrence of each unchanged stalled binary word. The
[plan](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal/forced/plan.json)
preceded these additional solver calls. It fixes the literal topology,
whether to graft the old parent label and the proposed action. The script
synthesizes each donor by the original assignment rule, checks the parent
genome and uses the final installed Larch3 with the original continuation
budgets. The independent replayer checked each branch.

Of 690 binary stalled scenarios, 110 changed their predicted terminal
score. The original prediction missed all 110. Deeper search recovered
**all 110** after explicitly installing those donors, reducing the sum of
absolute terminal errors from 441 to zero. Both unchanged controls also
matched. All 112 runs agreed with the original forecast through job six.
The [word summary](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal/forced/groups.tsv)
and [branch ledger](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal/forced/named.tsv)
record the results. The ledger's `candidate_id` identifies the offer and
`action` is the pre-arrival score. The 110 cases represent only nine
distinct words across seven founders. Selecting disagreements tests the
proposed fallback where it matters. It cannot measure its frequency or
benefit in unselected runs. Checking two unchanged controls leaves open
the possibility of missed opportunities among other stalled branches.

## Reproduction

Run from the checkout with NumPy and the sibling archives available.
The [archive](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal)
retains the input manifests, model identities, timing observations,
branch receipts and formula outputs. Check mode compares deterministic
content. Fresh timings can vary.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-directed.LnrCh2No
B="$Q/final/install/bin/larch3"
python3 -B docs/atg/phase_temporal.py "$Q" --check
python3 -B docs/atg/phase_temporal_grade.py "$Q" --check
python3 -B docs/atg/phase_temporal_batch.py "$Q" --check
python3 -B docs/atg/phase_temporal_native.py "$Q" "$B" --check
python3 -B docs/atg/phase_temporal_pipeline.py "$Q" "$B" --check
python3 -B docs/atg/phase_temporal_shared.py "$Q" "$B" --check
python3 -B docs/atg/phase_temporal_challenge.py "$Q" --cpus 4,5 --check
python3 -B docs/atg/phase_temporal_challenge_grade.py "$Q" --check
python3 -B -m unittest discover -s docs/atg -p 'phase_temporal_test.py'
~~~

The challenge accepts any two available CPU IDs. Its replay validates
the donor bytes and the original source, selected action and work ledgers.
