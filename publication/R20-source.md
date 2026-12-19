# R20 source review

19 December 2026 · [Snapshot and hashes](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/setup/review-758d5279-summary.tsv) · [Per-file review](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/setup/review-758d5279-changes.tsv) · [Evidence checksums](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/setup/review-758d5279-sha256)

The physical export of `758d5279436196524df179f05c420ed992a2bd9d` matched
the [manifest](manifest.tsv). I compared it with the pristine upstream
worktree at `e2e79d42b0d4e2d85c1ddf9a738f73269ae1b044`. All
[file contents and modes](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/setup/review-758d5279-files.tsv)
matched their respective commits. The [sync preview](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/setup/review-758d5279-preview.log)
accounted for every difference. Of 282 upstream files, 220 were unchanged.

| Area | Added | Modified | Retired |
|---|---:|---:|---:|
| Bounds, search and replay | 96 | 29 | 0 |
| Build and documentation | 2 | 4 | 1 |
| Charts and optimization | 25 | 17 | 0 |
| Commands and controller | 13 | 0 | 1 |
| Tests | 44 | 8 | 2 |
| **Total** | **180** | **58** | **4** |

## Export boundary

Recomputing the [source inventory](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/setup/review-758d5279-closure.tsv)
from the export found 449 production and test files plus nine explicit
assets. All active local includes resolved. The public configuration
disables [49 native and three CMake references](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/setup/review-758d5279-guarded.tsv)
to omitted files.

Manual bank import and widening now live behind research guards.
[Research CMake](../cmake/Larch3Research.cmake) owns the archive,
diversity, projections, restart and target implementations. Automatic
widening and point evaluation remain public. Two internal option checks
remain in `topology_certify_wide.cpp` without a public manual entry point.
The [source scan](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/setup/review-758d5279-signals.tsv)
found no benchmark identifiers, founder hashes or selected record targets.

The export preserves the upstream Matsen Group MIT [LICENSE](LICENSE)
byte for byte. It adds Ognian Milanov’s [BSD 2-Clause notice](../LICENSE)
as `LICENSE.research`. The [install rules](../cmake/Larch3Production.cmake)
place both under `share/larch3` by default.

## Retirements and compatibility

- `cmake/Larch3Production.cmake` replaces `cmake/Larch3Public.cmake`.
- `tools/larch3_production.cpp`, `tools/larch3_script.hpp` and
  `src/larch3_production_optimize.cpp` replace `tools/larch3_public.cpp`.
  The workspace and plan implementation in `src/larch3_public.cpp` is unchanged.
- `tests/larch3_plateau/cli.py` and `tests/larch3_plateau/registration.cmake`
  leave the native suite. The four upstream workflows covering arguments,
  pinned and unpinned runs, and founders require separate compatibility
  checks outside the [66 registered tests](../../ogi-phylo-results/larch3-r20.Dx7Dhp29/setup/review-758d5279-tests.txt).

Legacy `optimize` options select the plateau path with 2,400 seconds
overall, a 900-second handoff, 16,384 MiB and the original CPU selection.
It preserves top-level `RESULT.json`, `LEDGER.jsonl` and exits 0, 3 and 2
for plateau, bounded result and failure. Only `--donor`, `--refine`,
`--tbr-passes` or `--tbr-work` select the extended optimizer.
[Regression tests](../tests/topology_certify/production_optimize.cmake)
cover both paths and option-like filenames.

This review found no outstanding source boundary issue. Build qualification,
runtime compatibility, record recovery and release eligibility remain separate checks.
