# Independent machine-session Original

This finite Python-stdlib harness qualifies the released `--machine-session`
protocol and real command/workspace effects. Root attested Source-first commit
`c17853b`, independently reviewed and Release built, before this new body. The
author read only `MACHINE-SESSION.md`, public frontend/base headers, Root's public
help capture and public clarifications. No machine-session implementation,
private Source packet/diff/header, native ELF or private runtime output was read.
No project command, script import, compilation or native test was executed by the
author. The failed attempt to reactivate an existing helper hit the thread limit;
this body has one author. App241 will independently review it.

Root installs `machine_session.py` and `INPUTS.json` together, supplies the actual
CLI target and a new owned directory per execution/profile, then runs the CMake
proposal after clean review and a test-only commit. The input hashes are fixed in
`INPUTS.json`; relocated byte-identical copies are allowed. The author hashed but
did not decode these two small existing gzip files. The program actually imports
their MAT/reference with `load_usher`, saves native graphs exclusively, drops and
reloads them, and checks workspace retention across requests and a fresh process.
There is no substituted host scientific implementation or expected real score.

## Independent wire consumer

Only control lines between data bodies are parsed. Each `data` header is bounded
to 1..4096 bytes, its numeric ID must match the request, and exactly that many raw
bytes are consumed before looking for another header. Real multiline `help` and
repeated `objects` exercise framed result streams. The host decoder's literal
controls independently join two frames containing all256 byte values, NUL,
newlines and text resembling `data`, `done` and `session` headers. They also reject
zero/oversized data chunks, wrong IDs and truncated bodies. This does not claim
that the command language exposes a binary echo or names with newlines: the
public NAME profile is ASCII identifiers<=63, and real binary engine output is
not invented. Invalid request payloads do contain arbitrary bytes/header-like
text, and must preserve exact framing and prohibit prefix effects.

Every normal request waits for its terminal record while stdin remains open.
Thus successful receipt tests completion flushing without waiting for EOF.
Small chosen stdin fragments test the byte-stream contract without assuming
producer read sizes, syscall counts or data-frame boundaries. The response
consumer permits any legal frame partition. Stdout/stderr use distinct pipes;
selectors drain both while reading or waiting for writable stdin. Diagnostics
cannot be mistaken for response records.

The public errc declaration bounds numeric codes to0..6. Success must have
code/offset0, `phase=complete`, and the exact per-request committed prefix. Error
families require nonzero public codes and exact phase where the released
contract identifies it: ID rejection, malformed/truncated header, truncated
payload, refinement and runtime dispatch. The arbitrary-byte source rejection,
the source LF-cap check and oversized known-header refusal do not guess an
undocumented internal allocation/admission phase. They still require correct
fatal/recoverable status, exact prefix0, no command data/effects and later
recovery where promised. Tiny positive parser memory must report resource_limit
if it acknowledges a request.

## Finite acceptance cases

- Resident process: IDs0 and increasing IDs; fragmented headers/payloads;
  real gzip MAT/ref import and multiple exclusive saves; duplicate/out-of-order
  `drop;quit` requests have no data/effects; syntax-error IDs remain consumed.
- Whole-payload validation: a valid `drop` before invalid syntax has no effect;
  genuinely unfinished `drop(held` with its unclosed parenthesis is rejected at
  the request boundary, not continued by the next frame; arbitrary bytes are
  length-delimited; invalid syntax after `quit` prevents that quit. Fresh requests
  still save the protected graph.
- Source constants: declaration plus save commits exactly1; the next submission
  cannot use the old constant and fails during refinement, before file effects.
- Runtime prefix: save and drop commit2; missing-object drop then fails. The save
  remains, the graph stays dropped, and later load/save commands did not run.
  Duplicate retry is rejected. A fresh request reloads the saved prefix and
  resumes useful work. A new process loads/stats/lists/drops the final native file.
- Quit at MAXuint64 commits exactly1, exits0 and does not execute a later valid
  save; its suffix was nevertheless checked. A separate process accepts MAX as
  an ordinary request and finishes by clean EOF. Earlier recoverable errors do
  not force a nonzero final exit. Immediate EOF after readiness is also clean.
- Request headers: exact64 bytes using legal leading zeros; adjacent frames
  without separators; signs/tabs/CR/extra spaces; bad verb/blank header;
  ID/count overflow;65-byte header; EOF inside header/payload. Malformed unknown
  headers have global fatal/header records; a known truncated payload has one
  fatal done record. Controlled fatal exits must be positive, not a crash signal.
