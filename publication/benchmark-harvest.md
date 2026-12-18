# R11 · Continuing from checked integer assignments

The [harvest driver](benchmark-harvest.sh) prepares three candidate parents for the [activation experiment](benchmark-activation.md). Its purpose is to test forecasts when the history includes an integer assignment checked against an earlier bank. A newly feasible assignment has zero violation on that bank. It becomes informative about violations only if a later bank changes the constraints. The activation continuation gives the restored assignment at least one fit before the comparison when the native loader finds it viable. Inspect the observed history and violation counts to see whether that opportunity actually arose.

| Candidate | Main input | Starting point |
|---|---|---|
| `held10` | `cold10` | R5 d10 literal witness, automatic starter |
| `held7` | `control7` | R7 d7 proof at 4,245 and first bank |
| `held7b` | `control7b` | Same proof and source, second R7 bank |

Use the main campaign directory after it has pinned its inputs. The driver reads the frozen seed copies, roster and limits and checks the corresponding manifest entries. It also checks the fixed R5 and R7 byte identities and the dataset register. No completed activation arms are required. The executable must support `--probe harvest` and the delayed activation trigger. Use fresh output directories. Omit `--cpus` for serial execution.

~~~bash
L=/path/to/larch3
D=/path/to/campaigns
publication/benchmark-harvest.sh --binary "$L" --main "$D/main" \
    --out "$D/harvest" --cpus 1,3
sha256sum --quiet -c "$D/harvest/pins.sha256"
names=$(cat "$D/harvest/inputs.txt")
if [[ -n $names ]]; then
    publication/benchmark-activation.sh --binary "$L" --out "$D/held" \
        --parents "$D/harvest/parents.tsv" --inputs "$names" --cpus 1,3
    publication/benchmark-activation.sh --score "$D/held-score" "$D/held"
fi
~~~

Each producer receives `--probe harvest --branch-percent 0`, 96 billion production units, 3,600 seconds, 4,096 MiB and a separate verification cap of 120 billion units. The d10 starter can spend up to 2.4 billion production units. The native search stops on its first full survivor and attempts to save it before adding guards. A feasible point of the relaxation does not establish a lower bound or realize a tree.

## What goes into the roster

The harness independently replays each resumed seed and every resulting certificate using a copy of only the source and proof. It checks the source, observations, reference, UA, both endpoints, proof hash, ancestry and work accounting. The producer and checker run with `PATH=/nonexistent`. A replay or identity failure aborts the campaign. The seed checks and endpoint checks use separate verification budgets.

Only `ready` rows enter `parents.tsv`. An open interval must have a successful restore when applicable, a positive `early_point_work`, a completed checkpoint on the probe pass and no immediate guard additions.

The [private wire format](../src/topology_certify_discovery_state.cpp) is version sensitive. The driver reads `L3DISC02` with GNU `od` and verifies the payload digest, observation and reference hashes, pass, row count and point layout. It requires a point count of one at byte offset 272, the full flag at 280 and the live flag 40 bytes before the end, all little-endian 64-bit words. It records the embedded bank identifier and hashes the point coordinates. These checks detect earlier snapshots from the same pass that lack a full point. The native loader must still rebuild the bank and recheck feasibility.

`plan.tsv` links the seeds, CPU allocation and identities. `results.tsv` records all three attempts, including missed triggers, proofs, closures, missing survivors, unretained snapshots or failed restores. A blank line in `inputs.txt` means no eligible parents. Each parent directory contains the commands, raw reports, standalone replay copies and a trial manifest. Keep the binary, scripts and input archives unchanged for manifest replay.

## Interpreting the comparison

Report the harvest production work, internal verification, parent replay and endpoint replay separately. The early probe and checkpoint charges already overlap production. Count each shared prefix once for the full campaign. Include its cost in any standalone strategy claimed to start at that seed. The continuation scorer measures only work in the new arms.

Selection requires a surviving point. This panel estimates behavior conditional on finding and retaining one. Keep it separate from the original panel and never pool different producer builds. The two d7 banks share a dataset and belong to the same holdout fold. Check `coverage.tsv` for matched parents and `arms.tsv` for checked versus rounded assignments, violations and evaluation availability. A roster with fewer than two matched datasets can only support paired diagnostics.
