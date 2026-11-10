# External App372 originals

All authoring stayed under this directory. No author configured, built,
preprocessed, probed, imported or executed the tests, installed source, read
selected producer internals/diffs/reviews/handoffs/ELFs/current runtime, or
committed anything. Public include APIs, completed older tests and the two
Root-curated data-only English specifications were the only inputs.

Root must preserve this packet and its hashes before copying files. A clean
original peer must review the packet independently before Root executes it.
Keep actual first compile/runtime failures and make narrow repairs openly.

Installation is a plain copy of `batch`, `archive` and `bootstrap` beneath
`tests/app372/`, preserving sibling paths. Older fixture dependencies are
already completed repository test sources and should be pinned with the run.
Do not install either hash manifest as executable code.

`batch/proposed-CMake.cmake` is an inert target proposal for the ordinary
full-state suite, separate failure-injection suite, focused `--parallel` suite,
and bounded101 acquisition
suite. `archive/targets.fragment.cmake` proposes two standalone archive targets
and separate empty artifact directories. Its CMAKE_CURRENT_LIST_DIR assumes
the fragment remains in the installed archive directory. Root may instead
spell the exact source paths in the main CMake file. Both archive executables
take one empty writable directory as their sole argument.

Bootstrap targets are ordinary hosted test consumers. Build `test_native.cpp`
against `ogi_phylo`; `test_workspace.cpp` and `test_frontend.cpp` need
`ogi_larch3`. Give all targets the repository `tests` include directory for
completed App368 fixture includes. Normal host C++ test facilities are allowed;
these test files do not inherit any shipped-source prohibition on STL use.
No hosted facilities were added to production.

Run bootstrap native with no arguments, workspace with one nonexisting PB
pathname, and frontend with no arguments. Bootstrap native also offers
`--write-native PATH` for the CLI's bounded synthetic input generator.
Register the Python file with explicit `--larch3`, `--native-helper` and
`--output` paths. The script does no import-time execution, and the authors
did not import it. Root supplies the freshly built executables and an empty
output directory. Suggested names are `app372_bootstrap_native`,
`app372_bootstrap_workspace`, `app372_bootstrap_frontend`, and
`app372_bootstrap_cli`. Keep CTest serial and proportionate timeouts (900s for
native acquisition, 1200s for full-state/fault suites, 300s for bootstrap CLI).
Root may run the focused parallel mode under its reviewed TSan runner where
supported; it adds no timing or overlap requirement.

The packets state their scientific oracles in `batch/ORACLE.md`,
`archive/README.txt` and `bootstrap/README.md`. The bootstrap packet alone is
zero-locus; the separate `batch/test_moderate_acquisition.cpp` supplies the
actual101-member acquisition/trial/history control. It has one original A
site, so it is a bounded active-zero policy/control test and makes no claim
about full-pattern science scaling or a biological improvement.

No author claims a passing test result. Root owns all execution and decides
qualification from actual evidence, including sanitizer coverage.
