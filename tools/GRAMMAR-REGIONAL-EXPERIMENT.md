# Target-hidden regional grammar experiment

Implemented and qualified on the affected Release, ASan-leak and UBSan controls.
The [d1 experiment record](../../ogi-phylo-results/grammar-regional-producer.ed_bsgjt/RESULTS.md)
contains the fixed pre/post controls and independent whole-output checks.

`larch3-grammar-regional-experiment` proposes regional solver topologies from an
existing Source grammar and one working witness TREE. It shares checked literal
construction with endpoint replay, retains one root chart across the bounded
portfolio, and publishes an owned final family/context pair only after whole
verification.

```sh
larch3-grammar-regional-experiment SOURCE.pb WITNESS.pb REPORT.jsonl \
  --output-prefix RUN \
  --work 20000000000 --seconds 120 --call-work 200000000 \
  --search-work 2000000000 --trials 1000000 --accepts 100000 \
  --engine auto --starts 4 --rounds 12 --sampled-targets 40 \
  --seed 1 --min-leaves 40 --max-leaves 150 --regions 8 --outcomes 3 \
  --macros 4 --production-nodes 32 --production-edges 256
```

SOURCE is an ordinary reference-UA DAG. WITNESS is an ordinary TREE with the
same exact reference and original singleton named observations. There is no
Target argument, future topology, endpoint/basis input, known-name selector or
Source-port override. REPORT is JSONL. Output paths must be fresh; the optional
prefix names `RUN.family.pb` and `RUN.context.pb`. Without a prefix, there is no
publication claim or output pair.

## Multifurcation producer

Use `--producer multifurcation` to exchange whole child families across
adjacent internal nodes. Both nodes must have at least two children and at
least one must have three or more. The producer swaps one child of the inner
connector with a sibling of that connector. Both child counts and the named
leaf set are preserved. Existing hard-polytomy alternatives and every other
old production remain available in any adopted Source.

This mode starts from the supplied witness alone and uses stable exact
steepest descent over its declared exchange neighborhood. It accepts
`--starts 0|1` and `--engine auto|full`. The ordinary restart and SPR behavior
remains the default (`--producer solver`). A no-gain completed exchange sweep
certifies only that neighborhood on that incumbent. The existing WORK, trial,
acceptance, time and round allowances still bound execution. A score attained
before a cap can survive as an exact local candidate, with its completion
flags reflecting the cap.

Automatic regions in this mode must contain an eligible connector. A checked
explicit proper region without one is reported as `no_multifurcation_exchange`.
The `regional_policy` producer is `multifurcation_exchange`. Its search and
start rows include `exchange_accepted` separately from the existing NNI and
SPR counts. The same fixed-witness Q, literal admission, exact retained
repair and output checks apply.

## Numerical scope

Keep three different quantities separate:

| Quantity | Meaning |
| --- | --- |
| W | Fresh whole assignment/verification value of the supplied working witness topology. |
| V | Complete exact root-chart value for the current finite Source grammar, when available. |
| Q fixed W | Exact attained local-topology value under the frozen working-witness exterior. |

The working witness topology remains fixed after fresh assignment. It is not
silently replaced by a chart-selected TREE. W does not substitute for V. An
incomplete or inexact baseline root chart stops before an exact-V strict
admission threshold is used.

Q is not an exact complete-closure-family prediction. Current can already have
V smaller than W or Q. A Q>=V proposal may be deferred; it is not a numerical
veto over other Source exteriors or a no-improvement certificate.

This first delivery adopts strict candidates only. Q<V marks a promising
witness candidate. Q becomes an attained candidate-grammar upper bound only
after proof of the actual compatible Source port and successful inclusion of
the literal topology in the constructed candidate. Complete exact retained
root-chart repair then must satisfy:

```
Vnew <= min(Vold, Q fixed W)
```

Equality is not required: retained Current alternatives may admit additional
recombinations. Adoption commits a complete valid candidate and completed exact
repair together. A partial build or pending repair is not published.

## Region selection and Source ports

Automatic selection scans proper inner working-witness regions within the leaf
band, orders them by ascending leaf count then stable working-witness preorder,
and selects at most `--regions`. The report preserves eligible, selected and
omitted counts and truncation. Nested regions remain eligible.

