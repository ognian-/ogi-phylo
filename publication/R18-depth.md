# R18 · Recovering the d4 lower bound from a shared checkpoint

The R18 pilot reached **11,049** under the original d4 production cap
and **11,051** under the larger cap. The R17 policy stayed at 11,047 at
both caps. The larger R18 run reproduced the [manual R17 proof](R17-d4-recovery.tsv)
byte for byte. It still fell four short of the strongest imported bound.
Neither control case gained a point.

These are warm comparisons. Each R18 launch ran one automatic command
from a checkpoint in the first R17 cold solve. The [plan](benchmark-r18-depth-plan.md)
set the starting step one call **before** the first saved integer stall.
The controller had to observe that stall itself. In all four runs the
next proof and discovery file matched the original stalled state exactly.
The R17 executable independently verified all four R18 solutions.
Only launches from original founders enter [release qualification](R18-gate.md).

## Results at fixed caps

Production and internal verification use separate units. The table gives
production in billions, including each path's shared prefix once. Each
path also had 120 billion verification units. The [path ledger](R18-depth.tsv)
gives exact charges and digests. The [call ledger](R18-depth-calls.tsv)
includes all calls after the prefix, including the failed d3 refit and
the discarded tails.

| Case | Cap | Literal tree | R17 charged | R17 lower | R18 charged | R18 lower |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 248 | 11,870 | 141.339 | 10,995 | 247.762 | 10,995 |
| d3 | 336 | 9,364 | 335.972 | 7,941 | 336.000 | 7,941 |
| d4 | 280 | 14,227 | 279.977 | 11,047 | 279.843 | **11,049** |
| d4 | 326.026 | 14,227 | 325.763 | 11,047 | 325.763 | **11,051** |

For the original caps the R17 comparisons come directly from the
[recorded launches](R17-cold-stages.tsv). For the larger d4 cap the
[control](benchmark-r18-depth-control.sh) keeps steps 0–4 from that
launch. It reproduces the R17 controller's abundant-time decisions with
three separate certificate commands. The first changed grant is 96
billion at step 5. Their final proof matches the independently replayed
R17 d4 proof. The cap of 326,025,531,036 comes from the production
cost of the earlier manual recovery.

## Where d4 improved

Both R18 paths resumed from R17 step 2 after 117,949,613,789 production
units. Their first two calls produced identical proofs and banks. The
ordinary portfolio switch reached 11,049. At the original cap only
8.448 billion units remained, below the pilot's 15 billion minimum
for a full refit. Two further calls left the same lower bound.

The larger path used the remaining budget for the following sequence.
Clocks are seconds on the shared research host.

| Resumed stage | Policy | Lower | Cumulative production | Rows | Load | Replay | Other | Whole call |
|---:|---|---:|---:|---:|---:|---:|---:|---:|
| 0 | Two sweeps | 11,047 | 155,093,754,199 | 48,989 | 6.39 | 2.55 | 88.31 | 97.25 |
| 1 | Ordinary portfolios | 11,049 | 271,552,083,955 | 61,682 | 8.90 | 6.10 | 251.90 | 266.89 |
| 2 | One four-sweep refit | 11,050 | 306,120,189,252 | 61,916 | 13.10 | 2.46 | 57.24 | 72.80 |
| 3 | Two four-sweep refits | **11,051** | **322,136,180,765** | **62,635** | 10.63 | 2.42 | 22.42 | 35.47 |
| 4 | Two sweeps after failed restore | 11,051 | 325,762,918,823 | 6,036 | 3.99 | 2.41 | 6.56 | 12.96 |

At stages 1 and 2, both the proof and the bank matched the corresponding
manual follow-ups. At stage 3 the proof matched, while the bank differed.
The pilot requested two rounds in the last refit call where the manual
run used three. The packing reached 1,082,921 / 98. Through this first
crossing the solver charged 20,830,130,359 verification units, including
488,493,851 for rechecking the resumed proof. The final unsuccessful
restore consumed more work but left stage 3 as the selected certificate
and checkpoint. The smaller d4 run likewise kept 64,259 rows over a
3,667-row replacement at the same score.

## Controls and costs

- **d1.** The portfolio switch raised the fractional packing from 10,994.5
  to 10,995. The integer bound stayed fixed. The pilot spent 106.423
  billion more production units than R17. It retained 48,504 rows after
  the final restore failed.
- **d3.** The switch matched the [manual switch](R17-switch.tsv) on
  both proof and bank. The next refit ran for 94.38 seconds and returned
  no receipt. The controller charged both full grants, 22,313,951,367
  production and 114,617,417,353 verification units. These conservative
  debits explain the exhausted counters. Actual partial work is unknown.
  The selected bank held 106,571 rows. The [earlier manual refit](R17-depth-tail.tsv)
  from the same bank used 38.206 billion production units and kept 7,941.

The pilot records loading, internal proof replay and whole-call clocks.
For full refits loading includes opening the proof and rebuilding the
bank. For ordinary calls it covers optional checkpoint reconstruction
and selection. Other time is the remainder of the call, including
solving, setup and publication. There is no separate solve-only clock.
Startup and restore work overlap. The receipt clock covers the producer
inside a call. All these components are included in the relevant totals.
The later standalone verification is separate and reports no work
counter for a solution. Clock comparisons are descriptive because
the launches shared a host and used fresh deadlines.

## Reproduction

The [archived inputs and results](../../ogi-phylo-results/larch3-r18.5ojYkZo9/depth/)
use the checked R18 pilot with SHA-256
`d10c40defa31cf4361472e1c22110f278f38ca2582f65733445751d630c7f1df`.
From the research checkout, regenerate the ledgers with Perl, JSON::PP
and Digest::SHA.

~~~bash
set -euo pipefail
r17=$HOME/github/ogi-phylo-results/larch3-r17.beSc2vA4
r18=$HOME/github/ogi-phylo-results/larch3-r18.5ojYkZo9
out=$(mktemp -d)
publication/benchmark-r18-depth-report.pl "$r17" "$r18/depth" "$out/report"
cmp publication/R18-depth.tsv "$out/report/R18-depth.tsv"
cmp publication/R18-depth-calls.tsv "$out/report/R18-depth-calls.tsv"
~~~

The [reader](benchmark-r18-depth-report.pl) checks stage costs, lineage,
literal and proof digests, the resumed bank, the first stalled state and
the independently checked endpoints. R17 stage numbers retain their
original indices. R18 numbers start at zero on resume. The selected
stage supplies the final certificate. For the extended R17 control it
is the last completed invocation. The manual match columns compare the
named R17 follow-up to the R18 call. A dash denotes an unavailable or
inapplicable measurement.

To repeat the searches in fresh directories, use the [driver](benchmark-r18-depth.sh)
with the original R17 research archive. The four R18 jobs originally ran
concurrently on the CPU numbers below.

~~~bash
bin=$r18/pilot/checked/larch3
driver=publication/benchmark-r18-depth.sh
publication/benchmark-r18-depth-control.sh "$r17" "$out/control"
taskset -c 0 "$driver" "$bin" "$r17" d4 crossing "$out/d4-crossing"
taskset -c 2 "$driver" "$bin" "$r17" d4 original "$out/d4-original"
taskset -c 4 "$driver" "$bin" "$r17" d1 original "$out/d1-original"
taskset -c 6 "$driver" "$bin" "$r17" d3 original "$out/d3-original"
publication/benchmark-r18-depth-report.pl "$r17" "$out" "$out/new-report"
~~~
