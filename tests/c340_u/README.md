# U340 independent originals: controlled borrowed-ID sorting

Source-only frozen candidate. The author has not read the current selected
compiled producer, private headers, source reviews/handoffs or ELFs. Inputs are
the permitted public `fallible_sort_u64.hpp`, public App APIs and the six completed
RS fixtures listed in SOURCE-PINS.json. No compiler, configure, preprocess, probe,
test, import, scorer or native execution was performed. Nothing is installed.
Root owns registration, independent review, compilation, instrumentation and runs.

## Direct contract

`test_u340_sort_control.cpp` observes the public comparator and synchronous
before/after hooks in distinct borrowed contexts. It does not implement another
heap/sift/extraction algorithm. Distinct IDs carry immutable keys, including
equal keys and the full unsigned boundary. Ascending/descending, already ordered,
reverse and equal-key cases retain every ID and order its keys correctly. No
stability is required. Empty/singleton null-range calls must read/call nothing.

The callback observer checks that the range changes only between an admitted
before and its matching after. Each after sees one completed transposition of
two distinct IDs. Guards and multiplicity counts independently protect the whole
range. Before-only, after-only and absent-hook configurations are also exercised.
Absent-hook linked sorting is compared with the preserved four-argument API's
observed stream, not an implementation-derived absolute comparison count.

One bounded nine-ID successful observation supplies dynamic comparison/admission
cutoff counts (at most128/64). Each observed comparison and admission is refused
in each of three caller policies: resource error, cancellation error, and an
unchanged preexisting error. Every failed call must stop at its callback snapshot,
perform no subsequent callback, retain a permutation, preserve guards and retain
the exact observed successful event prefix. Both sift and extraction denials must
occur. Caller work is one unit per attempted admission; caller copied bytes are
two u64 writes per completed after, so a denial contributes no completed-copy
charge. These are the fixture's policy equations, not library-owned counters.

All four libc allocation entry points are observed/refused while each generic
sort runs, including empty/singleton calls; no allocation/free may be attempted.
The two-write after observation and denial snapshot verify visible mutation.
They do not instrument individual machine loads or claim a private instruction
count. No pointer/range/key mutation or reentrancy is used by a callback.

`test_u340_sort_header_only.cpp` is a SEPARATE executable with only the public
include path and no linked libogi target. It checks old four-argument success,
duplicate multiplicities, empty/singleton admission and first-comparison failure.
Root must inspect its actual link recipe to retain this linkage control.

## Both complete App consumers

`test_u340_sort_consumers.cpp` calls public fixed-context initialize and complete
candidate-slot envelopes. It reuses completed fixture construction and independent
enumeration of all internal endpoint assignments, never a private member sorter.
The six named leaves, all seven original columns, two positive class weights2/5,
four-state inside/outside/incoming rows, reference closure and full-context total
are checked. The two listed alternatives share the same three-member clade;
their per-class envelope is7 whereas every coherent listed splice costs at least9.
All root/slot selection and option authority use public owner-qualified views.

The envelope's repeated alternative-member contributions must retain its unique
three-leaf semantics. Fixed context rejects a valid nonfixed union as a carrier.
The defensive duplicate-member branch of a fixed immutable fold is not fabricated:
valid public construction already has unique named clades. Generic sorting itself
preserves duplicate multiplicities. This does not claim direct private-branch
coverage or that generic sorting performs consumer-specific compaction/rejection.

For each whole workflow the successful public work, copied-byte counters and peak
budgets are observed. A fresh repeat at exact measured work/peaks must finish with
the same rows/work/copies. Peak-minus-one refuses; five bounded increasing work
caps refuse with copied bytes forming admitted prefixes bounded by the full call.
Pre-cancel also refuses. Source backing/current/copied-byte counters stay unchanged.
Unrelated initial owned allocations leave exact53-byte output/39-byte query
baselines; temporary storage drains back to them and then to zero.

A baseline logs at most96 allocation request sizes. The first occurrence of each
distinct size is refused, capped at16 per workflow; actual calls/selected counts
are printed. This is a bounded actual-prefix fault selection, not a hardcoded
allocation-count or all-ordinal sweep. Each injected refusal must be reached,
reported incomplete, leave no published scientific totals and drain. Envelope
failure keeps the caller's preexisting row and owner unchanged. No fallback is
inferred from an allocator count. A separate retirement workflow destroys all
original fold wrappers, completes the public query through retained owners, then
destroys context/candidate and verifies that self-contained rows remain valid.

## Installation proposal and limits

proposed-CMake.cmake is inert until Root binds existing public library/include
targets. Three serial parents/targets are proposed:

- `u340_sort_control` / `test_u340_sort_control` (ogi::memory, four libc wraps).
- `u340_sort_header_only` / `test_u340_sort_header_only` (no libogi link).
- `u340_sort_consumers` / `test_u340_sort_consumers` (App public library, malloc wrap).

Use exact anchored regex `^(u340_sort_control|u340_sort_header_only|u340_sort_consumers)$`.
Run the relevant sanitizer profiles under Root's shared native lane when admitted;
actual compile/link/dependency flags and raw outcomes must be recorded by Root.
No source-first compilation is repeated by this author. No async cancellation,
race, LSan, performance win, full conformance or scientific gain is claimed.
