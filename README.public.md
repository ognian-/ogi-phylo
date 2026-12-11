# Larch3

Larch3 optimizes phylogenetic trees with drift-enabled subtree pruning and
regrafting, a shared history DAG, and exact chart and grammar enrichment.
The command line and REPL use the same native optimizer.

## Build

The initial build profile targets Linux on x86-64. Use CMake 3.31 or newer
and a GCC toolchain with the C++26 reflection support required by libogi.
Install libogi with `OGI_BUILD_MEMORY=ON` and `OGI_BUILD_IO=ON`, then build
and install ckit against that libogi installation. Set `CMAKE_PREFIX_PATH`
to both installation prefixes when configuring Larch3.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER=/path/to/g++ \
  -DCMAKE_PREFIX_PATH='/path/to/libogi;/path/to/ckit'
cmake --build build
```

Use `LARCH3_LIBOGI_SOURCE` and `LARCH3_CKIT_SOURCE` to select source checkouts
when building the dependencies alongside Larch3. Use `LARCH3_SANITIZER` when
building with matching instrumented dependencies.

The source build uses libogi and ckit with the Linux C/POSIX runtime and
compiler support libraries. Gzip decoding is provided by libogi. Python is
required only for the legacy test harness enabled by
`LARCH3_PUBLIC_PYTHON_TESTS=ON`.

## Optimize

Start with a native Larch3 protobuf tree. Give each run a new output directory
with a valid UTF-8 path so the reported artifact paths can be read from JSON.

```sh
build/larch3 optimize --source founder.pb --out new-run
```

By default, the OS schedules the optimizer across the CPUs available to the
process. SPR uses this CPU count as its worker budget. Memory limits and the
64-worker limit of an individual SPR search can reduce the active width. Shared
SPR assigns workers to concurrent searches and reserves a CPU for the DAG owner
when possible. Chart repair and publication have serial work.

Use `--threads N` to cap SPR parallelism, or `--cpus A,B,C,D` to pin the
historical four-CPU configuration to distinct physical cores. The REPL accepts
the thread cap as the final argument. The `--no-affinity` flag and REPL keyword
`unpinned` also select the default placement.

```text
optimize("founder.pb", "new-run", 4);
```

Set `--plateau-spr-seconds`, `--seconds`, and `--memory-mib` to select the
drift search window, total wall-clock budget, and tracked memory allowance.
Run `build/larch3 optimize --help` for the defaults. Exit code 0 denotes a
qualified plateau in the declared finite enrichment menu. Code 3 reports a
checked bounded result, and code 2 reports failure. `RESULT.json` records
the CPU budget, affinity mode, stop reason, and paths to the checked artifacts.
`LEDGER.jsonl` records the worker widths, source admissions, and search stages.

## Prepare a founder

Import an UShER MAT with its reference in the REPL. Both files may be gzip
compressed.

```text
load_usher(founder, "tree.pb.gz", "reference.txt.gz");
save(founder, "founder.pb");
optimize("founder.pb", "new-run");
```

For a native Larch3 DAG, select a minimum-score founder with `chart_free`.

```text
load(source, "source.pb");
chart_free(founder, source);
save(founder, "founder.pb");
```

Run named scripts with `larch3 --script PATH`. Use `--script-mode submission`
to check the whole script before execution, and add `--check` to validate it
without performing commands. In submission mode, `const` can name a path or a
checked integer expression used by later commands.

## Certify a topology score

`topology_certify(SOURCE[, WITNESS], WORK, BYTES[, MILLIS])` computes an
interval for the minimum TOTAL over all topologies on the named observations
with the Source reference fixed at the universal ancestor. A Source DAG
provides an upper endpoint when a derivation is scored. An optional literal
tree `WITNESS` supplies another upper endpoint after its observations,
reference, and score are checked. When both proved endpoints agree,
`globally_optimal=1` certifies the optimum. A bounded interval retains the
best proved endpoints when the proof budget runs out.

Save stdout to keep the complete receipt. For example, run the following
script with `larch3 --script-mode submission --script certify.l3 > proof.txt`.

```text
load(S, "source.pb");
topology_certify(S, 12000000000, 1073741824, 40000);
```

In a new process, load the same Source under the same name and replay the
receipt under independent limits. If the receipt uses a literal witness,
load it and pass its object name after `S`.

```text
load(S, "source.pb");
topology_verify(S, "proof.txt", 24000000000, 1073741824, 80000);
```

Use positive finite integers for `WORK`, `BYTES`, and the optional deadline
`MILLIS`. The report includes charged work, peak owned bytes, the stop reason,
and which endpoints are available. Replay reports `verified` when the saved
endpoints have been checked, `unresolved` when verification leaves an
endpoint outstanding, and `invalid` for malformed or incompatible evidence.

## License

Larch3 is distributed under the BSD 2-Clause License. See [LICENSE](LICENSE).
