# Shared Source optimization

## Adaptive optimization

Build `larch3` and `larch3-context-search` into the same directory. From the
repository root, run the adaptive mode on a native Larch3 protobuf TREE or DAG.

```sh
python3 -m tools.larch3_shared.adaptive \
  --binary /path/to/larch3 --source /path/to/source.pb --out /path/to/new-run \
  --seconds 600 --memory-mib 8192 --cpus 4,6,8,10,12,14
```

The host controller reserves memory for itself, the resident chart, and its
concurrent worker leases. `--cpus` defaults to up to six available physical
cores on Linux. The memory default is at most 8 GiB and uses available host
memory and the visible cgroup allowance when reported. When capacity
permits, the large-input lead gets four cores
and a longer uninterrupted grammar SPR lease. Scouts draw compatible trees
from an immutable snapshot of the current Source in private processes. A scout
deadline leaves the resident chart available. `--context-binary` specifies a
regional companion outside the Larch3 binary directory.
Once the SPR workers drain, their memory shares become available to the
single enrichment worker. Its host and native subprocesses share that allowance.

Completed full SPR passes, the effective radius, and checked drift or diverse
seed evidence qualify a plateau at the current Source generation. A bounded
SPR run can also hand off when its time allowance expires. The chart settles
queued additions first. A checked TREE at the exact current score seeds the
next phase. When needed, `chart_checkpoint` materializes that TREE while the
Source and its chart remain resident.

Enrichment tries pure refinement, fixed-exterior regional search, and exact
column-pair release. Measured search and repair cost, memory pressure, and time
left determine whether it widens the regional and pair menus, opens coupled
releases, or tries a different compatible exterior. The deepest release rung
can enumerate every binary layout on up to six intact atoms, grading all
active originals jointly within the fixed exterior. Verified offers enter the
same additive chart. A strict winner or a distinct competitive admitted tree
can seed one bounded SPR re-entry. Measured initial chart and checkpoint costs
set the reserve for final repair and publication.

`RESULT.json` records the best checked TREE, the live Source, the current chart
certificate or bound, and the handoff and enrichment stop reasons. `LEDGER.jsonl`
and the per-job receipts record actual radii, paid requests, and admissions.
Exact chart claims concern the retained Source. A completed enrichment menu
concerns the registered geometry, columns, and coherent exteriors in its
receipt. A resource limit can leave those searches incomplete.

### Score targets and continuation

`--handoff-score` (also accepted as `--target-score`) requires the exact
current Source score to meet the SPR target before enrichment. When the first
SPR window misses it, the same owner and the surviving private lanes can use
the enrichment allowance. `--final-score` sets the score needed to qualify
the returned witness. On small inputs with score targets, SPR uses wider
drift leases and retains distinct competitive tree lineages across waves.
`--regional-reserve SECONDS` protects the first fixed-exterior search toward a
final target after handoff. If enrichment ends above the final target and
there is time left, SPR resumes on its existing lineages toward that target.
On small inputs, new tied endpoints get a bounded pure-refinement check
because drift can expose improvements without changing the endpoint score.

Pass `--incumbent PATH` to preserve a known checked TREE. The optimizer
copies the tree, rechecks its reference and original named leaf states, and
tries to include it in the resident Source. The verified copy is also a
feasible fallback if Source admission or chart repair reaches a cap.
`CHECKPOINT.json` identifies the retained Source and best checked TREE for a
later run. Pass those artifacts as `--source` and `--incumbent`. When the
Source already meets the desired handoff score, `--start-phase enrichment`
starts there. A run with a checked result above its final target exits with
code 3 and retains the checkpoint.

### Single-tree drift plateau runs

Build the `larch3` CMake target in Release mode. The native CLI and REPL run
the single-tree plateau controller in the same executable. Choose four
available logical CPUs, one per physical core, to reproduce a particular
allocation. `lscpu -e=CPU,CORE,SOCKET` lists those assignments. With CPU IDs
omitted, the controller selects from its current affinity.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_SCAN_FOR_MODULES=OFF -DOGI_PHYLO_BUILD_REFERENCE=OFF \
  -DBUILD_TESTING=OFF
