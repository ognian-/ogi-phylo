# Larch3

Larch3 searches for low-parsimony phylogenetic trees and proves lower bounds
on the best possible score over **all topologies**. TOTAL counts unit changes
with freely assigned internal states. It includes the edge from the fixed
reference at the universal ancestor (UA). A zero verified gap proves optimality.

## Build and install

Use Linux x86-64, CMake 3.31 or newer, Ninja, Git and a GCC toolchain with the
C++26 reflection support required by libogi. A standalone build uses installed
Ckit and libogi packages when available. Otherwise it fetches pinned Ckit,
which fetches libogi. Set `CMAKE_BUILD_PARALLEL_LEVEL` to bound nested builds.

~~~sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER=/path/to/g++ -DBUILD_TESTING=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
cmake --install build --prefix /path/to/larch3-install
~~~

For an offline build use `-DLARCH3_FETCH_CKIT=OFF` and set `CMAKE_PREFIX_PATH`
to installed packages, or set both `LARCH3_LIBOGI_SOURCE` and
`LARCH3_CKIT_SOURCE` to local checkouts. Installed libogi needs the IO and
memory components. `LARCH3_SANITIZER` selects matching instrumentation.
The program uses the Linux C/POSIX runtime. Build, test, search, proof
generation and replay require neither Python nor an external solver.

## Solve and check

Start with a native Larch3 protobuf tree or history DAG. Use a fresh output
directory with an existing parent. Run `larch3 COMMAND --help` for options.
The solve examples accept either a closed or a bounded result and run
the verifier in a separate process.

~~~sh
rc=0
build/larch3 solve --source founder.pb --out result || rc=$?
case "$rc" in 0|3) ;; *) exit "$rc" ;; esac
build/larch3 verify --solution result
~~~

A successful `solve` writes `RESULT.json` and a checked literal tree in
`witness.pb`. Exit 0 means the endpoints agree. Exit 3 preserves a verified
interval with a gap. Exit 2 means the operation failed. A partial working
directory without the final summary is incomplete. `verify` exits 0 on
successful replay, including for a bounded result.

The controller reserves work for independent verification. A small initial
proof can establish optimality before tree search. Otherwise verified
site prices and remaining per-site excess can prioritize search. The
optimizer returns unused time to certification. With a short search window
the controller can skip SPR and work directly on the input grammar.
For panels above 4,096 named leaves the automatic producer starts with
a projected partition. The controller gives that producer the remaining
proof allowance. With at least 24 billion proof units and no prior, it
reserves at least half the remaining search time for proof and verification.

The following limits apply unless you supply overrides.

| Command | Seconds | SPR workers | Tracked MiB | Proof work | Verification work |
|---|---:|---:|---:|---:|---:|
| `solve` | 420 | 4 | 4,096 | 12 billion | 24 billion |
| `solve --profile frontier` | 3,900 | 4 | 16,384 | 1,040 billion | 120 billion |
| `verify --solution` | 420 | – | 4,096 | – | 24 billion |
| `certify` | 60 | – | 1,024 | 12 billion | 24 billion |
| `verify --certificate` or `verify --source` | 60 | – | 1,024 | – | 24 billion |

Set time and memory with `--seconds` and `--memory-mib`. Deadlines are
cooperative. File operations and cleanup can add time. Thread stacks,
mapped input pages and process overhead also contribute to RSS. Set the
proof and verification allowances independently with `--work` and
`--verify-work`. Work counters use different units by stage. `RUN.json`
records the search allocation and the separate counters.

The solution contains the original `source.pb`, the checked tree,
`certificate/` and any initial or supplied `evidence/`. Move these together
with `RESULT.json` to replay on another machine. The verifier checks the
proofs, the tree and its named observations against the founder. It rebuilds
the interval and compares the saved summary, including hashes. It ignores
search logs and timings. `lower_owner` and `upper_owner` identify which
artifacts support each endpoint. `witness_total` and `actual_UA` describe the
saved literal. If an independent proof supplies a tighter attainable upper
endpoint, `upper_bound` and `upper_actual_ua` describe that endpoint instead.
The latter can be null when the proof establishes only the total.

