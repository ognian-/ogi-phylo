# R19 · Where the Startmat donors help

**The two R18 trees improve together.** Both scored 59,425. Direct
repair left both unchanged. Exchanging clades reduced the score to
59,423 in either order. Only the order starting with the repeat tree
then reached **59,422**, matching the earlier single-founder result.
The [new certificate](../../ogi-phylo-results/larch3-r19.FpyeaYQr/comparison/certify-dc/run/)
checks **52,783–59,422** with UA 1. The two R18 solves that supplied
its trees already used **4,263.897 job-seconds** in total. This is
an assisted result, 16 points above the [tree target](R19-gate.md).
The [single-leader experiment](R19-founder.md) measures a separate
way to produce descendants from one saved tree.

The historical pair also improved together. Each older tree started at
59,408. Both orders reproduced **59,406**. The mixed R18 pair gained
three points against two for the older pair, even though its trees
[differ on fewer shared leaf sets](R19-startmat.tsv). The older pair began
17 points ahead and ended 16 points ahead.

## Ties and input order

A and B are the [prepared donors](R13-donors.md) in archival order.
C and D are the R18 [first](R18-cold-solutions.tsv) and
[repeat](R18-repeat-solutions.tsv) witnesses. The first letter names
the source, the second the donor. Dashes denote direct continuation.
Each score in this table includes one change on the edge from the
reference (UA 1).

| Inputs | Start | Exchange | Indexed | After four calls | Wall s | CPU s |
|---|---:|---:|---:|---:|---:|---:|
| A | 59,408 | – | 59,407 | 59,407 | 80.947 | 79.011 |
| B | 59,408 | – | 59,408 | 59,408 | 55.314 | 47.776 |
| AA | 59,408 | 59,408 | 59,407 | 59,407 | 197.493 | 192.719 |
| BB | 59,408 | 59,408 | 59,408 | 59,408 | 142.616 | 131.462 |
| AB | 59,408 | 59,407 | **59,406** | 59,406 | 177.276 | 176.586 |
| BA | 59,408 | 59,407 | **59,406** | 59,406 | 183.367 | 179.153 |
| C | 59,425 | – | 59,425 | 59,425 | 53.145 | 48.547 |
| D | 59,425 | – | 59,425 | 59,425 | 52.054 | 48.536 |
| CC | 59,425 | 59,425 | 59,424 | 59,424 | 275.506 | 252.633 |
| DD | 59,425 | 59,425 | 59,425 | 59,425 | 233.383 | 201.614 |
| CD | 59,425 | 59,423 | 59,423 | 59,423 | 127.968 | 125.992 |
| DC | 59,425 | 59,423 | **59,422** | 59,422 | 158.396 | 157.726 |

The [independent readbacks](R19-startmat-checked.tsv) explain why a
self-pair is a useful control. Each self-exchange reproduced the
reassignment from its direct trial byte for byte. It preserved the
input topology digest but changed the literal digest. On C the
original labeling gave no indexed gain. The reassigned tree admitted
one. The two mixed orders also gave different topology digests in
each pair. In particular CD and DC had the same score after exchange
and different opportunities for repair. Both saw 12,362 products.
Indexed examined 36,986 quotes on CD and found no gain. On DC it
examined 36,704 and gained one. AB and BA each saw 18,829 products.

## Regenerating descendants

The [earlier four-tree family](../../ogi-phylo-results/larch3-r19-plan/startmat/ancestry.md)
contains two Larch3 outputs costing 59,454 and two matOptimize outputs
costing 59,463 and 59,465. F2 uses the archived family DAG containing
just the Larch3 pair. F4 uses the archived four-tree DAG. Each trial
started with the first Larch3 tree as the literal source and gave its
family DAG to the same exchange operator. Each generated a new
descendant through the fourth call.

| Family | Exchange | Indexed | Pairs | Current | Wide | Wall s | CPU s |
|---|---:|---:|---:|---:|---:|---:|---:|
| F2 | 59,454 | 59,446 | 59,445 | 59,437 | **59,435** | 466.961 | 455.428 |
| F4 | 59,442 | 59,434 | 59,433 | 59,429 | **59,428** | 471.212 | 411.829 |

