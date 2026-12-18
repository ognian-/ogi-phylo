# R13 · What it cost to prepare the two Startmat donors

18 December 2026 · [Individual jobs and raw counters](R13-donors.tsv) · [Lineage](../../ogi-phylo-results/larch3-origins.nETEeRzn/startmat/README.md) · [Extract and checksums](../../ogi-phylo-results/larch3-r13.0nYf7N7K/startmat/donor-cost/)

**The two 59,408 donors account for 7,674.67 seconds of recorded job
time plus untimed work.** This sums the reported durations of the historical
stages on both paths, counting their common inputs once. Some jobs could
run concurrently. End-to-end elapsed time and the minimum reproducible
cost remain unknown. The distinct production run
that already had both donors took another **86.95 seconds** to reach
59,406. These are tree scores.

| Historical stages | Measured wall seconds, summed | Recorded CPU seconds, partial |
|---|---:|---:|
| H · serial lead, Hamming split, searches, graft and merge to 59,420 | 5,129.21 | 7,987.55 |
| B · retained family and repairs to 59,434 | 640.25 | 74.69 |
| F · four-release repairs from H to 59,416 | 578.58 | 113.81 |
| **Shared by both donors** | **6,348.04** | **8,176.06** |
| First donor beyond shared stages | 196.29 | Unknown |
| Second donor beyond shared stages | 1,130.35 | 462.24 |
| First donor including shared stages | 6,544.32 | 8,176.06 |
| Second donor including shared stages | 7,478.39 | 8,638.30 |
| **Both donors together** | **7,674.67** | **8,638.30** |

The CPU column adds only measurements that survive in the archive.
For process records it uses user plus system time. For several native
repair wrappers the only CPU measurement belongs to the child verifier.
Those entries include only that child on the CPU side and only the
outer elapsed time on the wall side. Process affinity and thread counts
do not establish CPU use. Unknown time is excluded from the sums.

## Where the costs came from

**H.** The 59,946 input conversion took 0.52 seconds. The 59,422 serial
lead took 1,322.89 seconds. The actual paired search used
`paired-de-novo-1-assign`. The remainder came from the separate
`control-prep` split. The two searches took 993.87 and 1,085.64 seconds.
The seam trial reports 4.25 CPU seconds without a wall duration. The
full search started at 66,974 and reached 59,426 in 1,601.34 seconds.
Its **source DAG** entered the 60.80-second merge with the 59,422 tree.
The induced paired control, alternative unions and discarded founder
assignment do not enter this accounting.

**B.** The earliest charged job is the [feedback run](../../ogi-phylo-results/chart-propagation.ftoctmia/startmat-feedback-R1/RESULTS.json)
which produced the retained 59,446 family in 122.45 seconds. Its
[load script](../../ogi-phylo-results/chart-propagation.ftoctmia/startmat-feedback-R1/load.l3)
already requires `incremental-chart-repair.he2w9i0o/prepare-startmat/source-2.pb`
and `startmat-repair-direct-R1/winner.pb` under that archive.
Acquiring those families, observations and earlier witnesses is outside
the subtotal. The next two exterior searches and retained chart runs
are charged once each. The corresponding fresh chart controls are
excluded. The late-wide winner at 59,442 has a 10.81-second verification
record. The discovery and prior geometry costs cannot be isolated from
the broader study. Wide and low repairs plus their joint combination
then produced 59,434.

**F.** The low producer and its combination reached 59,418. The
longer path producer and its combination reached 59,416. These
computations are shared because the first donor uses the resulting
59,416 witness directly, while the second uses that witness in its clade
menu and the 59,418 witness in its initial union.

**First donor.** The [s1-final plan](../../ogi-phylo-results/atg-ab.AcpRA1PF/live/s1-final/plan.json)
mixed F with H's DAG and B's 59,434 tree. The intermediate public
executable emitted the exact archived first donor in
`enrichment-000029.pb`. The later release arm reached 59,410.

**Second donor.** The [union plan](../../ogi-phylo-results/atg-native.BSPHH5Oj/donors/union-transfer/PLAN.json)
used the 59,418 and 59,434 witnesses and H's DAG. This merge alone took
351.42 seconds. A [six-input clade search](../../ogi-phylo-results/atg-native.BSPHH5Oj/donors/clade-all/trace.log)
records 47,026 clade products and a 59,412 parent. Only the subsequent
16.44-second verification has a recovered wall timer. The three
selected scout logs report 10.60, 10.55 and 10.09 seconds within their
producer calls. Their scores were 59,411, 59,410 and 59,410.
Unmeasured setup and publication overhead remains outside these timers.
The [s2-release plan](../../ogi-phylo-results/atg-ab.AcpRA1PF/live/s2-release/plan.json)
used all three literals and the parent. Its 238.27-second run produced
`enrichment-000003.pb`.

**After acquisition.** The [production reproduction](../../ogi-phylo-results/larch3-production.sDVamcbc/reproduce-donors.sh)
spent 1,464,165,010 exchange units and 108,429,907 indexed repair units.
It passed through 59,407 and reproduced the historical 59,406 witness
byte for byte. Its 86.95 seconds exclude the separate proof replay.
The archived clocks and work counters span different implementations.
The TSV keeps enrichment job work, publication, repair, offer, chart,
host and scout counters separate. Some counters nest or are cumulative.
Adding them would give a misleading total.

## What to reuse and how to measure a new run

Two exact byte matches suggest cheaper reuse. The constructor split
already emits the remainder file used from `control-prep` (9.28 seconds).
The nested far combination emitted the same 59,416 witness as the
ordinary one (94.72 seconds for the nested run). Both historical jobs
are charged in the table. A future replay can bind the existing bytes
to both input slots. The guard executable also emitted the exact second
donor in 89.11 seconds on the same inputs. Treat this as a separate
alternative to the 238.27-second release arm.

For an equal-CPU comparison with founder discovery, measure a fresh
search from the same raw inputs. Record per-job CPU including child
processes, concurrent start and end times, hashes of reused inputs,
and rejected as well as accepted trials. Charge preparation, exchange,
repair and independent verification separately. The archived job
totals cannot supply a fair CPU cap for that experiment.

## Reproduce the accounting

The [extractor](../../ogi-phylo-results/larch3-r13.0nYf7N7K/startmat/donor-cost/extract.pl)
uses Perl core modules to read archived logs. It pins the historical
lineage, checks producer and combination references by digest across
relocated paths, checks the six clade inputs and verifies the exact
outputs of both final plans and the guard. No search is rerun.

```bash
set -euo pipefail
cd ~/github/ogi-phylo-results
H=$PWD/larch3-r13.0nYf7N7K/startmat/donor-cost
sha256sum --quiet -c "$H/audit/inputs.sha256"
out=$(mktemp -d)
perl "$H/extract.pl" "$out/audit"
for file in cost.tsv summary.tsv inputs.sha256; do
    cmp "$H/audit/$file" "$out/audit/$file"
done
```
