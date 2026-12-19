# R19 · The same Hamming graft with two 59,422 trees

**Combining the saved graft search with the R18 mixed tree gave
59,421.** The same procedure with the earlier 59,422 witness
reproduced the historical 59,420 tree byte for byte. Both new receipts
certify a 52,783 lower endpoint with UA cost one. These comparisons
use a prepared graph of alternative trees. They measure its value
after acquisition and carry no founder-only credit.

[Stage costs and hashes](R19-graft.tsv) · [Raw receipts](../../ogi-phylo-results/larch3-r19.FpyeaYQr/graft/) · [Earlier lineage](R19-plan.md#3-startmat--find-out-where-complementary-trees-come-from)

## Rebuilding the join

The original distance-one experiment divided 33,039 observations
into a 20,267-tip cohort and the remaining 12,772 tips. We reused
the two [optimized halves](../../ogi-phylo-results/startmat-hamming-one.js9vnYuf/REPORT.md)
scoring 25,392 and 41,583. The reconstruction priced all 29,304
proper attachment edges in the first direction and 19,253 in the
second. The best choice joined the two roots at **66,974 / UA 1**.
Both the reconstructed topology file and the independently assigned
literal match their archived counterparts byte for byte. Rebuilding
and checking the join took 214.233 wall seconds including setup,
with 210.548 CPU seconds.

The historical full search subsequently allowed moves across the
two groups, reached 59,426 and saved a source DAG. Its SHA-256 begins
with `fc26bc0b`. Both comparisons use this exact graph. We reran
the join and both chart searches. The prior optimization of the two
halves and the cross-group search were taken from the archive.
Their [earlier measured durations](R13-donors.md) sum to 3,680.85
job-seconds before accounting for preparation, the other parent,
a merge or proof work. Those jobs could overlap.

## Recombining the alternatives

| First tree supplied to the merge | Tree after chart search | Chart work | Proof work | Independent replay |
|---|---:|---:|---:|---:|
| [R18 repeat then first, with repair](R19-startmat-comparison.md) | 59,421 | 25,826,686,635 | 16,782,307,026 | 2,037,016,805 |
| [Historical serial leader and repairs](../../ogi-phylo-results/larch3-r19-plan/startmat/ancestry.md) | 59,420 | 26,348,688,106 | 16,782,330,485 | 2,037,054,394 |

The chart value is exact on the merged family. It gives a feasible
tree for the full optimization problem. Equal initial scores left
different opportunities for exchange. The one-point difference is
specific to these inputs. Timing varied with concurrent work.

The first check attempted to reuse the earlier 59,422 receipt with
the new 59,421 tree. The verifier correctly rejected the changed
witness hash. We retained that rejection under `prior-witness-check/`.
Each successful check now uses a fresh certificate issued with the
original 59,946 founder and the new literal. The two independent
checks agree with the issuers. A separate reader also checked every
named observation and all 29,903 reference columns, scored each
literal and recomputed its topology score.

## Reproduction

The archived [private tools](../../ogi-phylo-results/larch3-r19.FpyeaYQr/graft/tools/)
are inputs to this experiment. They are outside the production
distribution. The [driver](benchmark-r19-graft.sh) pins the raw data,
the private chart binary, the R18 verifier and the donor artifacts.
Set `STARTMAT_DATA` to the input directory if it is outside
`$HOME/matsen/larch/data/startmat`. The current driver issues
the new certificates directly.

~~~bash
a=../ogi-phylo-results
r=$a/larch3-r19.FpyeaYQr
(cd "$r/graft" && sha256sum --quiet -c SHA256SUMS inputs.sha256)
python3 -B publication/benchmark-r19-graft.py "$r/graft" | cmp - publication/R19-graft.tsv
publication/benchmark-r19-graft.sh "$a" "$r" "$r/graft/tools" "$(mktemp -d)/graft" 15
~~~
