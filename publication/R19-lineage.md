# R19 · Earlier d1 growth

**A fresh continuation from R18's own opening reached 10,998–11,870
with UA cost zero.** Reopening a partially priced portfolio recovered
the extra point before the first exchange. The prepared 11,000 and
the assisted 11,015 still use other inputs. See the [matched searches
and transfers](R19-d1.md) for the corresponding controls.

The test starts one step earlier than the matched d1 comparisons.
R18's [first challenger](../../ogi-phylo-results/larch3-r18.5ojYkZo9/cold/d1/solution/step-0/)
had 17,486 rows, the same count as the [earlier rows experiment](TEMPORAL.md).
That earlier path supplied the opening for the [R12 portfolio](R12.md)
which reached 10,999. We followed the order of operations without
using its bank, its proof or its tree. Two rounds with final branching
disabled let us spend the difference on a portfolio and a capacity
exchange. The new bank differs from the earlier 21,229-row bank.

| Last stage | Lower bound | Saved rows | Producer units so far | Internal checks so far |
|---|---:|---:|---:|---:|
| R18 step 0 | 10,996 | 17,486 | 37,703,995,382 | 1,588,165,410 |
| Reprice all rows and grow twice | 10,997 | 21,099 | 125,494,768,346 | 2,315,937,897 |
| Ordinary portfolio | 10,997 | 23,413 | 200,495,166,619 | 2,679,966,820 |
| Reopen and try one exchange | **10,998** | 23,414 | 205,382,162,425 | 3,407,813,246 |
| Two-sweep continuation | 10,998 | 30,686 | 235,889,346,352 | 3,771,630,749 |

The portfolio exhausted its discovery allowance after two completed
passes. The [stage log](R19-lineage.tsv) uses 0/0 to indicate an absent
final price. On the next call the opening fit gave 21,996/2. The
first round added one projection and needed zero additional pivots.
The further 16 passes preserved that value. Each call retained a
checked proof, including the limited call.

The [script](benchmark-r19-lineage.sh) subtracts the actual R18 prefix
from both limits and passes the remaining work to later stages. It checks
the literal tree, proof chain and scores after each call using the installed
R18 verifier on isolated source and proof files. The prefix's 854.20
seconds plus the four producer clocks sum to 1,964.80 seconds. The
separate calls each had a 1,560-second ceiling. Only a fresh launch
tests the single 1,980-second limit, including its final verification.

To repeat the warm path from the research checkout with the same
development executable, use a fresh destination.

~~~bash
a=../ogi-phylo-results
r=$a/larch3-r19.FpyeaYQr
taskset -c 14 publication/benchmark-r19-lineage.sh \
  "$a/larch3-r18.5ojYkZo9" "$r/setup/dev2" "$(mktemp -d)/lineage"
~~~

The [original files](../../ogi-phylo-results/larch3-r19.FpyeaYQr/lineage/)
include the exact commands, input hashes, timings and independent
replays. The fourth call was added after the initial three had finished.
