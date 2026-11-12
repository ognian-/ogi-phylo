# App378 ORIGINAL finite native transport

This is source only. Root alone reviews, builds, imports, executes and scores.
No scientific parameters, seed, trial target or time window are authorized here.
Every process performs a real fresh normal restore of its exact actual source
checkpoint. There is no initializer, preset, fork, history reset or W/P refill.

CLI is exactly argc12:

```text
adapter378 SOURCE_CP OUTPUT_DIR request.tokens CONTROLLER_CAP DOMAIN_CAP OBSERVATIONS_CAP CONTEXT_CAP LOCAL_CAP SCRATCH_CAP PRIMARY_CAP ALTERNATE_CAP
```

The13 header cells are unsigned decimal integers, in this exact order:

```text
1 mode W_limit P_limit W_spent P_spent expected_TOTAL expected_UA RNG checkpoint_P_cap restore_P_prefix selection_cap operation_count
```

Mode0 declares1..32 operations. Mode2 declares zero operations and performs the
normal final restore, actual final checkpoint, owned finish/reset/provider drain.
Limits/spent/objective/RNG describe Root's actual source, never old labels.
Cumulative W/P are at most2T; checkpoint cap is positive and at most600b. Paid
restore prefix must fit remaining P. The public restore extra-P accumulator is
initialized to that prefix and must return prefix+this call's actual work.
Installed P must equal literal source-saved P plus the cumulative accumulator;
W is unchanged. `restore_costs` separates prior_extra/current_call_work/
cumulative_extra/source_saved_P/logical_paid_before_P/logical_paid_after_P/
installed_P/restore_okay/cost_accumulator_consistent, even on failure. Normal
restore from a checkpoint already embedding all paid costs uses prefix0.

Eight owner caps are explicit CLI arguments and selection_cap is a header
argument. CLOSED checkpoint providers use writer1GiB/graph4GiB/fold4GiB/IO1GiB.
All caps together must fit48GiB. These are provider bounds; host measurements
retain their own physical/RSS/IO scopes. Providers outlive all terminal views,
prepared owners and final owned folds. The selection provider holds only the
two immutable exact member keys, released before final provider-drain reporting.

Each operation begins with a kind cell:

| Kind | Following cells |
|---|---|
|0 query|`work prefixes`|
|1 explicit continuation|`expected_query J old_cap new_cap work`|
|2 prepared|`publish target work neighborhoods spr retain starts advance_rows publish_work spr_policy fences require_terminal_bank`|
|3 inspect|none|

Every requested operation WORK is positive and at most600b. Query prefixes are
1..100000; the native saved/current query policy still narrows requests. The
client inspects actual saved trajectory kernel/geometry, never creates a preset,
and narrows requested kernel WORK by the captured kernel and owner remaining W.
The full14966 weighted classes/tile64 remain in scope. No literal query locus
count1 or older revision's query receipt is substituted for the actual reports.

Continuation requires explicit positive expected_query, J==old_cap and
old_cap<new_cap<=50689280. A fresh basis is acquired immediately before the native
call. `continuation_request` binds every Root scalar and current basis;
`continuation_operation` reports the actual call's outcome/error/before_W/P/
work/copies/attempted/published/stale/W/P. Returned `continuation` metrics and
passive inspection emit every public
admission field: present/revision/query_ordinal/joint_trials/old_ceiling/
new_ceiling/before_work/after_work/admission_work plus actual work/copies/
attempted/published/stale/domain W/P. Successful admission must preserve owner
inventory and W/P limits/P spent and add exactly13 W. The consumed basis is
never reused; every later query/prepared call acquires a fresh basis. The one
transaction is native-authorized; neither inspection nor another process grants
a second transition or a per-call trial window.

Prepared fields: publish0(discard)/1(publish), target0(parent)/1(nested),
neighborhoods1..512, spr0..128, retain1..16, starts1..8,
advance_rows1..8192, publish_work1..session WORK,
spr_policy0(best_complete)/1(first_improving_cut), fences0/1 and
require_terminal_bank0/1. A required bank implies publish1. Root declares all
limits and exact finite rows; no example supplies scientific authority.

Exactly `starts` five-cell declarations follow:

```text
kind generator_seed generator_depth terminal_attempt terminal_index
```

