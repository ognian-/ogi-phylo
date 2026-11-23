# Bounded grammar endpoint experiment

Build target `larch3-grammar-endpoint-experiment`. This opt-in consumer studies
how a bounded grammar edit inventory can reconstruct a known target topology:

```sh
larch3-grammar-endpoint-experiment START.pb TARGET.pb REPORT.jsonl \
  --source G0.pb --mode replay --output-prefix OUTPUT
```

Report and output paths must be fresh. Omitting `--source` derives G0 from START.
START and TARGET are ordinary rooted TREEs with the same exact reference and
concrete named observations. G0 is the initial grammar; START must be a coherent
member. Membership ignores internal assignments but checks actual rooted child
partitions and complete Source-edge choices. Unary levels and hard polytomies
keep their literal meaning.

The target supplies retrospective structural guidance. It is not hidden-target
discovery evidence, an arbitrary endpoint compiler or an exhaustive search.
The durable motivation and intended controls are in
[endpoint reconstruction and controlled grammar-edit studies](../GRAMMAR-NATIVE-SEARCH-DIRECTION.md#endpoint-reconstruction-and-controlled-grammar-edit-studies).
The detailed public contract is
[PUBLIC-ENDPOINT.md](../../ogi-phylo-results/grammar-endpoint-pool.nt_xq9l_/PUBLIC-ENDPOINT.md);
the qualified alias/comparison scope is preserved in the
[c2494f88 contract snapshot](../../ogi-phylo-results/grammar-endpoint-pool.nt_xq9l_/endpoint-original-v5/PUBLIC-ENDPOINT.md).

## Values and modes

Checked START/TARGET scores are whole-TREE witness values, including reference-UA
changes. The exact grammar value V(G0) can be lower than START's witness value.
TARGET's score is not the optimum of the lowered grammar or the ordinary union
control. `--expected-start` and `--expected-target` verify input scores; supplied
expectations do not establish score authority or drive candidate selection.

Default `--mode replay` evaluates supported edits using all original weighted
patterns, complete trial/actual regional functions, fresh coherent H and retained
whole-root repair. Regional baselines exclude UA. Exact Q predicts
`min(old V, Q)` only under the checked one-port footprint; unrelated regional
minima cannot replace a coherent whole-root calculation.

`--mode structure` replays supported singleton-name structure and reports the
structural diff/membership evidence. It supplies no grammar optimum, H or gain
authority. Checked endpoint witness scores can still be reported when supported.

## Recipes, subsets and orders

Only actual proper common-clade interfaces qualify. The bounded mixed candidate
prefix uses THREE, FOUR, JOIN and FRAGMENT; target subtree/production matches
rank complete structural candidates, with raw ordinal breaking ties. Canonical
local union is disabled. Whole-root interfaces, nonbinary connectors, missing
donors, canonical insufficiency, represented candidates and untested inventory
remain explicit coverage outcomes. A refused or truncated prefix does not prove
that no endpoint reconstruction exists.

Recipes freeze actual required family members and production meaning, including
creator-connector prerequisites. Runtime coordinates and clade hashes are not
portable replay authority. A closed subset starts at G0 and includes every
prerequisite; an unavailable dependent singleton has no zero-gain interpretation.
Changed Current-sensitive family expansion is an ordered transition, not the
same fixed symmetric edit set.

For a common exact baseline and feasible fixed edits, gain is
`g(A) = V(baseline) - V(A)`. Pair interaction is
`I(i,j) = V(i) + V(j) - V(i,j) - V(baseline)`.
Availability additionally requires independent admissibility, joint compatibility
and a checked joint grammar with the same family/production meaning. Caps or
incomplete repairs yield only explicitly available bounds. Signed magnitudes in
`interaction` avoid unsigned subtraction. Do not assign symmetric interactions
to infeasible, nonclosed, unobserved or Current-sensitive combinations.

Subset attribution covers at most the first six recipes, in ascending mask
order. Later inventory remains untested for exhaustive attribution. The two
order controls choose the smallest-ready and largest-ready dependency-valid
orders; they do not enumerate every topological order.

## Outputs and completion

With `--output-prefix`, optional outputs have separate meanings:

| Output | Meaning |
| --- | --- |
| `.family.pb` | Main-branch lowered additive grammar, preserving old productions and literal payload. |
| `.context.pb` | Owned member selected from a completed retained root chart, freshly assigned and fully verified. |
| `.reference.pb` | Separate ordinary whole-target union control; old literal payload preservation is not promised. |

The reference grammar is not assumed equal to the Source-anchored lowering.
Read each grammar's own completion/exactness and membership results. An assigned
context need not retain Source internal genomes: literal Source embedding is
checked before assignment, and assigned topology membership is checked separately.

Complete function copies precede H/bank retirement. Partial H can supply an
attained score upper bound, but no owned witness or updated U_best. Selected
support comes only from a completed retained root chart and then receives fresh
full assignment/verification. An incomplete main repair stops that branch with
explicit bounds/status and publishes neither its candidate nor a new main
context. Its candidate outlives chart destruction; original G0/START files remain
unchanged. On a cap, summary values refer to the last committed Current when
available, not an uncommitted candidate. A completed reference control retains
its separate authority.

Main replay and saved family/context use branch0. Subsets use `1+mask`; order
controls use `1000+ordinal`. These report coordinates identify the run's frames,
not a general recipe-file import format.

## Alias support

Exact existing terminal alias/sample groups retain every name and its genome,
independent of sample-list order. Splitting or merging groups across endpoints
is an explicit unsupported comparison; changed reference, named universe or leaf
genomes are semantic mismatches.

Grouped aliases support exact all-name observations, topology diff and coherent
membership comparison only. Native patch preparation is singleton-only, so
lowering/recipes/replay are unavailable in both modes. The historical stop name
is `numeric_sdk_unsupported` even in structure mode. A complete structure summary
then covers comparison only; `target_member=true` means TARGET was already a
member of G0. It does not promise target reconstruction or a new context. No
alias normalization bridge or silent expansion is provided.

## Finite controls and report interpretation

| Option | Default | Scope |
| --- | ---: | --- |
| `--mode structure\|replay` | replay | Supported structural or numerical replay. |
| `--work N` | 20,000,000,000 | One cumulative allowance across all phases and branches. |
| `--seconds N` | 120 | One soft deadline from entry, including preparation. |
| `--discovery-work N` | 100,000,000 | Nested cumulative topology/diff/selection ceiling. |
| `--call-work N` | 200,000,000 | Structural/query/extension call ceiling. |
| `--outside-work N` | 200,000,000 | Per-owner ceiling inside remaining global WORK. |
| `--max-cuts N` | 4 | 1..4 proper common-clade interfaces. |
| `--min-leaves N`, `--max-leaves N` | 4, 128 | 2..128, with minimum no greater than maximum. |
| `--max-macros N` | 6 | 1..16 selected changed macros. |
| `--max-candidates N` | 256 | 1..256 combined raw candidates per cut/epoch. |
| `--subset-bits N` | 6 | 1..6; first min(N,recipes) macros. |
| `--max-subsets N` | 64 | 1..64 ascending masks; nonclosed masks skip explicitly. |
| `--orders N` | 2 | 1..2 dependency-valid order controls. |
| `--reference on\|off` | on | Separate whole-target union control. |
| `--expected-start N`, `--expected-target N` | absent | Optional nonnegative checked input-score assertions. |

Resource values are positive finite uint64, excluding UINT64_MAX. Chart solves
capture remaining global WORK; branches do not refill it. Source limits are 1M
nodes/4M edges; chart/profile limits are 1M states/products/patterns, with 4M
profile choices. Outside limits are 4096 rows, 1M products and 1M context edges.
Reported provider reservations stay below16GiB. All failed prefixes remain paid.

Input admission charges observed record prefixes immediately, including partial
loads. Qualified parser and merger kernels do not expose complete internal WORK
counters; bytes, copies, wall time and provider costs remain separate evidence.
Validation/finalization and persistent-set radix visits are bounded and reported,
not disguised as Fitch-cell WORK. Final owner snapshots overlap phase metrics;
do not add them again as work or elapsed time.

Invalid CLI exits2 before opening the report. IO/semantic failures and leaks fail.
A valid unsupported, capped or no-lowering result can exit0: inspect
`endpoint_summary.stop`, `complete`, `capped`, `value_exact`, bounds and completed
membership records. UINT64_MAX denotes unavailable values; flags govern their
authority. `search_exhausted` remains false. `retirement.all_owned_roles_retired`
is enforced, and budget rows report drained owned roles. The report's finite
coverage supplies no global optimality, arbitrary expressiveness or biological
improvement certificate.
