# Compact pricing and connector discovery on d10

[Native driver](active_native.py) · [Flags and formats](../../README.public.md) · [d7 recovery controls](active_retention.md) · [Offline 620 construction](active_parity.md)

## Repeat the same search from the same bank

The [earlier five-stage run](memory_native.py) ended on a checkpoint with 46,999 primitives and 1,118 rounded inequalities. All arms below start from its **identical 48,117 rows**, the same source, 604 premise and site hints. The previously verified d10 benchmark is 610. Every command uses Devex, basis carry, convergence, up to 65,536 pivots per fit and zero outer counter rounds. In this experiment a search step is an internal batch and refit.

The [preparation pass](../../../ogi-phylo-results/atg-active.yHXtlBEJ/seed/stdout) refitted the entire bank. It verified 610 and wrote 165 paid rows, 12 additional basic variables and 57 cut ingredients into a 1,802-byte index. It cost 20.560 billion work units, including verifier replay and writing. No numerical inverse passes between commands. In the [four subsequent runs](../../../ogi-phylo-results/atg-active.yHXtlBEJ/bench/log), all policies used four batches of up to 32 modular cuts and 16 parity cuts plus eight batches of up to 1,024 paid-support exchanges. The selected rows and future proposals evolve separately.

| Pricing | Fits | Pivots | Rows at end | Index at end | Last rational charge | Work, billions | Peak MB | CPU s | Wall s |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Full | 9 | 7,501 | 53,232 | — | 609.68939 | 31.510 | 143.34 | 176.7 | 243.8 |
| Compact | 9 | 1,578 | 55,222 | 191 | 609.61923 | 12.182 | 103.58 | 130.9 | 189.0 |
| Compact + 64 | 17 | 1,675 | 54,583 | 235 | 609.60963 | 12.753 | 103.54 | 70.3 | 72.9 |
| Compact + 1,024 | 16 | 1,911 | 53,002 | 309 | 609.64226 | 13.330 | 107.01 | 83.3 | 84.3 |

**All four verified 610.** Every requested basis transfer succeeded and every fit converged on its own working set. The optional budgets restored 512 and 5,734 dormant rows cumulatively. Costs include the command's input, search, proof replay and publication. All four commands spent about 1.64 billion units in replay. The driver also makes a separate verification call, recorded in each `verify.stdout`. Times are single observations on a shared, intermittently throttled host. Compare deterministic work before interpreting timing.

The 61.3% saving for compact pricing is for **reuse**. Counting preparation for just one continuation, 32.743 billion exceeds 31.510 billion for the full solve. Two comparable continuations would amortize preparation. This is a cost projection. It assumes the same saving on another branch. No branch beat the other three on verified score.

## Reprice the full projection catalog

The [connector pass](../../../ogi-phylo-results/atg-active.yHXtlBEJ/connect/first/stdout) used the same starting bank and index without new proposals. It recomputed 45,194 projection prices, raised 9,951 debits by a total of 20,968 units and strengthened 475 dependent cuts. The implied improvements overlap on the same sites. They cannot be summed as proof credit. The first compact fit exposed 8,551 positive fractional deficits. One rescue refit after reactivating 8,192 rows gave 611.24573646, **verified 612**, in 8.306 billion work units. The final index had 189 entries. This establishes that even the earlier bank contained unrealized proof value.

## Which exchanges add information?

A second matched [direct](../../../ogi-phylo-results/atg-active.yHXtlBEJ/connect/direct/stdout) and [probe](../../../ogi-phylo-results/atg-active.yHXtlBEJ/connect/sampled/stdout) comparison starts from the same 234-row index and enables connector repricing in both arms. Five batches of 256 offers and 1,024 restorations per batch verified 612 with and without an extra 3,000 probes per pass. The last charges were 611.39413814 and 611.40620043 for 9.224 and 9.357 billion work units respectively. All twelve fits converged in both runs. Probing reduced the number of ordinary exchange patterns processed from 212,169 to 169,003. Both used all 1,280 slots.