CURRENT0 has generator0/depth0; INDEPENDENT4 has depth0; PERTURBED5 has explicit
depth1..64. All three have terminal fields0. PREPARED_TERMINAL6 has generator
fields0, explicit positive bank attempt and index0..7. Its exact native bank
reference is printed in declarations and each per-start report. Historical bank
scores are diagnostics; native restart reconstructs current context/protection
and evaluates a fresh full objective. No generated descent or RNG is replayed.
An equal-to-CURRENT terminal can be usable when declared first; completed
duplicates are observations, never a forced diversity/gain quota.

Then exactly `advance_rows` triples follow:

```text
start_index neighborhoods work
```

Indices are ordered and every declared start has at least one row. The public
API advances only its active start; an unfinished start cannot switch to another.
Each quantum has1..512 neighborhoods and positive WORK at most session WORK.
8192 rows accommodate8*(512+128+2) conservative full-scan/construction/terminal
calls. Root supplies sustained finite quanta or a finite call cap. Completed
starts skip unused rows. Actual trial/work/key stops6/7/8 halt the exact unused
tail immediately. Other errors and the exact visited/unexecuted rows are
reported distinctly. Nonterminal error-free calls require public construction/
start/neighborhood progress, including improving-cut prefixes. On Root's finite
call cap a complete retained incumbent may publish; this never claims that an
unfinished scan, improving cut or bounded stop established plateau/optimality.

Prepared reports are complete session totals; charge only successive work
differences. They include spr_policy and spr_improving_prefixes in operation,
aggregate, LAST and per-start records; declarations contain all five fields.
`terminal_bank` reports attempt/part/count and separately reports current LAST
attempt, because a later failed attempt need not replace a prior successful bank.
Each used `terminal_descriptor` reports all13 public historical fields. Exact
live key equality is not claimed from scores, labels, lengths or descriptors;
the host independently checks actual payloadv4's307 fixed words and owned keys.

If require_terminal_bank1 and a successful publication captures no current
terminal bank, `engineering_gate_complete` is0. The actual result is checkpointed
and gated, its dependent operation tail is left unexecuted, and the owner still
finishes/drops cleanly. The process can return a valid owned-prefix receipt while
the engineering gate remains explicitly incomplete. Root may declare a new
attempt on the same continued owner/cap; the client never invents a bank,
retries, regrants trials or forces capture/adoption. A fatal native operation
instead returns failure after preserving an appropriate actual checkpoint.

Initial restore emits its actual fresh reload metrics, `state` restored,
`policy` before, complete query/one-shot/prepared/terminal/continuation observers,
two exact recovered keys and full patterns, then state `restored-gate`. It waits
on `restored.ready`/`allow-restored` or `refuse-restored`; no presearch checkpoint
is created. Keys are recovered from exactly two mandatory public PLAN parts of
505 and292 members, sorted unique full logical ranks, with proper nested subset.
Each public port inspection emits actual ordinal/parent/depth as diagnostics;
no absolute parent/depth/ordinal admission rule exists. Root's host binds the
keys to saved epoch primary/protection metadata. After query/adoption each
prepared target is freshly resolved by the full immutable member tuple.

Query, continuation and prepared publish each save an actual fresh-source AND
fresh-reload checkpoint, then wait at `boundary-NNN.ready`/`allow-boundary-NNN`
or `refuse-boundary-NNN`. `boundary_request` and `snapshot.file` bind the actual
operation/checkpoint ordinal, filename and label. Earlier files are
`boundary-NNN.local`; the final actual file is `final.local`. Discard/inspect
have no immediate checkpoint on success; a failed prepared discard control
instead saves/gates its actual closed-owner paid prefix at `final.local` before
returning failure. An unready or uncheckpointable owner remains an explicit
failure with its actual reported costs. If discard/inspect is last, the process creates a real final
checkpoint and gate. Missing required capture or failure may stop early at an
actual `final.local`. No native PB/qualifier receipt is invented. Root's host
independently qualifies actual whole outputs before releasing gates.

After the final gate: complete passive state/policy/history/bank/admission
inspection, owned finish, domain reset, full observation-universe check,
`retirement`, actual `phase_complete` counts and engineering completion flag,
then destruction/provider drain. Every new process restores actual serialized
state and performs fresh native reload scoring. Cross-process terminal restart
and the final normal restore in BOTH arms remain Root workflow requirements;
this source alone does not claim those future executions occurred.