Repeated `--carrier ID` options request at most eight distinct native wire IDs
from the loaded input WITNESS. They are labelled controls, resolved through the
checked correspondence after fresh assignment. They cannot force a foreign
Source carrier or override the Source port. Duplicate raw IDs are malformed CLI;
unresolved IDs are semantic errors. Nonproper or out-of-band mapped scopes are
explicit unsupported outcomes.

Every selected scope binds through one coherent whole Source parse's actual
node and incoming-edge maps. The selected Current parent/group/anchor/edge tuple
must be checked at the real Source port. Global witness membership or matching
leaf clades alone is insufficient. Tuples are captured while original map
identities remain live and revalidated against each immutable Current epoch.

Input Source wire IDs, runtime node IDs and saved FAMILY wire IDs are different
identifier domains. The report exposes the actual correspondence. Additive
Current appends preserve runtime node indices; the owned FAMILY saver uses dense
runtime node IDs. Strict serialized same-ID payload preservation is claimed only
when the input Source is proved dense (`source_dense_node_ids=true`). Generic
sparse inputs retain runtime-prefix preservation under their explicit mapping.

## Options and cumulative limits

| Option | Default | Bounds / scope |
| --- | ---: | --- |
| `--output-prefix P` | absent | Fresh owned final family/context pair. |
| `--work N` | 20,000,000,000 | One cumulative work allowance. |
| `--seconds N` | 120 | One soft deadline from entry, in seconds. |
| `--call-work N` | 200,000,000 | Narrows structural/map/materialization calls inside remaining work. |
| `--search-work N` | 2,000,000,000 | Total joined per-region search/capture/caller-copy envelope. |
| `--trials N` | 1,000,000 | Cumulative across all regions and starts. |
| `--accepts N` | 100,000 | Cumulative across all regions and starts. |
| `--engine MODE` | auto | auto, full or inc; existing native engine semantics. |
| `--starts N` | 0 | 0..8; zero uses native defaults; restart0 is identity. |
| `--rounds N` | 0 | 0..1,000,000; zero uses native defaults. |
| `--sampled-targets N` | 40 | 1..2048. |
| `--carrier ID` | absent | At most eight distinct nonnegative signed64 input-WITNESS wire IDs. |
| `--seed N` | 1 | Full uint64, including zero and MAX. |
| `--min-leaves N` | 40 | 2..2048, no greater than max. |
| `--max-leaves N` | 150 | 2..2048, no less than min. |
| `--regions N` | 8 | 1..8. |
| `--outcomes N` | 3 | 1..16 copied complete local endpoints per region. |
| `--macros N` | 4 | 1..16 successful changed Source adoptions total. |
| `--production-nodes N` | 32 | 1..128; includes reused frontier visits. |
| `--production-edges N` | 256 | 1..1024; required children plus attachment. |

Other positive numeric controls exclude zero and uint64 MAX. No control refills
work, trial, acceptance or time allowances. Root initialization/solve uses
remaining global work. Input graphs are bounded by one million nodes and four
million edges. The fixed 26-role reservation is 9,088 MiB (9,529,458,688 bytes),
strictly below 16 GiB; no CLI override enlarges providers or publication limits.
Reservation is not RSS or a measured live/peak total.

Before each joined region search, B=min(search-work, remaining global work).
The consumer captures deterministic subceilings:

```
T = min(10,000,000, floor(B/16))      native optional retention
U = min(100,000,000, floor(B/8))      native full response capture
C = min(100,000,000, floor(B/8))      caller copies and pairing checks
S = B - T - U - C                   native preparation and descent
```

All four must be positive. Mandatory complete-topology copy space is reserved
within C before the call; optional response copies cannot consume it. Actual
S/T/U/C work is separately checked and charged once to the same global ledger.
Native local capture work is already included in T. Unspent ceilings remain
unspent original allowance. Shared preparation, local materialization, literal
stages, repair/support capture and publication consume the same remaining work.

The existing outcome regret8 and response-diversity retention policy is bounded.
Response copying may be unavailable/censored while a complete copied primary
Q/topology remains usable. No B/H value or novelty is invented for unavailable
responses. Owned responses retain exact endpoint, scope, original basis and
provenance pairing; borrowed callback pointers never survive the synchronous
lease. Bounded diagnostic response dumps contain at most 64 original classes;
a partial dump does not erase a separately complete owned response.

## Reading reports and outputs

