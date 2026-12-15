# Joint proof allocation, cutoff scheduling and delayed partner prediction

This phase builds on [grammar access and directed discovery](NATIVE-DIRECTED.md). It asks when to spend a proof, what to test inside it and which newly available contacts will still be useful after a grammar change. See [measurements and limitations](obligation_results.md). All new controls are opt-in.

## Use a single shared writer

```sh
larch3 joint --shared-grammar --source A.pb --donor B.pb --donor C.pb \
  --out reserved --rounds 4 --slice-jobs 1 --search-seconds 16 --seconds 120 \
  --proof-candidates 0 --route exchange --route-work 12000000 \
  --access-screen --access-request-only --access-rounds 1 --access-panel 40 \
  --access-work 3000000 --post-request single \
  --proof-work 5000000 --proof-total-work 30000000 \
  --verify-total-work 7500000 --proof-reserve
```

These small synthetic-study limits are examples. Use a new directory. Exit 0 means verified optimum, 3 means bounded or unresolved and 2 means invalid input or failure. Replay the exported evidence with the installed `larch3_joint_replay.py reserved --larch3 /path/to/larch3`.

Exchange prices the full current grammar. A named request can subsequently introduce a different root and missing edges. The access call in the first round measures the optional contact envelope after that request. A strict singleton must pass traceback, independent literal checking and ordinary writer admission. The controller takes the next proof's source from the current committed snapshot. A checked TREE can be a better witness even when a writer admission is pending. No treatment turns a grammar minimum into an all-topology lower bound.

Omit `--post-request single` to pay for observation only. Remove the access switches too for ordinary exchange. For the other producer use `--route discover --neutral-mode slots` with the study's options in [the driver](obligation_trials.py). Omit `--proof-reserve` to process each proof immediately while its pools allow.

## Two lifetime pools

The [controller](../../src/larch3_joint.cpp) accepts either or both positive finite totals with ordinary joint runs. The per-attempt production and replay limits still apply. The defaults preserve the earlier per-attempt behavior.

* `--proof-total-work` pays for fresh automatic production, including priority work and guidance. The production meter draws at most `--proof-work` on a call. Guidance draws from the remaining balance after actual production, up to 2 billion units. An unverified attempt is charged too.
* `--verify-total-work` pays for native verification of these fresh proofs, at most `--verify-work` each. It is separate so production cannot consume the verifier's allowance.
* Prices imported from a prior and applied to guidance use `price_work`. Imported evidence and G4 have separate replay and production contracts. Routing, search, admission, intake, recovery, storage, output and external replay also remain separate. The counters limit charged units. They do not measure all CPU operations or constrain elapsed time on their own.

On a metered run, `proof` events record allowances and cumulative `fresh_proof_work`, `fresh_verify_work`. An exactly exhausted pool yields a `proof_skip` without creating an evidence directory. A positive remainder may still be too small to complete a stage. Only a verified replay can update an endpoint or supply a guide. `RESULT.json` reports cumulative work, `proof_skips`, the certified interval when available and `best_checked.TOTAL`. A positive difference between certified upper and checked TOTAL measures how far certification trails the current literal. A stronger score-only certificate can instead produce a negative difference.

### Hold work for a last attempt

`--proof-reserve` requires both total caps, a shared grammar and at least one requested search round. The first fresh attempt runs normally. For each later request let P be the per-call production limit and V the maximum fresh native replay charge seen so far, including unresolved calls. The controller estimates a future replay by

$$
R=\min(\text{verify limit per call},\max(1,\lceil 5V/4\rceil)).
$$

If the remaining pools cover at least 2P and 2R, the current attempt may spend from the balances above P and R. Otherwise it records `proof_defer`, including which pool triggered the decision. Deferred attempts create no proof directory, claim no endpoint and supply no fresh guide. Search may proceed. The balances cannot grow, so alternative probes stop after a deferral. On normal loop exit, any deferrals trigger at most one `final` proof on the best checked literal and current grammar if time remains and the interval is open. It draws against the full remaining pools and needs no guide. See `proof_deferrals`, `production_reserve` and `verification_reserve` in the output.

The 25% margin is a heuristic. There is no guaranteed fit, especially if the first replay exhausted its limit or a later grammar becomes much larger. The policy reserves work only. A deadline or resource failure can still prevent a last attempt. Time fields affect receipt byte length, hence small changes in verification charge across runs. Holdback can also withhold a guide or an improved cutoff that would change subsequent search.

## Schedule outstanding cutoff tests

On a guided shared proof, `--proof-priority obligation` retains ordinary cut nomination and mask offsets. The earlier `changed` policy alters nominations based on the previous grammar. The new policy works from the first proof. Its [bounded state](../../src/topology_certify_reprice.hpp) lives only inside one proof and has one row per nominated grammar cut. An advisory pair probe seeds each completed row. Later completed presence and omission tests refresh its prices and measured pair cost. Prices saturate at the tested threshold plus one. No state is carried across independent proofs.

For the current exclusion target K and measured arm prices a and b, define p and q as the nonnegative shortfalls from K+1. The [scheduler](../../src/topology_certify_reprice.cpp) orders by decreasing

$$
\frac{\left\lfloor 4s/(1+p+q)\right\rfloor+
      \left\lfloor s/(1+\min(p,q))\right\rfloor}
     {\max(1,\text{last paired pricing work})},\qquad s=2^{20}.
$$

The first term favors excluding both arms. The second favors a forced decision in the current scope. This estimates progress per unit of producer work. It has no direct estimate of the future verifier charge for an individual cut. Cross-products use 128-bit arithmetic, and ties keep their original order. Unmeasured, resolved and other candidates keep their positions. Measured candidates exchange positions only within equal residual-priority and scaffold-width tiers. `obligation-shuffle` uses a seeded hash within those same tiers. Both pay the same bounded sorting allowance for a given slate, plus metered scope comparisons and observations. Subsequent admissions can change the next slate and actual total expense.

The ordinary test always reprices both arms under its current premises. An exclusion is global only when the verified proof covers every case. The diagnostic estimates, order, counts and grammar sidecars add no premises. In particular, a completed measurement can precede an interruption of the receipt that would have used it.

In `LEDGER.jsonl`, `proof_priority.work` measures external nomination work. Obligation ranking is internal, so `proof_priority.obligation.work` is already included in production. `rounds` counts completed ranking passes, `competitive` counts passes with a choice and `reordered` counts passes that moved cuts. `feedback` counts visits using a later measurement. `complete` indicates a completed ordering pass, even if it had no competitors. Check `verified` separately. [Lineage export](temporal_lineage.py) includes `priorities.tsv`, `obligations.tsv` and `first_queue.tsv`. Each queue row gives the prior cut at the position and the cut now selected, with the selected cut's tier, score, price pair and cost.

## Test temporal predictions outside the proof loop

The [overlap generator](overlap_trials.md) provides nested parsimony grammars with named contacts. The [forecast reader](overlap_geometry.py) uses two observed stages to rank the next partner y of each contact x. The response is the next optional gain C(x) − C(x,y). The costs at a stage come from minima over complete coherent derivations. Different minima can have different witnesses. An edge in the resulting graph cannot certify a jointly realizable bundle.

Features progress from price history through direct graph measurements, the first correction and a filtered local edge response. Prices, residualization and held labels are separated by founder. The spectral analysis runs offline and has no effect on a native admission or a proof. Use unscreened measurements for root-specific histories. Screening may censor part of the very signal being tested.
