# Publishing the native Larch3 sources

**[R21](R21.md) recovered all ten d-series records twice from the
original founders.** The same installed frontier command passed
[all 20 launches](R21-public-gates.tsv). Both d10 runs now prove
628 against a 629 tree. The [review patch](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/larch3-r21-review.patch)
and [standalone sources](../../ogi-phylo-results/larch3-r21.e5SIe8JE/candidate/larch3-r21-source.tar.gz)
are ready for upstream review. Nothing has been pushed. Startmat
stays with the following release.

See the [build checks and artifact hashes](R21-qualification.md),
[reproduction instructions](R21-gate.md), [proof register](R21-replay.tsv)
and [d10 pricing study](R21-pricing.md). The [R20 baseline](R20.md)
reached 624–629 on d10 and passed the other nine pairs in both its
public and [fixed-budget](R20-comparison-gates.tsv) tests.

For R20 see the [scope](R20-plan.md), [source review](R20-source.md),
[standalone and review builds](R20-qualification.md),
[paired tests](R20-gate.md), [record register](R20.tsv) and
[offline checks](R20-replay.md). The [d1](R20-d1.md),
[d4](R20-d4.md), [projection](R20-shapes.md) and [d10](R20-d10.md)
studies separate development trials from the scored command.

See the [native CLI guide](../README.production.md) for user commands, the
[initial qualification](QUALIFICATION.md) for the production build and the
[R0–R5 reconstruction report](RECONSTRUCTION.md) for the founder lineages.
The [next certification experiments](PARTITIONS.md) compare structural
starts, network discovery and integer search against those lineages and
the historical targets. The [continuation guide](benchmark-resume.md)
and [fixed-input guide](benchmark-certify.md) explain how to repeat them.
The [R7 results](BANKS.md) and [paired comparison guide](benchmark-banks.md)
cover partition choice, transfer between proofs, projection attribution
and compact integer search. The [R8 report](ADAPTIVE.md) explains the
native d7 optimality proof, compact leaf revalidation and the
[adaptive donor comparison](benchmark-adaptive.md).
The [R9 report](CHALLENGERS.md) compares [early integer probes](benchmark-challengers.md),
[checkpoint restoration](benchmark-restarts.md) and [compact repair costs](benchmark-exclusions.md).
The [R10 report](TEMPORAL.md) covers the d1 and d3 advances from
[longer row-bank restarts](benchmark-adaptive-restarts.md),
[temporal forecasts and immediate refits](benchmark-temporal.md)
and [basis reuse and checkpoint saturation](benchmark-pivots.md).
The [R11 report](ACTIVATION.md) compares [completion costs](benchmark-completion.md),
[row payment forecasts](benchmark-activation.md), [survivor handoffs](benchmark-harvest.md)
and [paired box solves and checkpoint recovery](benchmark-persistence.md).
The [R11 proof register](ACTIVATION.tsv) separates the best new trial
for each of d1–d10 from the retained native proof and the historical target.
The [historical reconstruction study](ORIGINS.md) documents the remaining
automation gaps, the single-receipt d4 result of 11,047 and the two-part
research proof of 11,048. Neither new proof came from a cold campaign.

The [R12 study](R12.md) covers full pricing, transfer, joint receipts,
feedback, operand search and single-founder optimization. The
[R12 register](R12.tsv) separates native continuations from
donor-assisted results. The [forecast audit](R12-forecast.md) tracks
the effect of missing occurrence histories.

The [R13 study](R13.md) covers automatic donor construction, fast
repricing, projection recovery, fixed-bank branching and founder repair.
Its [proof register](R13.tsv) retains the strongest checked endpoints
across d1–d10. The [forecast study](R13-forecast.md) separates an old
payment returning from an inequality paying for the first time.

