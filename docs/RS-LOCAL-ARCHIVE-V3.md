# Owned local archive v3

This is the public completed-boundary value format for owned local domains with
bounded part refinement and explicit inclusive-cost fork lineage. It extends
the local archive framing; it does not change native PB, observation identity,
conditional values, acquisition epoch-v1, or query-v1 encoding. No numerical
plane, paused search cursor, process generation, cancellation token, source
pointer, whole donor, score receipt, or old pruning authority is encoded.

All numbered cells below are unsigned 64-bit little-endian values. Boolean
cells are exactly 0 or 1. Counts, products, sums, address-space extents and
allocation headers are checked before the corresponding allocation. Arrays
are owned by the restored controller; temporary validation trees and visited
banks use the caller's distinct scratch provider and drain before publication.

## Framing and compatibility

The eight magic bytes are `L3LOCA3\0`. They are followed by 48 fixed header
cells, then six sections in the order below. Header cells are one-based:

| Cells | Values, in order |
| --- | --- |
| 1–7 | version=3, policy=1, sections=6, normalization, leaves, sites, classes |
| 8–14 | whole TOTAL, reference UA, W limit, W spent, P limit, P spent, persistence operation-policy work ceiling |
| 15–27 | controller, domain, observations, context, local-owner, scratch, primary, alternate, native-writer, native-reload-graph, native-reload-fold, native-query, IO provider ceilings |
| 28–31 | native storage backend, native maximum nodes, native maximum edges, native output record ceiling |
| 32–37 | six section byte lengths |
| 38–44 | logical local entries, changed parts, new contexts, no-change rows, outside projections, retired ports, retired contexts |
| 45–48 | last domain outcome, last trajectory stop, outer archive byte ceiling, outer section/record ceiling |

The 392-byte magic/header prefix is followed by these nonempty sections:

1. Native PB for the current whole carrier.
2. Exact original observation snapshot identity.
3. Complete ordered conditional value language.
4. Acquisition epoch-v1: literal committed rows, complete initial PLAN keys and
   roles, exact row member exclusions, RNG and cumulative W/P.
5. Query-v1: the existing bound policy and aggregate plus LAST summary.
6. Refinement-v1, specified below.

The final 24 bytes are body byte length, body FNV-1a-64 checksum, then the eight
bytes `L3LOCE3\0`. The body comprises magic, fixed header and all six sections.
Its checked section sum must exactly match the framed body length. The checksum
is an integrity check, not observation, topology or scientific authority.

Outer v1 and v2 retain their exact existing magic, header, section count and
footer. Ordinary import from either installs empty refinement/fork/policy/LAST
with `trials_known=false` and `acquisition_trials=0`; zero denotes unknown in
that case. Fresh construction starts empty with `trials_known=true` and known
zero trials. The existing writer emits v2 when no v3 state is needed: a v1
import therefore resaves as v2, as before; an untouched v2 import resaves as v2.
With no fork or refinement and acquisition trials equal to committed epoch
moves, the old writer may remain compatible; restoring that older wire loses
the known-complete bit honestly. Any fork, refinement attempt or known
acquisition prefix beyond committed rows requires v3. Unsupported versions,
extra sections, noncanonical flags/enums or trailing bytes fail privately.

## Refinement-v1 fixed prefix

The prefix has exactly **84 cells**. There is no optional omission of absent
fields. The first 40 cells are:

| Cells | Values, in order |
| --- | --- |
| 1–3 | refinement version=1, trials_known, acquisition_trials |
| 4 | fork_present |
| 5–18 | parent_archive_bytes, parent_archive_checksum64, parent_work_limit, parent_work_spent, parent_persistence_limit, parent_persistence_spent, parent_revision, parent_rng, parent_loci, parent_entries, extra_parent_work, added_work, import_work, parent_actual_trials |
| 19 | policy_bound |
| 20–26 | kernel work ceiling, maximum classes, tile classes, maximum neighborhoods, maximum SPR escapes, maximum trials, retain |
| 27–40 | attempts, finished, failures, adoptions, work, nni_attempted, nni_completed, spr_attempted, spr_completed, candidates_scored, accepted_steps, new_contexts, retired_ports, retired_contexts |

Cells 41–84 are the **44 LAST cells**, in this exact order:

| LAST cells | Values, in order |
| --- | --- |
| 1–7 | ordinal, input_revision, result_revision, part, before_work, after_work, work |
| 8–15 | before_total, before_ua, seed_total, seed_ua, endpoint_total, endpoint_ua, after_total, after_ua |
| 16–23 | nni_attempted, nni_completed, spr_attempted, spr_completed, candidates_scored, accepted_nni, accepted_spr, selected_endpoints |
| 24–31 | new_contexts, retired_ports, retired_contexts, stop, outcome, error_code, seed_kind, seed_identity |
| 32–39 | finished, adopted, cancelled, nni_plateau, spr_plateau, seed_ready, prefix_ready, prefix_completed |
| 40–44 | member_count, choice_count, endpoint_choice_count, seed_key_words, endpoint_key_words |

