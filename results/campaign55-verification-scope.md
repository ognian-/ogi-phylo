# Declared verification scope

The independently reviewed plan declared this proportionate scope before the
implementation tests: Release ALL native and actual CLI tests plus the NEW
host checker; Debug/ASan/UBSan/TSan all larch3 native/actual CLI plus that checker.
CTest command metadata now resolves these to87 and29 checks respectively:
78 native +8 actual CLI +1 new host;20 larch3 native +8 actual CLI +1 new host.
Exact anchored name filters are derived from those registered commands, not
from test outcomes. Unchanged historical host checkers and the heavy non-larch3
sampling-view/fixed-root/genome-transfer sanitizer history are not replayed.

Root alone admits jobs, at most two parallel build chains with -j2 each. Each
chain drains its build before testing that directory. Release was rebuilt and
drained before its checks. No timing or speedup threshold is a success gate.
