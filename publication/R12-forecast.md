# R12 · Can an early bank predict its later payments?

**Use direct ranking for a short payment menu.** The residual spectrum improved the ordering of many distant pairs, but a 32-row shortlist recovered fewer future payments. For exclusions, the most useful discovery was how much the *choice of coordinates* affects an apparent spectral gain. These experiments run offline and confer no proof credit.

## Later payments

The [R11 archive](ACTIVATION.md) supplies 22 continuations from seven parent states across d1, d3, d4, d7 and d10. The [coverage table](../docs/atg/origins/forecast-coverage.tsv) distinguishes full points from site hints and reports every horizon. We predicted whether an unpaid row would receive positive mass in the child's checked packing. We also grouped the parent's rows by shared column and predicted which groups would be touched by a paid support absent from the parent. A support is the sorted set of nonzero columns. A hit means at least one predicted column occurs in the new support. It does not show that a generator could have *constructed* that support.

| Predictor | Payment ROC AUC | Average precision | Paid rows in first 32 | New paid supports reached by 32 columns |
|---|---:|---:|---:|---:|
| Direct controls | 0.859 | 0.073 | 2.08 | 28.4% |
| Add panel summaries | 0.879 | 0.039 | 1.33 | 19.5% |
| Add observed spectrum | 0.887 | 0.040 | 1.10 | 23.5% |
| Add perturbation spectrum too | 0.886 | 0.036 | 1.12 | 27.5% |

Each fold excludes the entire target dataset, including all sibling banks and arms. Training and reporting give each dataset equal weight, divided among its parents and then its continuations. One-class outcomes remain in the [per-arm results](../docs/atg/origins/forecast-predictions.tsv) and are omitted from discrimination averages. Four datasets contribute to each payment column. In particular, neither d4 horizon activated a previously unpaid eligible row. The [complete comparisons](../docs/atg/origins/forecast-summary.tsv) include raw violation, degree and an exploratory decomposition of changes across eight ordered slices of each append stream. Append order is a proxy for age. The archives do not preserve a time stamp for every row. That last decomposition reduced new paid support reach to 10.4%.

## Excluding an earlier assignment

Three parents carried one full point each. Every earlier inequality was rechecked with integer arithmetic. The target here is a **new support violating the old point**. Thousands of such supports can eliminate the same assignment. Excluding that one point does not exclude every solution at its score. Site-only hints have a separate target and never count as a full exclusion.

| Mean share of new excluding supports touched | d10 | d7 |
|---|---:|---:|
| Uniform 32 columns, analytical expectation | 40.93% | 9.08% |
| Direct controls | 16.83% | 0.34% |
| Panel summaries | 63.46% | 0.34% |
| Both spectra | 66.46% | 0.34% |
| First 32 eligible columns | 77.54% | 13.60% |
| Uniform 32 eligible sites | 76.05% | 14.81% |
| First 16 sites, then 16 different sites by direct controls | 84.98% | 12.57% |
| First 16 sites, then 16 different sites by both spectra | 85.40% | 12.57% |

All raw violations tie at zero on a surviving point. The literal tie order selects sites first. On d10 only 312 of 1,085 eligible columns were sites. Restricting random choice to them recovered most of the apparent gain. The [site and occurrence controls](../docs/atg/origins/forecast-groups.tsv) were added after the pilot. With a fixed site quota, the spectral margin over the corresponding direct mixture is 0.42 percentage points on one parent and zero on the reverse transfer. The five d7b arms even end on identical state bytes. A useful next test would reserve separate site and occurrence quotas, predict *distinct* newly defeated assignments under a fixed generation budget and measure realized proof work.

## Independent R12 continuation check

The retained d1 and d3 portfolio and ordinary controls start from later checkpoints. The `future_` rows use the R11 coefficients for the held-out dataset. No R12 label enters a fit or the preceding tables.

| Later checkpoint | Old activations visible / total | New paid rows visible / total | New paid incidences | Payment AUC, direct → observed spectrum | First 32 hits, direct → observed spectrum |
|---|---:|---:|---:|---:|---:|
| d1 portfolios | 4 / 20 | 1 / 8 | 6 | 0.916 → 0.935 | 0 → 0 |
| d1 control | 4 / 12 | 1 / 2 | 1 | 0.924 → 0.950 | 0 → 0 |
| d3 portfolios | 4 / 25 | 1 / 69 | 67 | 0.865 → 0.915 | 0 → 0 |
| d3 control | 5 / 23 | 1 / 17 | 16 | 0.959 → 0.959 | 2 → 2 |

