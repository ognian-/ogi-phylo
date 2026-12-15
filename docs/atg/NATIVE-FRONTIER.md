# Spending work on a changing grammar

The [previous phase](NATIVE-OBLIGATION.md) introduced lifetime proof budgets, a final reserve and cutoff scheduling. This phase extends the shared run to 16 rounds, lets it decline a second repair measurement, and implements a shorter proof when a single unconditional argument suffices. All three gate modes and proof compaction are opt-in. The [experiments](frontier_results.md) also test signed predictions on held founders. Those predictions run offline.

## Run a longer search

Use a fresh output directory and choose work limits for your data. This example uses the [natural trajectory](frontier_natural.md) allowances. To repeat the main comparison omit `--proof-compact` in both arms, then vary `--proof-reserve`.

```sh
larch3 joint --shared-grammar --source founder.pb --out long-run \
  --rounds 16 --slice-jobs 1 --search-seconds 16 --seconds 420 \
  --proof-candidates 0 --seed 799403361 \
  --proof-work 20000000 --proof-total-work 65000000 \
  --verify-work 1000000000 --verify-total-work 120000000 \
  --proof-reserve --proof-compact
```

The [controller](../../src/larch3_joint.cpp) scales the profile pool with the requested horizon above eight, with extra slots for post-request admissions. Its budget still limits profile storage. The default horizon is two. Ordinary runs, retention plans and batches retain their eight-step limits. Early closure, deadlines and work limits can shorten a trajectory.

Inspect `RESULT.json` for the checked TOTAL, certified upper and lower and actual work. A checked improvement can arrive after the last successful proof. A change to proof timing or content can also change the tree through guidance. Preserve the sequence of committed grammar snapshots when comparing policies.

## Send the smallest sufficient proof we tested

For an eligible fresh shared proof, `--proof-compact` takes credit already obtained in an unrestricted mixed round and requests it directly through the existing v2 cover field. This only changes emission and the evidence available to subsequent guidance. All work spent discovering the original proof is still charged.

Let $D$ be the distinct-state floor on the observation basis, $C$ the extra conflict cover credit and $L$ the emitted lower bound. The [producer](../../src/larch3_joint_proof.cpp) checks all of the following before shortening the receipt.

* The ordinary combined proof has identified the observations, both endpoints and the witness. The incumbent is the source or witness. No supplied plan, completed shell, sealed refinement, sealed complement components or continuation is needed.
* Mixed evidence attains $L$ in exactly one round, with index zero, no blocks, cases, splits, required credit or block credit. Its residual floor equals $D$. The round's conditional floor equals $L$.
* $D+C=L$ exactly in wide arithmetic, and $C$ exceeds the current direct cover credit.

With no conditioning or removed block the residual conflict problem is the full one. The verifier can therefore stop after proving the requested $C$. The producer sets `cover_complete=false`, retains the mixed evidence and pins, and omits the auxiliary combined banks. **Only successful replay establishes an endpoint.** The verifier still reconstructs the problem and must establish the credit from the observations. No verifier change or new receipt type was needed. Conditional credits from other domains cannot be moved this way.

The proof event records `compact_cover`, `cover_credit`, `omitted_cutoffs`, `omitted_clauses` and `omitted_weights`. Ineligible proofs follow ordinary emission. Imported priors and G4 certificates are untouched. Grammar diagnostics and guidance use the transmitted evidence. A structural guide can therefore give way to a pair guide. A verifier cap can still interrupt replay. The controller does not spend a second allowance trying the full receipt on failure.

## Decide whether to price a second repair

```sh
larch3 joint --shared-grammar --source A.pb --donor B.pb --donor C.pb \
  --out selective --rounds 4 --slice-jobs 1 --proof-candidates 0 \
  --route exchange --route-work 12000000 --access-work 3000000 \
  --access-screen --access-request-only --access-rounds 1 --access-panel 40 \
  --post-request single --access-gate transfer --access-explore 100000 \
  --proof-work 5000000 --proof-total-work 30000000 \
  --verify-total-work 7500000 --proof-reserve
```