Reuse a previous certificate for the same observations and fixed reference
with `solve --prior DIR`. The supplied receipt is copied and replayed before
its information can affect the search. Use `--donor PATH` to explicitly
offer another tree or DAG to the optimizer.
Use `--threads N` to cap SPR workers and `--seed N` to choose the search
seed. Time limits, worker placement and available memory can change the
result even with a fixed seed.

### A longer automatic search

Use the installed command with a fresh output directory for a longer
search. Set separate limits for replay if the proof exceeds the
verifier's defaults.

~~~sh
rc=0
larch3 solve --profile frontier --source founder.pb --out longer || rc=$?
case "$rc" in 0|3) ;; *) exit "$rc" ;; esac
larch3 verify --solution longer --seconds 1200 --memory-mib 8192 --verify-work 120000000000
~~~

Check `witness_total`, `lower_bound` and `gap`. The solver uses verified
site guidance when available. With at least 300 seconds allocated to
optimization, a single tree of at least 256 nodes can use a longer SPR
search and two waves of alternative trees. On trees up to 12,000 nodes,
the optimizer can retry skipped reconnections within ten passes and one
billion reconnection work units. Larger trees can use compact clade
exchange and indexed path repair. Specifying `--tbr-passes` or `--tbr-work`,
supplying donors or requesting `--refine` keeps the standard search
schedule.

With sufficient time and work on smaller panels, several proof searches
can share the same production and verification budgets. Each can reuse
a checked proof or combine inequalities from compatible searches. Only
replayed proofs count toward the returned bound. `RUN.json` records
the stages and selected index. The winning directory becomes
`certificate/`. Earlier verified `step-N/` directories are optional
checkpoints. You can remove them after verifying the final solution.

For a moderately wide interval the controller can compare independent
partitions of the optimized tree. It can keep one proof while searching
the other partition. Weighted projections nominate groups of sites,
then a fresh fit checks their contributions against the full constraints.
A second fit can add short incidence groups and rounded cuts. On wider
intervals the controller can also restart from the paid rows in a proof
and reconstruct the ordinary constraints. On narrow intervals it can
edit both projections in a pair, check surviving integer assignments and
try a split proof. An unfinished split search cannot raise the bound.
A campaign normally has up to 16 stages. Continuing a paired search
can extend this to 48 stages within the same total limits.

The `winner` index identifies the selected campaign proof.
`checkpoint` identifies the last bank accepted for continuation.
If the two differ, find the latter in `step-N/`. When they agree,
use `certificate/`. Each stage records its `parent`, any second parent
in `donor`, whether the bank was `restored` or `saved`,
and whether a load hit its work limit
(`restore_limited`). A repeated checkpoint can end a search without
replacing a useful earlier bank. `repeated_from` identifies a matching
earlier stage when available. Missing indices are JSON null. A match
to the input bank can set `repeated` with no earlier stage.
The controller uses the stored digest only for detecting repeats.
Reusing a checkpoint still requires reconstructing its contents.
A merge records both `prior_proof_sha256` and `donor_proof_sha256`
in its own `RESULT.json`. The output proof stands on its own.

To extend a certificate produced on a literal tree, use a fresh output.
The original observations and fixed reference must match.

~~~sh
rc=0
larch3 solve --profile frontier --source founder.pb --resume longer/certificate --out continued || rc=$?
case "$rc" in 0|3) ;; *) exit "$rc" ;; esac
larch3 verify --solution continued --seconds 1200 --memory-mib 8192 --verify-work 120000000000
~~~

This mode keeps the certificate's source tree and skips optimization.
It accepts an automatic certificate with no separate plan or witness.
It checks the previous proof even when `discovery.bin` is missing.
If there is too little budget to continue, `retained_prior` in
`RUN.json` records that the checked input certificate was kept as
`certificate/`. In that case the stage index does not select a new proof.
Resume accepts resource limits. Omit `--prior`, `--donor`, `--refine`,
`--seed`, `--threads` and both TBR options. Use `--prior` for a new tree
search with verified evidence.

## Optimize a tree

Start from a native tree and use a new directory with a valid UTF-8 path.
The command line and workspace use the same plateau search.

~~~sh
build/larch3 optimize --source founder.pb --out search
~~~