cmake --build build --target larch3 -j4
```

Start with one native Larch3 protobuf TREE. To choose a founder from a native
DAG, use `chart_free` in the Larch3 REPL and check for `outcome=exact_witness`
before saving the TREE.

```text
load(source, "/data/input-dag.pb");
chart_free(founder, source);
save(founder, "/data/founder.pb");
```

For an original UShER MAT, import the tree with its reference and save it as
native protobuf.

```text
load_usher(founder, "/data/tree.pb.gz", "/data/reference.txt.gz");
save(founder, "/data/founder.pb");
```

Launch the full controller as a shell command. This is the Startmat schedule.
For the small benchmark schedule, use `--plateau-spr-seconds 300 --seconds 900`.
Use the benchmark's pinned founder for an exact-input rerun. Wall-clock
leases can complete different amounts of drift on different runs.

```sh
build/larch3 optimize --source /data/founder.pb --out /data/new-run \
  --cpus 0,2,4,6 --memory-mib 16384 --seed 799403361 \
  --plateau-spr-seconds 900 --seconds 2400
```

The REPL command takes the same paths and optional resource arguments. It opens
its own optimizer workspace for the duration of the command.

```text
optimize("/data/founder.pb", "/data/new-run", 900, 2400, 16384, 799403361, 0, 2, 4, 6);
```

Use a new output directory. The CLI exit codes are 0 for a qualified plateau,
3 for a checked bounded result, and 2 for failure. The REPL reports the
controller status and commits the command when the result is checked. Load the
published TREE or retained DAG in the REPL to inspect the artifacts recorded in
`RESULT.json`. `LEDGER.jsonl` records the drift, enrichment, and chart
admission receipts.

The SPR cutoff is measured from controller start. A four-core lead generates
the first alternatives with drift enabled, then independently seeded lanes search
members of the live Source and carry their attained radii forward.
Large runs give the lead a longer uninterrupted lease and start new shared
lanes at the radius the lead attained. The lead and all shared waves are
charged to the same SPR window.

The exact handoff opens pure refinement, fixed-exterior regional probing
and paid pair release without an external score gate. Large runs select
regions by clade size and coverage on a checked witness and then evaluate
selected regions under exact fixed exteriors with shared boundary
preparation. Small runs select regions from the exact Source with the
tension planner. The regional producer reserves its neutral offer allowance
for alternatives after discarding the unchanged primary result. Large runs
give the deepest paid release a separate work allowance. Search continues
after score or Source changes within the wall deadline, with a regional
neutral sweep budget per score. A flat round on the same Source followed by
checked terminal publication qualifies the plateau for the recorded menu. A budget
exit or incomplete producer stays visible in `RESULT.json`. The process returns
code 3 for a checked bounded endpoint without plateau qualification.

For historical Python runs, build `larch3-context-search` alongside `larch3`
and use the repository's `tools.larch3_shared.adaptive` module with
`--plateau-spr-seconds`. That runner requires Python 3.11 or later and the
Linux tools `taskset`, `timeout`, and `prlimit`.

## Fixed-policy controllers

Run an opt-in optimizer with one resident Larch3 Source and retained chart.
Lanes search checked TREEs selected from that Source. Their native working
trees and scoring indexes remain private. The coordinator receives owned
endpoints as workers join, so a verified offer can enter the shared Source
while other lanes are still searching.

From the repository root, with a Larch3 build that supports machine sessions:

```sh
python3 -m tools.larch3_shared.controller \
  --binary /path/to/larch3 --source /path/to/source.pb --out /path/to/new-run \
  --cpus 4,6,8,10 --seconds 180 --terminal-reserve 45