The [R14 study](R14.md) compares basis reuse during growth, withholding
batches, selective partition exchange, rare contacts, matched split
policies and sequential founders. The [proof register](R14.tsv) and
[replays](R14-replay.tsv) track the native and strongest verified bounds
separately. The [forecast study](R14-forecast.md) tests first payments
across pricing paths.

The [R15 study](R15.md) separates gains from longer searches and
the cost of reusing checked inequalities. It tests complementary
projections, directional exchange, shared branch budgets and protected
founders. The [register](R15.tsv) and [proof replays](R15-replay.tsv)
retain each strongest checked interval. The [forecast study](R15-forecast.md)
compares direct and spectral shortlists against exact price covers.

The [R16 study](R16.md) introduces `solve --profile frontier` and
the [cold release test](R16-gate.md). The [register](R16.tsv)
includes native and assisted endpoints. Use the independent
[proof replays](R16-replay.tsv) to check those records and the
[final founder runs](R16-repeat-runs.tsv) to assess single-command
recovery. The publication gate requires both targets in each
independently verified run.

The [R17 study](R17.md) reports paired trials from each founder,
with [matched caps and seeds](R17-gate.md), [default invocations](R17-defaults.tsv)
and [additional follow-ups](R17-post.md). See the [paired gate](R17-gates.tsv)
for release readiness and the [register](R17.tsv) for checked records.

The [R18 study](R18.md) compares starting partitions, proof restarts,
complementary projections and protected founder searches. See the
[paired gate](R18-gate.md), [costs to the first crossing](R18-crossings.tsv),
[checkpoint audit](R18-banks.tsv) and [proof register](R18.tsv).

The [R19 study](R19.md) follows the [original proof and tree
lineages](R19-plan.md). Eight cases met both targets twice, including
d4 at 11,057. The [paired results](R19-gates.tsv) keep the two
Startmat launches separate from the [59,405 exchange](R19-postpair.md).
The [register](R19.tsv) and [proof ledger](R19-replay.tsv) also
record the assisted d4 bound of 11,059.
The official checkout has not been updated.

Run these commands from the research checkout on Linux. Publication uses Bash, Git, awk and GNU command-line tools. The resulting tree builds independently using CMake 3.31 or newer, Ninja, readelf, a GCC toolchain with the C++26 reflection support required by libogi, Ckit and libogi. No Python interpreter, research archive or research checkout is needed to configure, compile, test or run that tree.

## Make a clean snapshot

```bash
stage=$(mktemp -d)
publication/inventory.sh --check
publication/export.sh --clean --dest "$stage/source"
publication/export.sh --clean --dest "$stage/source" --apply
publication/export.sh --check --dest "$stage/source"
```

By default the exporter prints a tab-separated plan with A for additions, M for modifications and D for explicit retirements. Only `--apply` writes to the destination. A clean export takes an absent or empty directory with an existing parent outside the research tree. It assembles the files in a temporary sibling directory before renaming the directory into place. A second clean export to a populated directory fails. Use `--check` to compare existing files with the current source checkout.

## Qualify the standalone build

```bash
publication/qualify.sh "$stage/source" --build "$stage/qualified" \
    --compiler /path/to/g++ --jobs 4 --fetch
```

This tests the pinned Ckit and libogi bootstrap. Use a new build path for every run. Omitting `--fetch` lets CMake try installed packages first. For an offline qualification, replace it with either `--prefix '/path/to/libogi;/path/to/ckit'` for installed packages or `--libogi /path/to/libogi --ckit /path/to/ckit` for two source checkouts.

The script checks the exported files, enables native tests, builds, runs CTest, installs, checks the installed ELF imports and notices, and exercises the installed CLI and workspace. It checks the compiler database and Ninja dependencies for references to the research checkout and compares the compiled source and header paths against the manifest. The build, installed tree, logs, source hashes and binary hash stay under the requested path. The source hash list covers regular files named in the manifest. The program under test is `$stage/qualified/install/bin/larch3`.

