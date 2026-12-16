# Global proof records after restoring and extending the bank

**Two global lower bounds improved by one.** On d1 the joint pool reached **11,007**. On d3 an exact refit of the first extended bank reached **7,935**. Best tree scores stayed at 11,870 and 9,364, leaving gaps of 863 and 1,429. The other eight [verified intervals](construct_records_intervals.tsv) held. d5 and d9 remain exact.

| Case | Earlier strongest | New lower | Best tree | Gap | Source of proof |
|---|---:|---:|---:|---:|---|
| d1 | 11,006 | 11,007 | 11,870 | 863 | [Joint pool](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/points/joint/d1/checked.json) |
| d3 | 7,934 | 7,935 | 9,364 | 1,429 | [Refitted bank](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/recovery/d3/checked.json) |

The [prior ledger](phase_records_intervals.tsv) identifies separate lower and tree owners on five cases. All 15 distinct inputs passed fresh replay. We kept both owners on ties with history. For equal upgrades we kept the first verified candidate in the listed experiment order. Certification applies to all topologies under unit scoring, free internal states and fixed reference UA. Each receipt independently replays on its own source. A searched bank, an integer assignment or a solver termination cannot replace a receipt.

## Where the records came from

**d3.** Native expansion started from the strongest 7,934 proof. A zero-round export exposed 5,069 inequalities. One round expanded this bank to 10,906. Its bounded native numerical search still returned 7,934. An [external dual simplex refit](construct_records_pack.py) then recovered the exact rational packing $249835272/31489$, approximately 7,934.049. Its ceiling gives 7,935 without any modular bonus. The public pre-release export matched the pilot bank byte for byte. The final public binary accepted the 537-entry receipt using 545,958,067 verifier work units.

The recipe retained 32 new incidence primitives and eight new rounded cuts relative to the zero-round bank. **It used none of the new shape proposals.** This gain demonstrates the value of carrying the enlarged ordinary bank into a better packing solve. It gives no direct credit to counterexample-selected shapes. Even the second-round frozen-price control refitted to the same exact value. The next refreshed bank reached $47358417/5969$, about 7,934.062, with the same integer endpoint.

**d1.** Refitting the first native extension gave $33017/3$ and a modulus-three correction of $1/3$, exactly 11,006. The [pooled experiment](construct_points_union.py) joined native and offline supports and recovered **11,007** rationally. The final public verifier charged 524,129,132 units. The [subset comparison](construct_points_ablate.py) isolates the effect of pooling. The stronger proof uses more than the native sequence alone.

For each external refit, numerical weights select a candidate support. We solve tight constraints in rational arithmetic and check all coefficient capacities. A fixed-denominator fallback rounds down and clips payments to available capacity if a suitable basis cannot be recovered. The [grading script](construct_records_grade.py) recomputes the exact charge from the stored bank and masses. A separate [price certificate](construct_counter_ceiling.py) can upper-bound the plain LP on that particular bank. That ceiling says nothing about a topology or a larger bank. Only a strictly improving candidate is sent for credit through the v5 receipt verifier and the [independent arithmetic checker](response_proof.py).

All 32 [rational price certificates](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/counter/ceiling) match the corresponding exact packing before the modular correction. This proves optimality of the continuous packing on each fixed bank. A stronger score proof from the same bank would need additional integer reasoning.

## Do replacement points help?

[The panel](construct_records.tsv) starts all eight open cases from the same historical owners as the preceding record comparison. Each call keeps the verified input receipt and imports only the saved bank. A bank reload rebuilds the inequalities and compares the serialized result. Full `POINTS2` assignments include occurrence coordinates. The [external generator](construct_records_bank.py) checks every row on the exported integer scale before sending a point. It also checks the site-excess budget. A point satisfying the bank can be impossible on every actual tree.

1. Restore the bank with zero rounds. The historical 16 vectors per case already satisfy every restored inequality once the occurrence coordinates are restored.
2. Run one native round using these checked assignments. For all eight cases none of the original 128 assignments survived.
3. On this identical first bank, compare a refreshed `POINTS2` round against a frozen `POINTS1` round with the original site prices. The latter remains advisory even when the previous assignment is excluded. It also uses the previous proposal filter. The two arms therefore measure a combined pricing and filter change.
4. Continue once more from the refreshed branch. Independently refit all four nonempty search branches per dataset. Keep earlier proofs even if a refit on a restricted bank looks worse.

