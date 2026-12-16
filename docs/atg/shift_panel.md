# Starting states for the enrichment experiment

The new seed 7719314 generated 64 synthetic founders. Every named observation hash was new against 1,792 earlier founders and unique within this sample. We kept the hold action for each founder and ran exactly two ordinary two-job slices on the prior sparse installation. This prevents a choice among actions based on any later stall, trajectory, donor or proof outcome. All 64 checkpoints were binary. All four producers on each were pure.

The recorded totals across founders were 26,664 before the first job, 21,754 after two and 21,012 after four. All 64 improved in the second pair. Fifty-five had fresh verified lower endpoints. Missing proofs do not become zero. These starting values describe a synthetic experiment, separate from the historical datasets.

The registered action plan, generator, driver, solver and policy, spectral and temporal designs were pinned before dispatch. Each successful solve has an independent external replay. Reconciliation checks the exact founder tree, admitted inputs, named observations, mutation cost, checkpoint commitment and solver counters. Acquisition used 405,501,887 native units including 2,005,988 producer, 41,674,294 proof and 228,355,727 verification units. The solver consumed 32.04 CPU seconds and external replay 49.74.

Use `panel/snapshots.tsv` to identify a checkpoint. The `snapshot` column gives its absolute directory, `source` points to the original founder, and `ledger` points to the full acquisition ledger. The separate `policy/roster.tsv` identifies the next decision after admitting the wide donor.

## Confirmation cohort

Seed 7719315 supplied a second 64-founder sample disjoint from all 1,856 prior observation hashes. Both the policy and utility designs were pinned at `confirm/panel/registration.json` before generating these data. The acquisition protocol, including the fixed hold action, installation, budgets and four jobs, was unchanged. All 64 histories comprised four pure jobs. One ended in a ternary checkpoint, `test-033` at 277. It stayed in the sample alongside the 63 binary starts.

The corresponding totals went from 26,870 to 21,879 and then 21,193. Fifty-four fresh lower endpoints were available. Acquisition consumed 404,537,292 native units, 34.87 solver CPU seconds and 57.44 external replay CPU seconds. These costs precede the wide proposal and the subsequent schedule comparison.

## Does the grammar change more than the literal tree suggests?

This exploratory supplement was designed after the forecast lock. It has no effect on the registered predictions. Across the first 64 founders the wide proposal adds two literal clades every time. Yet it also adds between **1 and 15 coherent derivations** to the installed grammar after grouping aliases by named child partitions. Newly installed edges vary from 2 to 10. Newly introduced partitions range from zero to four. A clade can already occur elsewhere in the source.

To count derivations, form a polynomial with weight one on installed child alternatives and weight `x` on a potential missing contact between compatible named partitions. Sum alternatives within each child slot, multiply across slots and sum root choices. Truncating after degree one preserves the count D with no missing contact and E with exactly one. This counts coherent choices in the named grammar. A separate physical count P retains the original internal vertices and arcs. None of these counts is a proof of score improvement.

We added nine predictors to the existing direct model. They summarize new partitions, installed edges, previously missing contacts now supported, new missing contacts, the largest newly covered clade, added physical internal vertices and changes in D, E and P. The same producer-specific ridge model and clock rollout predict ordinary eight-job savings. Each historical fold trains on the other three seeds. For the new seed all four historical panels serve as training data. The ordinary controls reproduce the registered clock and direct predictions exactly.

| Input | Historical leave-one-seed-out MSE | New seed MSE |
|---|---:|---:|
| Clock | 14.3962 | 14.8825 |
| Direct | **11.7356** | 13.1746 |
| Grammar counts alone | 14.2538 | 14.9153 |
| Direct plus counts | 12.1796 | 13.9999 |
| Direct plus counts permuted within each seed | 12.4485 | 13.0346 |

The extra counts varied appreciably and failed to improve either comparison against direct. The shuffled result on the new seed reinforces the need for replication. A next test could weight the added histories by conditional parsimony cost and whether the scheduled producer can reach them.

## Recheck

From `docs/atg` in the archived research environment, run the following against the sibling archive.

```sh
Q="$HOME/github/ogi-phylo-results/atg-shift.vh99z6DD"
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
python -B shift_panel_test.py
python -B shift_panel.py "$Q" --cpus 0,1,2 --check
python -B shift_panel_confirm.py "$Q/confirm" --cpus 0,1,2 --check
python -B shift_panel_access.py "$Q" --check
python -B shift_panel_forecast.py "$Q" --check
```

For reproducibility on an empty archive next to the named historical directories, run `shift_panel_fresh.py ARCHIVE --workers 3`, store the three designs at `{policy,spectral,temporal}/plan.json`, then run `shift_panel.py` without `--check`. For the confirmation, store the policy and utility plans under `confirm` and run the confirmation driver without `--check`. The exploratory audit uses the subsequent policy roster, spectral features and forecasts, and policy history. Rerunning the seed reproduces the same observations.
