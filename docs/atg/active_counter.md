# Pricing only the active inequalities

On d1 the compact solver reduced native work by **19.3%** and retained the verified bound of **11,015**. Its raw charge was 0.073 lower than the full run. Two distinct effects account for this difference. Rows absent from the final fit had value, and different prices during the search had also changed the rows that were discovered.

[Native projection](../../src/topology_certify_active.cpp) · [Basis transfer](memory_carry.md) · [Tests](../../tests/topology_certify/active.cpp) · [Matched experiment](active_counter.py)

## What changes in a refit

The complete bank remains available for discovery, exact challengers, cut dependencies, export and proof replay. The simplex sees a temporary row subset in the same order, with the original site and occurrence columns. Incoming weights and named basis rows are protected. The mapping protects zero-mass decisions and translates old cut ordinals past any newly inserted primitives. All selections and carry entries return to full coordinates. Every positive result passes an additional exact packing check against the complete bank before the modular test.

A removed row can be the only difference between two capacity columns, or contain the last positive coefficient of an old basic slack. The [compressor](../../src/topology_certify_repack.cpp) preserves one distinct slot for each representative of the carried inverse, even after its last supporting term disappears. Unpinned copies can still merge. Numerical or stale-state failures retain the ordinary restart path. The unit test covers signed suppliers, a zero-valued basic variable becoming productive, collapsed slack columns, stale ordinals and exhaustion during full replay.

The numerical dual has the full column dimension. Its feasibility and the convergence counter refer to the current subset. A dormant row can still have positive reduced cost. The full-bank replay certifies the achieved charge independently of convergence.

## Matched d1 trials

The first fit uses all 17,761 starting inequalities, the same [1,190-index restart](reach_counter.md), carried bases and Devex as in the previous experiment. Two rounds each request 32 modular cuts and 64 short projections. Every trajectory ends with 17,953 stored rows. Each compact trajectory prices only the retained rows and new arrivals at the next fit. Reactivation adds at most one extra solve per round on the largest normalized violations. The last arm can restore every currently violated row.

| Mode | Fits | Restored rows | Final active | Pivots | Native work, billions | Checked charge | Numerical full-bank optimum |
|---|---:|---:|---:|---:|---:|---:|---:|
| [Full](../../../ogi-phylo-results/atg-active.yHXtlBEJ/counter/run/d1/full/result.json) | 3 | — | 17,953 | 1,385 | 5.133 | 11,014.156181 | 11,014.156188 |
| [Compact](../../../ogi-phylo-results/atg-active.yHXtlBEJ/counter/run/d1/compact/result.json) | 3 | 0 | 1,398 | 1,268 | 4.142 | 11,014.083336 | 11,014.105133 |
| [Restore 64](../../../ogi-phylo-results/atg-active.yHXtlBEJ/counter/run/d1/restore/result.json) | 5 | 128 | 1,433 | 1,334 | 5.765 | 11,014.099465 | 11,014.105133 |
| [Restore all visible](../../../ogi-phylo-results/atg-active.yHXtlBEJ/counter/run/d1/exhaust/result.json) | 5 | 180 | 1,428 | 1,344 | 5.642 | 11,014.104020 | 11,014.105133 |

All fits converged with no carry fallback. Each output independently replayed and passed a separate arithmetic audit. All started with an 11,006 premise. None surpassed the 11,015 register. The final column is a floating LP diagnostic on each trajectory's own bank. The external solves are excluded from native work. They show that even a complete refit cannot be expected to recover the full trajectory from these compact catalogs.

## How long can useful rows remain unpaid?

The [frozen-bank study](active_counter_face.py) fixes the compact run's terminal catalog. Starting from its final 1,398 active rows, minimize the cover cost afresh. At each step add the 64 largest positive normalized deficits among the dormant rows and refit. Use a single compression of the complete columns throughout. The [first eleven batches](../../../ogi-phylo-results/atg-active.yHXtlBEJ/counter/run/d1/compact/face.json) added 704 rows without improving the LP value at tolerance 1e−7. The twelfth gave the first increase. At 2,305 rows the sixteenth batch recovered the full value. Seven positive deficits remained on the particular cover returned by that solve. Point violations alone were a poor measure of remaining objective error.

