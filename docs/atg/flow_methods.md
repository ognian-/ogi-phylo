# Running and interpreting the E3–E4 comparisons

[Findings](flow_results.md) · [Original protocol](geometry_design.md) · [Grid enumerator](geometry_design.py) · [Archived inputs and outputs](../../../ogi-phylo-results/atg-flow.32u9r9gL/)

This is an offline policy experiment with real Larch3 actions and proof replay. No native default, search API or acceptance rule changed. The [coverage table](flow_coverage.tsv) preserves the enumerator's zero-based row IDs. It covers the finite list of configurations, at one setting per row, on two different tasks. The broader design includes additional scales, interventions, data sources and live schedules outside this run.

## Decision boundary and fitting

1. [Capture](flow_panel.py) loads the old [E0 panel](geo_results.md) and 120 new prefix menus. Check distinct named observations and prefix hashes. Matching uses the actual named contact, root and physical label in the relevant context. A current package can be quoted against each earlier donor set. This comparison is available at the last decision. It makes no claim that the package existed earlier. No outcome of the next donor or search enters feature extraction.
2. Fit on 260 founders with 11 nonhold actions each, using signed savings over the corresponding hold at arrival and after one and two jobs. The earlier cohorts have different maximum job numbers. Use only their common three targets. Use the job-two forecast unchanged for jobs three and four. The intervention rule always uses that job-two forecast, even when grading an earlier response.
3. [Predict](flow_predict.py) with the existing [reduced-rank fitter](temporal_operator.py). Direct uses standardized ridge with penalty 0.1 and the 36 [price and package features](survive_predict.py). For a correction, predict the targets and the extra features from the direct block, using five inner folds that keep each founder intact. Regress the held-fold target residuals on the feature residuals. Refit the nuisance models on all 260 training founders before forecasting fresh menus. Preprocessing of geometric channels is fitted on that outer training set. The inner folds estimate nuisance residuals only.
4. Act only above a predicted gain of 0.5. Keep the first candidate in the sealed order at a tie. A fixed-price variant respects direct's hold and selects within the exact immediate physical gain of the direct winner. The primary temporal policy adds the ordered four profiles, filtered square, causal history and zigzag age and deletion with a rank-one residual. It uses no test-time tuning.
5. [Bind](flow_lock.py) the primary policies, grid forecasts and controls to the same inputs and action order. [Score](flow_grade.py) only after the [native grader](flow_actions_grade.py) has checked all branches. Report positive savings for a lower verified upper and positive floor gain for a higher verified lower. Use 4,000 percentile resamples of complete founders with seed 91281. This gives the primary interval in the results. The [work audit](flow_lineage.md) repeats the sampling with a different seed as a sensitivity check.
6. [Confirm](flow_confirm.py) one exploratory winner on 600 further disjoint founders. Reproduce the selected discovery forecasts and decisions before applying that exact model. Seal the three forecasts and choices before [native launch](flow_confirm_actions.md). [Validate](flow_contrast.py) the complete union of distinct choices for every disputed case. Agreed choices contribute exactly zero contrast. Resample all 600 founders with seed 91282. Both intervals describe one cohort's total saved points. Secondary intervals are unadjusted diagnostics.

## What the variables represent

The [temporal profiles](flow_profiles.md) carry 24 site, 56 grammar and 44 physical channels at each stage. The ten [proof channels](flow_panel.py) are a proxy linked to these particular eight-triplet assignments. For each of 256 complete assignments, restrict each group to its chosen cherry and retain the reference. At each original site take the strongest of the distinct-state bound and the eight exact restricted scores. Sum once across sites, then evaluate the distribution across supported assignments before and after the hypothetical submission and within the donor's own support. This prices a necessary restriction of the represented shapes. Neither the two roots nor the supported assignments exhaust the universe of trees. Only the [separate verified receipts](flow_intervals.tsv) count toward global records.

