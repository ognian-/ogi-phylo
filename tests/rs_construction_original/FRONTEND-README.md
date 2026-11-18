# Source-blind construction/frontend Original

`test_rs_construction_frontend_original.cpp` is one standalone HOST test. Pass
one fresh temporary-directory argument. Root owns registration, compilation,
native execution and sanitizer qualification; the author performed none of
those operations.

The body includes public `ogi_phylo` headers and the separately frozen
`original_tree_oracle.hpp`. It does not include private test fixtures or
production implementation files. The public SDK and public common Libogi
headers are the intended include inputs. No frozen core test/header/README or
manifest is changed by this frontend addition.

The authored six-terminal alignment, reference and unresolved Newick are
independent literals. A separate raw edge-allele walker checks loader and
save/reload observations against them. The retained construction callback copies
only plain original records/lists and carrier structure, names and masks into
HOST-owned vectors. It performs no scoring, alias acquisition, workspace reentry,
query or persistence inside the callback. All set/topology/score assertions run
after the callback returns; source retirement is checked through a second
callback and an owned finished output.

Coverage includes typed raw import/save/carve, no-port and invalid staged
replacement atomicity, exact sorted constructor PLAN, frozen complement and
original-to-normalized binding, authored construction/failure rows, Legacy
whole-locus/owned-local policy and finite J, seven independent numeric line-begin
arguments, blocked dependencies in every argument, numeric/domain/type failures,
inclusive boundary values, full-line versus scoped profiles, and pure
advance-zero/status/discard. Constructor PLAN order is not assumed to equal
conditional-builder physical port order.

A bounded public local-owner checkpoint/restore separately verifies that a
restored owner reports unsupported from the construction observer, invokes no
callback, and invents no original unresolved provenance. The unsupported
observation preserves owner history and MAIN allocation/copy observations.
Callback copies read only each original record's declared child/member ranges;
they do not assume packed arrays or assign meaning to empty-range offsets.
Checkpoint archives and finished-output exports use explicit 4 MiB byte and
1 MiB record caps; finished-output export also caps nodes at 256 and edges at
512, within the 16 MiB provider roles. Early `frontend.begin` refusals become
effect-free failed submissions, while successful controls still require ready
refinement and successful dispatch.

Five requests exercise the public machine-session entry point. Exact frame byte
counts, request IDs, committed prefixes, recoverable refinement failure, profile
rows and quit are checked. The actual authored finish output is freshly scored,
exported through typed `workspace::rs_checkpoint`, retired, independently reloaded
and compared against complete original observations, exact normalized topology
and exhaustive free-inner-state/whole-UA scoring.

This fixture deliberately does not advance a full-line session positively. It
qualifies configuration, observation and transport behavior, and makes no claim
about an enriched search domain, full-line neighborhood completion or biological
improvement. Timings and fixed implementation work/copy counts are not asserted.

Rejected submissions have explicit expected admitted-command counts. Completed
no-port construction and the admitted WORK-limit attempt each consume one
command while preserving the previous owner. Semantic-invalid arguments and
blocked expressions consume zero. Indivisible WORK admission may refuse before
the constructor starts or any work is charged: the WORK-limit case requires a
resource-limit error, no publication, incomplete construction, and actual
construction WORK and new-history W spent each within zero through one.
Rejection diagnostics include the exact
command, expected/actual count, refinement/status, error and output observations;
committed command count does not imply owner publication or mutation.

The exact first frontend body and README are retained under `frontend-r1/`.
This followup changes only early-begin failure handling, the restored-owner
provenance refusal control, explicit small persistence/export caps, declared
range copying and this description. The frozen core/helper files remain
untouched.