An absent fork has all 14 lineage fields zero. An unbound policy encodes all
seven policy cells as zero, irrespective of positive C++ constructor defaults.
Empty history has all aggregate and LAST cells zero and all five arrays empty.
Policy can bind on a first admitted failed call. Bound policy work and classes
are positive; tile width is 1–64, neighborhoods 1–64, SPR escapes 0–3, trials
1–12,672,320 and retain 1–2. Kernel policy is bounded by the held model and
acquisition policy and cumulative W ceiling, never by a newly refueled default.

The public enum encodings are:

| Enum | Encodings |
| --- | --- |
| outcome | unavailable=0, complete=1, retained_incomplete=2 |
| stop | none=0, nni_plateau=1, spr_plateau=2, no_eligible=3, neighborhood_limit=4, spr_limit=5, trial_limit=6, work_limit=7, key_limit=8, cancelled=9, invalid=10 |
| seed_kind | current=0, root_selector=1, complete_word=2, last=3 |
| error_code | none=0, io=1, malformed=2, overflow=3, resource_limit=4, unsupported=5, invalid_graph=6 |

`part` is the input model's PLAN coordinate. It is historical after rebase;
it is not an initial-key index or an enduring current root ID. A failed seed
may retain the unsigned-maximum AUTO sentinel. A ready seed has a finite
coordinate bounded by the initial PLAN count. `seed_identity` is zero for
current and complete-word modes, a local selector ordinal for root-selector,
and the earlier LAST ordinal for last mode. It is diagnostic, not authority.

## Five variable arrays and exact keys

After cell 84 come, with no padding or extra count cells:

1. `member_count` canonical global logical leaf ranks, strictly increasing.
2. `choice_count` seed tuples, four cells each: port, partition, left, right.
3. `endpoint_choice_count` current endpoint tuples in the same four-cell form.
4. `seed_key_words` seed key tokens.
5. `endpoint_key_words` endpoint key tokens.

Thus section bytes are exactly
`8*(84 + m + 4*c + 4*e + seed_key_words + endpoint_key_words)`.
Both word tuple counts are at most the complete initial PLAN count. Tuple
ports are unique and finite under that historical count; partitions are below
the held per-port derivation ceiling (at most 100,000), and side selectors are
below the held option ceiling (at most 64). These finite historical checks do
not assert that old choices still exist in the current model.

A key is ordered binary preorder: `(1,0)` for an internal node and
`(0,global_logical_leaf_rank)` for a leaf, child zero before child one. The leaf
token is a **global canonical value**, not an index into the selected member
array. For m complete members, n=2m−1 and a complete key has exactly 2n words.
The independent decoder validates binary arity, no extra roots, complete
unique leaf coverage and exact equality to the sorted member set. Selected
members stay within the actual saved PLAN band and original observation leaf
domain; no wider part-size default is introduced.

An unready seed has no claimed complete member, seed-word, seed-key or endpoint
identity arrays. A ready seed owns all three seed identity arrays. A ready
prefix owns a complete endpoint key. A finished call also owns its complete
current endpoint word. A failed call stores no current endpoint word, even
when a measured seed/prefix key survives as historical evidence.

When LAST.result_revision equals current revision, a nonempty endpoint word is
freshly rebound: locate its exact complete member set once in the current PLAN,
expand the whole reached assignment in root-first DFS (left before right),
and compare its ordered emitted key directly. Expansion follows actual
annotation links, consumes exactly one tuple per reached port, and rejects
duplicate, missing, inactive or trailing choices. The same endpoint key then
passes the independent binary decoder. Older words and keys remain historical;
no score, count, checksum, old ordinal or saved generation grants currentness.

The checked decoder allowance is
`Bdec=16n+8(n−1)+m*(ceil_log2(max(m,2))+4)+32`.
The final current word/key headroom is `Kcheck=Bdec+16n+16P+32`, with complete
member relocation separately charged under O(P+S). These are held bounds,
not executed WORK. The stream compares global leaf values in O(1); it performs
no member search, per-port rescan or global language validation. The separate
decoder performs its own bounded sorted-member lookup. Actual visited/stored
prefixes and copy bytes, including failures, are charged to P during restore.

## Completed boundaries, lineage and costs

Checked summary relations include finished+failures=attempts, adoptions<=finished,
completed<=attempted for each neighborhood kind, accepted steps<=completed
neighborhoods, and LAST counts no larger than their matching aggregates.
LAST.ordinal=attempts and LAST.after_work=before_work+work<=epoch W spent.
LAST work includes its 58 actual terminal stores and fits the latest bound
call policy; aggregate work includes at least 58 stores for every attempt.
Prior aggregate refinement work must already fit LAST.before_work; query work
plus refinement work fits epoch W spent. All UA values are at most their TOTAL.
The current revision's LAST whole after-objective equals fresh current scoring.

Finished calls have a complete certified seed/prefix, no error/cancellation and
one or two selected endpoints. Complete is restricted to NNI/SPR plateau or
no-eligible stop; bounded resource/neighborhood/SPR/trial/key stops are retained
incomplete. `prefix_completed` certifies that a complete neighborhood preceded
the saved prefix; a measured seed alone earns no completed-neighborhood credit.
An adopted call is finished, strictly improves whole TOTAL and increases model
revision, with after-objective equal to endpoint objective. No adoption keeps
the whole objective; complete structural enrichment may still grow revision.
Failures preserve the canonical model/carrier and cannot install a current
endpoint word or an adoption.