The [grid](flow_grid.py) standardizes each channel on the training founders across stages and proposals, zeroes constant coordinates and divides each view by the square root of its channel count. For each of the 15 nonempty view subsets, form an 11-row action matrix per stage. The selected views determine the fingerprint. The direct block, paid geometry, root loads and known structural masks can still carry information from other views. A site-only row is therefore a test of a site signal on the same measurement budget. Some profile channels already contain lagged information, even in the current-stage readout.

* [Response, lift and metric](flow_kernel.py) use the ordinary Gram, the Gram of all distinct unordered feature products within each action, and a normalized Laplacian from Gaussian affinities. The lift subtracts the Gram of squared coordinates from the entrywise square of the original Gram and divides by two. This avoids constructing every feature pair. The squared bandwidth is the median positive squared training distance.
* Center the two response Grams across actions. Compare their rank-two projectors, including all tied positive modes at the cutoff, with the filter λ/(λ + m), where m is the median positive eigenvalue per menu. For a Laplacian compare heat and resolvent at unit scale after dividing by m. Keep the diagonal, its square and the diagonal times each root's within-root gain less its deficit. For transfer, exclude the diagonal, measuring total squared response, energy beyond the bandwidth and response to both signed root loads.
* [Sheaves and directed stars](flow_spatial.md) compare restricted responses across incident contacts and agreement of shared oriented edges. [Witness complexes](flow_witness.md) place a face only with a common complete winning assignment in the folded chart, taking downward closure. Forcing all cliques to be faces would add 3,064 unsupported faces across the prefix panels and reduce the sum of harmonic ranks from 967 to 109.
* [Temporal transport](flow_transport.md) and [zigzag persistence](flow_zigzag.md) are measured directly for E3. The [90 view-dependent comparisons](flow_special.md) use a separate graph construction. In particular these graph cycles have no filled triangles. [Physical hulls](flow_hull.md) probe compatible sibling products at three stages for the eight subsets containing physical coordinates. The [modular study](flow_modular.md) uses actual site, assignment and support fingerprints on a separate seven-variable conflict system.

The core clocks are current readout, ordered readouts plus consecutive differences, lag covariance SVD, and rank-one regression of residual future outcomes on ordered readouts. For lag SVD standardize on training data and use the two adjacent transitions per training trajectory. Whiten both marginal covariances with 0.1 regularization. Project each observed row into the leading two left singular directions in whitened coordinates and reconstruct that projection in the whitened basis. Cut through no tied band. No future transition is used to transform a test row. Other than the rank-one clock and the special prefix rows, the grid uses full residual rank.

## Checks beyond the winning row

[All 27 additional controls](../../../ogi-phylo-results/atg-flow.32u9r9gL/grades/controls.tsv) use the complete four views or a designated control. They compare undecomposed profiles, each of six carrier families, their conjunction with raw profiles, within-menu action permutation, unweighted incidence, clique filling, quadratic terms and random cosine features. They use final-stage readouts. The main panel also includes shuffled time and matching, raw differences, zero transport, exponential history, random lag directions and unrestricted fits. The random subspace control matches latent rank. These comparisons do not supply a full nonlinear or hyperparameter sweep.

For example, the four-view witness carrier had terminal mean absolute error 1.835, versus 1.836 after filling cliques and 1.817 after shuffling its readouts across actions. The large change in harmonic rank alone gives little evidence of a better forecast. Across all six families, adding decompositions to raw profiles failed to beat direct's signed error. Keep these controls when studying why a readout changes a particular decision.

The [action forecast archive](../../../ogi-phylo-results/atg-flow.32u9r9gL/grid/) uses per-module NPZ arrays indexed by configuration ID. Each forecast has axes founder, nonhold offer and horizon. The [primary freeze](../../../ogi-phylo-results/atg-flow.32u9r9gL/fresh/predict/freeze.json) specifies their order. The [bin table](../../../ogi-phylo-results/atg-flow.32u9r9gL/grades/bins.tsv) connects each raw current or prefix channel to actual outcomes, using training quintile cutoffs, preserving tied values. The [full scores](../../../ogi-phylo-results/atg-flow.32u9r9gL/grades/grid.tsv) include policy hashes to detect identical selections.