**The main limitation is observability.** The [eligibility audit](../docs/atg/origins/forecast-eligibility.tsv) counts new paid row ordinals, including repeated supports. The d3 portfolio raised the checked bound from 7,918 to 7,928 while only one of 69 newly added paid rows could be evaluated from the eight saved site hints. The 67 paid incidences all needed private occurrence coordinates. The AUC measures only the visible subset. Save several full fractional covers and integer challengers per partition, plus the dependency lists of paid cuts. That would let the next model predict the payments actually seen in the wide incidence search.

## Method and cost

The [extractor](benchmark-r12-forecast-export.cpp) links against the archived R11 native reader and stops immediately after it reconstructs the bank and checks the payment slate. Closed d7 endpoints skip normal discovery loading, so the reader reconstructs those child states against the verified open parent's premises. The [analysis](benchmark-r12-forecast.cpp) checks every earlier coefficient, divisor and right-hand side after shifting cut ordinals past new primitives. Only rows with all coordinates observed enter a panel. Parent features are built before reading child payments.

Direct controls include width, support degree, row type, payment, activity, binding, ordinal and the last stored margin. The panel adds statistics over the available assignments and eight deterministic perturbations. Each perturbation decreases positive coordinates in a different hash bucket by one, clipped at zero. For each panel separately the analyzer removes the direct controls from the matrix of log-one-plus positive normalized violations and diagonalizes its small column Gram matrix. It uses leading amplitude, remaining energy, leverage and retained energy fraction. On a single feasible point the observed violation matrix is zero. Only the perturbations can provide a nonzero spectral signal. These are sensitivity probes. The held-out ranking uses class-balanced ridge regression with penalty 0.1 and parent-local standardization. The scores are not calibrated probabilities.

The 22 R11 continuations consumed 1,107,267,818,382 production units plus 14,388,143,871 verification units. The four R12 continuations added 233,711,596,910 and 3,934,797,272 respectively. These exclude prefix acquisition and standalone replay. Reconstructing the 31 distinct states cost 60,123,655,930 native load units and about 999 CPU seconds including intake, counting one successful extraction per state. Analysis took 35.0 seconds wall time and 337 MiB peak RSS. The three decompositions together took 1.58 seconds, included in that total. The machine was shared. These figures do not estimate the cost of online generation.

## Reproduce

Use the original R11 archive with its verified Ninja build, GNU linker and original compiler paths. The analyzer uses a host C++20 compiler. The [driver](benchmark-r12-forecast.sh) reads frozen inputs only. Each optional TSV row gives a unique name, dataset, absolute parent directory and absolute child directory. Prefix external checks with `future_` to exclude them from training and R11 summaries. Leave out the final TSV argument for the R11-only replication.

~~~bash
A=$HOME/github/ogi-phylo-results
U=$A/larch3-activation.r4byyuCr
R=$A/larch3-r12.SDetaCcP
T=$(mktemp -d)
for id in d1 d3; do
    base=$R/portfolio/trials/$id/retained
    for arm in portfolios control; do
        printf 'future_%s_%s\t%s\t%s\t%s\n' "$id" "$arm" "$id" "$base/seed" "$base/$arm/run"
    done
done > "$T/future.tsv"
publication/benchmark-r12-forecast.sh "$U" "$T/panel" "$T/future.tsv"
publication/benchmark-r12-forecast-score.sh "$T/panel" "$T/report"
(cd "$T/report" && sha256sum --quiet -c results.sha256)
audit=$PWD/publication/benchmark-r12-forecast-audit.awk
(cd "$T/report" && awk -f "$audit" panel.tsv) | cmp - docs/atg/origins/forecast-eligibility.tsv
publication/benchmark-r12-forecast.test.sh
~~~

The [archive](../../ogi-phylo-results/larch3-r12.SDetaCcP/forecast/) includes extraction costs, fitted coefficients, ranked ordinals and eligibility-stratified results in `report/pools.tsv`. An optional `FORECAST_CACHE` can point at a previous extracted panel with an identical reader and matching checksums. Reused snapshots retain their original charges. The [tests](benchmark-r12-forecast.test.sh) check holdout isolation, changing cut ordinals, support coverage, stale assignments and altered prefixes.
