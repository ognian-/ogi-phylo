# Reusing proof and repair work as the grammar evolves

The [earlier implementation](NATIVE-FRONTIER.md) added compact cover receipts, a longer horizon and empirical repair gates. This phase separates a better witness from a stronger lower proof, prices the exact singleton objective with a reusable chart and studies the physical labels needed to realize a proposed action. The proof and repair changes run in native Larch3. The physical intervention generator and spectral models are offline research tools that submit actual native donors.

All additions are opt-in. The [integrated results](realize_results.md) include costs, failure cases and limitations. The [public command guide](../../README.public.md#refresh-an-improved-witness-and-reuse-singleton-charts) gives a combined example.

## Keep the lower proof and refresh the upper

```sh
larch3 joint --shared-grammar --source founder.pb --out refreshed \
  --rounds 16 --slice-jobs 1 --search-seconds 16 --seconds 420 \
  --proof-candidates 0 --proof-work 20000000 --proof-total-work 65000000 \
  --verify-work 1000000000 --verify-total-work 120000000 \
  --proof-reserve --proof-refresh --proof-compact
```

[The controller](../../src/larch3_joint.cpp) uses `--proof-refresh` only for a fresh attempt on the best literal when it already holds a verified lower and the literal improves the certified upper or supplies a missing upper. Imported receipts, G4 and alternative candidate probes retain their normal procedures. A tied candidate can still receive a full proof. With no verified lower, a refresh cannot rescue an expensive first replay. The first attempt may benefit from `--proof-compact` independently.

[The producer](../../src/larch3_topology_certify.cpp) stops after the observation census, reference and sample checks, route validation, witness pin and distinct-state lower. A refresh spends nothing on stronger lower discovery, grammar probes, cutoff ordering or shell construction. It skips source chart optimization. The resulting v2 receipt includes its own elementary lower and the actual TREE score including UA. A fresh verifier reloads the files, rechecks the basis and authorizes endpoints exactly as before. No receipt claims a floor copied from another proof.

The admissible interval is the maximum verified lower and minimum verified upper on the pinned problem. Their proof directory names can differ. The ledger records `refresh` and `previous_lower_proof`. The latter records provenance. Removing the earlier receipt removes its authority. `RESULT.json` reports `proof_refreshes` and `verified_refreshes`. Inspect `best_checked.TOTAL` separately. A stopped producer or verifier cannot turn a checked search result into a certified upper.

### Work reservation

The per-call and lifetime limits in [the proof scheduler](NATIVE-OBLIGATION.md) still apply. The reserve protects a full production allowance and the previous replay estimate. An ordinary intermediate proof still needs room for two passes. A refresh can use smaller excess balances above the holdback. After the first successful refresh, the controller expects at least its most recent measured production and replay costs, excluding optional guide work. If either excess falls short it defers. This is a scheduling prediction. The exact meters still decide how much may be spent.

At normal loop exit, deferrals release the reserve for a final attempt when the bracket is open. An unsuccessful refresh that leaves the upper behind the best checked literal can also trigger the final attempt, even if the intermediate pass used so little work that the controller never recorded a deferral. This fixed the [d9 budget boundary](realize_natural.md). The final pass can still expire. A held balance reserves no wall time.

### Carry constraints across trees

The [joint proof cycle](../../src/larch3_joint_proof.cpp) supports two independent guidance choices.

* `--proof-keep-guide` requires guided `--proof-compact`. It writes the shorter sufficient receipt and its diagnostics first. The advisory ranker can then read the original structural rows while the producer still owns them. Replay only sees the published proof. This lets a cheap receipt coexist with the original move ordering.
* `--proof-refresh-guide` requires guided `--proof-refresh`. When a full proof supplies structural guidance, it may retain the partition of original columns, rank constraints and conflict clauses. The copy is limited to 16 MiB and at most half the free retained allowance. No old graph, witness score, cutoff state or ranking vector is reused. A failed replay discards its provisional capture.

[Repricing](../../src/larch3_joint_guidance.cpp) compares both the observation and reference hashes, recounts the new witness by original column, recomputes block excess above intrinsic floors and re-evaluates rank and clause pressure. A changed literal therefore gets new priorities. Optional verified prior weights are applied afterwards. A missing bank, interrupted ranking or zero vector yields no active guide. Losing a guide does not invalidate a successfully replayed witness. No priority from an unverified pass can steer search.

The event field `guide_cache_work` is part of `guide_work`, which is charged to lifetime production. The fields `guide_cached`, `guide_cache_bytes`, `refreshed_guide` and `guide_origin` distinguish building, retaining and successfully using the partition. `refreshed_guides` counts newly active vectors. A later request can supersede a guide before any search uses it. See [the child-job audit](realize_reguide.md).

## Safely screen a single optional contact

```sh
larch3 joint --shared-grammar --source A.pb --donor B.pb --out repairs \
  --rounds 6 --slice-jobs 1 --route exchange --route-work 300000000 \
  --access-screen --access-request-only --post-request single \
  --access-work 30000000 --access-incremental
```

Use `--access-singleton` for the cold control. Both modes require the screened request-only single settings and exclude heuristic gates. They remove degree-two products, pair scratch and pair prices. The envelope and root curves contain only zero and at most one optional contact. The panel limits diagnostics. A winner outside the displayed panel still competes.

For a fixed top production $r$ and a forced contact $e$, sum each site's cheapest compatible cost over the all-open grammar with $e$ forced. Each site can independently choose its other productions. Every coherent derivation using $e$ under $r$ is feasible for every one of these site problems. Their weighted sum therefore lower-bounds the TOTAL of every such derivation. The same argument without the forced edge supplies a cheaper root test. The fixed-reference edge participates in both calculations.

The [screen](../../src/larch3_root_screen.cpp) may discard a contact only if no reachable root has a forced relaxation strictly below the checked incumbent. The unmarked menu contains the incumbent, so this preserves the optional optimum and every possible strict winner. Root-specific prices affected by omitted contacts remain censored. The [chart](../../src/larch3_root_chart.cpp) still resolves a single coherent derivation and the [publication path](../../src/larch3_root_access.cpp) independently assigns states and verifies the literal. This argument applies to the measured grammar only. It gives no all-topology lower bound.

### Rebind a previous chart

1. Keep at most one completed bank within the shared session. Compare reference states, named ranks and full sparse leaf masks. Map productions bottom-up using slot boundaries, ordered alternatives, child identities and installed or missing status. Hashes choose a bucket and complete comparisons decide equality.
2. Reuse an identical root's relaxation and forced prices only with the required stored coverage. A formerly excluded root that becomes live must be recomputed if forced prices were missing. Rebuild the union of surviving marks at the new threshold. New root contexts can make an old contact valuable.
3. Reuse a response set only when its eligibility bits match and all enabled children are clean. Rebind contact IDs, row masks and child traceback offsets. Recompute the root cost including UA. Changed ancestors pay for fresh products. A width, row, memory, work or time stop cannot authorize an incomplete chart.
4. A retained chart is limited to 16 MiB with at most 4 MiB for dense root by contact prices. Charge all lookups, copies and trace work. After pricing, reserve estimated work for the trace and, for a winner, independent assignment and verification. Skip the optional cache copy if it does not fit. The attempt can still finish. The next comparison without a bank is cold. A failed access invalidates prior state.

The `access` event and trace expose `reused_roots`, `reused_nodes`, `reused_rows`, `invalidated`, `cache_bytes` and `cache_work`. These costs are already included in screening and chart work. [Lineage export](temporal_lineage.py) checks both curve formats, cache accounting, guide provenance and proof endpoints. The [public regression](../../tests/topology_certify/realize.py) covers independent enumeration, interrupted proofs and chart publication, repricing, swapped witnesses and both replay caps.
