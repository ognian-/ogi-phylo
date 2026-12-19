# R19 · Two repair orders from one saved Startmat leader

**Both twelve-call searches reached 59,426 / UA 1.** The direct run took
six calls to reach that score. The split run took nine plus an exchange.
Its two branches ended at 59,430 and 59,428. The exchange kept the
better score and indexed repair gained two. These runs miss 59,422 by
four and the prepared 59,406 by twenty. The second branch cost more
and tied the direct score.

[Measured runs](R19-founder.tsv) · [Every producer and publication](R19-founder-events.tsv) · [Evidence directory](../../ogi-phylo-results/larch3-r19.FpyeaYQr/founder/)

## What was held fixed

All trials reopened the exact [R18 first leader](../../ogi-phylo-results/larch3-r18.5ojYkZo9/cold/Startmat/solution/optimization/search/spr-leader.pb)
at **59,448 / UA 2**. The [SPR ledger](../../ogi-phylo-results/larch3-r18.5ojYkZo9/cold/Startmat/solution/optimization/search/LEDGER.jsonl)
records 24 full passes, six completed neutral pulses and a seventh
started. The leader ran for 1,175.02 seconds. The warm trials checked
the original labels and kept them on a tie. They added no SPR pulses
and received no donor or proof.
Only the cold qualification runs include acquisition of the leader.

The fixed-call trials had 1,200 seconds, one thread, 8,192 MiB and
30 billion work units each, including six billion reserved for the
partition audit. Three direct rounds and one split round per branch
plus one round after exchange each completed twelve producer calls.
Publication, selection and exchange count against the common cap.
Actual costs differed. The processes used CPUs 8 and 10 while other
work ran on their sibling hardware threads. Times describe this host
load and provide no isolated speed comparison.

| Path | First | Second | Third | Fourth |
|---|---:|---:|---:|---:|
| Direct, both trials | 59,440 | 59,439 | 59,433 | 59,430 |
| Direct, second round | 59,427 | 59,426 | 59,426 | 59,426 |
| Split, independent reverse order | 59,440 | 59,432 | 59,431 | 59,428 |
| Split, after exchange at 59,428 | 59,426 | 59,426 | 59,426 | 59,426 |

Direct used indexed, pairs, current and wide in sequence. Its third
round was flat. The reverse order began at the saved leader. Both
trials emitted byte-identical checked outputs through the first four
calls. The split run spent 16.06 billion trajectory units and 209
million audit units. The direct run spent 10.55 billion and 139 million.
Repair publication alone cost 12.19 billion versus 8.13 billion.
Direct first reached 59,426 at 10.12 billion trajectory units and
the split run at 15.91 billion. Their final trees differ.

## How much diversity did the two orders supply?

The [named-leaf census](R19-founder-partitions.tsv) counts shared leaf
sets whose division into children differs. The two inputs to exchange
disagree on 16 such sets. Contracting internal edges without a change
reduces that count to six. Exchange retained seven contracted partitions
specific to the direct parent and nine specific to the reverse parent.
It recombined branches even though the score stayed at 59,428.

The final 59,426 trees disagree at nine raw and **four contracted**
shared leaf sets. By comparison, the [two R18 cold launches](R19-startmat.tsv)
differ at 66 contracted sets and the prepared donors at 180. None
of the 12 and 13 contracted partitions unique to one warm endpoint
within this pair appear in the prepared 59,406 tree. This comparison
describes the available alternatives. It cannot establish why particular
trees scored better.

The census labels the direct and reverse inputs 1 and 2 in `parents`,
then the single and split winners 1 and 2 in `endpoints`. Count the
work field once per pair across both views.

## Why protect the fourth call

The 600-second comparisons allowed up to six rounds per branch and the
same work cap. CPU 10 ran direct and CPU 8 ran split in these trials.
The [first split pilot](../../ogi-phylo-results/larch3-r19.FpyeaYQr/founder/clock-split/run/RESULT.json)
reserved three fifths of the remaining repair window before the first
menu. A 122-second pairs call left too little of the 183.5-second
branch window for wide verification. The pilot returned 59,433 after
236.8 seconds overall. The ledger records the incomplete fourth call.
The [direct control](../../ogi-phylo-results/larch3-r19.FpyeaYQr/founder/clock-single/run/RESULT.json)
finished twelve calls in 439.6 seconds with the same 59,426 witness
bytes as before. I edited its wrapper while the binary was running.
The [wrapper failed](../../ogi-phylo-results/larch3-r19.FpyeaYQr/founder/clock-single/WRAPPER.md)
after publication and timing, before recording the child exit code
and end date. The manifest checks and independent replay ran separately.

