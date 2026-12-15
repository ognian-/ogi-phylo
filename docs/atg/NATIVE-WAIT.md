# Choosing when to change the grammar

[CLI examples](../../README.public.md#delay-a-producer-or-buy-a-measurement-selectively) · [Held decisions](wait_results.md) · [What happens to earlier gains](wait_watch.md) · [Exhaustive qualification](wait_oracle.md) · [Historical donors](wait_frozen.md) · [Previous rank comparison](rank_results.md)

Each extension is opt-in. The scheduled actions work on the committed shared grammar. A candidate still has to pass the ordinary literal checks, writer admission and any independently verified proof attempt. A schedule, contact filter or rank observation alone cannot exclude a cheaper topology.

## Delay one search slice

The [native scheduler](../../src/larch3_joint_route.cpp) supports the following five fixed trajectories, in model order.

| Schedule | First eligible slice | Subsequent eligible slices |
|---|---|---|
| `wide` | Wide expansion | Wide expansion |
| `exchange` | Unrestricted donor union | Unrestricted donor union |
| `abstain` | Skip strict producer | Skip strict producer |
| `wait-wide` | Skip strict producer | Wide expansion |
| `wait-exchange` | Skip strict producer | Unrestricted donor union |

Skipping leaves a named request, writer activity, a normal search and proof attempts available. A producer can be skipped entirely if the remaining budget is spent, the proof closes, or the run ends before a second eligible decision. The first choice fixes the schedule. The [controller](../../src/larch3_joint.cpp) reads the current committed snapshot for every subsequent call. A repeated method at an unchanged owner and grammar generation still has the ordinary duplicate guard.

All five support both unmeasured and measured controls. Setting `--rank-work N` buys a first measurement out of `--route-work`. A waiting schedule carries no chart row IDs or cached numerical prices into the next generation. Only a wide call at the same fork can reuse the measured chart prefix.

### Following named contacts

For fixed measured controls with at least two rounds, `--rank-watch` also buys a second observation at the next eligible decision if the first completed. This is diagnostic. Its cost still changes how much work remains. The per-observation maximum is the lesser of N and the lifetime remainder after ordinary decision work. Both observations are included in `RESULT.rank_work`, a component of decision work.

The [watch](../../src/larch3_root_watch.cpp) keeps the first hub followed by its panel in fixed order. A successful pilot without a hub fixes an empty panel. A 128-bit fingerprint identifies the named parent partition, child cover and child partition using the existing lineage machinery. The second observation looks up those keys in the live grammar, independently of its new panel. Fingerprints are advisory. A local mark ID is valid only for the chart that assigned it.

| Status | Meaning for optional pricing |
|---|---|
| `missing` | The adjacency is still purchasable. Reprice its current mark. |
| `present` | The adjacency is installed. Adding it yields zero extra gain. |
| `absent` | The required structural context could not be located. Leave the gain unknown. |
| `ambiguous` | The identity is not unique. Leave the gain unknown. |

In each chart let C(S) be the minimum coherent TOTAL over derivations using a subset of the missing contacts in S. Reprice singleton gain C(∅) − C(i) and conditional gain C(h) − C(h,i) against the original hub h. An already installed hub behaves like an empty permission set. The change counters use only values known at both times. The native rank at time two refers to its freshly selected panel. [Independent analysis](wait_watch.md) also reconstructed the full old-panel matrix at time two. Incomplete watches expose their work and status without supplying partial observations to the controller.

## Estimate the value of waiting

The [five-action token](../../src/larch3_joint_rank.cpp) uses `r2,margin` followed by five rows in the order above. Each row has an unsigned estimated remaining cost, signed intercept and 48 signed coefficients in the [original feature order](NATIVE-RANK.md#decision-contract). Abstention costs zero to select. Margin and coefficient magnitudes are bounded by one billion. The controller filters by remaining work after measurement, prefers the earlier active row on ties and requires strict improvement over abstention plus the margin. Existing `r1` tokens retain their three rows.

The [experimental fit](wait_fit.py) trains on final verified gap plus 0.2 per million producer work units, measured relative to abstention. Each producer's comparison with its own delayed version is a separate target. For producer p and direct fit u, the spectral correction changes only timing within the pair.

~~~text
u'(p now)  = u(p now)  − e(p)/2
u'(p wait) = u(p wait) + e(p)/2
~~~

For each of six family-balanced folds, fit both the delay advantages and six spectral channels from the first 42 direct features on the other folds. Regress the held residual advantages on held residual channels, using a separate output for each producer. For deployment, project the six channels on the direct features using the full training split. Apply the residual slopes to the new spectral innovation, giving e(p). No innovation means zero correction. Fold and projection fitting use standardized ridge regression with free intercept and slope penalty 0.25 times training size. The final linear map is collapsed into the token on a common integer scale. A shuffled control permutes spectral training rows together within family before residualization.

## Buy information selectively

With `--route rank --route-model r2,...`, the optional `--rank-gate g1,...` can skip the entire pilot, including grammar construction. The token consists of `g1,threshold` and five rows containing cost, intercept and 12 slopes. The [ordinary decision features](NATIVE-ROUTE.md#online-and-fitted-policies) are available before buying the chart. The gate uses the existing decision reserve for six dot products. The measured branch reserves the same fixed assembly and recording work as the matched paid controls.

* Score affordable schedules under the current allowance. Resolve ties by row order including the abstention row.
* Buy if the best score minus the second best is at most the threshold. A threshold of −1 never buys. The maximum, 10¹⁸, always buys and is the recorded separation when only abstention is feasible.
* Otherwise execute the cheap winner directly. A skipped gate leaves no rank record. The first route event records the five gate scores, choice, available work, estimated cost, threshold, difference and purchase decision.
* If the attempted pilot hits a cap, retain the cheap choice only when its estimated cost still fits. Otherwise abstain. A fully spent allowance ends routing. No partial observation supplies a model score.

The cheap fit uses five **unprobed** trajectories per founder. The paid fit uses five matched trajectories with measurement. Using separate targets accounts for searches displaced by a measurement. The work estimate for each producer is the rounded median remaining trajectory charge after the initial decision. The screen threshold is the lower third of the affordable score differences in training. It is an experimental setting.

## Discover contacts the positive panel excludes

[Native discovery](../../src/larch3_root_neutral.cpp) runs as a separate strict producer with `--route discover`, or as a frozen `--root-repair`. Both require `--neutral-mode`. A base chart computes the best reply with up to two contacts and preserves its layout. The [interaction rule](NATIVE-RANK.md#a-bounded-signed-operator) picks an optional hub. Three policies decide which other contacts receive exact joint pricing.

* `positive` keeps the largest positive conditional gains.
* `slots` makes up to two places available for zero conditional gains from distinct slots outside the hub slot. It prefers the hub's parent, then a slot unused by retained positive contacts, then a smaller ID. At capacity this can displace useful contacts.
* `random` reserves the same number of places. It uses a seeded hash of neutral IDs without slot preferences.

The incremental chart permits any subset of up to three panel members, with or without the hub. Zero conditional gain is defined for optional permissions. Forcing the same contact could be expensive. The base layout survives ties. The panel width ranges from 2 to 12 and defaults to 8.

### Independent flat triples

Even a hub-free chart can contain improvements that require three contacts. The independent pass checks up to N triples whose singletons and three pairs all have optional price C(∅). Set N with `--neutral-triples`, default 4, range 0–64. Within a slot it takes the lowest eligible ID. It visits distinct slots under one parent first, ordered by unmarked root cost and parent ID, then mixed parents. The total candidate scan is capped at 64 + 128N. A paid triple opens exactly those three permissions, and may leave any of them unused.

With `--neutral-rotate`, each same-parent slot triple can also try additional flat children. Visit one child assignment per slot triple, then cycle over the remaining assignments at that parent in lexicographic order. Recheck all three pairs on every visit. Linked successor lists and a bounded set of active cursors avoid materializing the Cartesian products. Rotation requires N greater than zero.

The solver shares product, row, memory, deadline and work limits across these extensions. Each temporary expansion releases its response IDs after traceback. A publication reserve protects the best completed layout when optional pricing hits its cap. If even the underlying chart or final verification cannot complete, the normal resource stop applies. The shared writer receives only a strict, verified candidate. The [lineage reader](temporal_lineage.py) checks schedule continuity, gate scores, charges, contact transitions, panel accounting and winner metadata. The [enumeration](wait_oracle.md) separately checks prices and actual named TREE witnesses.
