# A small working set with full integer recovery

A d7 fit retained **1,128 of 21,204** inequalities. With the decisive row removed from that working set, solving again gave 4,246. Supplying the historical 4,246 integer challenger reactivated exactly one inequality, restoring the verified 4,247 endpoint. The recovery fit used 46.6% less total metered work than fitting all rows again. Creating the first working set already required the full solve. This measures the cost of a repeat fit and the ability to recover from a missed row.

[Retention code](../../src/topology_certify_retention.cpp) · [Restricted solver](../../src/topology_certify_active.cpp) · [CLI checks](../../tests/topology_certify/retention_cli.py) · [Reproduction driver](active_retention.py)

## What is retained

The ordinary BANK1 file remains the complete indexed store of exact rows, including signed occurrence coefficients, primitive recipes and rounded cuts. The solver activates a subset for numerical pricing. The checked selection is lifted back to the full ordinals and its rational packing is replayed there. An emitted proof still has to verify without either checkpoint.

Use the optional compact arguments to `joint --widen-counter` after discovery options and before carry and pricing options.

~~~sh
--bank-out NEW --bank-in OLD \
  --compact-out NEW_INDEX --compact-in OLD_INDEX --reactivate 256 \
  --carry --devex --pivots 65536 --converge --points POINTS
~~~

Omit both compact input and reactivation on the first full fit. Requesting compact output implies carry. The compact input requires its corresponding BANK1 input. A compact output requires a bank output. The limit on the optional numerical reactivation step is 1 through 65,536. Sidecar updates use fresh paths. A mask is a scheduling hint, so removing rows from the index can slow or weaken a solve but cannot authorize a stronger claim.

~~~text
ACTIVE1 BANK_SHA256 ROW_COUNT ACTIVE_COUNT
A ROW
~~~

The header binds the index to the exact bytes of the reconstructed bank by lowercase SHA-256. There are ACTIVE_COUNT entries, in strictly increasing zero-based full ordinals, with all primitives preceding all cuts. An empty set is legal. The parser rejects a mismatched bank, repeated or unknown ordinals, malformed counts and trailing tokens. The input and output limits are 256 MiB.

1. **Before filtering new points**, close the loaded set under the primitive dependencies of every retained cut. Evaluate live POINTS2 assignments against these active rows using checked signed 128-bit accumulation. Freeze the set of survivors, then restore every dormant row they violate, without a cap. A point can require many rows. Closing the resulting set again preserves all cut ingredients. The ordinary full-bank filter then retires excluded assignments. POINTS1 skips this exact path.
2. **Before solving**, include newly appended rows, the paid support, explicit restart requirements and retained basic decisions. Carry preserves the basis within an invocation. The index alone does not save its inverse. Each insertion shifts the ordinals of old cuts past new primitives.
3. **After the fit**, optional fractional pricing ranks dormant inequalities by signed LP deficit divided by the maximum absolute cleared coefficient, with a threshold of 1e-8 and ties ordered by full ordinal. Add up to the requested count and close any dependencies. A newly active ingredient consumes no further LP selection slot. This permits one additional refit per batch. A numerically converged subset can leave dormant violations.
4. **Before the next batch or snapshot**, retain both the latest paid rows and best checked support, additional basic decisions including zero-valued ones, and the dependencies of their cuts. An unpaid challenger exclusion can return to dormancy. Recheck it on the next compatible challenge.

The diagnostic counters are cumulative over the invocation. `compact_loaded` counts imported IDs before closure. `compact_exact` counts distinct dormant violations found by integral substitution and `compact_hits` counts the assignments they exclude. `compact_priced` and `compact_restored` count LP violations and direct LP selections. `compact_paid`, `compact_basics`, `compact_forced` and `compact_dependencies` count admissions by reason, including repeated closures. `active_rows` sums restricted row counts across solves. `compact_kept` measures the final mask. `compact_work` is part of discovery work. It covers mask operations and dormant scans. Solver work and sidecar writes are also charged to the outer meter.

## d7 recovery experiment

The benchmark uses the [prior dormant study](memory_archive.md), a structural premise at 4,208, and the complete 21,204-row bank. The exact point satisfies every row except zero-based ordinal 20,691. On that six-site projection it pays ten against a debit of eleven. Each fit uses the same 65,536 pivot cap, Devex, zero ordinary widening rounds, 160 billion work units, 4 GiB memory and no external weight or basis hint. The control supplies the same site values in POINTS1 form. Exact restoration receives the full point including occurrences. All fits still reconstruct the entire BANK1 input and serialize all rows.

| Fit | Rows in first solve | Pivots | Native work | Lower bound |
|---|---:|---:|---:|---:|
| [Full bank](../../../ogi-phylo-results/atg-active.yHXtlBEJ/retention/full/stdout) | 21,204 | 21,433 | 40,576,701,956 | 4,247 |
| [Omit decisive row](../../../ogi-phylo-results/atg-active.yHXtlBEJ/retention/passive/stdout) | 1,127 | 10,124 | 19,557,478,646 | 4,246 |
| [Exact recovery](../../../ogi-phylo-results/atg-active.yHXtlBEJ/retention/exact/stdout) | 1,128 | 10,831 | 21,684,770,948 | 4,247 |
| [LP only, one reactivation](../../../ogi-phylo-results/atg-active.yHXtlBEJ/retention/lp/stdout) | 1,127 | 10,531 | 27,807,934,462 | 4,247 |