Drift-enabled subtree pruning and regrafting (SPR) feeds a shared history
DAG. The optimizer evaluates the chart and enriches the DAG until the
declared set of searches completes a flat round or a limit is reached.
The defaults are 2400 seconds overall, 900 seconds from the start to the
SPR handoff, 16384 MiB and seed 799403361. Use `--seconds`,
`--plateau-spr-seconds`, `--memory-mib` and `--seed` to adjust them.
Allow at least 10 seconds for SPR and more than 15 seconds after handoff.

The OS schedules workers across the CPUs available to the process.
Use `--threads N` to cap SPR parallelism or `--cpus A,B,C,D` to pin four
workers to distinct physical cores. `--no-affinity` selects the default
unpinned placement. The workspace accepts a thread cap as the final
argument, for example `optimize("founder.pb", "search", 4);`.

Exit 0 confirms a qualified plateau in the declared menu. Exit 3 preserves
a checked bounded result and 2 signals failure. Read `best_checked`,
`plateau.status` and `optimizer_stop` in `search/RESULT.json` for the
witness, score and stopping reason. `search/LEDGER.jsonl` records worker
widths, accepted proposals and enrichment rounds.

### Extend the search with reconnection or donors

Any of `--tbr-passes`, `--tbr-work`, `--donor` or `--refine` selects
the extended optimizer. It accepts a tree or DAG and defaults to
360 seconds, 4096 MiB, four SPR workers and an automatic SPR window.

~~~sh
build/larch3 optimize --source founder.pb --out extended --tbr-passes 7
build/larch3 optimize --source extended/witness.pb --donor sibling.pb \
  --refine --out polished
~~~

Tree bisection and reconnection (TBR) considers up to 32 positions per
side. By default, seven calls share 500 million work units, including
an early proposal between SPR and enrichment and probes of retained
alternatives when the chart stalls. `--tbr-passes 0` disables reconnection.
`--refine` skips SPR and the initial plateau search. Up to six donors can
supply alternative clades with the same named observations and reference.
Large trees can exchange named clades and repair the resulting paths
without building a full union.

Inspect `leader`, `handoff` and `passes` in `RESULT.json` for the search
stages. When the plateau search runs, its ledger is in `search/LEDGER.jsonl`
under the output directory. Exit 0 means the extended search completed,
3 signals a bounded search with a checked witness, and 2 signals failure.
Neither optimizer proves global optimality.

## Certify or replay a score

~~~sh
build/larch3 certify --source founder.pb --witness search/witness.pb --out proof
build/larch3 verify --certificate proof
build/larch3 verify --source proof/source.pb --proof proof/proof.txt \
  --witness proof/witness.pb
~~~

Omit `--witness` when certifying a single source. The optional witness must
be a literal tree on exactly the same data. The producer saves pinned inputs,
`proof.txt` and a verified summary. `certify` uses the same exit conventions
as `solve`. For a single receipt check `lower_available` and `upper_available`
before interpreting either endpoint. Supply a matching `--plan PATH` to
certify a particular plan or to check a receipt's plan pin. An explicit plan
keeps control of proof production.

The automatic search starts from a verified structural bound. Where the
proof supports refinement, it generates constraints on small projections,
reprices a packing of inequalities, tries integer cuts and can split into
integer cases. Each stronger candidate must pass separate native replay.
An incomplete search retains the last verified proof. Use `--no-improve`
for the initial method alone. The defaults are 60 seconds, 1024 MiB,
12 billion production units and 24 billion verification units. Increase
these together for large instances. A previous certificate can also be
continued with `certify --resume DIR --out NEW_DIR`.

~~~sh
build/larch3 certify --resume proof --out extended \
  --seconds 180 --memory-mib 4096 --work 60000000000 --verify-work 120000000000
build/larch3 verify --certificate extended --seconds 180 --memory-mib 4096 --verify-work 120000000000
~~~

For an open solution, use the directory named by `lower_owner` under the
solution as the first certificate to continue. Supply the newest directory
to the next pass even when the lower bound is unchanged. The solver
retains the independently checked proof on ties. Search can still have
found useful new constraints.

