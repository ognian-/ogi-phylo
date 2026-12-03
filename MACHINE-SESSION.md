# Machine sessions over stdin/stdout

`larch3 --machine-session` keeps one workspace alive while a harness submits
bounded requests. It uses the same command grammar, refinement and typed
dispatcher as the REPL. This opt-in mode requires a build with compatible
`fopencookie`/`cookie_io_functions_t` support detected for the target libc; the
libc's name does not select the backend. Ordinary CLI modes are unchanged. No
socket or daemon is involved.

The option excludes `--script`, `--script-mode`, `--check`, `--stay` and
`--spr-publication-prefix`. Publication capture writes directly to stdout and is
therefore unavailable here. Progress and human diagnostics remain on stderr;
keep stderr separate from stdout and drain both streams. CLI help/usage failures
occur before session startup; a harness must first receive the `session` record.

## Wire format, version 1

All headers use ASCII and LF, with no CR, signs, tabs or extra spaces. Decimal
integers accept leading zeros. Byte counts measure bytes, not characters.

The process first flushes:

```text
session protocol=1 max_source_bytes=N max_commands=M data_chunk_bytes=4096 id_rule=increasing
```

Send each request as the header below followed immediately by exactly `N` source
bytes. The next request header starts immediately after those bytes; add no
separator that is not included in `N`.

```text
request ID N
```

The complete header, including LF, is limited to 64 bytes. `ID` and `N` are
uint64 decimals. IDs must increase strictly within a process; zero and the exact
uint64 maximum are valid. A new well-formed ID is consumed even when its request
fails. Duplicate/out-of-order IDs have their bounded payload drained and are
rejected before frontend or workspace effects. There is no retry cache or
cross-process exactly-once promise. After the maximum ID, finish with EOF, or
include `quit;` in that last request.

Payloads can contain multiple commands and physical lines. An empty payload or
one lacking final LF receives one parser LF; that byte counts against the
advertised source cap. An exact-cap payload lacking LF is rejected without
dispatch. The normal per-submission command and parser-memory limits also apply.
Whole-payload refinement precedes dispatch. Parser constants belong to that
request; named graphs, mergers and retained runs belong to the workspace.

Result bytes are streamed as zero or more data frames:

```text
data ID N
```

Read **exactly `N` following bytes**, with `1 <= N <= 4096`. Concatenating those
bytes for a request reconstructs the ordinary tagged result rows. Frame breaks
can occur anywhere, including inside a row. Result bytes may contain arbitrary
text resembling protocol headers: never scan them for completion sentinels.

Each well-formed request header receives one terminal record while the output
transport remains writable:

```text
done id=ID ok=B fatal=B committed_commands=C code=E offset=O quit=B phase=PHASE
```

`C` is the exact committed prefix **of this request**, not a session total.
`code` is the existing `errc` value; success uses code/offset zero. `phase`
distinguishes `complete`, `id`, `begin`, `append`, `refine`, `output_setup`,
`dispatch`, `header` and `payload`. A request can emit result bytes and then fail
after committing effects. There is no rollback; do not replay its commands.

## Recovery and termination

Complete bounded requests with ID, source, refinement or runtime errors receive
`ok=0 fatal=0`. The session then accepts a fresh request and keeps prior workspace
effects. An incomplete command at its declared payload boundary is an error;
the next frame is not appended to that command. Borrowed error messages are
rendered to stderr before the next request retires their source storage.

Malformed/overlong headers cannot safely identify a request and produce a
flushed `fatal code=E offset=O phase=header` record, then exit nonzero. Invalid
startup parser limits produce the same form with `phase=startup`, without a
readiness record. Oversized payload declarations are fatal without consuming
the oversized body. EOF inside a header or declared payload is fatal; EOF
between requests succeeds. Known-header fatal errors use `done ... fatal=1`.

Output errors end the session immediately. A partial data frame may remain and
no completion can be promised on a broken transport. The output adapter has a
sticky failure state and never retries a partially emitted frame during close.
Normal SIGPIPE behavior is unchanged. A harness should treat any truncated frame,
missing completion or abnormal process termination as an indeterminate request
outcome and inspect/recover explicitly instead of retrying blindly.

Every completion is flushed after the request's result stream closes. Existing
per-command flushes also reach the real transport, preserving output-error
boundaries. Data streams through a fixed 4 KiB buffer; no whole-response spool is
created. Standard C stream internals are separate from graph-budget accounting.

Clean EOF or a successful request containing `quit;` returns exit 0 even if
earlier requests reported recoverable errors. Exit 0 describes session transport
completion; inspect every `done` record for command success. Cancellation and
scientific budgets retain their existing meanings. Dispatch is synchronous:
another request cannot asynchronously mutate or cancel an operation in flight.
Use bounded operations/soft budgets and between-call status queries as usual;
the harness still owns process deadlines and stream backpressure.

## Minimal use

This writes two frames, the first with a multiline payload, and records protocol
output separately from diagnostics:

