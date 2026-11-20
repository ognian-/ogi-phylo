# Native chart-guided context restart search

`larch3-context-search` is a thin native caller for
`compute_dag_witness_tension`, `plan_context_targets` and
`search_native_context`. It follows the
[automatic enrichment plan](../AUTOMATIC-ENRICHMENT-PLAN.md), building on the
[d1 context-search plan](../D1-CONTEXT-SEARCH-PLAN.md).
The [bounded native round](NATIVE-ENRICHMENT.md) now joins these APIs with normal
union/chart and fresh steering in scripts and machine sessions. This executable
remains the diagnostic/control caller for explicit targets and per-start files;
witness checks and map helpers are shared native implementation. It does not
add an independent search algorithm or alter the ordinary optimizer.

## Invocation

```sh
larch3-context-search family.pb output/price --price-only
larch3-context-search family.pb output/seed --basis seed --tension-only
larch3-context-search family.pb output/search --seed 3907
larch3-context-search family.pb output/best-only --retain 1 --seed 3907
larch3-context-search family.pb output/tau-control --top 8 --seed 3907
larch3-context-search family.pb output/single --rank 0 --seed 3907
larch3-context-search family.pb output/explicit --target 42 --engine full
```

The output directory must already exist. Every output is created exclusively;
use a fresh prefix for another run. A later failure can leave partial files
alongside earlier checked endpoints; only the corresponding endpoint/outcome
verification report grants a file authority. `--help` lists the complete argument
set. No input or
existing output is overwritten.

The executable loads and finalizes the native grammar and prepares its original
site-pattern descriptors. It reports observed source child groups, alternative
counts, prepared pattern bytes and owned bytes before any coherent chart solve.
Seed-mask and four-state relaxation plane payload estimates have explicit
availability flags; they exclude allocation headers, indexes, backpointers and
growth overlap. No frontier-width or whole-owner peak prediction is invented.
`--price-only` stops at this preparation boundary, creates no prefix files and
does not build a seed, relaxed DP or full frontier. An actual preparation
refusal remains a failed, measured attempt.

`--basis exact` is the default: complete the exact native chart before selecting
its witness. `--basis seed` closes only the coherent seed phase, then stops
before independent-pattern relaxation or full frontier enumeration. A seed is
an in-span whole-witness upper bound, with no exact family-optimum claim. Both
paths materialize a source-embedded witness and check its embedding with the
ordinary sampler. Fresh whole-tree Fitch assignment/verification then
establishes the baseline TOTAL and actual UA. A checked ordered tree bijection
composes the witness-runtime to grammar-SOURCE map after assignment; payload
IDs do not establish this map.

The chart remains alive while tension copies its original pattern descriptors.
Tension computes its own independent-pattern relaxed DP; it needs the exact
verified witness and current descriptors, without needing the complete coherent
chart. Complete four-state witness clamping must telescope from that relaxed
bound to the checked whole witness score before any target is ranked. When a
complete chart relaxation is available, its value is also checked. The chart
owner then retires. Missing descriptors, an unverified witness, incomplete
clamping or a nonclosing sum cannot authorize a target search.

## Target selection and search

Default selection ranks up to eight positive-tau proper carriers, then descends
to affordable natural clades in a generic 32..96-leaf band. Four coverage slots
prefer maximal affordable descendants; the remaining slots consider all
eligible descendants. A descendant with zero own tau remains eligible through
inherited carrier pressure. Each stage ranks inherited pressure, descending
leaf count, then stable preorder/runtime. Exact target identities are deduplicated;
nested and overlapping targets remain eligible. UA, the real root and leaves
are excluded. No dataset identifier, known leaf set or target score enters this
policy. `--auto-min-leaves`, `--auto-max-leaves`, `--auto-targets`,
`--auto-hot-carriers` and `--auto-coverage-targets` expose its limits. The planner
has an independent `--plan-work` allowance, default 100 million units.

Carrier origin, inherited pressure, distance, stage and estimated nodes-times-
leaves work appear in the selection table. That estimate is a scheduling
heuristic, never a scientific pruning bound. Reports distinguish omitted
carriers, unselected candidates, unselected maximal descendants and overlapping
pairs; they do not claim disjoint leaf coverage or exhaustive search.

`--top N` selects the old positive-tau-only control, at most N eligible targets
with N in 1..64; `--rank N` selects one zero-based rank in the same tau order.
These controls use `--min-leaves`/`--max-leaves`, default 4..512, and rank tau
descending before stable preorder/runtime. `--target N` selects an explicit
proper witness runtime node in that control band, including a zero-tau node.
These three selectors are mutually exclusive. A runtime ID identifies this
exact saved baseline generation; the target's leaf-name table is its stable
taxon-set description. `--tension-only` prepares, verifies, clamps and plans,
then stops without context descent; with `--basis seed` it never solves the
coherent chart.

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

## Bounded outcomes

