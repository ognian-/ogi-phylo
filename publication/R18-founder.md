# R18 · Startmat leader time and single-rule replacements

**Keep the fourth repair call.** The saved leader reached 59,449 after
three calls and **59,441** after four. All eight paths from targeted
replacements tied the three-call score. Running the leader longer during
a separate timed comparison left both the handoff and final tree unchanged.

The [12 trials](R18-founder.tsv) start from saved R17 trees. Neither
their results nor their costs enter [cold qualification](R18-gate.md).
The best warm score here remains 35 above the prepared 59,406 target.
The [design](../../ogi-phylo-results/larch3-r18.5ojYkZo9/startmat/design.md)
records the matched horizons and two ranks per scout. It was written
after the first direct controls, before the timed and replacement trials.

## Where the scores separate

The two R17 launches saved the same leader bytes. We also took both
retained scouts tied with that leader in the repeat launch. All three
inputs scored 59,466 with two changes on the edge from the fixed reference
(UA). Each direct control paid to reassign the internal labels on its own
topology. On a tie, the literal run kept the supplied tree and the
normalized run used the reassignment.

Each received one round, 12 billion work units including the audit,
one thread and 8,192 MiB. All six paths reached 59,458 with UA 2 at
`indexed`, then 59,457 with UA 1 at `pairs`. UA stayed at one thereafter.

| Starting tree | Third, literal | Third, normalized | Fourth, literal | Fourth, normalized |
|---|---:|---:|---:|---:|
| Leader | 59,449 | 59,449 | **59,441** | 59,442 |
| Scout 1 | 59,450 | 59,449 | 59,446 | 59,445 |
| Scout 2 | 59,449 | 59,449 | 59,445 | 59,444 |

The third producer, `current`, left five of the six paths tied.
The fourth, `wide`, gained seven or eight on the leader and four or
five on the scouts. The choice of labeling helped the two scouts by one
point each and cost the leader one point.

The [event ledger](R18-founder-events.tsv) separates search, selection
and publication charges. For the leader literal, assignment consumed
1,374,105,086 units. The next four calls spent 5,780,985,593 units,
including 5,416,005,227 on publication (93.7%). The separate audit
cost 103,366,366 units. Lowering publication cost could make more
complete continuations affordable.

## How much of the protected time reached the leader?

Both arms gave the saved leader two threads, 16,384 MiB, 640 seconds
overall and a 340-second SPR window. The [SPR controller](../src/larch3_plateau_spr.cpp)
caps `--leader-seconds` at the available time after margins. Both
arms used `--leader-pulses 16 --scout-waves 2`.

| Leader observation | Short | Long |
|---|---:|---:|
| Requested seconds | 165 | 336 |
| Assigned seconds | 165.000 | 309.998 |
| Worker wall seconds | 161.105 | 302.654 |
| Completed full passes | 4 | 5 |
| Effective radius | 16 | 32 |
| Pairs examined | 473,298,304 | 2,427,532,695 |
| Drift pulses started | 0 | 0 |
| Checked leader score | 59,466 | 59,466 |
| Subsequent scout waves | 2 | 0 |

All [four workers](R18-founder-workers.tsv) reached their time caps with
checked trees. Neither scout improved. Each arm handed off 59,466,
retained no scout donor and ended enrichment at the time limit. The
same four repairs then reproduced the leader literal's final bytes.
The short and long trials used 545.531 and 668.468 process CPU seconds.
They ran concurrently on sibling hardware threads, CPUs 9 and 11 versus
8 and 10. This comparison measures a restart on a saved leader. Neither
arm reached a neutral pulse, so it leaves the value of more pulses during
a cold descent unresolved.

## What changes when a scout supplies one partition?

A cover is a set of named leaves. At a shared cover with different
child partitions, [the native intervention](../src/larch3_plateau_exchange.cpp)
forces the donor's partition at one selected cover. The option
`--replace-rule N` takes a one-based rank. The leader keeps its other shared choices.
Donor-only descendants can enter until the next shared cover. Ranking
favors pairs whose partitions differ even after suppressing zero-change
internal edges in both trees, then smaller covers, then the cover hash
and local identifier. Contraction affects ranking only.

The leader and scout 1 differed on 1,020 shared covers, including 32
with visible differences after contraction. For scout 2 the counts were
572 and 11. The [independent census](R18-founder-census.tsv) also
compared trees contracted **before** finding shared differences. It found
34 and 12 respectively. Changes below a common raw rule can change the
partition visible at an ancestor.