A separate [native continuation](active_chain.py) gives probes and substitutions much more room. All prices, cuts, contacts and exchanges come from the native solver. It uses no 620 challengers, external LP or additional proof rows. The seed bank comes from the earlier five-stage native d10 run. The previously verified 610 serves as benchmark across the entire chain. Costs below are the original study runs, with 1.64–1.65 billion units of internal verification work per stage included in each total.

| Step | Exact connector probes | New exchange rows | Restorations | Total bank / index | Final charge | Verified | Work, billions |
|---|---:|---:|---:|---:|---:|---:|---:|
| Seed | 0 | 0 | 0 | 48,117 / 234 | 609.49120 | 610 | 20.560 |
| [Probe](../../../ogi-phylo-results/atg-active.yHXtlBEJ/connect/probe/stdout) | 380,137 | 18,739 | 4,800 | 66,856 / 143 | 617.99862 | 618 | 72.571 |
| [Extend](../../../ogi-phylo-results/atg-active.yHXtlBEJ/connect/extend/stdout) | 29,000 | 657 | 17,274 | 67,657 / 174 | 618.84633 | 619 | 14.619 |
| [Finish](../../../ogi-phylo-results/atg-active.yHXtlBEJ/connect/finish/stdout) | 96,000 | 3,093 | 19,449 | 70,990 / 156 | 619.40694 | 620 | 22.316 |

All 60 fits after the seed converged on their working sets. All 57 attempted basis transfers succeeded. The cumulative cost was 130,066,499,943 work units from this checkpoint. The growth in budget and different schedules preclude attributing the ten points to probing alone. The terminal [ordinary receipt](../../../ogi-phylo-results/atg-active.yHXtlBEJ/connect/finish/proof.txt) verifies with the [preceding binary](../../../ogi-phylo-results/atg-active.yHXtlBEJ/connect/finish/backward.log). The [independent arithmetic check](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/native-late.tsv) recovered 30,970,347,223 / 50,000,000.

The [final installation rerun](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/rediscovery.log) reproduced the banks, active indices and v5 receipts byte for byte at all three exchange stages. A [separate Python check](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/words-finish.log) reconstructed the terminal words and checked the connector debits for all 19,503 P6 projections in the final bank.

## The joint proof depends on different reachable supports

The [cross-check](active_challenge.py) evaluates every integer dot product on the same 667 site and 774 occurrence coordinates. The [d10 offline experiment](active_parity.md) saved four assignment files at 620. Their [digests and first violations](../../../ogi-phylo-results/atg-active.yHXtlBEJ/connect/challenges.json) show **two distinct vectors**. The first is feasible on 124,116 inequalities. The next three are identical copies of the replacement surviving up to 145,703 inequalities.

| Native bank | Exclusions of first vector | Exclusions of replacement |
|---|---:|---:|
| Reprice only | 0 | 0 |
| Five direct batches | 0 | 0 |
| Five batches with probes | 0 | 0 |
| Probe | 1,336 | 1,631 |
| Extend | 1,369 | 1,661 |
| Finish | 1,508 | 1,773 |

The [union receipt](../../../ogi-phylo-results/atg-active.yHXtlBEJ/parity/retest-follow/union-extend-621/verify.log) verifies **621** by incorporating projections found by the native extend step into the offline search. The 619 native checkpoint therefore contributed information the 620 branch lacked. Counting excluded assignments alone cannot prove this result. The reoptimized rational combination, replayed from the source, supplies the proof.

## Which projections supplied the extra point?

The [exploratory ablation](active_ablation.py) restarted from the same paid offline rows each time. It retained every offline inequality, changed only the indicated right sides or supports and separated over the entire selected bank until no deficit exceeded 0.000001. The [full table](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/ablation.tsv) reports numerical LP values. The last column counts new rows with positive dual price above 0.000000001 in this particular fit.

