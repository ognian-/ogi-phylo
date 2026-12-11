# Native topology certification and public export

## Delivery contract

Port the exact cutoff proofs preserved in `8b7a323` into `topology_certify`.
The private implementation must discover the proof from a loaded Source,
check its steps, and publish its result in one native request. A second
native entry point must verify the published receipt against the pinned
input with its own limits. The public checkout must build, run, and verify
the command with libogi, ckit and Larch3, with Python absent.

Retain `topology_certify(SOURCE[, WITNESS], WORK, BYTES[, MILLIS])` for
interactive and scripted use. The private command also retains its explicit
plan argument for calibration and replay. The ordinary call discovers its
own projections, score budgets, split cases and continuation schedule. It
starts from the Source in a fresh process. A plan or archived certificate
can test a proof stage in isolation. Keep those inputs outside the ordinary
qualification invocation.

The result is a certified unrestricted `TOTAL` interval on the original
named observations and fixed reference. Use unit changes and free internal
states. The Source DAG supplies observations and an attained upper witness.
The lower proof covers all named topologies. A literal witness must pass
the same leaf, reference and route checks as the Source, and its own score
must be recomputed. Exact original-column attainment from a complete
refinement is also an upper witness. Actual UA is present only when the
checked assignment supplies it. Preserve score-only attainment and the
command's read-only workspace behavior. A matching verified pair of
endpoints certifies the optimum.

## Starting points and ownership

The native command already checks observations and attainment, builds
disjoint and weighted proof banks, prices named cuts, checks small coherent
connector floors and runs the full-column refinement chart. Its qualified
d10 lower is 603. The private research continuation proves 604 and adds the
panel gains below. The port extends the native stages through their shared
typed inputs and reuses their scoring and proof arithmetic.
[Native workspace and schedule](src/larch3_topology_certify.cpp) · [Combined state](src/larch3_topology_certify_combined.hpp) · [Research frontier](tools/topology_score_only/RESEARCH-FRONTIER.md)

- Share the existing observation basis, intake and witness checkers across
  proof search, verification and the two frontends. Use a short-lived typed
  request owner for checked original-coordinate supports, named-cut scopes,
  projection bounds, retained connector tables and sealed proof records.
  Borrow the Source through its checked workspace handle for the duration
  of the request. Use indices or offsets for retained rows across buffer
  growth.
- Keep genomic projections, oriented clades, connector occurrences,
  refinement and proof semantics in Larch3. Use libogi storage, checked
  arithmetic, containers, sort, hashing, cancellation and I/O in shipped
  code. Reuse existing `buffer`, `memory_budget`, `topology_bound_meter`,
  and libogi exact number storage with limb and copy accounting. Extract a
  generic primitive to libogi only when a concrete reusable operation is
  missing. Keep the existing dependency direction through public ckit and
  libogi. [Observation and budget interface](include/larch3/topology_bound.hpp) · [Exact storage binding](src/exact_count_work_internal.hpp)
- Give a conditional result its observation and reference pins, original
  coordinates, cutoff, parent scope and exact score assumptions. Cache
  unconditional projections or numeric connector catalogues on their own
  pins. Key any cache of a scoped result by the scope and allowed scores.
  Recheck every proved implication at a raised cutoff. A separately checked
  connector rule can be reused wherever all its premises are proved again.
- Use one finite work, byte and optional deadline allowance. Charge retained
  tables, scratch, old plus new memory during growth, copies, replay data and
  receipt publication. Reserve the last sealed receipt before growing a new
  search. Use stage slices and check the same cancellation token throughout.
  Report the best seal, limiting stage, reason and progress. Publish an
  allocation as an integer-model result and a relaxed survivor as an open
  case. Only a verified realizable tree score supplies a new upper bound.

## Implementation sequence

### 1. Scope, allocation and residual proof

