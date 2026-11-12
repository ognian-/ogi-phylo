# Continued large prepared refinement

This route extends one exhausted large owner at a closed boundary. It preserves
the exact PLAN, language, acquisition rows/exclusions/RNG, trial history and
paid W/P prefixes. It creates no new experiment, numerical cursor or work grant.
The [large profile](RS-LARGE-PREPARED-REFINEMENT.md) and existing best-complete
prepared/one-shot routes retain their old admission and archive interpretation.

## Query before the one-time transition

Close preparation, obtain a current `rs_local_query_basis`, then query the
current owned conditional bank with `query_and_adopt`. Local trial exhaustion
does not prohibit that operation. The query must produce a freshly verified
feasible boundary; a verified incomplete search is sufficient. Adoption and a
global optimum are not required. A historical query of an older revision does
not cover the current language. If query adopts, inspect/rebind the resulting
current revision and proper part before continuing.

Native admission is:

```cpp
bool admit_prepared_continuation(rs_local_query_basis,
    uint64_t expected_query, uint64_t expected_joint,
    uint64_t expected_old_ceiling, uint64_t new_joint_ceiling,
    uint64_t operation_work, rs_local_continuation_metrics&, error&);
bool inspect_continuation(rs_local_continuation_metrics&, error&) const;
```

The workspace methods are `continue_rs_local_domain` and
`inspect_rs_local_continuation`. Their report is
`resident_rs_local_continuation_report { common, continuation }`. The authored
transition is:

```text
rs_local_domain_continue(NAME,REV,QUERY,JOINT,OLD_CAP,NEW_CAP,WORK)
```

Admission requires the exact owner/generation/revision and last verified query
ordinal/result revision, no preparation, empty private numerical roles, known
actual trials, and an unextended large profile. It requires
`JOINT == OLD_CAP`, the actual saved old ceiling, and
`OLD_CAP < NEW_CAP <= 50689280`. The upper bound is finite profile capacity,
not an execution allowance. The caller must explicitly declare its new target
and operation WORK. A fresh initializer/preset or checkpoint fork cannot create
`continued_large`; a second transition is refused.

The successful scalar transaction installs experiment kind3 and the new saved
joint ceiling, records its exact query/J/old/new-cap and W boundary, and expires
old process-local basis tokens. It charges13 control W and actual metadata
copies. Every unadmitted rejection leaves the owner unchanged. The final commit
has no allocation or cancellation point. W/P limits and their spent prefixes
are preserved; only the actual admission W is added. Model revision, PLAN,
language, histories and RNG do not reset. Inspect before obtaining a new basis.

The joint usage remains acquisition-base actual trials plus one-shot candidate
and seed evaluations. Prepared completions are already included in that base;
the prepared summary is an observation, not another addition. Continued owners
use their saved target in all joint admission/restore checks. There is no
separate per-advance trial refill/window. The held one-shot per-attempt limits
remain12,672,320 trials,64 neighborhoods,3 SPR escapes and2 endpoints. Each
operation remains bounded by600b W and existing captured/current limits. Saved
W/P limits remain unchanged and no greater than the large2T profile ceilings.

## Exact first improving complete cut

`rs_local_prepared_limits::spr_policy` is `best_complete=0` by default. The
continued-large profile also admits `first_improving_cut=1`:

```text
rs_local_prepare_first(NAME,REV,PORT,"STARTS",NEIGHBORHOODS,SPR_SCANS,RETAIN,WORK)
```

Existing `rs_local_prepare` keeps best-complete/batch8 behavior. First-cut mode
uses the existing serial cut coordinator with stable cut/target order and cut
batch1. Its [one-cut prepared H scorer](RS-PREPARED-FIRST-H.md) reuses the exact
prepared outside-response leaf without lookahead. It evaluates every legal target of a cut over every weighted pattern,
including exact invariant contributions, selects the existing best target/tie
order within that cut, then may stop at the first strict improving complete
cut. The selected structure is realized and freshly identity-scored before an
accepted step; normal NNI descent then continues. There is no sampling or new
objective/RNG policy.

An improving cut is a neighborhood prefix, not a complete SPR neighborhood.
`spr_improving_prefixes` counts that explicit scope. `spr_completed` continues
to mean a fully exhausted neighborhood; only full nonimproving exhaustion can
establish SPR plateau. An interrupted or trial-truncated cut cannot accept its
provisional best or claim plateau. Complete numerical prefixes, comparisons,
copies and failed realization/retention work remain charged. A complete
improving-cut scan can therefore be recorded even if its later accepted-step
verification fails. Existing per-start neighborhood/SPR-attempt bounds remain.

## Saved terminal structures and real later restart

