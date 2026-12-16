# Carrying and repricing a basis as the bank grows

**Two extra stages on d1 took 195 pivots after installing the index-only hint.** Starting with the same hint and refitting each stage on the paid rows had taken 8,192 pivots without converging. With basis transfer and Devex, all three numerical solves converged. The exact raw charge rose above the [earlier enlarged-bank result](reach_counter.md#refit-after-discovery). The unrestricted lower bound is still 11,015. The policy changes the set of rows discovered on later passes, so the charge comparison measures the whole search.

[Native solver](../../src/topology_certify_repack.cpp) · [Unit checks](../../tests/topology_certify/carry.cpp) · [CLI checks](../../tests/topology_certify/carry_cli.py) · [Reproduction and grading](memory_carry.py)

## What is reused

Add `--carry` to `joint --widen-counter` after the discovery options and before `--devex`, `--pivots COUNT`, `--converge` and `--points FILE`. Both new switches are optional and require `--bank-out`. No additional input is needed. A `--warm` hint applies once, before the first fit. The carry object lives only for that invocation. The output checkpoint continues to contain the exact rows and recipes. Transport between invocations still uses checked restart hints.

Each new inequality becomes a new packing variable that can start at zero. The same basic variables and tight capacity constraints therefore remain feasible. Let P index the capacity constraints whose original slacks have ever left the basis and I the rest. In this order the basis has the form

\[
B=\begin{pmatrix} B_{PP} & 0 \\ B_{IP} & I \end{pmatrix}.
\]

The solver transfers the paged dense inverse of the small block by ownership, along with basic variable identities, including zero-valued decisions and reentered slacks. It rebuilds the sparse index. Cuts move past newly inserted primitives. Previously identical columns can split when new rows distinguish their sites or occurrences. The old representative keeps its basic slot. Each additional group starts with its own slack. This retains a valid block factorization.

The next fit checks the remapped inverse against the current matrix, reconstructs the primal values and prices and applies a deterministic tie perturbation. An empty, incompatible or numerically unstable state falls back to fresh pricing from the checked selection. Resource stops follow the ordinary metered path. The diagnostics count transfers, fallbacks and cumulative restored **decision** variables, including how many had scaled mass at most \(10^{-9}\). The reported `carry_work` is part of discovery work. It covers basis bookkeeping and numerical checks. Ordinary sparse indexing, the pricing scans and pivots are metered separately within discovery.

## How Devex changes the search

The default choice maximizes positive reduced cost. With `--devex` the solver ranks eligible decisions and slacks by squared reduced cost divided by an estimate of squared edge length. The reference set consists of nonbasic variables at the start of the fit. For the entering variable it computes the actual squared edge length on that reference set. The pivot supplies an update to every other estimate using the normalized leaving row. When the estimate and actual value differ by more than a factor of 1,000 it resets the reference set. The complete sparse update is charged before mutating the inverse. The two switches are independent. Reference weights restart after each insertion.

The floating solver nominates a packing. Each fit rechecks the previous rational selection against the new bank and keeps it if the numerical candidate loses exact value. Readback uses unperturbed capacities, checks the repaired integer weights and replays the modular correction. A new receipt must beat its supplied premise and verify independently. Neither numerical convergence nor a small inverse residual gives proof credit.

## d1 with two rounds of joint separation

These trials start with the same 17,761-row bank, 11,006 premise and [1,190-row basis](reach_counter.md). External generation of that initial hint is common and excluded. All runs request two passes each of 32 modular cuts and 64 short projections, zero ordinary rounds and a cap of 4,096 pivots per fit. Work includes ingestion, discovery, refits, proof replay and writing. Each link gives the hashes, command, diagnostics and independent arithmetic audit.

| Mode | Converged fits | Total pivots | Work, billions | Raw charge | Verified bound |
|---|---:|---:|---:|---:|---:|
| [Paid support only](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/carry/results/d1/base/result.json) | 1/3 | 9,382 | 9.794 | 11,014.054425 | 11,015 |
| [Carry](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/carry/results/d1/carry/result.json) | 3/3 | 3,497 | 8.190 | 11,014.126795 | 11,015 |
| [Devex](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/carry/results/d1/devex/result.json) | 3/3 | 7,366 | 10.927 | 11,014.116905 | 11,015 |
| [Carry and Devex](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/carry/results/d1/both/result.json) | 3/3 | 1,385 | 5.133 | 11,014.156181 | 11,015 |

Both carried fits reused 310 zero-mass decisions from the first basis. The combined run restored 2,387 basic decisions over two transfers, including 621 at zero. Its carry overhead was 24,443,957 units. It made no fallback and used 47.6% less total work than the support-only run. Devex also changes dual prices on tied faces, so agreement in objective would not guarantee identical follow-up proposals.

Devex alone finished all three solves in fewer pivots while consuming more work than the ordinary run. Its extra sparse scan is worthwhile here when coupled to the retained basis. The combined run reached the largest fractional charge and used 122.7 MB of tracked memory, compared with 105.7 MB for Devex alone. The extra memory includes the retained pages during discovery.

## d7

The [earlier short trial](reach_diversity.md) started at 4,208 and ran six diversity passes of width six with 500 starts. The ordinary solves hit the 16,384-pivot cap seven times and ended at 4,211 using 94.420 billion units. The [full d7 bank](reach_bridge.md) is a separate transfer experiment. It contains the decisive restored projection and is supplied as input. Discovering that row from scratch is a different task. Neither trial uses an external weight hint.

The [short trial with both options](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/carry/results/d7/both/result.json) converged on all seven fits with 19,065 total pivots, 33.710 billion units and no fallback. It restored 6,172 basic decisions over six transfers, including 2,693 at zero. The charge 4,216.52303535 verifies 4,217. Work fell by 64.3% relative to the historical run. The two trajectories accepted different projections and ended well below the standing 4,247 proof.

On the full 21,204-row bank there is one fit, so carry has no role. A [16,384-pivot Devex run](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/carry/results/full/devex/result.json) verified 4,245 at 27.301 billion units. The [ordinary run with a 65,536 cap](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/d7/cold/stdout) converged after 45,727 pivots at 57.196 billion units and verified 4,247.

With the same 65,536 cap, [Devex](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/carry/results/full64/devex/result.json) converged after 21,433 pivots at 40.574 billion units. Its [receipt](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/carry/results/full64/devex/proof.txt) gives 424601665085/100000000 and verifies **4,247 without any weight or basis hints**. This took 53.1% fewer pivots and 29.1% less work than ordinary pricing. Both runs started with the same bank and premise and had enough work for convergence. The ordinary run used the preceding build with a larger work and time allowance. The ordinary charge was slightly higher at 4,246.01665148. Neither result improves the standing optimum.

These runs favor carrying the basis during repeated separation. They also show that Devex can spend extra work when it cannot keep the resulting basis. A next test would compare exact versus estimated edge lengths for a shortlist of entering variables on the most expensive pivots, retaining the adverse costs of unsuccessful lookahead.

## Reproduction

The grading script compares command arguments and input hashes, independently replays each publication and recomputes the mixed arithmetic. Runs have a 160-billion work allowance, 4 GiB of tracked memory and a 440-second time limit. Elapsed times include contention and are recorded only for diagnosis. Remove `--check` and use a fresh destination to reissue.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
Q=$(realpath ../ogi-phylo-results/atg-reach.AOhb4FEy)
M=$(realpath ../ogi-phylo-results/atg-memory.Vqv2L2c4)
L=$M/devex/install/bin/larch3
R=$M/carry/results
python -B tests/topology_certify/carry_cli.py "$L"
python -B docs/atg/memory_carry.py "$Q" "$L" "$R" d1 base carry devex both --check
python -B docs/atg/memory_carry.py "$Q" "$L" "$R" d7 both --check
python -B docs/atg/memory_carry.py "$Q" "$L" "$R" full devex --check
python -B docs/atg/memory_carry.py "$Q" "$L" "$R" full64 devex --check
~~~
