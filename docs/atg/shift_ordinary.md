# Historical enrichment and a neutral donor

**No score or record changed** in these controls on d1–d10. All 50 solver runs passed independent replay. Each began from one historical best witness in `atg-construct.Ds7nvgQZ/natural/dN/run/witness.pb` or from the checked equal-price replacement described below. We retained the [strongest prior endpoints](construct_records_intervals.tsv) separately. A short proof that returned a weaker bound did not replace its prior owner.

## Ordinary search

The previous sparse installation ran two two-job rounds with seed 788039. The shared controller used its ordinary producers, unguided search, no extra proof candidates, a 16-second ceiling per search, 48 seconds overall, 3 million proof work and 120 million verification work. All 40 jobs completed. The proof attempts on d1 and d4 were incomplete. The remaining eight independently verified bounds were below the existing records.

The exploratory longer control ran one continuous 13-job slice. Verification preflight with one unit of total allowance prevented new proof spending. All 130 jobs completed. The first four matched the short control for every dataset on producer, depth, width, input and output scores, completion, stop, offers and work. No ordinary job in either run made a proposal.

| Dataset | Verified tree | Short proof | Producer work, 4 jobs | Producer work, 13 jobs | 13-job producer wall, s | 13-job solver CPU, s |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 11,870 | — | 3,808,597 | 737,743,183 | 2.465 | 7.545 |
| d2 | 493 | 379 | 202,167 | 30,832,074 | 0.124 | 0.348 |
| d3 | 9,364 | 3,995 | 1,944,914 | 2,163,945,706 | 5.296 | 7.126 |
| d4 | 14,229 | — | 6,521,949 | 2,132,987,491 | 6.390 | 11.767 |
| d5 | 392 | 383 | 285,397 | 24,064,974 | 0.126 | 0.334 |
| d6 | 853 | 588 | 366,384 | 31,528,478 | 0.197 | 0.560 |
| d7 | 4,247 | 3,077 | 1,441,327 | 112,488,786 | 0.434 | 2.042 |
| d8 | 2,217 | 1,827 | 486,279 | 18,042,948 | 0.191 | 0.812 |
| d9 | 1,770 | 1,752 | 216,588 | 2,977,215 | 0.092 | 0.459 |
| d10 | 629 | 432 | 260,879 | 49,829,260 | 0.147 | 0.309 |

The long control spent 5.304 billion producer units and 15.46 seconds of producer wall time. The sixth job, path search, consumed 215.41 million units. The seventh, regional search, consumed **5.017 billion units, or 94.6%**. Deepening ordinary search has a very uneven price across positions. Total solver CPU was 31.30 seconds, with a further 17.13 for independent replay.

The short run consumed 15.53 million producer units, 28.95 million proof units and 19.72 million internal verification units. Wall times summed to 0.53, 3.38 and 1.91 seconds for those phases, respectively. Total solver CPU was 30.21 seconds with a further 14.13 for external replay. Solver CPU includes loading, checking, chart work and persistence. Subphase wall measurements and aggregate CPU are separate. The archive gives each job's cumulative producer work and time. Only completed slice boundaries yield stored snapshots.

## Passive and active use of equal-price trees

We reran the four-job control on the window installation and matched every prior short score, producer charge and proof endpoint. We then added `--construct neutral --construct-work 2000000000`. The neutral branch paid for pricing, materialization and the additional grammar admission. Across the ten datasets, 19,435 windows yielded 88,090 equal-price alternatives, including 43,213 with a changed conditional profile.

The grammar accepted a checked neutral donor in all ten cases, growing by 671 nodes and 1,500 edges. **The chart kept the original witness bytes in every case.** Every subsequent job matched the paired control on the recorded prefix fields, and all ten final witnesses were byte-identical across arms. No reversals occurred.

A separate sensitivity restarted each search from the accepted donor as the sole founder. All ten starting topology digests changed and all ten survived chart initialization. All 40 jobs completed. Producer work changed in each case and fell 5.1% in aggregate. The four-job endpoint and every available short proof stayed unchanged. This reset discards the original grammar context. Its costs below exclude the donor generation already paid by the passive arm.

| Four-job arm, same binary | Producer work | Construction work | Total native work | Solver CPU, s | Replay CPU, s |
|---|---:|---:|---:|---:|---:|
| Ordinary | 15,534,481 | 0 | 196,805,434 | 30.95 | 13.22 |
| Neutral admission | 15,534,481 | 124,771,565 | 389,136,415 | 55.16 | 17.92 |
| Donor as sole founder | 14,739,765 | 0 | 189,101,009 | 31.25 | 12.34 |

These runs isolate two failure modes. Passive admission can leave the next producer on precisely the old trajectory. Starting from the different topology changed the work, but those changes did not reveal a lower tree score in this four-job horizon.

## Recheck

In `docs/atg` with the research Python environment, reconstruct the summaries and per-job records from the pinned calls, checkpoints and replay receipts.

```sh
Q="$HOME/github/ogi-phylo-results/atg-shift.vh99z6DD"
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
for stage in shift_ordinary shift_ordinary_long shift_ordinary_neutral shift_ordinary_active
do
  python -B "$stage.py" "$Q" --cpus 0,1,2 --check
done
for stage in shift_ordinary_grade shift_ordinary_compare shift_ordinary_active_grade
do
  python -B "$stage.py" "$Q" --check
done
```

The recorded tables are `summary.tsv` and `jobs.tsv` in `ordinary`, `ordinary/matched`, and `ordinary/matched/active`. Reproduction on a new sibling archive requires both installations. Without `--check`, run the short and long phases then their grade, the neutral phase then its comparison, and finally the active phase and its grade.