| Change to the offline catalog | Raised | Added | LP | New rows paid |
|---|---:|---:|---:|---:|
| None | 0 | 0 | 619.235746 | 0 |
| Stronger prices only | 2,526 | 0 | 619.235746 | 0 |
| New supports only | 0 | 9,140 | 620.346628 | 43 |
| Exclude replacement | 0 | 1,631 | 620.242579 | 16 |
| Exclude either | 0 | 1,992 | 620.242579 | 16 |
| Exclude neither | 2,526 | 7,148 | 619.494487 | 17 |
| Full union | 2,526 | 9,140 | 620.346628 | 43 |

Of the 1,661 native violations of the replacement, 30 are cuts. Transferring just the 1,631 projections and refitting produced an [independently replayed v5 receipt](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/replacement-621/verify.log) charging 1,240,485,157,311 / 2,000,000,000, enough for **621**. This additional diagnostic receipt ties the registered bound. It was generated after the register closed. The 16 paid new projections describe one sufficient combination alongside the offline ingredients. Minimality is unknown.

The full fit also paid for 26 new projections that neither integer point violated. Together the rows missed by both points contributed about 0.104 beyond the best point filter. That difference is a numerical target for future forecasts. A different optimal basis can change which rows receive prices. Filtering here used the entire saved menu and two observed points, so these results measure neither acquisition savings nor prospective accuracy.

## Reproduction

The [native kit](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/larch3-d10-native.tar.gz) contains all inputs for the four-step continuation and the self-contained terminal receipt. For the matched controls, run in the checkout with the preceding archive present. The existing active index is a reproducible warm selection for separate branches. The preparation command below regenerates it. The original seed used the basic build and the four control runs used the pinned build. The first connector pass used the strong build. These [binaries](../../../ogi-phylo-results/atg-active.yHXtlBEJ/release/BINARIES.sha256) differ in work telemetry, basis pinning, available discovery flags and hash-table indexing. Use the same build to compare work exactly. The final installation supports all commands.

~~~sh
U=$(realpath ../ogi-phylo-results/atg-active.yHXtlBEJ)
M=$(realpath ../ogi-phylo-results/atg-memory.Vqv2L2c4)
P=$M/release/native-d10
D=$(mktemp -d)
L=$U/release/install/bin/larch3
python -B docs/atg/active_native.py "$L" "$P" "$D/start" "$P/5.bank" "--compact-out active.txt"
a="--modular 4 32 --parity 4 16 --exchange-growth 8 1024"
python -B docs/atg/active_native.py "$L" "$P" "$D/full" "$P/5.bank" "$a"
for k in none 64 1024; do
  extra=""
  if test "$k" != none; then extra="--reactivate $k"; fi
  python -B docs/atg/active_native.py "$L" "$P" "$D/$k" "$P/5.bank" \
    "$a --compact-out active.txt $extra" --active "$D/start/active.txt"
done
python -B docs/atg/active_native.py "$L" "$P" "$D/first" "$P/5.bank" \
  "--connectors --compact-out active.txt --reactivate 8192" --active "$D/start/active.txt"
python -B docs/atg/active_growth_words.py "$D/first"
for k in direct sampled; do
  extra=""
  if test "$k" = sampled; then extra="--probe-connectors 3000"; fi
  python -B docs/atg/active_native.py "$L" "$P" "$D/$k" "$P/5.bank" \
    "--exchange-growth 5 256 --connectors $extra --compact-out active.txt --reactivate 1024" \
    --active "$D/start/active.txt"
done
python -B docs/atg/active_chain.py "$L" "$P" "$D/chain"
python -B docs/atg/active_challenge.py "$U" first direct sampled probe extend finish --check
python -B docs/atg/active_ablation.py "$U" "$D/ablation.tsv" --verify "$L"
cmp "$D/ablation.tsv" "$U/release/ablation.tsv"
~~~