The returned refinement metric `published` equals `finished`: it reports an
installed, verified refinement boundary, including a seed or enrichment without
whole adoption. Strict whole-TOTAL improvement is reported separately by
`adopted`. Without adoption, the whole carrier/objective stays fixed even when
the retained language and its revision grow. Query publication keeps its
separate contract and occurs exactly on adoption.

The five top-level refinement work portions are `preparation_work`,
`search_work`, `staging_work`, `verification_work` and `control_work`. They are
disjoint and their sum is at most `work`. Nested context, preparation and
scoring diagnostics describe work within those portions; they are not extra
W/P debits and must not be added again.

The NNI/SPR plateau flags record encountered neighborhood events. The literal
stop and outcome describe the terminal result; a flag alone establishes no
terminal or global convergence. A finished retained-incomplete boundary may
still be eligible for current-word LAST continuation after exact rebinding.
Continuation and complete-neighborhood coverage remain distinct.

Known acquisition trials are at least committed epoch moves. Acquisition trials
plus all refinement scored candidates, including failed-call prefixes, are at
most 12,672,320. Unknown legacy history requires canonical zero acquisition
trials and no refinement attempts. It is not a claim of zero historical work.

A fork preserves the complete parent language, literal history/RNG and actual
spent costs. Its checked child W limit is parent W limit+added work, no larger
than 600 billion. Parent W spent+extra parent W must fit the old parent limit
and be included in child spent W. Parent P limit is unchanged, and parent P
spent+actual import P is included in child spent P. Import P includes at least
the 18 actual fixed fork installs. Parent revision/locus/RNG bind the literal
epoch prefix; declared parent actual trials cover that
committed prefix and do not exceed current joint actual trials. Entry counts
may shrink through later optional retirement. The parent checksum identifies
the fully checked import; it does not replace full language/observation checks.
Ordinary restore never creates an added-W grant. Refork is unsupported by the
fork entry; restoring an existing fork child remains legal.

W covers acquisition/refinement intrinsic work. P covers public persistence,
import, rebuilding and fresh public source/reload validation. Every operation
uses min(request, retained policy, cumulative remaining) with literal spent
costs; remaining headroom is not persisted as a new policy and failure does not
refund spent cost. Larger later byte/record requests clamp retained minima;
provider-role requests retain their stricter admission rules. Native output
record and outer section record policies stay distinct. Operation-policy,
provider, output, byte/record and geometry minima survive restore/resave.

Checkpoint still performs fresh whole source and native reload gates, exact
identity/value binding, measured write and readback, then final non-replacing
publication. Restore privately reconstructs and freshly verifies the native
carrier, exact observation identity, complete language, unchanged epoch/query
and the new section before installation. Restore work adds to literal saved P;
the explicit caller-owned extra-P counter carries actual failed attempts too.
There is no implicit reset, crash-recovery claim or numerical receipt waiver.
The 58 per-refinement terminal cells are 14 aggregates+44 LAST; they are actual
scalar publications inside that call's fixed work ceiling, distinct from the
84 wire cells or allocation/copy byte counts.

The transient compact reuse storage observations are published together only
after setup completes. If setup fails, zero capacity and charge mean unavailable
observations; provider peaks, copies and WORK retain their actual spent prefix.
Withdrawal after successful setup retains that completed storage observation.
A compiled immutable plan may remain ready when reusable numerical responses
are withdrawn; `responses_ready` and `reuse_ready` describe their availability.

## Workspace provider roles

The workspace's local-domain adapter derives its eight held provider limits
from `workspace_options` in this order:

| Index | Held role | Option |
| --- | --- | --- |
| 0 | Controller | `controller_bytes` |
| 1 | Domain | `controller_bytes` |
| 2 | Observations | `working_bytes` |
| 3 | Context | `working_bytes` |
| 4 | Local owner | `controller_bytes` |
| 5 | Scratch | `score_bytes` |
| 6 | Primary | `output_bytes` |
| 7 | Alternate | `output_bytes` |

Checkpoint and restore expose five temporary providers in
`resident_rs_local_persistence_report::temporary`, in this order:

| Index | Persistence role | Limit |
| --- | --- | --- |
| 0 | Writer | Fixed bounded workspace writer allowance, reported as `limit_bytes` |
| 1 | Reload graph | `working_bytes` |
| 2 | Reload fold | `working_bytes` |
| 3 | Query | The held local-domain scratch provider (`score_bytes`) |
| 4 | I/O | `score_bytes` |

All thirteen receiving provider ceilings must respect the saved ceilings.
These rules apply in both directions, including a direct native restore of a
workspace checkpoint. A caller can use the public held and temporary limit
reports to plan receiving providers; the writer allowance is separate from
the configurable controller allowance. Providers must outlive their restored
owners and views. Memory-limit alignment leaves saved W/P limits, paid work,
query/refinement history and numerical expectations intact.