By default, each target may retain three outcomes including its mandatory best
primary result. Accepted arrivals and restart terminal states can supply the
additional local topologies. Exact rooted keys preserve leaf identity and
unary/n-ary shape; a rooted-clade multiset distance supplies a structural
diversity heuristic. Different seeds or equal totals alone do not establish
diversity. No per-pattern mosaic is admitted. Strict own-current descent and
candidate eligibility remain unchanged by retention.

`--retain 1` is the best-only control; `--retain N` permits up to sixteen total
outcomes. Additional outcomes must lie within `--retain-regret` whole-score units
of the final primary best (default 8). Local retention has separate finite caps,
default 32 MiB and ten million work units, exposed as `--retain-bytes` and
`--retain-work`. The best primary remains represented separately if optional
retention refuses allocation, exhausts work or rejects an alternative.

Only bounded retained local snapshots become whole trees, after descent. The
core reuses its ordinary whole publisher and independently verifies each graph;
the caller receives a synchronous read-only lease, performs its own whole-tree
reassignment/verification and saves before that lease expires. Extra whole
publication has an aggregate allowance equal to `--max-work`, separate from
the primary publication allowance. Retention, extra publication and sink errors
are distinct from primary search/publication authority. An extra sink I/O or
verification failure produces a failed caller run after saving the independently
checked primary; an optional retention/publication refusal is reported while
the primary remains valid.

## Outputs and bounds

The caller emits:

- `PREFIX.baseline.pb`: the freshly assigned and checked whole witness.
- `PREFIX.source-map.tsv`: explicit raw/fresh witness-to-SOURCE correspondence.
- `PREFIX.tension.tsv`: all witness rows, including tau, leaf counts, proper
  eligibility and completeness flags.
- `PREFIX.selected.tsv`: selected ordinal, control rank/current identifiers,
  automatic carrier/pressure/coverage metadata and structural work estimate.
- `PREFIX.target-NNN.leaves.tsv`: exact target leaf runtime IDs and primary names
  encoded as hexadecimal bytes, avoiding delimiter/control-character ambiguity.
- `PREFIX.target-NNN.events.tsv`: scalar start/accepted/finished events with each
  start's own current score and the separately retained best score.
- `PREFIX.target-NNN.starts.tsv`: actual seeds, initial/final scores, trials,
  accepted moves, stop reason, completeness and sampled-no-gain flags.
- `PREFIX.target-NNN.endpoint.pb`: the primary best whole endpoint per successful
  target, including unchanged identity when no better result was found.
- `PREFIX.target-NNN.outcome-MMM.pb`: bounded additional verified whole trees.
- `PREFIX.target-NNN.outcomes.tsv`: primary/exploratory flags, exact TOTAL/UA,
  provenance, structural separation, restart stop/completeness, publication work,
  caller verification costs and bytes. Primary row 0 uses sentinel provenance
  because it can originate at any point in the search; per-start completeness
  remains in the start table. No whole tree is emitted per proposal or arrival.

Each published endpoint is freshly reassigned and verified again by the caller;
its whole TOTAL/actual-UA, literal record counts, original named leaf genomes,
reference identity and topology-preserving assignment must agree with the core
report. The core retains the fixed exterior and independently verifies its final
whole output. Per-target output files can be union-merged by the normal merger;
run a new chart on that explicit enriched family. This caller does not claim to
have performed that union or to have obtained a recombination bonus.

The batch reports direct primary context gain, separate exploratory counts and
best scores, and actual published bytes. Additional chart gain is explicitly
unavailable until the normal merger/chart path solves the new family. Record
that cost and any extra gain separately from context gains and retention bytes.
Every target still uses the same original witness/exterior, so overlapping
improvements do not acquire an additive-gain claim.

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
plus the dedicated retention cap against `--aggregate-bytes` (default 16 GiB).
These are conservative owned-memory limits, not RSS predictions. Input file
mapping is separately reported and
limited to 8 GiB. This initial caller caps native inputs at 100,000 nodes and
400,000 edges, chart patterns/combinations/states at 1,000,000 each, and mapping
proof work at 10,000,000. The whole Fitch reassignment policy independently caps
one-pass node/site work at 1,000,000,000, with complete observation checks.
Native libraries retain their own explicit policies and can serve other callers.

Scalar stage reports and provider peaks/copies appear on stdout. Start/finish
progress appears on stderr. Core `search_ns` excludes retention time, which is
reported separately; primary and extra publication times are also distinct.
Extra sink time covers caller verification and saving. The core `total_ns`
includes those joined sink callbacks, while the final run wall time includes
preparation and all caller work. Merge/chart costs remain external.
Trace/output failure is reported after the joined
core call; files created earlier remain for inspection. Success requires all
owned roles to retire. Exit 0 is successful declared execution, exit 2 is invalid
CLI usage, and exit 1 is a scientific/resource/I/O failure. No partial score is
published as a checked witness, and a timed or capped best endpoint carries its
actual core stop reason.