Exchange and indexed both yielded UA 2. Pairs reduced it to 1, which
held thereafter. The two higher-scoring trees helped the exchange
stage by 12 points. The advantage shrank to seven after the fourth
call. The F2 and F4 input solves cost 841.007 and 1,692.415 job-seconds
respectively (2,916.266 and 6,236.467 CPU seconds), before merging,
qualification and the timed trials above.

### Withholding all three older descendants

The [input ledger](R19-startmat-inputs.tsv) records two menus from the
[historical route](../../ogi-phylo-results/larch3-origins.nETEeRzn/startmat/README.md).
Both start on the 59,416 tree. P supplies the Hamming union DAG at
59,420 and an optional tree. Q rebuilds a union of 59,418, that
optional tree and the Hamming DAG. Q then supplies the rebuilt DAG,
a second copy of 59,416 and the 59,419 low repair. The historical
merger materializes the DAG. R18 needs a tree first, so Q puts one
copy of 59,416 ahead of the DAG. The same order applies to every Q
trial. Both menus use the same four repairs as the pair comparison.

* **H** uses the historical 59,434 descendant of 59,442 as the
  optional tree. QH also admits the two siblings at 59,432 and
  59,435. Its rebuilt union matches the historical bytes.
* **0** omits the optional tree and both siblings.
* **2** and **4** use the fresh F2 and F4 endpoints respectively.
  Both exclude all three older descendants. F2 ties one sibling at
  59,435. Their different hashes distinguish them.

| Menu | Exchange | Indexed | Pairs | Current | Wide | Wall s | CPU s |
|---|---:|---:|---:|---:|---:|---:|---:|
| P0 | 59,414 | 59,412 | 59,411 | 59,411 | 59,411 | 446.566 | 421.691 |
| PH | 59,412 | 59,411 | 59,410 | 59,409 | 59,409 | 609.650 | 520.754 |
| P2 | 59,412 | 59,411 | 59,410 | 59,409 | 59,409 | 538.510 | 507.581 |
| P4 | 59,412 | 59,410 | 59,409 | 59,409 | 59,409 | 389.607 | 360.736 |
| Q0 | 59,414 | 59,412 | 59,411 | 59,411 | 59,411 | 473.651 | 463.194 |
| QH | 59,412 | 59,410 | 59,409 | 59,409 | 59,409 | 513.638 | 483.869 |
| Q2 | 59,412 | 59,411 | 59,410 | 59,409 | 59,409 | 512.885 | 483.390 |
| Q4 | 59,412 | 59,410 | 59,409 | 59,409 | 59,409 | 467.537 | 409.297 |

P0 and Q0 produced byte-identical exchange and final trees. Restoring
the historical branch improved both menus by two points. Replacing
that branch with either fresh descendant also recovered **59,409**.
The F4 descendant reached it on the second repair call in both menus.
The F2 descendant needed the third. All six final trees at 59,409
have distinct topology digests.

The two matOptimize inputs helped produce a better descendant. The
Larch3 pair alone supplied a descendant that ultimately tied its
score in these menus. Both menus still use
the Hamming and 59,416 inputs. These tests leave open which inputs
a new search needs to reach 59,406.

Times include the two optimizer processes and each Q merge. For
paths using a fresh replacement, add its F2 or F4 preparation row
once, even if both menus consume that descendant.

## Work and verification

The [per-trial table](R19-startmat-comparison.tsv) reports incumbent
scores through all four calls. The [event ledger](R19-startmat-events.tsv)
keeps unsuccessful calls as well. Each optimizer ran the installed
R18 executable with one thread, 8,192 MiB, seed 799403361 and a
1,200-second limit. Direct trials ran one literal-start round.
They paid for reassignment and kept the supplied literal on a tie.
The 12 billion work allowance included the audit.
A return code of 3 denotes a bounded run with a checked winner.

A trial with exchange used two optimizer processes.

1. Compact exchange wrote a tree, ran indexed repair and opened the
   resulting chart with zero TBR passes. The exchange column scores
   the saved tree *before* repair.
2. A fresh process started on that exchange tree and ran the direct
   menu of indexed, pairs, current and wide repairs. The repeated
   indexed call matched the first in work, quotes and outcome,
   including the output bytes whenever it published a tree.

