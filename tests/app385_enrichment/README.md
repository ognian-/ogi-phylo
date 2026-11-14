Immutable v4 public paid-validation/caller-role correction; frozen v1/v2/v3 remain unchanged.
See V3-TO-V4.patch and CHANGED-PINS.json for this exact delta.
Use a fresh owned output directory; no-replace files from earlier failed runs are not reused.
V1-TO-V2.patch preserves the earlier peer-assertion correction history.

App385 Original source-only packet. No body has been compiled or executed by
an Original actor. Root owns review, installation and all native qualification.

Include `proposed-CMake.cmake` for the four small parents. After those qualify,
the optional `proposed-continued-CMake.cmake` adds a separate logical invocation
`test_app385_integration --continued DIR` / CTest `app385_continued`. It belongs
in the final Release and ASan/UBSan scope and is not covered by the four default
small invocations.

See `CONTRACT.md` for expected coverage and `MEASUREMENT-CLIENT-PROPOSAL.md`
for an unexecuted generic Root client design. There are no real-data results,
performance claims, automatic input grants or follow-on campaigns in this
packet. Core and optional-extension hashes are recorded separately.