In [coverage](flow_coverage.tsv), tree rows give terminal error per candidate, absolute error on differences for all immediately tied pairs, correct order among the 202 discordant pairs, and the two selection deltas over direct. A predicted tie counts half. Residue rows give the evaluation score and reference control on their own task. Transitions count DP attempts and charge measures mean absolute error in residual price. Lower is better on both. NA marks fields belonging to the other task.

The original 380-founder extraction calls took 5.57 CPU seconds for direct plus conditional floors, 23.63 for profiles, 27.27 for transport and 12.47 for zigzag. Measured preparation and view/fit times summed to 56.06 seconds for the three kernel families, 47.55 for sheaf and stars, 25.53 for witnesses, 23.85 for special temporal rows and 36.44 for hulls. These offline figures omit loading, some preprocessing, validation, separate controls and native execution. They are machine-dependent and cannot be added to native work counters.

## Replay from the checkout

Use the sibling results archives, a Python environment with NumPy and SciPy, Linux process workers and one BLAS thread. The recorded environment was Python 3.14.10, NumPy 2.5.5 and SciPy 1.18.1. Raw pins include absolute archive paths and driver hashes. Use the original paths for byte checks. Recreating estimates on a different numerical stack can require a separate directory and numerical comparison.

~~~sh
export OPENBLAS_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-flow.32u9r9gL
B=../ogi-phylo-results/atg-survive.CYM2Q0qV
CPU=5,6,7,8
python3 -B -m unittest discover -s docs/atg -p 'flow_*test.py'
python3 -B docs/atg/flow_profiles_test.py
python3 -B docs/atg/flow_natural.py test
for step in build base profiles transport zigzag
do
    python3 -B docs/atg/flow_panel.py "$Q" "$step" --verify
done
python3 -B docs/atg/flow_predict.py "$Q" --verify
for module in kernel spatial witness special hull
do
    python3 -B docs/atg/flow_grid.py "$Q" "$module" --verify
done
python3 -B docs/atg/flow_controls.py "$Q" --verify
python3 -B docs/atg/flow_lock.py "$Q" --verify
python3 -B docs/atg/flow_actions_grade.py "$Q/fresh" --cpus "$CPU" --check
python3 -B docs/atg/flow_grade.py "$Q" --verify
python3 -B docs/atg/flow_modular.py "$Q" "$Q/modular" --verify
python3 -B docs/atg/flow_modular_check.py "$Q" "$Q/modular" --verify
python3 -B docs/atg/flow_summary.py "$Q" --verify
python3 -B docs/atg/flow_confirm.py "$Q" --verify
python3 -B docs/atg/flow_confirm_actions_run.py "$Q/confirm" --install "$B/final/install" --cpus "$CPU" --check
python3 -B docs/atg/flow_contrast.py "$Q" --verify
~~~

For a fresh reproduction create a sibling run under the same archive parent. Follow the [complete branch](flow_actions.md) and [sparse confirmation](flow_confirm_actions.md) generators. Build forecasts in the order above without the verification flags, and use the grade modes after locking. The sparse runner is pinned to the original choices. A different cohort needs a new seed, roster, frozen decision digest and disputed union size. The [work audit](flow_lineage.md), [natural transfer](flow_natural.md), [shape enumeration](flow_shape.md) and [proof discovery](flow_bank.md) give their own replay steps.

The compact proposal files need the original primitive ledgers and the pinned public executable. Reconstruct the four proof texts and compare them to the archived receipts. Then check all old and new endpoints with the earlier executable.

~~~sh
out=$(mktemp -d)
for pair in d1:wide/check1 d3:deep/check3 d4:deep/check4 d4-mod3:wide/check4
do
    name=${pair%:*}
    receipt=${pair#*:}
    python3 -B docs/atg/flow_bank_replay.py "docs/atg/flow_proposals/$name.json" "$out/$name"
    cmp "$out/$name/proof.txt" "$Q/banks/$receipt/proof.txt"
done
python3 -B docs/atg/flow_records.py ../ogi-phylo-results "$out/records"
cmp "$out/records/intervals.tsv" "$Q/records/intervals.tsv"
~~~
