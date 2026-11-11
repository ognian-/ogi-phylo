# Owned local generated starts and refinement payload v2

This extends the completed-boundary [owned local archive v3](RS-LOCAL-ARCHIVE-V3.md).
Whole archive framing, observation identity, conditional-language, acquisition-epoch
and query encodings stay unchanged. Section6 now writes refinement payload version2;
version1 remains readable with every old logical field, limit, aggregate/LAST,
word/key, fork lineage and spent W/P preserved. The V3 document specifies the v1
base. No inner cursor, numerical plane or extra budget is serialized.

## Native and authored requests

`rs_local_refinement_seed_kind` adds `independent=4` and `perturbed=5` after the
held current=0/root_selector=1/complete_word=2/last=3. The typed seed adds
`generator_seed` and `generator_depth` u64 values. Old kinds require both0.
Generated kinds require no supplied word/root selector and an explicit proper
current PLAN port. Expected owner/generation/revision and exact members remain
mandatory. INDEPENDENT requires depth0; PERTURBED requires depth1..64.

The existing operation is unchanged:

```
rs_local_domain_refine(NAME, EXPECTED_REVISION, PORT, "CHOICE", NEIGHBORHOODS, SPR_ESCAPES, WORK)
```

CHOICE additionally accepts `independent:SEED` or `perturbed:SEED:DEPTH`, with
complete unsigned-decimal u64 coordinates. The latter is **NNI perturbation**,
not the legacy acquisition SPR-start policy. Existing current/retained:K/word/
last choices retain their semantics. Native, workspace and authored commands
invoke the same typed producer; no host topology list or alternate optimizer
is involved. UINT64_MAX PORT remains LAST-only.

One call constructs one start. Different explicit kinds/depths/seeds provide a
heterogeneous sequence of separately charged calls; no acquisition locus/start
credit or acquisition RNG movement follows. The saved acquisition policy,
initial exact PLAN member keys/roles, rows/member exclusions, RNG, cumulative
allowances and fork lineage remain held. A new retained language revision has
no inherited pruning/old CURRENT plateau or four-word optimum coverage.

## Exact legal construction

The input is a validated current local binary tree and its exact required-clade
marks. The part root is always a group; marked nontrivial clades form nested
groups. INDEPENDENT discards every unconstrained split: each group's atoms are
its direct required subclades plus remaining individual logical leaves. Groups
are completed from deepest to root. Repeated random pair agglomeration joins
two atoms into a binary node until one group root remains. Required groups are
therefore preserved by construction. This distribution is not claimed uniform
over all legal trees. It can be forced by protection, or duplicate its basis.

PERTURBED copies local adjacency, selects an unprotected nonroot internal edge
and one of its two NNI alternatives, and repeats up to requested depth. Only the
central unrequired clade changes, preserving every marked required clade. Empty
eligible edge sets stop construction with zero/fewer edits; they do not imply
genuine diversity. Generation banks and output are O(local nodes), with exact
reserved capacities. No whole-carrier copy or node-by-all-pattern plane is made.

Both outputs orient children by minimum global logical leaf rank. Duplicate
comparison separately canonicalizes the borrowed basis by that rule; pure
left/right serialization differences are not new construction credit. This
does not rewrite legacy ordered endpoint keys or introduce an all-history
deduplication ledger. `duplicate_starts` is explicitly **duplicate of the bound
basis topology**, not a count of every earlier generated start. Complete-key
construction count includes such duplicates; genuine relative-to-basis count
is constructions minus duplicates. Existing language merge still deduplicates
its actual structural contexts; context/active-word growth is reported separately.

RNG is the existing metered SplitMix64 ordinal sampler, with a caller-owned
initial state SEED and increment `0x9e3779b97f4a7c15` per actual draw, modulo2^64.
Rejection draws count. Bound1 selects0 without a draw or state change. Every
failed prefix retains actual next state/draws. It is independent of acquisition
RNG and cannot replenish W. Requested depth, actual NNI edits and RNG draws are
different quantities. INDEPENDENT reports depth/NNI edits0 and its required
group count; that0 does not mean zero construction work.

## Scoring, bounded retention and publication