Structural searches may save an optional `discovery.bin` alongside the
certificate. It stores active and dormant inequalities, restart data,
earlier price and assignment information, search positions and unfinished
integer branches. Resume reconstructs the bank against the verified inputs
and rechecks reused leaves. Reading and writing this file consumes the
search budget. Its size is limited to 192 MiB. Missing, damaged or incompatible history allows a restart
from the proof alone. Verification ignores this file. You may omit it when
distributing a proof. The `discovery` section in the producer's `RESULT.json`
reports restoration, new rows, branch reuse and any limits encountered.
Only a completely verified proof can change the reported global interval.

### Projected bounds and integer proofs

The starter checks a connectivity bound on three-site blocks. It also
tries directed cuts with flow balance on small projections. To nominate
specific positions on a larger alignment, save a version 2 discovery plan
such as the following in `blocks.txt`.

~~~text
topology_certify_plan 2
discover
count_block 6 1 2 3 4 5 6
~~~

~~~sh
build/larch3 certify --source founder.pb --plan blocks.txt --out projected
build/larch3 verify --certificate projected
~~~

The first number after `count_block` is the width. The remaining numbers
are one-based positions in the original reference. Use disjoint blocks of
up to 32 positions. The automatic search considers alignments with up to
128 active sites when the work budget permits. A plan can nominate blocks
on larger inputs. The producer currently considers at most 257 distinct
terminal words per block, including the reference, and explores up to
5,000 words. These search limits can leave a gap open.

The search may retain a stronger existing proof. When directed cuts
improve the lower bound, a version 7 receipt records the
cuts, integer weights and any nonzero flow potentials. Replay reconstructs
the terminals and reference from the observations and checks every affected
arc, including arcs from outside the search region. Each block replaces
the single-site contributions on its positions. The verifier takes the
maximum of this partition bound and the other independent bounds. Use the
updated verifier for version 7 and for proofs using the stronger three-site
bound.

When the starter tries directed cuts, `starter_dicut` in `RESULT.json` reports
the graph size, reductions, ascent and LP work. A `partition_lower`
of zero means the search returned no improvement over the single-site floor.

During automatic improvement the solver can find three or four characters
that are compatible in pairs but cannot all attain their individual minima
on one tree. It checks these constraints on small sets of named tips. During
integer search it can also tighten variable ranges from exact residual prices
and propagate them through the inequalities. Each excluded branch still
requires an ordinary version 6 proof. The `joint_conflict_*` and `fixing_*`
counters in `discovery` summarize these searches. A split forced at one
score cutoff need not be forced at a higher score. `fixing_zero_binary`
counts informative binary columns over the root trials. `fixing_crossings`
counts independently checkable four-gamete rows added after a trial.

<details>
<summary>Joint conflict measurements on the Explore panel and four viral datasets</summary>

A triple can be compatible in every pair yet require at least one extra
change on any tree. Its row is **violated** at a fitted LP solution when
the three site excesses sum to less than `1 − 10⁻⁷`. The same test applies
to a minimal quartet. Different optimal solutions can violate different rows.

In both tables, `a + b` counts `a` triples with three multistate sites and
`b` triples with two multistate sites and one binary site. A multistate site
has at least three observed states. An independent scan tested all
pairwise-compatible triples of these types on parsimony-informative sites.
It also checked quartets of multistate sites with at least one four-state
site and all proper subsets compatible. It found **no minimal quartets**
in this class on any of the twelve datasets.

| Explore alignment | Incompatible triples | Violated at first native fit | Violated at independent refit |
| --- | ---: | ---: | ---: |
| E03 · OrthoMaM 100131137 | 14 + 3 | 2 + 0 | 6 + 0 |
| E04 · OrthoMaM 55128 | 47 + 49 | 1 + 1 | 19 + 42 |
| E05 · OrthoMaM 5897 | 30 + 29 | 5 + 9 | 28 + 25 |
| E06 · OrthoMaM 84189 | 66 + 39 | 2 + 2 | 60 + 36 |
| E07 · PANDIT PF08079 | 6 + 0 | 0 + 0 | 5 + 0 |
| E08 · PANDIT PF00957 | 24 + 0 | 0 + 0 | 4 + 0 |
| E09 · PANDIT PF02912 | 1 + 0 | 0 + 0 | 0 + 0 |
| E10 · PANDIT PF04143 | 0 + 0 | 0 + 0 | 0 + 0 |
| **Explore total** | **188 + 120** | **10 + 12** | **122 + 103** |