For each dormant inequality let its scale be the largest absolute integer coefficient. Minimize the maximum scaled deficit over the active optimal covering face, allowing 1e−7 objective tolerance. The minimum was **0.107781** on the compact bank. Thus even before the first unsuccessful batch, the numerical face calculation identified a joint obstruction. These diagnostics use single-threaded dual simplex and check primal feasibility, dual feasibility and the objective gap within 1e−6. They give no exact proof credit.

### A smaller batch from the entire optimal face

The [next diagnostic](active_counter_margin.py) extracts the dormant rows with positive dual multipliers above 1e−10 in that minimax LP. Add these rows to the working set, refit, then repeat. In exact arithmetic a positive dual objective separates the active face using just its positive support. The thresholded numerical version needs a refit to check each gain.

On the [compact trajectory](../../../ogi-phylo-results/atg-active.yHXtlBEJ/counter/run/d1/compact/margin.json) this selected **18 rows over 16 batches**, recovering the same 11,014.105133 numerical optimum as 907 added by direct batches of 64. Every batch gave a strict gain above 1e−7. On the very same 16 snapshots, the equally sized one- or two-row batches with largest normalized deficits gave **zero** strict gains. Each of the two joint selections included a row that was unviolated at the particular covering point. Those controls reset to the face-directed trajectory after each comparison.

After [restore 64](../../../ogi-phylo-results/atg-active.yHXtlBEJ/counter/run/d1/restore/margin.json) the same policy recovered the full value in six single-row batches, compared with 866 additions over 14 direct rounds. After [restoring all visible](../../../ogi-phylo-results/atg-active.yHXtlBEJ/counter/run/d1/exhaust/margin.json) it needed four single rows, compared with 619 additions over ten direct rounds. Across these three related trajectories all 26 face-based batches gained value. No matched-size direct control gained value.

The minimax calculation uses the entire dormant catalog and an additional LP per step. This is a retrospective test of *which rows to keep* and identifies a small target set for future forecasting. It does not show a runtime advantage. A useful next test would shortlist the normalized constraints by historical signed margins and contact patterns, then ask how often the cheaper restricted game finds these separating sets. Keep a full-face adversary as the final check.

## Connector-aware exchanges

The subsequent [exchange producer](../../src/topology_certify_growth.cpp) accepts paid diversity and connector projections as anchors. With connector probes enabled it considers one deletion or one addition before applying the ordinary distinct-word filter, including supports with zero distinct-word excess. Insertions use the cheapest representative of each canonical nonconstant pattern. The cap counts attempted connector evaluations per pass. The metered count and metric routines supply the larger floor, then the producer subtracts the singleton floors. Only a strictly violated projection is offered. A stronger debit uses the connector kind. The [regression](../../tests/topology_certify/probe.cpp) uses words 000, 001, 110 and 111. Their distinct-word floor is three, but joining the two unit pairs costs at least four. These probes were separate from the matched d1 experiment.

## Reproduction

Use the sibling archives. The first command checks the archived runs, index pins, cut closure, independent verifier and numerical reports. Remove the check flags and use a new directory to regenerate. The floating diagnostics depend on solver tie choices.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
Q=$(realpath ../ogi-phylo-results/atg-reach.AOhb4FEy)
U=$(realpath ../ogi-phylo-results/atg-active.yHXtlBEJ)
R=$U/counter/run
python -B docs/atg/active_counter.py "$Q" "$U/pinned/install/bin/larch3" "$R" full compact restore exhaust --check
python -B docs/atg/active_counter_face.py "$R" full compact restore exhaust --check
python -B docs/atg/active_counter_margin.py "$R" compact restore exhaust --check
~~~
