# Native proof emission from independent evidence

`joint --shared-grammar --compact-proofs` can omit three expensive families of evidence when the remaining certificate already supports both endpoints. It is opt-in. The native verifier and v2 wire format are unchanged. A successful replay can recover a bound that previously exceeded the verification budget. The producer's mathematical lower bound stays the same.

For a proof-only shared epoch with a 64M online ceiling, use

~~~sh
larch3 joint --source tree.pb --out new-run --shared-grammar --unguided \
  --rounds 0 --online-work 64000000 --online-release --compact-proofs \
  --final-proofs 3000000/1000000,128000/1000000,256000/1000000
~~~

## Dependency rule

The [native producer](../../src/larch3_joint_proof.cpp) checks the sealed objects before serialization. It requires a pinned literal witness with a checked UA charge, identified observations, both endpoints and an ordinary combined v2 certificate. The winning phase must pass one of two numerical checks.

* For `cheap`, the distinct-state floor plus the larger of the disjoint pair count and the cover floor must equal the claimed lower.
* For `blocks`, the available full-domain mixed proof must attain that lower. Its block, conditional, split and residual evidence remains in the receipt.

Both structural and weighted floors must be strictly smaller. At least one bank or cutoff must exist. The response omits the entire structural, weighted and repricing chain, including rows and claims. It preserves the independent evidence, identities, witness, production effort and stage diagnostics. The original structural solution remains in memory for guidance. An omitted cutoff cannot be cited as a receipt case. A failed replay clears provisional guidance and endpoints.

Other cases use full emission, including tied floors, refinements, continuation and shell proofs. Priors are copied unchanged. Refreshes and G4 use their existing paths. The older `--proof-compact` option changes the cover proof and cannot be combined with this option.

Each attempt gets one verification with the original memory, work and time allowances. Ineligibility selects full emission before verification. An unsuccessful compact verification obtains no credit and no automatic second budget. Scheduled later attempts keep their own caps and previously verified owners survive. The ordinary proof event records `compact_status` as `compact`, `full`, `prior` or `refresh`. Omission counts and original bank floors are diagnostic. The [joint replay helper](../../tools/larch3_joint_replay.py) checks their consistency and independently verifies every credited receipt.

## Historical parity

The [regression](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/compact/regression/comparison.tsv) reran the 54 trajectories containing the [64 previously projected receipts](futures_hold_retry.md) from seed 7719465. These were selected using earlier failures. They measure implementation parity. They cannot estimate the success rate on fresh founders.

All 64 new receipts matched their previously verified projections byte for byte after excluding timing fields. They preserved source, witness, verification script and production work. Their total size fell from 247,475,092 original bytes to 1,327,847 bytes. All verified under the original 1M ceiling, using at most 239,678 units each. For base test-029 under 0100 the first receipt shrank from 4,089,567 to about 21,100 bytes, recovering 142–286 from a previously verified 119–286.

| All three attempts per trajectory | Original | Compact enabled |
|---|---:|---:|
| Verified attempts | 95/162 | 162/162 |
| Production work | 180,492,460 | 180,492,460 |
| Verification work | 36,114,374 | 24,521,925 |
| Total online work | 1,765,790,082 | 1,754,197,633 |

Of the 162 attempts, 86 used compact emission and 76 used full emission. The best checked tree score stayed fixed on each trajectory. Thirty trajectories cost less and 24 cost more. The verifier can reject an oversized original receipt almost immediately, so successfully verifying a shorter receipt can consume more work. For the 64 selected attempts alone verification cost rose from 9,999,682 to 11,956,353 units. The savings elsewhere more than covered that increase.

## Reproduction

The [generated fixture tests](../../tests/topology_certify/compact_proofs_cli.py) run in both public and development builds. They cover independent block and cheap floors, guidance parity, a one-work-unit stop, full refinement fallback, prior ownership, malformed evidence and tampered ledger metadata.

~~~sh
ctest --test-dir BUILD -R TopologyCertify_CompactProofsCLI --output-on-failure
F=$(realpath ../ogi-phylo-results/atg-futures.nXwQj86H)
Q=$(realpath ../ogi-phylo-results/atg-reversals.kWiz1OWq)
python3 -B "$Q/compact/regression.py" "$F" "$Q/release/candidate" "$Q/compact/regression" --check
~~~

The [regression runner](../../../ogi-phylo-results/atg-reversals.kWiz1OWq/compact/regression.py) uses the original archived paths. Omit `--check` and supply a new output directory to rerun production and fresh-process verification. Timestamps can affect encoded lengths and the exact work of replay.