Use [benchmark.sh](benchmark.sh) separately to evaluate that executable with research inputs. Those trials need the research results archive. The benchmarks and all export scripts remain outside the exported tree.

## Synchronize a review branch

The [upstream pin](upstream.commit) records the exact public main commit reviewed for this release. Refresh the local `origin/main` reference before using the exporter. It checks local refs only and never contacts the remote. A freshly created Git worktree avoids overwriting work on an existing branch.

```bash
public=/path/to/larch3
git -C "$public" fetch origin main:refs/remotes/origin/main
git -C "$public" worktree add -b review-native-update "$stage/review" origin/main
publication/export.sh --sync --dest "$stage/review" --dry-run
publication/export.sh --sync --dest "$stage/review" --apply
publication/export.sh --check --dest "$stage/review"
git -C "$stage/review" status --short
git -C "$stage/review" diff
```

The worktree must start clean, including ignored and untracked files. Both HEAD and `origin/main` must match the pin. The exporter rejects symlinks in managed paths, sparse or assume-unchanged entries and destinations overlapping the research checkout. It writes only changed managed paths and removes only files explicitly listed in [retired.txt](retired.txt). Other tracked files remain intact. Inspect new files separately because ordinary `git diff` omits untracked additions.

A sync applies individual replacements after staging the new bytes and repeating the guard. Use an exclusively held worktree. A filesystem error during replacement can leave a partial worktree. Inspect it and restart from a fresh worktree in that case. The exporter leaves staging, commits and any external publication to the reviewer.

### When upstream advances

Inspect `git -C "$public" diff "$(cat publication/upstream.commit)" origin/main`. Reconcile upstream changes in the corresponding research sources before updating the pin. Review every retirement. Remove obsolete entries once the deletion has landed. Keep third-party changes and notices intact. Then record the reviewed revision with `git -C "$public" rev-parse origin/main > publication/upstream.commit`, inspect the next dry run and repeat both qualifications. Neither an unreviewed branch head nor a newer remote reference overrides the pin.

## Inventory maintenance and tests

[manifest.tsv](manifest.tsv) contains one research path and one export path per row, separated by a tab and sorted by export path. [assets.tsv](assets.tsv) supplies fixed mappings. They include the standalone CMake entry point, production README, dependency bootstrap, ELF audit, native workspace test, shared command fixtures and notices. The project ships one MIT [LICENSE](../LICENSE). [Third-party notices](../THIRD_PARTY_NOTICES.md) cover the pinned dependencies. Both files install under `share/larch3` by default.

[closure.awk](closure.awk) starts from the explicit compilation roots and production CMake tests in [Larch3Production.cmake](../cmake/Larch3Production.cmake). It expands the literal `foreach(NAME IN ITEMS ...)` lists used by the tests and traverses local quoted and Larch3 includes. It follows the release settings for `LARCH3_PUBLIC_RELEASE`, `LARCH3_CHAIN_ONLY` and `LARCH3_RESEARCH_CONTROLS`. Other conditions retain both branches. [Larch3Research.cmake](../cmake/Larch3Research.cmake) and the guarded research includes stay in this checkout. Because the exporter copies whole files, keep manual implementations in separate source files. If a target begins generating sources or using new CMake syntax, extend the scanner and its tests first. The exporter compares the generated mapping to the reviewed manifest before use.

```bash
publication/inventory.sh --print > "$stage/candidate.tsv"
diff -u publication/manifest.tsv "$stage/candidate.tsv"
# After reviewing the additions and explicitly accounting for removals
publication/inventory.sh --write
publication/test.sh
publication/test.sh --public "$public"
```

The fixture suite runs in temporary directories, tests transitive includes and dynamic test names, and exercises dry runs, drift, malformed mappings, symlinks, dirty worktrees, changed upstream references and preservation of unmanaged files. The optional integration test clones the local public main into a temporary directory, applies the incremental plan there and compares the resulting files with a clean export. It requires the public checkout's local `main` to match the reviewed pin.