- Oversized known declarations65 and MAX with source cap64 must emit fatal done
  and exit without being sent any body or EOF first. This catches attempted
  draining of oversized bodies. No completion is promised after broken output.
- Advertised source64:63 bytes without LF fits after the parser LF;64 with LF
  fits;64 without LF fails recoverably with prefix0; empty source is a no-op;
  later valid requests recover. Advertised command256 with generous128MiB parser
  memory accepts256 minimal commands;257 is rejected during source append or
  refinement before dispatch, with exactC0/nonfatal/no command data; a fresh
  request then succeeds. The public contract does not require count checking to
  wait for refine. There is no invented CLI command-cap knob.
- Startup/CLI: every excluded mode has a real individually valid ordinary-CLI
  counterpart. A real harmless script supports file/whole-submission/check/stay;
  line mode receives valid legacy stdin; capture supplies prefix/bytes/count.
  The SAME bundles plus machine-session must reject with positive exit and no
  readiness, and receive valid legacy stdin so an accidental fallback succeeds
  and is caught. Clash runs before its positive counterpart, keeping identical
  file/prefix arguments fresh. Capture has no files after the clash; any legitimate
  positive-side metadata remains retained. Check's successful counterpart is
  silent; other harmless `objects` counterparts produce ordinary output.
  Zero source/parser caps remain separate no-readiness refusals. No private layer is forced:
  ordinary CLI usage failure may precede the documented startup driver record.
  A positive one-byte parser budget may also reject before readiness; if it
  acknowledges a request, that request has exactC0/resource_limit/no publication.
- Broken output: first load a real graph, then close the parent's stdout reader.
  The next request is `objects;save(...)`. The public per-command flush boundary
  must stop before the save; the child exits with controlled nonzero or SIGPIPE.
  The test does not expect a completion on the broken transport and never retries
  the indeterminate request.

## Ownership, bounds and retained evidence

Children are launched serially in fresh process groups. SIGINT/TERM are deferred
only during spawn/ownership assignment and bounded cleanup, then delivered as a
failure; normal test execution stays interruptible. Every context exit kills the
owned group when its known CLI leader is still live, then waits/reaps that CLI.
These commands create one CLI process per context; this is not a generic proof
of descendant cleanup if a future CLI outlives its leader through subprocesses.
No global process search or unowned kill is used. Cleanup retains stdout/stderr transcripts, per-case command/completion
metadata, generated native outputs and partial files. No cleanup fixture removes
failure evidence. Input files are readonly and never unlinked.

Selector/exit deadlines default60s and are configurable host watchdogs, not
performance/scientific gates. Root's recipe uses120s I/O bounds and overall900s.
The host consumer limits one accumulated response to16MiB and control lines512
bytes; all finite fixtures are small. Producer results remain independently
length-framed and have no assumed whole-response size or private buffer layout.
Root owns all native scheduling and profile changes.

This is protocol/workspace qualification. It does not independently validate all
seedtree alleles, optimizer scores, asynchronous cancellation, socket behavior,
post-crash durability, arbitrary binary command output, every resource phase or
cross-process exactly-once semantics. Domain Originals qualify scientific work.
No timing or compiler-memory win is claimed. The body is frozen before its first
reviewed Root execution; failures must be preserved before any proposed repair.

## V2 correction scope

V1 and its complete review remain immutable. H1 now uses the unclosed delimiter
`drop(held`, with the same refusal, zero-prefix, no-effect and recovery checks.
H2 adds only valid ordinary CLI counterparts and complete clash preconditions;
`Session` can omit the machine flag for those counterparts, and its ordinary
output helper still uses the existing selector/deadline/reap machinery. Root
confirmed that explicit line mode without a script is valid stdin mode. All
other wire, workspace, numerical bounds, input bytes, IDs, file effects, resource
controls and process cleanup logic are held. The cleanup wording is narrowed to
the known CLI process, as the nonblocking review note requested. No producer
execution or observed output supplied an expected value.

## V3 command-cap phase correction

V2 and its independent PASS remain immutable. The public wire contract lists
append and refine as request phases and promises whole-payload validation before
dispatch; it does not require command-count admission to wait until refine.
The257-command control therefore accepts only append OR refine, with every
existing rejection, recoverable status, code, prefix0, no-data and following
request-success assertion unchanged. No other request, input, budget, legacy
counterpart, cleanup, timing or scientific expectation changes. This is a
caller phase-premise correction, not acceptance of command effects or a producer
change. Native execution/import/compilation by the author remains zero.