Factor scoped pricing out of the existing reprice driver so a caller can
price an explicit branch on the same checked native banks. Keep scope
construction and authority at the cutoff owner. Derive a projected score
interval from charged intrinsic floors, ranks, threshold clauses, weighted
terms and the complementary original sites. Use exact rational capacity
accounting. Distinct unit owners partition the sites, including the
residue. Check overlap before using one-spend enumeration. Lower-bound
branches use proved minima and upper intervals on the same domains. Round
only proved values with the corresponding integer rule.

Port the paired split propagation, complete inclusive projection score
cases, singleton implications, omission covers and one-spend partition.
Each binary split prices both presence and omission. A complete proof of
one arm authorizes the other under the parent scope. A score interval whose
case count exceeds its allowance stays open. Combine alternative exhaustive
cases by their weakest proved bound. Fold these passes into the current
cutoff loop so an exclusion advances the lower endpoint and a fresh cutoff
receives new scope deductions.

Expose the existing threshold flow's checked residual arcs and flow value
through a small view for bound propagation. Compact active ranks and
clauses before admission. This lets a small residual problem such as d7
use the bounded solver even when the original partition is large. Reuse
the residual flow once per scope. Large-capacity paths and bounded
additional flow under the tested threshold polarity prove that the branch
would exceed its available doubled slack. Check the original flow and the
new residual charges. For doubled cutoff slack `s`, a constrained residual
cut lower greater than `s` excludes the tested polarity. Restore any
permitted score above truncated threshold levels when translating a bound
to a block ceiling. Use the proved ceilings to force binary scores and
reprice their common scope.

Qualify d7 through compact scoped surplus, d8 through paired propagation
and the narrowed chart, and d3/d4 through the residual cap proof. Keep the
old scalar, rank and palette stages available within the same schedule.
[Native repricing](src/topology_certify_reprice.cpp) · [Native surplus](src/topology_certify_surplus.cpp) · [Score accounting](tools/topology_score_only/laminar_budget_cases.py) · [Residual proof](tools/topology_score_only/cutoff_residual_caps.py) · [Paired split proof](tools/topology_score_only/cutoff_split_propagation.py)

### 2. Connector catalogues and repeated occurrences

Keep the existing single-word packed projection path for up to 32 sites.
Give connector stages an explicit original-coordinate view and a bounded
two-word path for wide projections, including the decisive 33-column d2
block. Validate indexing, allele lanes, tail masks, vertex ordering and
Hamming operations across the word boundary. Keep named-leaf bitsets
separate from packed genotype words. Wider weighted owners can retain
original-coordinate ownership while proving charges through smaller
projections. Admission uses charged graph size, projected widths and
support budgets.

Extend the native exact-floor connector catalogue with complete bounded
above-floor cases. For each admitted score, account for both unseen
genotypes and duplicate occurrences. Extend a completed floor catalogue
where the near-floor argument permits it. Preserve the observed-allele
normal form for fixed-topology minima and check all cases its conditions
require. Distinguish a numeric support, its occurrence graph, a positive
spanning tree, and the zero-cost attachment choices. A bounded enumeration
can exclude a score only once the search has exhausted its covering domain.
Spanning shape labels and placement representatives need stable occurrence
IDs even when genotype labels match.

Use the existing bridge and component checks before enumerating spanning
trees. Derive split rules with explicit graph premises and derive implied
cuts for each cutoff scope. Verify both premise clades and the absence of
a topology at the charged score. For the d2 one-spend proof, two genotypes
straddling a required split force one
duplicate at floor plus one and determine the named placements of both
copies. Stream those fixed occurrence graphs and test the bridge conflicts.

Port the general one-repeat symbolic feasibility check used on d10. Anchor
one name at the first clone, with the fixed reference pinned when present.
Describe each variable positive edge side by its fixed mask and the subset
of free names or its complement. Required clade compatibility becomes
disjunctions of partial assignments. Forbidden positive cuts veto exact
assignments. Propagate common assignments and bound the remaining search.
Preserve the distinction between positive-cut exclusion, a relaxed
survivor, and a checked full zero-refinement witness. In a covering
relaxation, zero-cost refinements can remain more permissive for exclusion.
Memoize only within the exact graph, occurrence and scope identity.
[Native catalogue](src/topology_certify_network_catalog.cpp) · [Near-floor reference](tools/topology_score_only/laminar_near_floor.py) · [One-spend proof](tools/topology_score_only/cutoff_one_spend.py) · [Symbolic reference](tools/topology_score_only/laminar_symbolic_connector.py)

