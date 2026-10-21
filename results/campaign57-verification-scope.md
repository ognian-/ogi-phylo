# Declared verification scope

The reviewed plan selects Release ALL native tests and ALL actual larch3 CLI
tests plus ONLY the new current host checker. Registered command metadata,
inspected before profile outcomes, selects91 checks:80 native +10 actual CLI
+1 current host. Focused Debug/ASan/UBSan/TSan select33 checks:22 larch3 native
+10 actual CLI +1 current host. Exact anchored-name filters derive from those
commands, not outcomes. The historical host checkers and unchanged heavy
non-larch3 sanitizer workloads are not replayed; no new failure is excluded.

Root alone admits native work, at most two -j2 build chains (four global compiler
jobs). Each directory's build drains before its tests. Private changed-TU probes
use one drained warm compiler job, exclude configuration, restore exact bytes
and rebuild/relink BETWEEN probes and before verification. Unchanged workspace,
native kernels, ckit/MIR and libogi costs are not reacquired. Maximum-child RSS
is not aggregate compile memory or runtime ownership; no performance gate.
