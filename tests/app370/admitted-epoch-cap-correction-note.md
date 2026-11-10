# Original-only maximum admitted epoch boundary

Root preserved actual runtime5 before this correction under
`failures/App370-nearMAX-setup-runtime5`. The owned-only log
`App370-budget-R-ctest5.log`, SHA
`c5a6495658a610d595787898d611d7a08583de5bbb8cbef47681b4342d64dad6`,
shows the corrected numerical-stop/verified-retained distinction was reached,
then initialization failed inside the closed App369 fixture before the new
boundary query. It is not a new query or scoring defect.

The public COMPLETED App368 original
`tests/app368/test_local_domain_acquisition.cpp:125` explicitly rejects
`work_limit=600000000001`; Root confirms the unchanged admitted owned-epoch
cap is600000000000. The prior positive UINT64_MAX limit was an invalid
precondition. This repair does not increase a policy cap or change production.

The positive fixture now uses the maximum ADMITTED600e9 for W/P. It derives
the actual mandatory initialization debit from the same generous public
baseline, then pays that debit before leaving128 WORK. A checked addition
forms `initialization_work+128`; actual post-initialize remaining128 is still
required. The unchanged128 query must fail as an outer transaction, retain
the owner/output, charge its actual phase/owner-W delta within the admitted
cap, avoid allocation fallback and drain the owner/providers/aliases. The
completed raw mathematical UINT64_MAX checked-add boundary remains in the
independent math test, not mislabeled as a valid native epoch.

A single strict negative admission uses the already valid ordinary carrier /
builder, a fresh empty destination and distinct providers. Only its W limit
is UINT64_MAX; P uses the valid600e9 cap and both spent values are zero. It
must refuse with some error, without assuming an enum error code, and all
fresh providers must drain after reset. This adds no query or sweep and
cannot replace the positive remaining128 control.

All code outside the boundary block of `work_failures` is byte-held: numerical
WORK-stop versus outer outcome, positive failed-class coverage from existing
budget probes, root-inclusive counters, finite147/233/189 proofs and actual
tile partials, fresh whole-score refusal/UA/cancellation, old outputs,
allocation fallback, restore/currentness, alias/provider drains and CLI.
Prior source/diagnostic/failure epochs remain intact. Main and CLI passes
remain retained; Root may retry only the reviewed failure parent.

This is source-only original correction. No author native/scorer/host import,
compiler/probe/test, current producer/private-header/ELF read or canonical
edit/commit occurred. Install this note separately from earlier correction
history; no policy, release or runtime PASS is conferred here.