### 3. Shared topology and chart continuation

Expose bounded spanning visits and named port covers from the connector
owner through its catalogue visitor. Retain the cuts and ports needed
downstream. Factor articulation choices and keep the correlated alternatives
at each zero-cost junction. An exhaustive exact projected cover requires a
complete numeric, occurrence, spanning and zero-refinement search.
Build necessary-clade covers from the complete languages, retaining one
compatible arrangement per pinned projection. An empty conjunction of
such covers excludes the scope. Laminar subsumption may drop a narrower
cover only within the same assumptions and with the broader cover still
represented. Partial projections can guide selection. Exact witnesses from
them can be checked for attainment.

Reprice compatible covers on the original-coordinate ledgers. Apply
proved required and forbidden cuts from complete spanning tables and
repeat within the scope budget. Feed all remaining cover cases together
to the symbolic check. Keep an unpriced case in the cover. Where an exact
projected topology grammar is affordable, intersect its named partitions
with the scaffold and pass the result to the original-column chart. Use
lazy partition lookup and reuse inside rows under the same dependency
identity. Separate branch-local chart scratch from the compact sealed
refinement evidence. The current combined owner retains a single
refinement result. Let multiple scopes and successive cutoffs use the
chart within the same request. The chart may exclude an exhausted covering
relaxation. It may attain a new upper only through an exact original-column
derivation and fixed-UA closure. Exhausting a local family gives a local
result until the enclosing proof covers all other cases.

Exercise the d10 proof from the freshly checked prior pivot cutoff through
all score and split cases. The two score-12 cases close by incompatible
clade arrangements. In the score-13 case, reprice the complete cover and
exhaust the remaining named attachments symbolically. The independent
target 603 must exclude without a saved plan or pre-supplied split masks.
[Arrangement reference](tools/topology_score_only/laminar_arrangements.py) · [Implied cuts](tools/topology_score_only/laminar_implied_cuts.py) · [Composed proof](tools/topology_score_only/laminar_joint_recipe.py) · [Native refinement](src/topology_certify_refinement.cpp)

### 4. Large-data complementary proof

Extend the existing genome-preserving retained/complement partition path
in parallel with the cutoff branch work. Rebuild the complementary weighted
conflict cover on its original coordinates and prove the stronger charge.
Split into connected conflict components. For a complete affordable small
component, compare its distinct-state plus exact local cover payment with
its original-column projected genome and connector floor. Replace the
component payment by their maximum, and add across disjoint components.
Count the retained side once. Preserve unstrengthened payments on capped
components. For the one-connector test, exhaust all allowed one-step
neighbors and check whether one vertex can touch every observed component.
Use sparse observations and reuse the partition's active coordinate index.

Startmat must generate the partition and stronger lower in-process.
Independently verify the stronger literal upper when a witness is supplied.
Keep the large-data route useful under the same caller deadline even when
no named-cut scope is available.
[Native partition path](src/larch3_topology_certify.cpp) · [Complement reference](tools/topology_score_only/cutoff_complement_components.py) · [Startmat replay](../ogi-phylo-results/topology-d10-recipe-panel.zEBaKsxC/startmat-screen/REPORT.md)

### 5. Automatic continuation and native replay

Integrate each stage through the typed proof owner and its checker before
enabling default search. Rank projections by proved score slack, support size,
named-cut progress and estimated catalogue or chart cost. Derive candidates
from active original partitions and checked Source proposals. First try
proofs that can cheaply close the whole scope, then narrow compatible case
covers, then use full-column refinement for affordable remaining scopes.
Retain the completed evidence when later work is capped. Use deterministic
private selections for parity during development. The default priority rules
use only input-dependent features and budgets.

