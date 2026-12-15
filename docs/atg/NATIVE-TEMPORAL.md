# Temporal steering in the shared grammar

[Public commands](../../README.public.md#steer-expansion-with-grammar-history) · [Earlier four-round results](../../../ogi-phylo-results/atg-time.45BHtNrs/README.md) · [Exact retention experiment](temporal_probes.md) · [Historical donors](temporal_frozen.md) · [Predictive trials](temporal_results.md) · [Archive](../../../ogi-phylo-results/atg-temporal.CjBMtnKj/)

**Keep these experiments opt-in.** Implementation `475b2f8` makes two decisions. Which extra contacts deserve a place in the conditional chart? When that chart improves the immediate tree, should the writer receive it or the original first-pass tree? The native controller measures the first decision before the conditional chart and the second after traceback. It still submits at most one checked tree per root call. Neither decision supplies a certificate.

[The retention extension](NATIVE-RETENTION.md) now supports a third decision. Which verified tied tree should the grammar acquire before the next request? It has its own chronological state and separately trained predictor.

## T0. Identify the same opportunity across generations

A local mark number belongs to one grammar. A missing contact can be renumbered, become an ordinary supported edge, disappear, or return. The [lineage catalog](../../src/larch3_root_lineage.cpp) fingerprints each adjacency by its parent partition, named slot cover and child partition. The two 64-bit lanes use bytewise terminal ranks on the same checked basis. Covers are accumulated bottom up. Changing a descendant resolution preserves its ancestral cover. Compare keys only within the same observation and reference basis. Hash agreement grants scheduling information only. It never establishes membership, availability, a cache hit on a numerical price or a global bound.

The [bank](../../src/larch3_root_history.cpp) records up to 32,768 contacts in the controller's existing retained allowance. For each missing mark it retrieves prior exposure, age, enabling and displacement magnitudes, paid attempts and transitions to a supported edge. It favors recent contacts at capacity. Age counts completed observations since the last changed evidence. The two magnitudes decay by one binary shift per four observations. A changed signature incorporates the new extrema and at least half the aged previous extrema. A signature includes **partner count**. Changing the number of partners can refresh all the rows while the two extrema stay constant. Attempts record completed menu selections. Supported contacts remain tracked. Sixteen missed observations expire an entry. The current controller permits at most eight rounds. These are engineering defaults for investigation.

Updates are staged. A failed solve, including a failure to write or verify its tree, discards staged memory. A successful no-gain call can still update it. `temporal.adopted` counts previously tracked contacts now supported anywhere in the pooled inputs on this call. Repeated observations of one such edge contribute repeatedly to the panel sum. A new process starts cold even after a grammar restore. The trace is an audit stream, never an input granting rights.

For an earlier observation on the first round, give `--root-prefix-work N` with at least two donors. When the writer reaches the penultimate donor in the normal admission sequence it observes that committed grammar and its own checked witness. Earlier visibility of the last donor in the intake pool cannot change this measurement. A prefix never publishes a tree. The `root_prefix` event uses `root-prefix.json`. A prefix cap can leave an empty bank. A pending or exhausted writer or the large-grammar donor deferral can skip the observation altogether. Check for the event.

### Reconstruct a trajectory

~~~sh
Q=../ogi-phylo-results/atg-temporal.CjBMtnKj
run="$Q/sweep/operator/fresh5-000"
python3 -B tools/larch3_joint_replay.py "$run" --larch3 "$Q/install/bin/larch3"
python3 -B docs/atg/temporal_lineage.py "$run" --out "$(mktemp -d)/tables"
~~~

The [extractor](temporal_lineage.py) checks checkpoint transport, rebuilds history, checks features and decisions and links them to the subsequent admission, request, search and final price. It reads one detail file at a time. It checks consistency with a saved replay if available. The first command performs independent verification.

| Table | What to join |
|---|---|
| runs, events and snapshots | Observation and reference digests, epoch, parent commit, tree, proof and search sequence |
| calls | Gate and feature vector before adoption, measured work, failure and pending status, selected witness and downstream outcomes |
| contacts | Lineage, current mark, eligibility, prior measurements, menu selection, first and expanded membership |
| offers and probes | Common local marks, measured prices including UA, forecasts and optional four-corner calculations |

Compare histories at the same fork. Features for a root decision end before the proposed admission. Never train on fields such as the next request price, future commit or final outcome as inputs. Missing or capped measurements are separate from ties. Work fields overlap. Prefix work has its own cap and is included in aggregate root work. Tick is earlier cumulative root work, including any prefix and preview. It is not a clock for all optimizer and proof work.

## T1. Price retention against identical future offers

Use a completed degree-two original chart with baseline $B=C(\varnothing)$. Here $C(U)$ is the cheapest complete tree over all roots when only the marks in $U$ are available. The optimizer may bypass any of these marks. [Native probes](../../src/larch3_root_probes.cpp) compute

$$
D(a,b)=C(a)+C(b)-B-C(a,b).
$$

Positive means the marginal benefit of granting $b$ increases when $a$ is retained. Negative means some savings overlap. Absence of a strict pair row is meaningful for these optional minima because chart dominance preserves an equally good or cheaper subset. For every pair outside the strict exceptions, $C(a,b)=\min(C(a),C(b))$, hence $D(a,b)=-\min(B-C(a),B-C(b))$. This gives exact counts and per-mark extrema without enumerating the full pair matrix. The bounded trace prioritizes strict pairs and samples controls. `--root-probes 0` disables pricing while history can still track exposure and attempts. A degree-one chart leaves pair prices unavailable.

A flat optional price does not establish that a tied tree actually uses the contact. [The independent experiment](temporal_probes.md) builds a real tied donor first, adds it, remaps the remaining marks, and recomputes the future prices. Across 1,235 donors there were 277 gains requiring two later offers jointly, invisible to either single future test. In the earlier case 57, retaining 21 or 26 recovers 53 to 52 despite both having zero pair signal. This experiment supplies the neutral donors explicitly. The standard writer still requires a strict improvement for root submission.

## T2. Control both the menu and the admission

**Menu.** `--root-order temporal` ranks remembered positive interactions against displacement, discounts benefit after repeated attempts and gives a small exploration credit to unseen contacts. Ties use direct incidence and then ID. If no eligible contact has a prior, ordering exactly follows direct. Standalone runs always begin this way.

**Admission.** Under `--temporal`, the [controller](../../src/larch3_joint.cpp) runs the existing named-request collection and selection on the common parent when the bound, owner and guidance allow it. It has at most one quarter of root work, limited also by request work. The [preview](../../src/larch3_joint_request.cpp) stops before the construction quote. It can be capped or return no nomination. No branch receives a preview proof. The actual request is priced later against the selected owner. Preview work counts inside each root allowance. `decision_work` is included in frontier work. Expansion, tracing, whole-tree export and writer verification still cost work even when a gate retains the first tree.

The [gate](../../src/larch3_root_temporal.cpp) can act only when the expanded chart has a strict improvement. Both layouts are available before the decision. `expand` keeps the improvement and `base` retains the first pass. `direction` accepts when the preview prefers absence or is unavailable. The temporal gate subtracts the reduction in UA from the immediate saving, flooring the result at zero. It adds the absent-branch advantage and remembered positive extrema on the winning support. It compares that total with the present-branch advantage and remembered displacement. A tie uses direction. These heuristic margins are advisory. A measured price is never replaced by a forecast.

## Predictive operator and interface

The [training implementation](temporal_operator.py) takes training examples from matched forks. One history index binds both alternatives and the subsequent measured trajectory. Here the four columns of $Y$ are signed differences between the base and expand checked totals at successive jobs. Positive favors expansion. The direct vector $D$ includes the current tree prices and request signal. Additional coordinates $X$ describe interactions and history.

| Native vector | Meaning in order |
|---|---|
| 0–4 | Unmarked price, first-pass gain, extra gain, first UA, expanded UA |
| 5–9 | Nomination available, prefers absence, absence advantage, presence advantage, position count |
| 10–11 | Seed and neighbor counts |
| 12–15 | Positive, negative, joint-only pair counts and first-pass truncation flag |
| 16–17 | Current enabled and displaced extrema summed over actual expanded marks |
| 18–22 | Previously seen marks, remembered enabling, displacement, attempts and age on that support |
| 23–27 | Matched marks, previously tracked supported edges, root call index, incumbent improvement since the last successful observation, prior root work in thousands |

For a completed conditional chart the 28 unsigned features are capped individually at one billion. `evaluated` distinguishes a contested fork. A no-seed or capped chart has no gate comparison. Use `temporal.candidate` for the conditional minimum and `temporal.chosen` for the action. The trace's `expansion.winner` indexes only a selected improvement.

Fit $D\rightarrow X$ and $D\rightarrow Y$ on grouped training folds and compute out-of-fold residuals. After centering and standardizing the residual predictors, let $Z$ be their design matrix, $R$ the centered response residual and $W$ normalized nonnegative exposure weights. Compute the leading singular directions of

$$
(Z^\top W Z+\lambda I)^{-1/2} Z^\top W R.
$$

Undo whitening after truncation. Refit the two direct regressions on the complete training partition. The prediction is the direct forecast plus the residual correction on $X-\widehat X(D)$. This is a reduced-rank ridge fit, implemented via the SVD of the weighted design. Raw coefficients for each horizon combine into a single intercept and 28 slopes. `export_model` chooses one horizon, rescales to a maximum magnitude of one billion and rounds to signed integers. The native dot product uses signed 128-bit arithmetic. A strictly positive result takes the expansion. Rounding can affect a near-zero decision. [Tests](temporal_operator_test.py) check quantization, disjoint founders, rank deficiency and an independent Cholesky implementation.

Only training and evaluation need NumPy. [The experiment](temporal_results.md) freezes the fourth-job policy before running its test founders. Its test data include just one prior donor observation at the decisive fork. Long-term memory and the influence of later contacts require a broader frontier study.