The Explore inputs match the cleaned FASTA and observation hashes from
`larch2-chart-experiments` (`2026-12-21-orca05`). Each star tree used the
first taxon as both the reference and a named tip. The survey captured
the first converged hybrid LP before joint pricing in `certify` with
12 billion work units. E04 and E05 needed a continuation with 120 billion
units to reach that fit. HiGHS dual simplex (SciPy 1.18.1) independently
solved the same LPs. With a limit of 1,024 rows per call, the separator
found all 22 violations at the native fits and all 225 at the refits.
The production runs added 18 rows. The search deferred joint pricing on
E06, where the survey found four violations at the first native fit.

| Viral dataset | Incompatible triples | Violated at refit of saved hybrid LP |
| --- | ---: | ---: |
| Dengue | 52 + 224 | 19 + 80 |
| WNV | 0 + 0 | 0 + 0 |
| Hepatitis B | 2 + 8 | 1 + 3 |
| Rotavirus A | 0 + 0 | 0 + 0 |

The viral measurements use the final saved LPs. On Explore, the verifier
accepted all 308 triples as ordinary version 5 shape rows and rejected
each test receipt with a duplicated tip. Exact rational checks confirmed
that adding all candidate rows left the continuous optimum unchanged on
each of the twelve LPs. A violated row excludes one fitted solution.
Another solution can attain the same score while satisfying every row.

</details>

## Workspace and input preparation

Import an UShER MAT with its reference in the REPL. Both files may be gzip
compressed.

~~~text
load_usher(founder, "tree.pb.gz", "reference.txt.gz");
save(founder, "founder.pb");
~~~

Select a minimum-scoring tree in an existing DAG with `chart_free`.

~~~text
load(source, "source.pb");
chart_free(founder, source);
save(founder, "founder.pb");
~~~

Run a file with `larch3 --script PATH` or read standard input with
`larch3 --script -`. Use `--script-mode submission`
to check the whole script before execution, and add `--check` to validate
without executing. Use `--stay` to keep the workspace open on standard
input after a named submission succeeds. Named submissions support
`const` paths and checked integer expressions. The workspace also provides
`optimize`, `topology_certify` and `topology_verify`.

### Certify a topology score in the workspace

`topology_certify(SOURCE[, WITNESS][, PLAN], WORK, BYTES[, MILLIS])`
bounds the minimum TOTAL over all topologies with the same observations
and fixed reference. A checked source derivation or a literal tree
`WITNESS` can supply an upper bound. When the proved endpoints agree,
`globally_optimal=1` certifies the optimum. The limits are work, bytes
and optional milliseconds.

For example, save this submission as `certify.l3`.

~~~text
load(S, "source.pb");
topology_certify(S, 12000000000, 1073741824, 40000);
~~~

To specify a declarative plan, write the following to `plan.txt`.

~~~text
topology_certify_plan 2
discover
~~~

Replace the last line of `certify.l3` with these two lines.

~~~text
const PLAN = "plan.txt";
topology_certify(S, PLAN, 12000000000, 1073741824, 40000);
~~~

If the second argument names both a loaded object and a path constant,
the object serves as the witness. Use a quoted path such as `"plan.txt"`
to supply only the plan, or pass `WITNESS, PLAN` to supply both.

Run either submission and save its output.

~~~sh
build/larch3 --script-mode submission --script certify.l3 > proof.txt
~~~

For a loaded plan, the receipt records `plan_available=1`, `plan_bytes`
and `plan_sha256`. Check the evidence in a new workspace with the original
source name. If you supplied a witness, reload it under the same name and
insert it immediately after `S` in the verification call.

~~~text
load(S, "source.pb");
topology_verify(S, "proof.txt", 24000000000, 1073741824, 80000);
~~~

`topology_verify` independently checks the evidence without consulting
an external plan. To also compare the plan digest against a file, use
`larch3 verify --plan PATH` with the source, proof and any witness.

## License

Larch3 is distributed under the [MIT License](LICENSE). See
[third-party notices](THIRD_PARTY_NOTICES.md) for Ckit, libogi and the
adapted GCC header in libogi.