Provide a typed native verifier taking a receipt, the same Source and any
referenced witness or private plan, plus independent work, byte and time
limits. Expose one public native verification entry point for the saved
receipt. Reuse intake and small deterministic math checkers. Replay the
selected proof steps and their local exhaustive subproblems using the
recorded proposals as inputs. Check bounds,
the actual ownership and exact coefficients, scope transitions and coverage,
and the concrete or score-only attainment proof. Use proof rows or bounded
deterministic recomputation for local exhaustion. Counts and terminal flags
are diagnostics. A capped verifier reports the checked prefix and leaves
the disputed endpoint unresolved.

Keep the existing core interval fields, version the new proof rows and use
a bounded frame reader. Include identity and row counts, a final seal,
proof references for both endpoints and the cutoffs of each branch. Check
canonical ordering and reject malformed, mismatched and torn frames. Keep
the archived version-1 and version-2 readers usable in the private
qualification harness. Replay the existing proof contributions used by
new native receipts, including exact Source attainment and legacy bound
rows needed for a new endpoint. The native public reader must cover all
proof kinds emitted by the exported command. During development, compare
native replay with the private Python oracle and keep that oracle outside
the public target.
[Native response owner](src/larch3_topology_certify_response.cpp) · [Combined rows](src/larch3_topology_certify_combined_response.cpp) · [Existing independent verifier](tests/topology_certify/replay.py)

## Qualification and export

Run the native producer in a fresh process against the pinned Source for each
row. Run the native verifier in a second process. First reproduce the checked
research endpoints, then enable automatic selection under documented limits.
Use the same observations and fixed reference in all comparisons. Intervals
are inclusive and may improve when an additional proof or upper witness is
verified. D1 and d6 control useful bounded output. Exact controls must
return both endpoints.

| Source | Required verified lower | Existing verified upper or exact total |
|---|---:|---:|
| d1 | 10,962 | 11,870 |
| d2 | 490 | 493 |
| d3 | 7,771 | 9,364 |
| d4 | 10,565 | 14,229 |
| d5 | 392 | 392 exact |
| d6 | 839 | 853 |
| d7 | 4,199 | 4,247 |
| d8 | 2,211 | 2,217 |
| d9 | 1,770 | 1,770 exact |
| d10 | 604 | 629 |
| Startmat, Source only | 48,576 | 59,423 |
| Startmat, literal witness | 48,576 | 59,420 |

Pin inputs, prior native results, chart and proof budgets, native and replay
elapsed time, peak bytes, charged work, and caps. Use the archived one-worker
12B work, 1 GiB and 40 s profile as the small-panel control. Retain the
24B/1 GiB/80 s d1, 12B/4 GiB/40 s d8 and 120B/4 GiB/120 s Startmat trials
as separate controls. Record the native qualification allowance per case
and compare timing only under matched native profiles. Include d8's chart
comparison before and after split propagation and the d10 forced-stop
control at 603.
Use tiny exhaustive named-tree and allele oracles, flow vs integer allocation
controls, observed/crossing/duplicate cases, and 31/32/33-column boundaries.
Exercise shifted and stale cutoffs, lost score or split arms, conflicting
positive vs zero-cut evidence, overlapping or rounded charges, false
completeness, wrong reference or witness, and a truncated receipt. Force
work, byte, deadline and cancellation stops in production and replay. Check
the preserved endpoints and actual-UA availability at each stop. Build
affected Release code and run focused sanitizers for new bounds, arithmetic
or lifetimes under the shared verification policy. Use the shared native
build allowance and drain builds before high-memory timed trials.
[Pinned panel and cap evidence](../ogi-phylo-results/topology-d10-recipe-panel.zEBaKsxC/REPORT.md) · [D10 complete and capped replay](../ogi-phylo-results/topology-recipe-private-commit.40K2AYLO/d10-replayed.json) · [Verification policy](../ckit/VERIFICATION-POLICY.md)

