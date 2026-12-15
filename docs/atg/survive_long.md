# One longer ordinary proof against two later discovery attempts

**d8 is a counterexample to always splitting the budget.** An ordinary 60M first proof reached 2,198. Two specialized attempts after a compact 20M proof reached 2,192. On d1, d3, d4 and d7 the adaptive schedule delivered the stronger certified result. Two of the longer ordinary receipts exhausted replay work before establishing any interval.

## Equal lifetime allowances

These five inputs were chosen for their [prior supplemental opportunities](survive_probes.md). This is a targeted control on the first discovery build `71066ea55`. The [driver](survive_long.py) keeps the original cold source, shared grammar, 16 search rounds, one job per slice, seed 799403361, zero extra candidates, proof reserve and cheap refresh. Each arm gets 65M production units including guides and 120M replay units across the run.

* **Long** gives the initial ordinary producer up to 60M. It can still refresh an improved upper from the remaining allowance. If verification fails, the last attempt can retry ordinary production.
* **Split** uses the [natural discovery schedule](survive_natural.py) with a 20M per-call cap. It refreshes improved witnesses and can buy up to two further lower proofs. The ordinary repeat control uses the same schedule with ordinary producers for those attempts.
* The compact row switches on `--proof-compact` for both policies. No credit comes from unresolved receipts. A dash indicates no verified interval for that run.

| Input | Long interval | Split interval | Repeat lower | Long work M | Split work M |
|---|---:|---:|---:|---:|---:|
| d1 | — | 9,331–12,482 | 4,957 | 185.00 | 114.69 |
| d3 | 4,026–9,387 | 5,499–9,387 | 4,002 | 68.15 | 76.72 |
| d4 | 3,498–14,513 | 7,174–14,475 | 3,449 | 74.26 | 117.29 |
| d7 | — | 4,107–4,269 | 3,189 | 184.94 | 118.57 |
| d8 | 2,198–2,227 | — | — | 71.90 | 160.18 |
| d8 compact | 2,198–2,227 | 2,192–2,227 | 2,115 | 71.90 | 56.54 |

Work sums production, guide and in-controller replay including failures. It excludes search, post-run audits and diagnostics. Actual spend varies. The [paired records](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/long/paired.tsv) show identical search score histories, final source and literal hashes across long and split on five of six rows. The exception was uncompressed d8, where split exhausted verification on its first proof, never entered discovery and ended with a checked 2,241 tree. The [proof ledger](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/long/paired-proofs.tsv) separates production and replay.

## Three different bottlenecks

**d8 needed enough work to count one partition.** In a [fixed-founder sweep](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/long/d8/first.tsv) without search, 25M produced no counted blocks, 38,478 weight rows and an unresolved 120M replay. With 30M the producer sealed 141 blocks at 2,193 and the structural surplus raised the floor to 2,195. The receipt required 5.04M replay units. At 60M the same counted floor was followed by more structural work, reaching 2,198. With search restored, [30M plus refresh](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/long/controls/summary.tsv) attained 2,195–2,227 for 42.80M combined work. Enabling two subsequent discoveries raised spend to 80.14M without moving either endpoint. These settings were tried after seeing the d8 result.

**d4 needed work left for the witness.** The 60M first producer and guide left 4.44M production units. The final refresh stopped before it could certify the checked 14,475 witness. The earlier 14,513 remained the upper. This motivates reserving measured intake cost before lengthening the first proof.

**d1 and d7 needed smaller receipts.** [Higher replay allowances](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/long/diagnostics.tsv) measured 218.07M for d1 and still failed at 2B for d7. A separate d7 run with compact emission verified 3,836–4,269 for 70.51M combined work. The adaptive split result was stronger.

On d1 the winning proof was simply 4,934 singleton changes plus 179 disjoint incompatible pairs. On a copy, [removing unused structural, weighted and repricing evidence](survive_long_pairs.py) reduced 66,528,372 bytes to 111,110. Both the first and previous public verifiers replayed 5,113–12,533 in 5,839,267 work units each. Both rejected a missing pair and a shortened pair list with corrected counts claiming the old lower. These [copy-only controls](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/long/pair-control.log) never alter the live d1 outcome. They suggest a narrow extension of compact emission when the unconditioned pair rows alone establish the entire lower.

## Reproduction

The [archive](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/long) includes raw outputs, pinned commands and independent fresh-process replay under the first and previous public builds. In the archived workspace with CPUs 13 and 14 available, run from the project root using Python 3.11 or later with assertions enabled.

```sh
study=../ogi-phylo-results/atg-survive.CYM2Q0qV
out=$(mktemp -d)
python3 -B docs/atg/survive_long.py "$study/natural" "$out"
python3 -B docs/atg/survive_long_grade.py "$study/natural" "$out" --diagnose
python3 -B docs/atg/survive_long_d8.py "$out"
python3 -B docs/atg/survive_long_controls.py "$out"
python3 -B docs/atg/survive_long_pairs.py "$out"
```