| Stage | Full points checked and then excluded | Native shape additions | Converged solves | Native work, billions |
|---|---:|---:|---:|---:|
| Restore | — | 0 | 8/8 | 6.696 |
| First | 128 | 14 | 14/16 | 14.434 |
| Second, refreshed | 126 | 8 | 12/16 | 18.521 |
| Second, frozen | — | 2,832 | 11/16 | 20.787 |
| Third, refreshed | 128 | 10 | 12/16 | 20.333 |

**The two second-round arms produced identical refitted rational objectives and modular bonuses on every dataset.** The refreshed arm admitted just eight shape rows in total, versus 2,832 with frozen prices. This is a strong reason to test earlier filtering. It does not show an end-to-end speedup. External integer generation, LP refitting, proof verification and the later pooled experiments cost additional resources.

Eleven of sixteen refreshes produced a checked solution at the requested integer budget. The other five remained **unresolved** after bounded search. Those trials continued with explicitly higher-cost assignments, repaired by adding occurrence mass, covering site deficits and then removing redundant site mass.

| Refresh | d1 | d3 | d4 |
|---|---:|---:|---:|
| First target | 11,006 | 7,934 | 11,043 |
| Second point | 11,006 | 8,150 | 11,215 |
| Third point | 11,012 | 8,181 | 11,235 |

The verified pilot d3 proof raised the requested budget to 7,935 after the first extension. On d1 the later pooled gain was outside this schedule. Every higher-cost fallback is solely an advisory test of continued expansion. Neither its existence nor the failure to find a cheaper point implies any increase in the global lower bound.

## Costs and replay

The public pre-release build generated 40 calls under the same per-call ceilings as before, 120 billion work units, 4 GiB and 480 seconds. The common search parameters were width 16 and up to 24,000 groups. Each nonzero call performed one round. The historical counter and conflict controls had five rounds per call. The [trial ledger](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/records/grade/trials.tsv) records all costs separately. The previous five-round work columns are reference values only. Fresh replay allows 120 billion work units, 4 GiB and 300 seconds per receipt. No new native-only lower endpoint arose in this panel.

The generator requested seven seconds per mixed-integer feasibility solve. Presolve, cleanup and concurrent work can extend the actual duration. Its Python setup and feasibility time are reported in `generate_seconds`. The d3 frozen LP exceeded its first 60-second solver budget during host throttling. We retained the [unresolved diagnostic](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/frozen-timeout/run.json) and then refit the identical bank under a separate 145-second limit. The successful result is used for the rational comparison. This second budget is excluded from all native work totals.

The [grade](construct_records_grade.py) checked all 40 native exports, 32 refits and six improving receipts against the earlier ledger. The latter consist of four d3 bank refits and two joint pools. They represent two distinct dataset improvements. The [archive manifest](../../../ogi-phylo-results/atg-construct.Ds7nvgQZ/records/run.json) covers 460 files and has SHA-256 `18ca40e4199accae54fb268929badfcc645567a206b44be4719ee84bd21f4abf`. The retained historical inputs and candidate sources remain available in the sibling results directory.

Run the following checks from the repository root with the archived Python environment. The verifier path identifies the exact installation used by the manifest. The later warm-solve extension is a separate trial.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
export PATH=/tmp/larch-atg/env/bin:$PATH
A=../ogi-phylo-results
Q=$A/atg-construct.Ds7nvgQZ
F=$Q/final/install/bin/larch3
python -B docs/atg/construct_records_test.py
python -B docs/atg/construct_records_grade.py "$A" "$Q/records" "$F" --jobs 2 --check
python -B docs/atg/construct_counter_ceiling.py "$Q" --check
cmp docs/atg/construct_records.tsv "$Q/records/grade/pairs.tsv"
cmp docs/atg/construct_records_intervals.tsv "$Q/records/grade/intervals.tsv"
~~~

To repeat the search in a fresh directory, first reopen the older binary and price archive. The pilot condition for d3 requires identical first-bank bytes before using 7,935 as the next replacement target. Re-solving time-limited mixed-integer searches can change later prices. The exact replay command above audits the assignments actually used. This example refits the first d3 expansion.

~~~sh
R=$(mktemp -d "$A/replay-construct.XXXXXXXX")
python -B docs/atg/construct_records.py "$A" "$R" --jobs 2
python -B docs/atg/construct_records_run.py "$A" "$R" "$Q/pre/install/bin/larch3" --jobs 2
python -B docs/atg/construct_records_pack.py "$A" "$F" "$R/refit" d3 "$R/d3/first/bank.txt"
~~~