```sh
python3 - <<'PY' | larch3 --machine-session >session.frames 2>session.log
import sys
for request_id, payload in [(0, b"objects;\nobjects;\n"), (1, b"quit;\n")]:
    sys.stdout.buffer.write(f"request {request_id} {len(payload)}\n".encode("ascii"))
    sys.stdout.buffer.write(payload)
PY
```

A live harness launches one process, validates its readiness header, writes and
flushes a request, then decodes data frames until its `done` record. It can
continue with another increasing ID without reloading the workspace. Relaunch
after rebuilding: an existing resident process keeps its original executable.
Reload supported saved inputs/checkpoints under their normal compatibility
rules; in-memory handles and request IDs do not transfer to the new process.

The shared Source optimizer uses this protocol to keep one merger and chart
authority across checked endpoints from multiple private SPR workers.
[Shared Source optimizer](tools/larch3_shared/README.md)

`chart_port_quote(SESSION, SOURCE_SLOT, SOURCE_GENERATION, PARENT, CLADE, WORK)`
queries one proper physical port of the session's current exact Source chart.
It checks the Source handle before reading the group. The returned
`through_total` is exact when `exact=1` and both `inside_complete` and
`outside_complete` are set. `through_available=1` with `exact=0` is an
attained upper bound when the work allowance stops a partial scan. The query
uses temporary budgeted storage for numeric rows. Its receipt reports
`outside_context_edges_retained=0`. The resident chart stays available for
further repair. See [live grammar target control](tools/larch3_shared/README.md#live-grammar-targets).

`chart_checkpoint(OUT, SESSION)` materializes an owned TREE from the current
exact Source chart. It verifies Source membership, whole TOTAL, and actual UA.
Each adopted Source binding grants one admitted checkpoint attempt. The
operation consumes cumulative chart work and uses the existing working and
output reservations. The owner remains available for `chart_extend`, and the
terminal `chart_finish` allowance remains available. The response sets
`checkpoint_admitted` for an admitted attempt and uses the `last_finish_*`
fields for the resulting checked materialization. A duplicate attempt and a
request while repair is pending refuse before materialization.

## Productive SPR edit engine

Launch with `--spr-engine grammar` to use typed production rewrites for
productive `spr_checkpoint` and ordinary whole-tree unweighted K1
`merger_optimize` rounds. The same selection, exact current-score check, and
owned endpoint verification apply. The process selects the engine before the
first request. A retained `merger_optimize_begin` captures it for later steps
and status queries. The default engine is `radius`.

Grammar mode selects productive indexed sparse checkpoints. Explicit prefix,
full scoring, disabled numeric source work, or disabled source-removal reuse
conflicts with this selection. Productive `--spr-neutral-pulses`,
`--spr-neutral-steps`, `--spr-neutral-pairs`, and `--spr-neutral-seed` apply to
the grammar engine. `merger_optimize_drift_begin` uses a separate authored
walk policy and returns an unsupported-operation error with this engine.

Successful grammar checkpoints report `spr_engine=grammar`, `grammar_trials`,
`grammar_commits`, and `grammar_neutral_commits`. Productive optimizer rows
report `productive_engine=grammar` and the corresponding `productive_grammar_*`
counters. Trials have passed exact candidate revalidation. Commits count
accepted grammar edits. The neutral counter tracks their equal-score subset.

`--spr-region-root ID` specializes a productive checkpoint on a checked TREE
to one proper named clade. Use `--spr-normalize-zero off` to preserve the
attachment. The checkpoint reports the initial and resulting carrier, leaf
count, and scoped convergence alongside its verified whole score.

## RS construction and full-line requests

The authored `rs_local_domain_carve` and `rs_local_domain_line_begin` commands
use this same transport and dispatcher. See [RS-OPTIMIZER.md](RS-OPTIMIZER.md)
for arguments and [automatic rich scheduling](docs/RS-AUTOMATIC-RICH.md) for
captured policy, cold authority and completion scope. Carve emits construction and owner rows
inside one request. Failed construction preserves any previous owner and does
not print its language as the attempted new result.

Inspect the committed prefix after failure. It counts consumed commands,
including admitted attempts that fail before publication. Refusing an indivisible
kernel step may leave actual WORK at zero; inspect the counters separately.
Replay starts another operation. Full-line policy, exact used-member history,
RNG and paid limits persist in the
domain archive. Cold restore withdraws numerical completion authority; a
historical `stop=complete` label alone does not establish fresh completion.

`rs_local_domain_induced(NAME,REV,"MEMBERS",WORK)` uses the same dispatcher and
framed transport. Its three compact rows distinguish native `attempted`,
completion, classwise-bound availability and paid costs. An admitted failed
diagnostic is consumed once. An unadmitted report supplies no effective-cap
authority. See [induced grammar semantics](docs/RS-INDUCED-GRAMMAR.md).

`rs_local_domain_induced_optimize(NAME,REV,PORT,WORK,PREFIXES)` uses the same
request path for rich-carrier optimization. Inspect search completion,
publication, strict adoption and paid costs separately. An admitted failed
attempt is consumed once; a new request starts another operation.
Successful external revision can fence a retained session as stale. See
[induced optimization](docs/RS-INDUCED-OPTIMIZE.md).