The [costs](R19-startmat-costs.tsv) include both executions of indexed
repair. The comparison sums both processes for each mixed or self
trial. Q trials include the union job. The table gives menu work to
the first gain and to the first occurrence of the final score. Intake
and audit work are separate. Exchange work includes its publication
charge. Per-stage wall time is available only for the continuation
menu. Wall and process CPU times cover each whole
command, including unsuccessful calls. Host load varied during these
trials. The elapsed times describe these runs, with no speed ranking.

For DC the first gain cost 1,403,431,423 exchange units. The second
took the total to 2,945,295,247. That first process finished in
100.677 s. The repeat of indexed plus the remaining three calls used
another 57.719 s including assignment. On AB the first gain took
1,464,165,010 units and the second brought it to 2,991,142,951. The
first process took 100.776 s. The repeat and remaining calls took
76.500 s. No call beyond indexed gained on these two pairs.

The [acquisition ledger](R19-startmat-acquisition.tsv) charges the
full archived R18 solves for C and D, including their original proof
issuance. They used 10,811.813 CPU seconds together. Including
both new DC optimizer processes, proof issuance and the fresh native
verification brings that path to 4,903.840 job-seconds and 11,440.637
CPU seconds. The group-wide R12 check is accounted for separately.
The [historical ledger](R13-donors.md) for A and B records at least
7,674.67 job-seconds and 8,638.30 CPU seconds, including common stages
once. It omits earlier jobs including the four trees used in the family
comparison. These are sums of job durations. Overlap and missing timers
prevent an end-to-end cold time estimate.

The [frozen checker](benchmark-r14-startmat-check.cpp) linked to R12
reopened each distinct tree file per group against the original
source, with 104 readbacks of 80 distinct files. It checked the
fixed labels, UA, 33,039 named leaves, all 29,903 reference sites
and the site-score sum. The raw source scores 60,019 with its stored
labels. The historical starting value of
59,946 uses [free internal labels on that topology](../../ogi-phylo-results/startmat-matoptimize-plateau.vovZicRi/baseline/verify/VERIFICATION.json).
Both include UA 2.

The [native replays](R19-startmat-proofs.tsv) checked the common lower
bound of 52,783 with the upper witnesses and the same observation and
reference digests. DC used a fresh proof on the original source
(449.453 s to issue including internal replay, then 32.094 s to verify).
AB matched the historical 59,406 witness byte for byte and verified
with its archived source DAG and proof in 39.557 s. The other trees
have independent scoring checks on the same coordinates.

The 59 measured commands in this comparison used 7,517.290 job-seconds
and 6,977.450 CPU seconds, including 368.504 and 307.411 respectively
for the independent tree checks. This includes all 58 repair calls
that exhausted their menus without a new tree, counting repeated
indexed checks separately. It excludes historical acquisitions.

## Repeat the controls

The [archive](../../ogi-phylo-results/larch3-r19.FpyeaYQr/comparison/)
holds the inputs’ digests, commands, actual affinities, stdout, stderr,
return codes, timers, checked trees and proofs. In the input ledger,
`comparison/` denotes this archive. Other paths are relative to the
results root. Run these commands from `publication/` on an available
logical CPU. This serial order repeats the comparisons. The measured
trials used several concurrent lanes.

~~~bash
set -euo pipefail
A=$(realpath ../../ogi-phylo-results)
O=$(mktemp -d "$A/startmat-r19-recheck.XXXXXXXX")
cpu=9
run_startmat_trial() { ./benchmark-r19-startmat.sh "$A" "$O" "$cpu" "$@"; }
check_startmat_group() { ./benchmark-r19-startmat-check.sh "$A" "$O" "$cpu" "$1"; }
for id in a b c d; do run_startmat_trial "$id" direct; done
for id in aa ab ba bb cc cd dc dd; do
    run_startmat_trial "$id" exchange
    run_startmat_trial "$id" continue
done
check_startmat_group pairs
check_startmat_group inputs
./benchmark-r19-startmat-pin.sh "$A" "$O" "$cpu"
for id in f2 f4 p0 ph q0 qh p2 p4 q2 q4; do
    if [[ $id == q* ]]; then run_startmat_trial "$id" union; fi
    run_startmat_trial "$id" exchange
    run_startmat_trial "$id" continue
    check_startmat_group "$id"
done
./benchmark-r19-startmat-report.pl "$A" "$O" "$O/report"
~~~