The [revised optimizer](../src/larch3_production_optimize.cpp) lets
each first menu use the remaining shared work and time. Only further
rounds must fit the branch share. Direct gets two fifths and the
alternate gets two thirds of what remains at its start. The remainder
can fund exchange and one more full menu. These shares apply to both
work and time. Unspent work returns to the common allowance. Any
incomplete attempt keeps its cost and the best checked witness survives.

The [revised 600-second trial](../../ogi-phylo-results/larch3-r19.FpyeaYQr/founder/protected-split/run/RESULT.json)
finished **both fourth calls**. Direct took 232.4 seconds against a
182.3-second share and reached 59,430. Reverse took 219.3 seconds
against 148.8 and reached **59,428 / UA 1**. The assignment and eight
repairs matched the corresponding fixed-call outputs byte for byte.
Both branches stopped before a second round. Four seconds remained
in the repair window. The partition comparison consumed 20,028,272
units before the deadline stopped it. No exchange ran. The final
tree passed independent replay. The optimizer used 507.9 seconds
of wall time and 486.3 seconds of CPU time. The `incomplete` column
counts interrupted repair calls only. The `stop` column records the
interrupted comparison as `screen_limit`.

On a cold start the alternate can begin from a retained scout or leader
whose new partitions complement direct and whose price deficit fits
the measured direct gain. Equal scores remain eligible. The screen
compares partitions of named leaves, ignoring internal labels and
sibling order. It skips exchange for identical partitions. A strict
exchange of tied parents followed by a flat menu can try the other
parent order if the observed cost and remaining event slots fit.
The [native tests](../tests/topology_certify/production_optimize.cmake)
include a pair of 13s with different UA costs that yields 12 in both
orders.

## Independent checks

The [replay script](benchmark-r19-founder-check.sh) checks saved event
trees and the final witness against the original 33,039 observations
and 29,903 reference columns. It separately replays the [R18 certificate](../../ogi-phylo-results/larch3-r18.5ojYkZo9/cold/Startmat/solution/certificate/)
with the R18 verifier and matches observation and reference digests.
This supplies the 52,783 lower endpoint once for the shared problem.
Its replay work is charged to the first direct trial. The trial scores
are independently checked upper endpoints. No new proof production is
credited. The original upper endpoint of the R18 certificate stays
attached to its own source. During the first direct replay, a wrapper
edit interrupted the script after successful verification of the lower
receipt. The [remaining profile checks](../../ogi-phylo-results/larch3-r19.FpyeaYQr/founder/resume-profiles.sh)
ran against that saved replay.

## Reproduction

The archived `pilot` was built before protection of the first menu.
The `grace` binary contains that change. Input hashes, complete
invocations and timings are beside each run. These commands reproduce
the trial settings from this checkout on the same host. Running them
sequentially changes concurrent load. Clock limits can change which
publications finish.

~~~sh
A=$(realpath ../ogi-phylo-results)
B=$A/larch3-r19.FpyeaYQr/founder
O=$(mktemp -d)
P=publication/benchmark-r19-founder
"$P.sh" "$A" "$B/pilot" "$O" 8 single calls
"$P.sh" "$A" "$B/pilot" "$O" 10 split calls
"$P.sh" "$A" "$B/pilot" "$O" 10 single clock
"$P.sh" "$A" "$B/pilot" "$O" 8 split clock
"$P.sh" "$A" "$B/grace" "$O" 8 split protected
"$P-check.sh" "$A" "$O/calls-single" 8
for name in calls-split clock-single clock-split protected-split; do
    "$P-check.sh" "$A" "$O/$name" 8 "$O/calls-single-replay"
done
"$P-census.sh" "$A" "$O" 10
python3 "$P-report.py" "$O" "$O/tables" calls-single calls-split clock-single clock-split protected-split
~~~
