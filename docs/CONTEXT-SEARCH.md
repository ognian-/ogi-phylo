# Native chart-guided context restart search

`larch3-context-search` is a thin native caller for
`compute_dag_witness_tension` and `search_native_context`. It implements the
first directly usable path in the
[d1 context-search plan](../D1-CONTEXT-SEARCH-PLAN.md). The same compiled APIs
can serve a later interpreter/machine-session adapter; this executable does
not add an independent search implementation or alter the ordinary optimizer.

## Invocation

```sh
larch3-context-search family.pb output/run --tension-only
larch3-context-search family.pb output/search --top 8 --seed 3907
larch3-context-search family.pb output/single --rank 0 --seed 3907
larch3-context-search family.pb output/explicit --target 42 --engine full
```

The output directory must already exist. Every output is created exclusively;
use a fresh prefix for another run. A later failure can leave partial files,
which are not successful endpoints unless the corresponding verification and
run reports say so. `--help` lists the complete argument set. No input or
existing output is overwritten.

The executable loads and finalizes the native grammar, completes its exact
native chart, materializes a source-embedded witness, and checks that embedding
with the ordinary sampler. Fresh whole-tree Fitch assignment/verification then
establishes the baseline TOTAL and actual UA. A checked ordered tree bijection
composes the witness-runtime to grammar-SOURCE map after assignment; payload
IDs do not establish this map.

The chart remains alive while tension copies its pattern descriptors. Complete
four-state witness clamping must telescope from the original relaxed bound to
the checked whole witness score before any target is ranked. The chart owner
then retires. A partial chart, incomplete relaxation, failed clamping or a
nonclosing sum cannot authorize a target search.

## Target selection and search

Default selection ranks positive-tau proper inner clades by descending tau,
then stable witness preorder and runtime ID. It keeps nested and overlapping
targets. UA, the real root and leaves are excluded. The default leaf band is
4..512. `--min-leaves` and `--max-leaves` change that band. `--top N` selects
at most the first N eligible targets, with N in 1..64; `--rank N` selects one
zero-based eligible rank. `--target N` selects an explicit proper witness runtime
node in the leaf band, including a zero-tau node. These selectors are mutually
exclusive. A runtime ID only identifies this exact saved baseline generation;
the target's leaf-name table is its stable taxon-set description.

Every target starts from the same immutable verified baseline. A better result
from an earlier target does not silently change later contexts or their outside
messages. Targets receive separately declared work/trial/time allowances; these
are separate jobs, not continuations under refilled budgets.

Automatic engine selection uses the following policy. Counts include identity
start 0; the remaining starts are independently generated binary trees on the
target's exact leaves and can initially score worse than the global incumbent.
Strict descent compares each start with its own current score. The best result
is retained separately, and no neutral move is accepted by these policies.

| Engine | Automatic band | Starts | Per-start descent cap |
|---|---|---:|---|
| Full | At most 50 leaves | 8 | 20 complete steepest rSPR sweeps |
| Incremental | More than 50 leaves | 5 | 12 NNI-then-sampled-SPR phases |

Full rSPR includes the virtual edge above the post-detach local root. Grafting
there creates a new local root attached at the same exterior location.
Incremental search excludes that destination, runs first-improving NNI to
quiescence and samples up to 40 legal SPR destinations per source. Root character
states remain free under the exact outside response. Neither engine relocates
the whole family. Full-engine complete no-gain, sampled no-gain, round caps and
resource/time stops remain distinct in the per-start reports.

`--engine auto|full|incremental` can override the automatic choice. The option
names `--small-starts`/`--full-sweeps` configure the full engine even when it is
explicitly selected for a larger target. `--large-starts`/`--inc-phases` configure
the incremental engine. Each engine admits one to eight starts.
`--sample-destinations` changes incremental sampling. These overrides constitute
a new declared experiment; they do not acquire the default policy's coverage
claims. Exact ties use the core's deterministic local ordering. No visited-set
exclusion removes an already scored topology from its legal neighborhood.

The identity retains literal n-ary topology. Independent binary starts are new
topologies in an explicitly enlarged search family; they are not grammar samples
and do not imply that the original grammar already contains their endpoint.

## Outputs and bounds

The caller emits:

- `PREFIX.baseline.pb`: the freshly assigned and checked whole witness.
- `PREFIX.source-map.tsv`: explicit raw/fresh witness-to-SOURCE correspondence.
- `PREFIX.tension.tsv`: all witness rows, including tau, leaf counts, proper
  eligibility and completeness flags.
- `PREFIX.selected.tsv`: selected ordinal, eligible rank and current identifiers.
- `PREFIX.target-NNN.leaves.tsv`: exact target leaf runtime IDs and primary names
  encoded as hexadecimal bytes, avoiding delimiter/control-character ambiguity.
- `PREFIX.target-NNN.events.tsv`: scalar start/accepted/finished events with each
  start's own current score and the separately retained best score.
- `PREFIX.target-NNN.starts.tsv`: actual seeds, initial/final scores, trials,
  accepted moves, stop reason, completeness and sampled-no-gain flags.
- `PREFIX.target-NNN.endpoint.pb`: one final whole endpoint per successful target,
  including unchanged identity when no better result was found. No whole tree is
  emitted per trial or accepted local edit.

Each published endpoint is freshly reassigned and verified again by the caller;
its whole TOTAL/actual-UA, literal record counts, original named leaf genomes,
reference identity and topology-preserving assignment must agree with the core
report. The core retains the fixed exterior and independently verifies its final
whole output. Per-target output files can be union-merged by the normal merger;
run a new chart on that explicit enriched family. This caller does not claim to
have performed that union or to have obtained a recombination bonus.

Tension and exact chart bounds apply to the input grammar span. There is no
unrestricted lower-bound claim. `batch completed=1` means the declared caller
operations succeeded and their endpoints passed verification; inspect the core
and per-start completion/stop fields for neighborhood or budget outcomes. A
sampled null and a timed partial descent are not exhaustive optima.

## Resource and error behavior

Defaults are 600 billion work units for each chart/tension/target operation,
10 million local trials per target, 100,000 accepts, 100,000 NNI steps and a soft
120-second local scan cap per target. `--max-work`, `--max-trials` and
`--scan-seconds` override the exposed limits; zero scan seconds explicitly
disables the timer while finite work/trial limits remain. Local work spans all
starts of a target. Whole publication has a separately declared finite allowance
equal to `--max-work`; publication never refills local search spending.
The context report exposes actual `publication_work` separately from local
`work`, together with `stop_error.code` and `stop_error.offset`.

The caller reserves thirteen roles of `--memory-bytes` each (default 512 MiB)
against `--aggregate-bytes` (default 16 GiB). These are conservative owned-memory
limits, not RSS predictions. Input file mapping is separately reported and
limited to 8 GiB. This initial caller caps native inputs at 100,000 nodes and
400,000 edges, chart patterns/combinations/states at 1,000,000 each, and mapping
proof work at 10,000,000. The whole Fitch reassignment policy independently caps
one-pass node/site work at 1,000,000,000, with complete observation checks.
Native libraries retain their own explicit policies and can serve other callers.

Scalar stage reports and provider peaks/copies appear on stdout. Start/finish
progress appears on stderr. Trace/output failure is reported after the joined
core call; files created earlier remain for inspection. Success requires all
owned roles to retire. Exit 0 is successful declared execution, exit 2 is invalid
CLI usage, and exit 1 is a scientific/resource/I/O failure. No partial score is
published as a checked witness, and a timed or capped best endpoint carries its
actual core stop reason.