The full fit reproduced the earlier [Devex](memory_carry.md) proof byte for byte. Its 8,799-byte index covered 1,059 paid rows, 40 additional basic decisions and 29 additional cut ingredients. The masked trials deliberately remove the last primitive from this index. The exact recovery uses a one-row larger working set than the passive control. The passive and exact rational charges were 4,245.99997958 and 4,246.01665135, respectively. Relative to the full run, peak tracked memory fell only from 68,591,946 to 65,445,338 bytes because the full bank and replay structures remain resident.

LP reactivation also recovered the decisive row. The restricted LP produced 4,182 positively priced dormant candidates. The one admitted row was ordinal 20,691. A second fit restored the basis without fallback and verified 4,247. This does not contradict the [earlier result](memory_archive.md), in which the winning row ranked 82–146 among proposals on the full pre-closure fit. Changing the active rows changes both the surviving price directions and which rows compete for restoration. In these masked runs the retained companions had already participated in a successful proof.

## Can an earlier working set close the gap?

The previous experiment learned the working set after closure. To remove that advantage, a second experiment fits the **21,203 rows available before the winning projection**. Of the 1,115 retained rows, 1,036 are paid, 45 more are basic and 34 more are dependencies. The driver checks that the larger bank contains exactly one additional row and recipe, remaps the cut ordinals and binds this working set to the larger bank, leaving the new projection dormant. Only 918 of those 1,115 companions occur in the masked 1,127-row working set from the solved bank, a Jaccard similarity of 69.3%.

| Fit | Rows in each solve | Pivots | Native work | Lower bound |
|---|---:|---:|---:|---:|
| [Before the winner](../../../ogi-phylo-results/atg-active.yHXtlBEJ/retention/prefix/stdout) | 21,203 | 19,313 | 31,016,264,040 | 4,246 |
| [Restore the exact violation](../../../ogi-phylo-results/atg-active.yHXtlBEJ/retention/prefix-exact/stdout) | 1,116 | 9,994 | 14,744,798,968 | 4,246 |
| [Also reactivate 256 LP violations](../../../ogi-phylo-results/atg-active.yHXtlBEJ/retention/prefix-price/stdout) | 1,116 then 1,375 | 9,999 | 16,952,197,559 | 4,246 |

Both restoration runs eliminated the historical challenger and retained the decisive row. Their checked fractional totals were 4,245.99999136 and 4,245.99999137. The LP pass selected 256 of 4,684 priced violations and activated three extra dependencies. The second solve restored the basis without fallback and used five additional pivots. These runs separate two goals. Recovering a row that excludes a known integer assignment leaves the problem of finding complementary inequalities to prove the bound. A repeated pricing experiment should track the remaining deficits after every refit and include a full-bank fallback. Even the cheaper two-stage route costs 45,761,063,008 units including the first solve, exceeding one full cold fit at 40,576,701,956.

All [seven verified replays](../../../ogi-phylo-results/atg-active.yHXtlBEJ/retention/verified.json) use historical d7 data. Neither the checkpoint nor the replay discovers a new global record. The original source tree costs 4,291. A [separately verified tree](memory_optima.tsv) supplies the matching 4,247 upper endpoint.

## Replay

The [checker](active_retention.py) pins the old data, verifies the active hash and ingredient closure, reconstructs the omitted row, substitutes the integer challenger on all 21,204 inequalities, and checks each receipt using a fresh native process with only the source and proof. It also recomputes the mixed arithmetic independently in Python. Use the archived build for identical meter counts. The two small CLI tests exercise cut dependencies, binding the index to the exact input bank, reactivation of all dormant exclusions of a live challenger, malformed inputs, solver stops and standalone verification. The connector fixture specifically checks that the mask is authenticated on the original bank and the integer exclusions are evaluated on the strengthened one.

The [probe fixture](../../tests/topology_certify/connector_cli.py) starts with twelve connected pair panels. Ordinary growth retains none of the four parity triples and verifies 18. A single connector probe recovers one triple and verifies 20. At the maximum probe budget all four triples enter the bank. Each triple has four distinct words, so its ordinary excess above three single-site floors is zero. Two extra connector steps justify an excess of two. The proof at 20 verifies again after all bank and index files are removed.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
A=$(realpath ../ogi-phylo-results)
M=$A/atg-memory.Vqv2L2c4
U=$A/atg-active.yHXtlBEJ
BIN=$U/basic/install/bin/larch3
python -B tests/topology_certify/retention_cli.py "$BIN"
python -B tests/topology_certify/connector_cli.py "$U/probe/install/bin/larch3"
python -B docs/atg/active_retention.py "$M" "$BIN" "$U/retention"
python -B docs/atg/active_retention.py "$M" "$BIN" "$(mktemp -d)/new" --issue
~~~