| Scout and rank | Leaves | Child counts, raw | Child counts, contracted | Third, literal | Third, normalized |
|---|---:|---|---|---:|---:|
| 1, first | 3 | 2 → 2 | 2 → 2 | 59,449 | 59,449 |
| 1, second | 4 | 3 → 2 | 3 → 2 | 59,449 | 59,449 |
| 2, first | 7 | 2 → 3 | 2 → 4 | 59,449 | 59,449 |
| 2, second | 7 | 3 → 2 | 3 → 2 | 59,449 | 59,449 |

Every trial first reproduced the six direct leader files byte for byte,
including assignment. The new partition and its reassignment each
scored 59,466 with UA 2. Both continuations then reached 59,458,
59,457 and 59,449. All eight third-step topology digests differ. The
[rule ledger](R18-founder-rules.tsv) charges 11.561–11.564 billion
additional units per trial against a 16 billion allowance, including
screening, intervention, reassignment and both continuations. All
completed their three calls. The four runs kept the direct 59,441 tree.
A fourth call on the intervened paths remains unmeasured.

Across direct controls, neither side adopted the other side's raw rule
at any compared cover. After contraction, both leader labelings first
showed a scout 2 rule on call four. Its local census identifier is 42472.
Only one shared difference in this pair has seven leaves and contracted
arity 2 → 4, matching scout 2 rank 1. Forcing it earlier did not improve
the three-call score. The coincidence cannot assign the fourth-call gain
to this rule alone.

The ledger's presence strings list leader and scout literal starts, then
their reassignments, then four producers in each of four paths in order
(leader literal, leader normalized, scout literal, scout normalized).
A census row labeled `neither` can include a missing cover or a new partition.

## Verification and reproduction

The archived [checks](benchmark-r18-startmat-check.pl) and
[direct replay](benchmark-r15-startmat-replay.sh) used the independent
[original-coordinate reader](benchmark-r14-startmat-check.cpp). It
checked 33,039 leaves and 29,903 sites against the original observations
and fixed reference, including every saved founder event and final
witness. All 106 founder events verified. The 126 readbacks include
repeated files and consumed 7,314,161,172 units outside the optimizer.
Every trial stopped at its one-round limit.

From the research checkout, regenerate the five tables from the
[archive](../../ogi-phylo-results/larch3-r18.5ojYkZo9/startmat/) using
the [report script](benchmark-r18-startmat-report.pl). This checks
both the optimizer and replay manifests, reconciles costs and joins
the two [censuses](benchmark-r18-startmat-census.pl) to the direct paths.

~~~bash
set -euo pipefail
A=$HOME/github/ogi-phylo-results
E=$A/larch3-r18.5ojYkZo9
T=$(mktemp -d)
publication/benchmark-r18-startmat-report.pl "$E/startmat" "$T/report"
for table in "$T"/report/*.tsv; do cmp "$table" "publication/$(basename "$table")"; done
~~~

For fresh trials the [direct driver](benchmark-r18-startmat-pairs.sh)
pins the R17 installation. The [warm driver](benchmark-r18-startmat-run.sh)
uses the preliminary R18 binary for timing and the checked pilot for
interventions. Run the direct controls first. The recorded CPU masks,
binary hashes and times are in the trial table. Timing and clock-limited
outcomes can vary across launches.

~~~bash
out=$T/fresh
pair=publication/benchmark-r18-startmat-pairs.sh
trial=publication/benchmark-r18-startmat-run.sh
"$pair" "$A" "$out" 8 leader literal
"$pair" "$A" "$out" 9 leader normalized
"$pair" "$A" "$out" 10 scout1 literal
"$pair" "$A" "$out" 11 scout1 normalized
"$pair" "$A" "$out" 8 scout2 literal
"$pair" "$A" "$out" 10 scout2 normalized
for scout in scout1 scout2; do
    publication/benchmark-r18-startmat-census.pl "$A" "$out" "$scout"
done
"$trial" "$A" "$E/pre/larch3" "$out" 9,11 short & short=$!
"$trial" "$A" "$E/pre/larch3" "$out" 8,10 long & long=$!
wait "$short"
wait "$long"
bin=$E/pilot/checked/larch3
"$trial" "$A" "$bin" "$out" 8 scout1 1
"$trial" "$A" "$bin" "$out" 10 scout2 1
"$trial" "$A" "$bin" "$out" 12 scout1 2
"$trial" "$A" "$bin" "$out" 14 scout2 2
publication/benchmark-r18-startmat-report.pl "$out" "$T/fresh-report"
~~~