Without a gate the same settings buy every eligible quote. A gate applies to guided exchange with screened, request-only singleton repair. The example limits it to the first round and samples complete declines at 10%. Omit `--access-explore` for deterministic threshold decisions alone.

### What changed structurally?

After a successful [exchange](../../src/larch3_plateau_exchange.cpp) the two structural modes keep a dictionary $E$ of productions from its actual inputs, including eligible donors. Each production is a partition into child covers, each cover a sorted set of named leaf ranks. Hashes select buckets. Full vector equality decides matches. This folds repeated physical realizations of one partition. The controller already pins names and observations. The index is bounded at 32 MiB, paid from the exchange allowance and released at the end of the round.

The [comparison](../../src/larch3_root_novelty.cpp) traverses the committed source $S$ after the request, in reverse topological order. Known productions reuse cover IDs. Only new ones require computing a new union. Let $P(R)$ pair each parent rule in $R$ with each internal rule partitioning one of its child covers. Let $I(S)$ be the set of parent and child pairs physically installed in $S$. The count is

$$
O = |(P(E ∪ S) ∖ P(E)) ∖ I(S)|.
$$

The implementation increments the product of parent and child choice counts at each affected cover, then subtracts distinct installed pairs with a new endpoint. Thus two adjacent new productions are counted once. This counts structural opportunities in a union. It says nothing about whether one derivation realizes several contacts, the price of any individual contact or whether an old contact has become useful under a new root.

### How much moved between sites?

Let $a_i$ and $b_i$ be the per-site costs of the checked trees immediately before and after the request, including the reference edge. The loss is

$$
X = ∑_i \max(0,b_i-a_i)
  = (\lVert b-a\rVert_1 + \mathrm{TOTAL}(b) - \mathrm{TOTAL}(a))/2.
$$

This measures changes sacrificed at individual sites even when the new tree improves overall. The two profiles already exist. The controller charges the distance computation. The thresholds below are empirical.

| Mode | Buy a quote on a completed comparison |
|---|---|
| `novelty` | At least one new production and either a new root production or $O>0$ |
| `transfer` | The novelty condition and $X≥\max(1,O)$ |
| `loss` | $X≥4$, skipping the dictionary and structural traversal |

The fixed four-unit threshold came from inspecting the first study. The [follow-up](frontier_results.md) tests it separately. Zero structural counters in loss mode mean unmeasured. A zero loss can hide a profitable repair. No decline is a certificate of local or global optimality.

### Work and audit

* `novelty_work` is part of `exchange_work`. Index failure leaves a published exchange intact. The comparison and quote share the smaller of the remaining route budget and `--access-work`. An incomplete comparison permits an ordinary quote from the balance. A depleted allowance prevents purchase.
* The `access_gate` event links the request, round, source generation and profile IDs. Its `work` includes the 12-unit decision charge clipped at the cap, structural traversal when applicable and any profile comparison. The following `access` event charges the quote separately. Total pricing cost is `novelty_work + access_gate_work + access_work`. All three already contribute to route work.
* For complete declines with funds left, the draw is a seeded integer in [0, 1000000). It uses the first 64 observation digest bits in big-endian order, the seed and the one-based request count. A draw below the requested parts per million admits the quote. Only checked strict improvements can pass the usual publication barrier.
* [Lineage export](temporal_lineage.py) checks budgets, request sequencing, draws and purchase decisions, and writes `access_gates.tsv` including declines. The [study grader](frontier_gate_report.py) separately reconstructs named contact sets and mutation transfers. The [public regression](../../tests/topology_certify/frontier.py) covers exhaustion, exploration, a missed improvement, long replay, both compact and ineligible evidence, invalid overcredit and prior preservation.