Continued-large successful prepared publication also commits a bounded bank of
at most eight certified local incumbents, one per usable started declaration.
The start's own immutable `local[0]` certificate is pinned before retirement;
the mutable working tree or another start's global best cannot substitute.
The active complete incumbent can be captured at publication after a resource
stop or a completed quantum. A declaration lacking a complete local certificate
contributes no fragment. The previous committed bank survives failed/cancelled/
discarded publication. New bank and existing language/carrier publication share
one nonfallible success boundary, including successful no-adopt publication.
A successful publication can record its attempt with zero terminal entries if
only its global certificate survived a later per-start retention refusal.

The bank uses existing confined `intrusive_owner` views of immutable local
key/member payloads. Final release uses the stable external controller budget;
providers must outlive every view. Metadata owners remain immovable. Pinning
does not clone payloads or whole carriers. Capture/export/install control,
actual copies and releases are charged. Old/staged banks may overlap during
replacement; the conservative unique-payload bound is old8+staged8+global16+
active2+construction1, before allocation growth/headers and numerical owners.
New capture/export reserve32/64 control W. Each retired live handle pays two
control W (release and slot store): preparation close reserves up to32 extra,
and failed staged publication/import reserve up to16 each. Bank installation
pays `22 + old_count + new_count`, at most38. These are bounded control tails;
unused reservation is not charged. Old profiles keep their96-cell close path.

`rs_local_prepared_metrics` exposes `terminal_attempt`, `terminal_part`,
`terminal_count` and up to eight historical descriptors. The new start kind is
`prepared_terminal=6`; `rs_local_prepared_start` has explicit
`terminal_attempt`/`terminal_index`, with generator fields zero. Authored STARTS
accepts:

```text
"terminal:ATTEMPT:K"
```

K is a current bank index0..7; ATTEMPT must match that bank's successful attempt
ordinal. Begin pins the immutable source views. Each start decodes the exact
key, matches current logical members and required protection, rebuilds the
current attachment/free-reference context, and evaluates a fresh full objective.
Historical TOTAL/UA are diagnostics. Generator draws/edits and old descent are
not replayed; acquisition RNG does not move. The fresh initial objective counts
one new seed trial. A terminal equal to CURRENT is usable when declared first;
later equal declarations follow the existing per-session exact-key dedup rule.

Publication, adoption and restore still retire numerical preparation. Restart
is new descent from an exact saved topology, not resumed partial numerical
state. Missing/stale part or current protection makes that restart unavailable.
It does not invalidate the historical bank or an otherwise valid checkpoint.
Old archives contain no such bank and cannot recover lost historical endpoints
from scalar seed labels or counters.

## Wire profile and accounting

Continued-large uses outer refinement version3/policy tag3, epoch version4/
kind3, and refinement payload version4, including immediately after admission.
Readers cross-check all declarations and the saved admission/ceiling before
installation. Old tag2/epochv3/kind2 retains payloadv2/v3 and its12,672,320 bound.
Legacy/moderate tags retain their old600b admission. Mixed/unknown declarations,
direct kind3 initialization and large-family forks are rejected.

Outer framing/section widths/checksum are unchanged: fixed u64 little-endian
words and the existing FNV-1a64 body trailer. Epochv4 preserves the37-word
epochv3 layout, changing only version/kind and the explicitly admitted trial
ceiling. Payloadv4 has307 fixed words before its variable arrays:

| Words, zero based | Contents |
|---|---|
|0|payload version4|
|1..100|existing v2 state cells, unchanged order|
|101..167|existing67 prepared-history cells, even with zero attempts|
|168..176|admission present, revision, query ordinal, J, old cap, new cap, before W, after W, work|
|177..180|one-shot LAST improving-prefix count (zero), prepared aggregate prefix count, prepared LAST prefix count, LAST SPR policy|
|181..196|eight declared terminal-attempt/index pairs|
|197..202|bank attempt, input revision, result revision, original epoch part, count, SPR policy|
|203..306|eight13-cell historical terminal descriptors|

Each descriptor orders declaration, seed identity, generator seed/depth/next RNG/
draws/edits, member count, key-word count, historical TOTAL, UA, seed kind, stop.
The existing five variable banks follow in their old order. Then each used
terminal row carries its member words followed by canonical topology-key words.
Unused descriptors are zero; no pointers/providers/response planes are encoded.

Restore checks exact scalar extents, bounded counts/arithmetic and historical
structure/provenance before installation. Key/member banks are read once into
private owned storage and moved into stable payload backing without a second
payload copy; complete structure is validated before owner publication. Actual
P, copies, allocations and failed-import EXTRA_P remain charged. Current-part/
protection/context checks occur at restart. Saving/restoring preserves the
single finite grant and never issues another one.