After private qualification, export the minimal compiled proof and verifier
dependency closure through the explicit public source list. Use the public
ckit grammar and object/argument handling in `src/larch3_public.cpp` to call
the same typed proof owner. Preserve the public startup, numeric syntax,
and adaptive optimizer. Port the private `FILE*` receipt writer to the public
libogi buffered output path. Keep the existing ELF dependency audit in the
qualification path. Use the public checkout's pinned ckit/ogi bootstrap and
check both the normal dependency fetch and installed-dependency builds. If
the port needs a new libogi facility, verify its public revision before
updating the dependency pin. Qualify public configure,
build, install, proof tests and receipt replay in a Python-free environment.
Any legacy test requiring a Python interpreter belongs behind an explicit
test opt-in. The exported proof tests use native executables, CTest and
small redistributable fixtures. Keep research tools, private plans and
nonpublic benchmark inputs in the private checkout and results workspace.
[Public command frontend](../public/larch3/src/larch3_public.cpp) · [Public source and dependency list](../public/larch3/cmake/Larch3Public.cmake) · [Public bootstrap](../public/larch3/cmake/Larch3Bootstrap.cmake) · [Public dependency audit](../public/larch3/cmake/CheckPublicLarch3.cmake)

Finish by documenting the installed command, receipt replay, limits, and
the meaning of exact and open intervals in the public README. Remove retired
adapter paths after both frontends use the shared native owner and the
legacy compatibility tests pass. Review the export diff and the installed
ELF dependency audit before preparing a public commit.

## Implementation notes

The cutoff continuation quotes exact original-column score arms against the
same checked ledgers as ordinary repricing. A compact weighted slate keeps
equivalent disjoint threshold terms when they preserve the exact charge and
give the continuation more precise coordinate owners. The one-spend proof
uses the prior sealed lower to remove zero spending. Its wide connector
check establishes whether each remaining payment can realize the required
named cuts.

When an earlier cutoff nominates a projected block, the continuation
reconstructs the new score range and rechecks the split premises. Every
score arm covers both sides of each still-relevant split. The continuation
prices those cases, intersects complete arrangement covers, and checks
remaining scopes with the shared symbolic connector kernel. A small
full-column refinement can check a surviving named scaffold. Caps preserve
proof authority only for completed exclusions.
[Continuation](src/topology_certify_continuation.cpp) · [Pivot discovery](src/topology_certify_pivot.cpp)

For large Sources, the automatic command prioritizes the genome-preserving
projection portfolio after a complete complement proof. This avoids
constructing dense named-cut tables after the complementary proof has
already supplied a stronger bound. Independent replay recomputes the charged
original-column complement components and checks the retained connector
floor and attained upper.
[Complement checker](src/topology_certify_complement.cpp)

The shared native verifier reads the receipt frame with its own limits. It
reconstructs the typed proof bank and cutoff scopes from the recorded
proposals. Once a checked lower dominates a plain legacy charge, replay
checks the shape of the older records without solving that cover again.
Terminal open cutoff proposals with no proof consumer provide diagnostics
and confer no score or scope authority.
[Verifier](src/topology_certify_verify.cpp) · [Bank replay](src/topology_certify_verify_banks.cpp) · [Cutoff replay](src/topology_certify_verify_cutoff.cpp)

Native producer and verifier qualification met every private panel target.
D7 and d8 improved to 4,205 and 2,212. The second Startmat projection raised
its lower bound to 48,615. D10 reached 604 and independently retained 603
under the tighter work cap.
[Private measurements and supported intervals](../ogi-phylo-results/topology-native-port.XbBPZMJT/REPORT.md)

The local public snapshot uses the same checked native proof owners. Its
fetch, installed-dependency, installed REPL, and ELF checks passed with the
Python legacy tests disabled. The native public commands independently
verified the d2 and d10 continuation receipts.
[Public export and installed checks](../ogi-phylo-results/topology-native-port.XbBPZMJT/REPORT.md#public-snapshot)