```

The first listed CPU hosts the resident owner unless `--owner-cpu` is set.
Each lane uses one of the remaining CPUs by default. A lane can use four
workers with `--worker-width 4` and a CPU list with enough capacity for the
owner. Each quantum prepares its own native index. Use `--help` for the
search, offer, and shape limits.

## Source and chart custody

The controller samples and verifies its opening TREE inside the initial
Source. New lanes use compatible draws from the current Source with a checked
competitive score. Raw draw signatures and assignment-conditioned contracted
topology screen the shortlist before Fitch reassignment. The verified result
goes through the distance gate again. This geometry informs CPU allocation.
Native Source validation and chart embedding establish grammar authority.

At each accepted handoff a bounded staging merger prepares a candidate Source
against the latest published Source. A successful `chart_extend` after native
compatibility and embedding checks publishes the new generation. Earlier
Source and chart authority survive a known pre-adoption refusal. Checked
offers can wait in a bounded queue while `chart_advance` repairs the current
generation. A cap after adoption leaves the new Source and its checked
feasible bound recoverable. The historical optimum remains explicitly tied
to its original generation. Indeterminate machine transport ends authority
calls and preserves the last recorded Source and TREE receipts.

Admission and lane dispatch have separate gates. Competitive, distinct
draws can get a worker only when a CPU slot and a full quantum fit. The
controller can retire an explorer after repeated checked overlap with a
peer. Numeric optima can be recorded on intermediate generations. The
retained chart spends its one witness materialization at the terminal
checkpoint.

The fixed-policy Python controller uses ordinary merger publication. Some
imported Sources carry a nonempty reference identifier that this path drops.
Chart extension refuses that reference change and keeps the previous Source
and its exact certificate. The single-tree native optimizer carries the
founder's reference identifier through additive admission.

## Run evidence

- `RESULT.json` holds the final Source, exact-chart state, best checked TREE,
  best retained literal, and terminal witness when one is published. A
  successful command exit means it obtained a checked TREE. Use the terminal
  `checked` status and chart receipt for the exact Source certificate.
- `LEDGER.jsonl` records lane issue and join, offer and repair outcomes, seed
  generations, and peers active at the time of admission.
- `owner/` preserves checked Source generations and retained chart receipts.
  `transport/` holds native commands and their framed completions. Private
  worker plans, output, and timing appear under `workers/`.

Source snapshots are serialized for reproducible custody. Private workers
load their checked TREE files. Admission stages a fresh bounded merger
against the current Source. Chart frontiers stay resident across generations.
[Machine protocol](../../MACHINE-SESSION.md) · [Chart extension semantics](../../SPR-CHART-DIRECTION.md#implemented-retained-repair-across-additive-source-publication)

## Live grammar targets

Use the target controller to assign lanes to named cuts in the shared Source.
The target key follows the named leaf cover and the parent partition that
defines its attachment. It survives renumbering and edits to the carrier's
own partition. Disjoint targets can use the same checked TREE for their first
quantum. An explicitly labeled whole-root target supplies a fallback when
no proper target can take a slot.

```sh
python3 -m tools.larch3_shared.grammar_controller \
  --binary /path/to/larch3 --source /path/to/source.pb --out /path/to/new-run \
  --cpus 4,6,8,10 --max-lanes 2 --seconds 180 --terminal-reserve 45
```

Use `--lane-mode tree` for the TREE-based controller above. The target mode
adds size, inventory, quote and per-target quantum allowances. A proper
target must resolve to a unique carrier in the checked TREE. The native
`--spr-region-root` option holds the exterior topology and the named cover
fixed while productive SPR updates that realization. The verified result
still reports the whole TREE TOTAL and actual UA.

Each published Source refreshes a bounded structural inventory and gives
still-present active targets precedence within the cap. A lane with an
unchanged inside and attachment signature keeps its checked TREE and
progress. A changed lane waits for a current chart quote. If a verified
current-Source draw preserves the attachment and has a better whole TOTAL,
the lane can use that TREE for its next quantum. Access to a worker also
depends on named-cover overlap with active targets. In-flight results carry
the Source and target record from issue through join. They may be offered
against the latest additive Source after their original target is checked.

`chart_port_quote` prices the currently represented parses through one
physical `(parent, clade)` group. Its exactness requires complete inside and
coherent exterior rows at the current Source handle. The receipt records
work, availability and stop reason. Score-only quote evaluation skips
supporting-edge reconstruction. A typed target may have several physical
ports, and the controller prices only the reported group. When the quote
covers the only physical port and rules out a strictly better checked seed,
the scheduler skips a paid draw.
Structural fingerprints guide invalidation. They provide no score bound on
future enrichment.

The same resident chart repairs accepted additions. Each SPR quantum still
builds its own index for its selected TREE, and the host re-reads each pinned
Source snapshot for target selection. Parking after bounded nonimproving
quanta, missing compatible draws, or an incomplete quote records a scheduling
decision. A later generation can reopen a target. `TARGETS.json` adds the
observed target state, price generation and lane progress to the run evidence.