Rows use one unique string `kind` discriminator. `regional_search_start` uses the
separate unsigned integer key `start_kind` for its start enumeration. Required
authority flags are JSON booleans. Missing, null or numeric flags do not establish
verification, exactness or publication. Unavailable uint64 quantities use MAX
only with their accompanying false availability flag.

Selection and phase rows are emitted only when their stages are reached or
completed. A handled early cap may leave no selection row and an unavailable
baseline. Here a completed report means workflow completion, not merely a
closed JSONL file. False proof flags mean the fact is unestablished; they are
not proof of its negation. Zero performed counters do not mean that the eligible
region inventory is empty.

Optional `regional_input_admission` rows report measured input-record admission
only. Their `record_work` is already included in the work ledger and must not be
added again. Diagnostic completion does not establish parser-kernel work, witness
readiness, exact score, membership or publication.

The main rows cover policy, baseline, selection, selected regions, per-region
search/starts/quotas, copied outcomes and responses, literal construction,
retained repair, phases, publication and final summary. Disjoint top-level
phases identify their own time/work/copies; nested diagnostics name their parent
and must not be added again. Fixed `budget` rows report actual per-role limits,
current/peak bytes and copies. Native response owner/scratch expose one combined
copy observation, reported once on the owner row; scratch copy0 is an included
subtotal, not an independently measured absence of scratch copying.

Interpret completion at its declared scope:

- `search_complete` preserves native descent completion, which may include
  sampled no-gain. `complete_neighborhood` is a separate all-requested-start
  predicate. Unstarted nonduplicate starts cannot prove either neighborhood or
  sampled no-gain completion.
- Summary `regions_attempted` counts attempted native calls. Completed counts
  attempted calls with `search_complete=true`; censored counts attempted calls
  with `search_complete=false`. Pre-call refusal contributes to neither count.
  Optional retention/response/caller-copy caps can coexist with native descent
  completion.
- `schedule_complete` means every selected region was attempted. Summary
  `complete` means bounded workflow completion. Neither is a topology-space,
  unselected-region or grammar-edit-space no-improvement certificate.
- `capped` preserves actual resource/round cutoffs independently of a valid
  complete local endpoint or a final exact Current/publication. A fully
  processed bounded portfolio may report complete=true and capped=true.
- `complete_closure_trial=false` and `search_exhausted=false` remain explicit.
  No local endpoint, adopted macro or bounded schedule establishes global
  exhaustion.

Publication is deferred to the end. The actual selected whole Source parse is
freshly assigned and checked against all original columns, exact observations,
reference, actual UA and final Source membership. Every old production and
literal payload must be preserved. Both saved files and all whole-verification
flags are required for `published=true`. A later bounded failure may publish
the last committed Source/support prefix with its historical exact value;
uncommitted candidates and pending charts confer no output authority.

Exit2 is malformed CLI before report creation. Exit1 covers IO, semantic,
contradiction and ownership failures. Exit0 may describe a handled unsupported
or resource stop with explicit incomplete/no-output or last-valid-prefix output.
Read the report flags and stop scope. Final `retirement.execute_succeeded` is
the actual consumer execute result; it does not mean all searches succeeded.
`all_owned_roles_retired` independently reports actual cleanup of the 26 owned
roles and forces failure if false.

This bounded producer does not yet provide complete variable-arity closure
trial pricing, all-carrier outside minimization, general canonical completion,
deletion, unrestricted or neutral family batching, an observed-state veto or a
learned policy. Independent assigned-TREE output checks can establish attained
whole score, preservation and coherent membership; they do not prove a whole
Source optimum or attribute gains solely to generated edits.

## First real portfolio

The automatic d1 controls each selected eight of fourteen eligible regions and
spent a cumulative one million trials. Independent checks confirmed published
scores of 11,875 and 11,870 respectively, with actual UA zero and preserved old
Source payload/span, observations and coherent output membership. Neither run
adopted a closure or improved its input score.

In the 11,875 control, five copied candidates across four regions had Native
fixed-witness Q=11,870. All five were refused as `insufficient_current_family`:
an existing canonical family did not contain the required child partitions.
Those local prices are distinct from newly published whole-tree results. The
next useful extension is safe completion of such families, with explicit shared
dependencies, literal inclusion and complete root repair. The post control found
no strict candidate under its declared caps; it is not an exhaustion claim.
