# Declared verification scope

The reviewed plan selects Release ALL native and actual CLI tests plus ONLY
the current new host checker. Debug/ASan/UBSan/TSan select all larch3 native and
actual CLI tests plus that checker. Registered command metadata resolves to89
and31 checks respectively:79 native +9 actual CLI +1 current host, and21 larch3
native +9 actual CLI +1 current host. Exact anchored name filters derive from
these commands, not test outcomes. Historical host campaign checkers and heavy
non-larch3 sanitizer histories are not replayed; no new failing test is excluded.

Root alone admits two -j2 build chains (max4 compiler jobs globally), each
draining its build before tests in that directory. Both meaningful private-TU
probes are complete; source restoration/rebuild BETWEEN probes and final
hash checks/full downstream relinks precede verification. No private costs for
unchanged workspace/native kernels/shared core/MIR are reacquired.