Generation feeds the existing exact four-state current outside/profile and
NNI/SPR descent. Only a complete full-pattern generated-seed objective increments
`seed_evaluations`; completed evaluation prefixes remain counted if a later
key/control/publication step fails. It is separate from `candidates_scored`
(existing neighborhood candidates) and accepted_nni/accepted_spr. The joint
ceiling is acquisition_actual_trials + refinement_candidates_scored +
refinement_seed_evaluations <=12672320, with inherited counts once. Admission
uses that same sum for acquisition, refinement, fork/import validation and IO.
At exact joint exhaustion a generated call is unavailable with resource_limit
before an attempt, generation credit or spent W is added; overflow/excess history
remains invalid_graph.
Generation/draws/keys/copies/scoring/staging/whole gates all spend the same held
per-call/cumulative W. P remains separately charged by persistence. Partial
geometry/keys and cancellation grant no endpoint or adoption authority.

Generated calls select best-plus-first-distinct retention in the existing1..2
slots. Slot0 is the first strict minimum TOTAL for adoption. Slot1, if admitted,
is the first complete distinct non-best structure, even if neutral/worse; later
best replacements preserve it. This retires score-only discard on the selected
generated route. Distinctness has a bounded scope: a strict NNI/SPR descent
cannot return an earlier topology with a different exact TOTAL in the same
fixed context, and an actual NNI alternative changes its central clade. Together
with exact ordered-key checks, these preserve two unordered-distinct slots here.
Legacy refinement/acquisition score-only selection and uniform acquisition
reset remain real compatibility consumers, with their old policies held.

Every retained endpoint goes through existing project/merge/compile. Strict
whole TOTAL improvement alone adopts, after materialization and fresh whole
verification; round/final gates, currentness, rollback and provider retirement
remain. UA ties retain existing deterministic conventions. New structural
retention does not grant a whole score, optimum, global plateau or improvement.

## Version2 fields and historical mapping

The first84 fixed cells have v1 order, except cell1 is version2. Cells85–101
are the following17 extension cells, then the unchanged five variable banks:

| Cells | Values, in order |
| --- | --- |
| 85 | legacy_attempts |
| 86–91 | aggregate generator_attempts, constructions, duplicate_starts, generator_draws, generator_edits, seed_evaluations |
| 92–100 | LAST generator_seed, generator_next_rng, generator_depth, generator_draws, generator_edits, constructions, duplicate_starts, seed_evaluations, required_groups |
| 101 | LAST structural_retention boolean |

Each new LAST count is an actual observed prefix; constructions/duplicates/seed
evaluations are0 or1. A complete construction includes canonical basis comparison,
local adoption/protection and exact key export. Generator attempts count admitted
generated calls, including later failures; constructions count completed keys;
duplicates count completed basis-equal keys; draws/edits count actual generator
operations; seed evaluations count the completed initial generated objective.
required_groups counts the root plus encountered nontrivial required groups;
it may be a partial diagnostic on failure. Structural_retention is true exactly
for generated seed kinds. Legacy kinds have all new LAST fields0. Completed
generated seed authority requires constructions=seed_evaluations=1; failure may
retain completed counters without publishing a seed or endpoint. The observed
next RNG must equal seed+increment*draws modulo2^64.

The existing seed word remains the historical retained **basis word** for
generated kinds; seed_key is the generated exact topology and is not relabeled
as that basis word. Both share the exact member set. Endpoint_word/key keep
their existing current binding and LAST replay semantics. An adopted endpoint
rebases through the same exact members and surviving optional contexts.

On v1 import all17 new logical fields default0 except legacy_attempts becomes
the imported attempts count. Every old field/bank stays literal. Old attempts
retain their58-cell terminal minimum; new attempts publish74 cells (58 held+
10 LAST+6 aggregate fields), including zeros on legacy-kind calls. Validation
uses `legacy_attempts*58 + (attempts-legacy_attempts)*74`, so importing old work
does not invent new spent W or make old history invalid. New fixed metadata has
100 state cells after its wire version; inspection/staged publication charges
all actual cells even when reading the shorter v1 wire. Legacy terminal and
fixed-wire sizes are never retroactively enlarged.

All fields appear on `rs_local_domain_refine_summary` as aggregate
`refinement_generator_attempts`, `refinement_constructions`,
`refinement_duplicate_starts`, `refinement_generator_draws`,
`refinement_generator_edits`, `refinement_seed_evaluations`, and LAST fields
with `last_` prefixes matching the C++ names above. Existing work/preparation/
search/staging/verification/copy reports contain the actual new cost. A source
implementation or generated topology alone establishes no runtime/scientific pass.
