# Optional ordinary-SPR measurement adapter

This inert packet proposes one executable, `app384_ordinary_probe`. Root alone
reviews, compiles, grants resources and runs it. It loads the explicitly supplied
native TREE and calls `workspace::spr_checkpoint` once, with indexed scoring and
the caller's explicit `sparse` or `dense_control` policy. Load failure prevents
that call. No sampling, fallback, automatic retry or additional search occurs.
This is a measurement client, not an independent scientific oracle, input
qualification, production API, Original test or campaign-completion claim.

Include `proposed-CMake.cmake` and call
`app384_add_ordinary_probe(EXISTING_LARCH3_WORKSPACE_LIBRARY_TARGET)` from a
reviewed build. The recipe needs CMake 3.17+ and registers no CTest job. It links
the existing application/runtime target and POSIX threads; it does not edit
production or select a build/run profile.

Every argument below is required exactly once as `--name=value`:

| Arguments | Meaning |
| --- | --- |
| `input`, `output`, `mode` | Native input path; literal `no-save` or a fresh output path; literal `sparse` or `dense_control`. |
| `workers` | Explicit 1 or 4 scan workers. |
| `radius`, `cap`, `packet`, `packets`, `commits`, `support_rows`, `max_scan_ns` | Exact public checkpoint options. CAP admits the counted neighborhood; packet limits bound completed packet prefixes. |
| `main_bytes`, `aggregate_bytes` | Workspace main provider limit and conservative aggregate reservation limit. |
| `controller_bytes`, `working_bytes`, `score_bytes`, `output_bytes` | Exact operation-used provider limits. |
| `writer_bytes` | Separate external writer limit, including when `output=no-save` leaves it unused. |
| `max_input_bytes`, `max_spool_bytes`, `read_buffer_bytes` | Explicit native input limits. |
| `max_nodes`, `max_edges`, `max_search_nodes`, `max_search_leaves` | Public graph and search geometry limits. |
| `tile_sites`, `max_active_sites`, `max_node_site_work` | Public tile and one-pass logical site/work admission limits. |
| `helper_stack_bytes` | Explicit POSIX cancellation-helper stack request; OS rounding/guard overhead is outside workspace provider/aggregate accounting. |
| `cancel_fd` | Inherited readable byte-stream descriptor, decimal and at most `INT_MAX`. |

There are no resource defaults or implied grants. Decimal zero values are
forwarded to their public operation/provider guards; they do not silently become
larger limits. The adapter fixes ordinary point projection, two-pass assignment,
and one final generation/verification lane each. It sets unused seed/merge/
merge-preparation/donor budgets, random attempts and the unused journal cap to0.
It does not expose a new selection, tie, destination-bound or continuation
policy. Root must keep the input unchanged until its owner retires.

Before load, a POSIX helper uses the explicitly supplied stack attribute, duplicates `cancel_fd` and polls it together with an
internal completion pipe. A byte or EOF requests the ordinary Libogi stop source
from that normal thread. `POLLERR`, `POLLNVAL` and read/poll errors are reported;
transport errors also request stop. `EINTR` and nonblocking `EAGAIN` are handled.
The host should pass only the read end into this process, keep report streams
distinct, and write a byte or close its last writer to request cancellation.

The main thread writes the internal completion byte, closes its writer and joins
the helper after load/checkpoint return, including load/native failure paths.
It retains the completion pipe's read end until after the join, so an early
helper exit cannot make the completion write race a closed reader/SIGPIPE.
The helper never touches a workspace, graph or memory provider. All bridge-owned
FDs close after join; the inherited caller descriptor itself is not closed.
There is no C++ call in a signal handler, `pthread_cancel` or forced thread signal.
An impossible-to-join helper is reported and ends via `_Exit(4)` without claiming
a retirement suffix; it is not an ordinary successful/cancelled measurement.

Cancellation is cooperative, not a hard deadline. Load, preparation, in-flight
kernels and publication gates may overrun a host request. The public soft
`max_scan_ns` policy remains a packet/coordinator boundary and excludes later
verification. An externally killed process can have an UNKNOWN suffix and no
returned diagnostics. Neither a hard kill nor a partial report proves completion.

Output is JSON Lines. Boolean fields use0/1. Error messages and path bytes are
escaped. Request, native errors, last-scan work, packet fences, retained
trajectory totals, cache preparation, candidate queries, maintenance, final
assignment/verification and each provider's actual allocation/copy/live/peak
observations are separate rows. Nanosecond fields retain their public scope;
DP-lane and query time sums are not wall time. Geometry snapshots/maxima,
conservative reservations and provider peaks must not be summed as RSS. Index
preparation/query/maintenance rows can overlap other report rows: they are not
an invented additive WORK/W counter. Empty/default phase fields mean only that
the phase may not have been reached; `called_once` disambiguates an uncalled
checkpoint after load failure.

The copied native report and bridge result print before owner retirement.
`output=no-save` writes no graph. A requested fresh path is used only after an
actual successful distinct output publication. Save errors are separate from
checkpoint success/publication; the exclusive native writer may leave a new
partial file and never overwrites an existing one. Ordinary PB has no fixed-UA
genome field: unsupported nonreference-UA export is an error, not coercion or
rebasing. A published tree is not a serialized sparse numerical cache.

Only an actually published distinct result is dropped, followed by the loaded
source exactly once. The adapter prints the post-retirement inventory and main/
writer observations after workspace destruction. Success exit0 requires load,
checkpoint, any attempted save, normal bridge transport, cleanup and flushed
report output. Normal cancellation/native/save failure returns1 with diagnostics;
invalid arguments return2 and bridge setup failure returns3. No biological gain,
timing ratio, memory superiority, unrestricted plateau, original-mask/name/
reference qualification or global optimum is inferred from these measurements.
