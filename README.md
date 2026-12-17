# Larch3

For the standalone optimizer and global score certifier, see the
[native CLI guide](README.production.md), the
[initial qualification](publication/QUALIFICATION.md), the
[founder-only reconstruction results](publication/RECONSTRUCTION.md),
[fixed-tree certification experiments](publication/PARTITIONS.md)
and [partition selection and compact integer proofs](publication/BANKS.md).

Phylogenetic DAG storage, loading and incremental merging built on libogi.
The C++ code lives under `matsen`, with the workspace, interpreter, and
adaptive optimizer under `matsen::larch3`. Include headers as
`<larch3/graph.hpp>` or `<larch3/larch3_workspace.hpp>`.
Native larch DAG and UShER protobuf import use planned MADAG storage and bounded
input buffering. Shared inherited genomes, appendable merge-owned storage and
exploratory rooted subtree-prune-regraft (SPR) operations extend that foundation.
Seeded tree sampling adds planned parallel extraction and exact-validation jobs.
Fixed-topology tree Fitch adds bounded ancestral reassignment and exact unit-cost
scoring, with planned parallel independent-tree jobs.
Bounded scored-SPR rounds and sessions compose private candidate evaluation,
strict selection, evolving incumbents and serial merge-back.
Anchored-clade jobs extract complete local clades, score them with a fixed
boundary parent and merge independent variants of the same frozen source.
The broader
direction is recorded in [PLAN.md](PLAN.md). Campaign checks,
measurements, counterexamples and current frontier are in [RESULTS.md](RESULTS.md).
The [RS optimizer guide](RS-OPTIMIZER.md) describes the owned multi-tier controller
and durable continuation. [Machine sessions](MACHINE-SESSION.md) provide framed
requests over stdin/stdout in one resident workspace.
The [adaptive optimizer](tools/larch3_shared/README.md#adaptive-optimization)
runs grammar SPR, additive merge, and deeper enrichment on a shared Source
under a single resource budget.
For a single native TREE, `larch3 optimize` and the `optimize(...)` REPL
command run drift and enrichment in the Larch3 executable. See
[single-tree plateau runs](tools/larch3_shared/README.md#single-tree-drift-plateau-runs).

Native serial radius-best and ranked/ALL collection can opt into
`job.operation.scoring = working_fitch_scoring::affected_ancestors`.
Each scan prepares an immutable baseline mask index from its actual retained
WORK and scores trial changes along affected ancestors, including suppression,
new graft and fixed-UA costs. Full-tree scoring remains the default.
Plan one mask byte per active node/site plus metadata and simultaneous tiled
query scratch in the existing distinct SCORE budget. The dense cache fails
explicitly if its limits do not fit; it is not a whole20B memory solution.
It retires before accepted replay and on failure/cancel. Copied `report.index`
separates baseline construction, candidate work and conservative payload bounds
from the budget's observed peak. Fresh TREE parallel collection uses the same
option, sharing one index in lane0 SCORE and private query scratch per lane.
All lanes bind the exact restored baseline before dispatch; join/drain precedes
index retirement and rank publication. Build/masks count once, query work sums
across lanes, and `query_workspace_bytes` reports private scratch.

Resident ordinary complete radius/CURRENT scans and inner walks opt in with `--spr-scoring index`
or `workspace_options.radius_scoring`. The default is `full`; cached serial
rows use distinct `score_bytes` owners and reserve COUNT*SCORE, while parallel
scans retain their existing lane owners. Publication always uses ASSIGNED memory
after cache retirement. Native endpoint fanout takes its explicit
`operation.scoring` independently; scripted fanout remains defaultfull. Walks
rebuild the baseline index after each accepted move and retire it before replay.
An indexed inner walk and indexed endpoint fanout reuse one row SCORE owner in
sequence; its history appears once, on fanout when fanout is indexed. Descent,
random-trial and old anchored-session scans retain full scoring.
Optional copied fields report LAST index work and retired serial SCORE history;
parallel owner history is reported once. New budget fields enlarge report-byte
diagnostics truthfully, while scientific outputs remain identical.

The random outer optimizer samples one CURRENT tree per iteration and draws up
to one total pair-attempt budget. It imports up to A native-valid non-noop
alternatives, including ties, worse moves and duplicate topologies, then imports
the baseline last. Each call runs a bounded pipeline: I/P are1..4, A1..10 and
T1..100. Native validity and the keyed RNG stream are explicit boundaries of
this initial larch2 random-strategy port.

```text
merger_optimize_random(builder,1979,1979,12,sampling(minimum,134217728,134217728),random(2,1,10,100));
```

Use a saved random run to continue beyond four iterations with the same global
IDs, RNG stream and patience state. Begin executes one iteration; generic step
advances up to four and status reads the saved cursor. TOTAL is positive and
PATIENCE0 disables early stopping. The most recent admitted random or automatic
begin selects the cursor used by step and status.

```text
merger_optimize_random_begin(builder,1979,1979,12,sampling(minimum,134217728,134217728),random(10,0,10,100));
merger_optimize_step(builder,4);
merger_optimize_status(builder);
```

The retained optimizer can continue across fresh script submissions and `--stay`
commands after `merger_begin`:

```text
merger_optimize_begin(builder,1979,12,32,sampling(minimum,134217728,134217728),rounds(100,10,1,8192,64));
merger_optimize_status(builder);
merger_optimize_step(builder,4);
```

Saved automatic runs also accept PATIENCE0 to continue to TOTAL without early
stopping. They keep best and idle observations across chunks; disabled patience
never triggers configured drift. One-shot automatic runs retain PATIENCE1..4.

Use `rounds(all_profitable,...)` to collect every strictly profitable directed
SPR record in traversal order. This move policy is independent of source-tree
selection through `sampling(all_local,...)` or `sampling(all_uniform,...)`.
Ordinary ALL requires K=0; begin retains MAX_LEAVES as its final argument and
reports the saved policy with `max_moves=0`. ALL normal rounds support either
drift mode with the four minimum-record source modes.

```text
merger_optimize(builder,1979,12,4,sampling(minimum,134217728,134217728),rounds(all_profitable,2,2,2,8192,0));
merger_optimize_begin(builder,1979,12,0,sampling(minimum,134217728,134217728),rounds(all_profitable,100,10,2,8192,0));
```

Patience-triggered drift uses the same cursor and step/status commands:

```text
merger_optimize_drift_begin(builder,1979,12,3,sampling(minimum,134217728,134217728),rounds(4,1,1,64,3),drift(uniform,final,1,0,0,1000,1000000,1));
```

Prefix the tuple with `walk_only` to publish only accepted endpoints or
checkpoints and skip fanout. The verified baseline stays private; an attempt
that accepts no move makes no public addition.

```text
merger_optimize_drift_begin(builder,2718,4,0,sampling(minimum,134217728,134217728),rounds(all_profitable,5,1,1,64,0),drift(walk_only,uniform,final,1,0,0,1000,1000000,1));
```

The drift tuple selects uniform/weighted moves, final/checkpoints publication,
steps, per-move worsening threshold, total worsening budget, temperature in
thousandths, cooling in millionths, and attempts per patience trigger. Steps and
attempts are1..4; temperature/cooling apply to weighted selection. Sampling mode
is minimum, minimum_uniform, minimum_ua_free or minimum_ua_free_uniform.
SEED, SOURCE and CAP also configure drift; native
callers can still supply independent full policies. Drift scans the whole sampled
CURRENT tree, so CAP must fit that neighborhood and endpoint fanout even when
ordinary iterations select a small clade. Status reports the stored policy;
step preserves pending resume, global IDs and the configured total window.

Begin executes one iteration; step executes up to four. Read `terminal` before
stepping again. A new admitted begin restarts the saved run on the current DAG.

Sampling modes `rf_minsum` and `rf_maxsum` minimize or maximize summed RF against
the physical trees represented by CURRENT. Their `_uniform` variants sample
optimal physical completions uniformly; ordinary variants choose locally among
optimal edges. RF eligibility and natural signed scores are exact, with explicit
count/range overflow errors. These modes require unique nonempty scalar leaf
identities and retain the SPR working-tree restrictions. One-shot optimization
supports COUNT1..4; begin uses one sample and RF drift is disabled. Signed output
keeps original whole-sample observations, strict initial/refresh preparation and
fresh Fitch scores separate. Patience follows the original RF observation through
proper-clade extraction and refresh.

`minimum_ua_free` and `minimum_ua_free_uniform` exclude records on edges parented
by the actual UA from the sampling objective and ordinary patience. They retain
those records, UA genomes and full fixed-UA Fitch scoring. Initial, refresh and
drift sampling share this policy; drift entry and post-change gates still use
full parsimony. Reports distinguish the selected sampling minimum from the full
minimum, raw selected records and fresh Fitch score. The full minimum is derived
from the existing DP, without another snapshot or cost table.

The tuple specifies seed/start/minimum leaves, sampling mode/source/tree byte
limits, then total iterations/patience/stages/pair cap/maximum leaves. Bounds0/0
select the whole tree; positive bounds enable clade selection, with actual whole
or no-eligible fallback reported. Each iteration starts from one CURRENT tree;
each stage keeps at most one eligible SPR alternative. `--workers` supplies its scoring lanes.
The initial CURRENT sampling/Fitch stage still processes the whole tree, so its
search and memory limits must fit that tree even when the selected clade is small.
Access/emission policies remain explicit, for example
`--fitch-genome-access stream-bulk --fitch-emission journal`.
`--workers 4 --fitch-verify-lanes 4` additionally splits exact verification of each initial
CURRENT tree and actual whole-tree refresh into site tiles on the existing
executor. The default1 retains the previous serial path. Each advertised lane
reserves its own `--score-bytes` limit; one scratch group is reused across rows
and refreshes. More lanes trade memory and cursor setup for parallel work.
Verification still checks all payloads, leaves, ancestral states and endpoint
mutations. Invalid candidates use deterministic tile/local errors followed by
per-node/per-edge cardinality errors; their first offset can differ from serial.
`--workers 4 --fitch-emission journal --fitch-generate-lanes 4` also splits
initial/refresh generation into private tile journals. The coordinator assembles
one canonical output and then runs exact verification. Generation defaults1;
parallel generation requires explicit journal emission. Generation and verification
join separately and reuse one scratch group sized to their larger lane count,
so enabling both at4 reserves four private score limits. The journal entry cap
applies to the combined actual transitions. Conservative private journal capacities
can sum above that cap, bounded by source endpoint counts and private memory limits.
In one frozen real10k bulk/journal observation, verification1→4 reduced the
optimizer call from1.432s to.934s and verification from.734s to.244s, with identical
output bytes. Process RSS rose from51,408 to73,884KiB. See [RESULTS.md](RESULTS.md)
for the exact workload, memory reservations and limitations.

Read-only status/publication preserve the cursor. Other DAG mutations can make it
stale; begin a new run to continue from the changed DAG. Only scalar progress
survives between calls; private trees, workspaces and workers retire after a call.
Older campaign notes below retain their original scopes.

App85 adds native-only `workspace::walk_merger_checkpoints`: sample/init once,
verify/ingest baselines FIRST, then join one continued step per active row and
freshly verify ALL eligible total+UA endpoints before ordered level ingestion.
It retains every accepted checkpoint, reusing one assigned output per row;
earlier PUBLIC levels survive later failures. Publish/retire explicitly.
Scripts and final-only APIs remain unchanged. All five runtime scopes PASS;
ordinal3 counts ONCE after final review/scoped clean closure PASS at3/10. See [App85 results](RESULTS.md#eighty-fifth-campaign-every-accepted-checkpoint-merge-back).

App84 adds native-only `job.continuation.enabled=true`: after each joined segment,
reset status to pending and reuse the SAME working/source/id/move seed/fixed budget.
RNG, known endpoint and committed spend persist; work/counts remain segment-local.
Keep source frozen and owners alive; reserve full advertised history. Continuation
reset starts a new trajectory. Disabled is the old path, scripts are unchanged,
and this primitive alone performs no checkpoint merge-back. All five runtime scopes PASS;
independent final review/scoped clean closure PASS at2/10. See [App84 results](RESULTS.md#eighty-fourth-campaign-joined-native-walk-continuation).

App83 exposes the existing typed walk through a concrete nested literal:

```text
merger_walk_budgeted(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,budget(STEPS,THRESHOLD,BUDGET));
```

All nine numeric roles accept checked expressions/earlier submission constants;
COUNT/STEPS=1..4 and radius/cap are positive. Selection precedes the finite
per-trajectory committed-worsening budget check; improvements never refund it.
Publish explicitly. Existing neutral commands/wires remain unchanged. Release
retry14/14 and FIRST Debug/ASan/UBSan/TSan10/10 each PASS; final coordinated
review/scoped clean closure PASS at1/10 under the active ten-campaign goal.
See [App83 results](RESULTS.md#eighty-third-campaign-budgeted-retained-walk-scripting).

App82 introduced a typed retained `workspace::walk_merger` overload
accepting the native walk options by copied value. It reuses the same minimum-
sampling/baseline-FIRST/joined-walk/final-assignment transaction, with independent
worsening budgets per trajectory and no new script command, flag, output slot
or implicit final publication. The old scalar neutral overload/wires stay intact.

All six remaining command families now use whole syntax and independent meaning
rules. The legacy splitter/acceptance/policy fallback is physically removed;
ACTIVE whole-command bootstrap fallback is ZERO. `begin` stages nine original
arguments within the eight-capture limit. This does NOT mean every numeric
primary/binding/scientific handler or compiler frontend is fully grammar-ported.
Release53/53 now passes with all41 new CLI children after one retained TEST-only
key-count oracle repair, with production unchanged/no rebuild between runtime
attempts. FIRST Debug/ASan/UBSan/TSan each pass44/44, retained native science/
source-free checks pass and native jobs are drained. Independent final review and
scoped clean/drained closure PASS; FINAL ordinal5 counts ONCE at5/5 and the SAME
goal is COMPLETE, with no sixth campaign started. See [App82 results](RESULTS.md#eighty-second-campaign-typed-retained-budgeted-walks-and-final-command-migration).

App81 implements an API-first SPR walk policy with explicit per-move
acceptance threshold and cumulative committed-worsening budget, both default0.
Uniform selection precedes the remaining-budget check; a blocked draw stops
successfully without committing or claiming convergence. No new resident
command/flag exposed this policy at that closure, and enlarged native report records may
change physical allocation-byte observations.

`sample`, `sample_batch`, `extract` and `extract_many` now compose ORIGINAL
argument ranges using real closed grammarlets, whole role productions and
separate meaning rules. Full checked expressions, constants, old actions/wires
remain; SIX richer command families still used bootstrap fallback at that closure. Release43/43
passes after two preserved TEST-only fixes; FIRST Debug/ASan/UBSan/TSan34/34
each PASS and native jobs are drained. Native four-job functional checks agree
across P1/P4, not a timing-win claim. Independent final review/scoped clean-drained
closure PASS; ordinal4 is COMPLETE and counted ONCE at ACTIVE4/5. App82 was
unselected then. See [App81 results](RESULTS.md#eighty-first-campaign-budgeted-worsening-and-original-range-command-grammars).

App80 implements opt-in `merger_add_prepared(M,INPUT0..3)` through the
existing retained merger: prepare unique immutable handles, join the complete
batch, then import EVERY occurrence in order. It creates no implicit output or
snapshot; donors may be dropped after the call and explicit publication remains
separate. Seven nonnumeric control families now use whole syntax and separate
semantic rules, leaving ten active numeric/rich bootstrap families at that closure. Existing
serial defaults and old actions/wires stay unchanged.

FIRST Release34/34 and Debug/ASan/UBSan/TSan25/25 each pass without failure/retry;
the FIRST finite pair and author/independent packet reviews pass with identical
source-free outputs. Prepared ingestion is slower overall and uses more RSS in
this observation; serial remains default. Independent current-document reviews
and scoped clean/drained closure pass; ordinal3 counts once at ACTIVE3/5. No complete grammar
conversion is claimed. See [App80 results](RESULTS.md#eightieth-campaign-retained-prepared-ingestion-and-control-grammars).

App79 is implemented/source-reviewed and all five affected runtime scopes
pass; FIRST finite comparison, independent reviews and scoped clean/drained
closure pass. Ordinal2 is counted once at2/5 under
the SAME ACTIVE goal.
`merge_prepared(OUT,INPUT0[,INPUT1[,INPUT2[,INPUT3]]])` exposes private preparation
and ordered SERIAL canonical import, deduplicating exact source handles only
within the synchronous call. Old `merge` stays serial/default. Old `merge` and
`fitch` plus the new command now use whole syntax and separate semantic rules;
17 active legacy command families remained in the bootstrap fallback at that closure.

FIRST Release28/28 and Debug/ASan/UBSan/TSan19/19 each pass. The three FIRST finite
children enrich the DAG with distinct trees and match final bytes, but preparedP4
is slower overall and uses more RSS than serialP1. The test-compile collision and its
TEST-only repair are retained; source-review test corrections were not failed
runs. See [App79 results](RESULTS.md#seventy-ninth-campaign-opt-in-resident-prepared-merge).
The serial default remains unchanged.

App78 is COMPLETE, ordinal1/5 under the C46–50/larch78–82 authorization;
the SAME goal stayed ACTIVE for four further campaigns at that closure.
Private whole-DAG preparation projects/checks immutable borrowed sources in the
existing typed executor; ordered import keeps the canonical suffix SERIAL.
Sources/stores must outlive preparation, imports and joins. The five existing
`load`/`stats`/`save`/`drop`/`validate` families now use whole syntax productions
and separate semantic rules, with unchanged actions/wires;19 legacy families
remained in the bootstrap fallback at that closure.

Release attempt2 passes25/25; Debug/ASan/UBSan/TSan FIRST15/15 each. Independent
source review and targeted dependency checks pass; initial compile/test-compile,
accounting-oracle and stale-build failures remain recorded. Three FIRST finite children preserve
identical science/bytes over repeated imports of ONE real DAG; preparedP4 is
slower overall and uses more RSS than serialP1, so serial stays default. See
[App78 results](RESULTS.md#seventy-eighth-campaign-private-merge-preparation-and-five-command-grammars).
This is neither complete grammar conversion nor parallel canonical merging.

## Development target

Larch3 targets **full larch2 feature parity except all ML and NN features**.
ML/NN model-based scoring, sampling modes, edge penalties, models, training and
inference, including larch2's `ml`/`thrifty` negative-log-likelihood modes and
aliases, will NOT be ported. Parity means scientific behavior and
usable workflows, not copying larch2's implementation, dependencies or exact CLI;
today's bounded SPR/Fitch/merge kernels do not yet establish that parity.

The ordered priorities are **merging → optimizer → sampling → analysis →
FASTA/Newick/VCF**. Remaining scope includes systematic non-ML optimizer
policies, objective-based and globally uniform/diverse sampling, represented/
optimal-tree counts and score/RF distributions/trimming, and complete input/
variant-application workflows. Performance remains a development target
throughout, using libogi, explicit lifetimes/budgets, useful parallelism and
equivalent-work runtime/memory measurements toward 20B and larger datasets.

Novel optimization algorithms are deferred **until non-ML parity is reached**,
not abandoned. See the [current roadmap](PLAN.md#current-direction--full-non-ml-larch2-feature-parity).
The completed five-campaign goal remains closed. A separately authorized TEN-
campaign continuation starts at Campaign63 below, now10/10 complete; the
shared ckit ledger owns counting. The roadmap does not claim these missing
features are implemented. Campaign71 verification/final reviews/scoped closure
PASS, counted ONCE at9/10. Campaign72 now implements bounded repeated complete
radius-best descent; runtime/technical/FIRST finite and author/nonauthor packet
checks, final documentation review and scoped clean/drained closure PASS.
Ordinal10 is counted ONCE and the SAME goal is COMPLETE at10/10.

The FIVE-campaign authorization covers C41–45/larch73–77, COMPLETE5/5;
Campaign77 execution/evaluation/reviews and final-document review/scoped
clean/drained closure PASS. No sixth scope is selected.
Campaign73 is COMPLETE and counted ONCE. The actual command
`spr_min_feedback(joined,source,1979,3,2,20,3,2);` runs count1..4 trajectories
over1..2 private feedback rounds, IDs `round*count+i`, then publishes ONE owned
merged result. Each round samples a canonical minimum-record source, verifies
and ingests all Fitch baselines FIRST, reuses their output budgets for complete
descent, and ingests freshly assigned endpoints only after strict commits.
No intermediate graph slots or public merge prefixes escape on failure.
Baseline-first differs from larch2's alternative-first order; this is bounded
workflow progress, not full optimizer parity. Independent C++/actual CLI proofs
establish17N/26E/17M with represented costs2/4/5/8. All five qualifying profiles
pass (Release55, Debug/ASan/UBSan/TSan25 each), with earlier focused/CLI/host
test-only failures retained. Technical/host checks and finite attempt2, the FIRST
COMPLETE functional P1/P4 pair, PASS; the first checker failure is retained.
Author/nonauthor packet audits, final documentation review and scoped clean/drained
closure PASS at1/5; the SAME goal stays ACTIVE for four further campaigns.
See [current evidence](RESULTS.md#seventy-third-campaign-private-baseline-first-minimum-descent-feedback).

Campaign74 now adds `spr_min_collect(joined,source,1979,3,3,28,2,1);`:
complete fixed-baseline profitable-move ranking and verified private merge-back.
Every scan trial and ranked reconstruction rolls back; K counts move records,
not unique topologies or committed descent epochs. The same baseline produces
both score2 and score3 alternatives, yielding19N/31E/20M and represented costs
2/3/4/5/8 on the independent fixture. One final DAG escapes, never private
intermediate prefixes. All five affected24-test profiles, root host8/8,
corrected actual CLI five methods/30 children and FIRST finite pair PASS;
earlier test-only duplicate-count/path errors remain retained. The tiny
functional P1/P4 observation is not a scaling/allocator/timing win or full
optimizer parity. Technical/original-packet/final-document reviews and scoped
clean/drained closure PASS; ordinal2 counted ONCE at2/5. No next scope is selected.
See [Campaign74 evidence](RESULTS.md#seventy-fourth-campaign-complete-ranked-profitable-move-merge-back).

Campaign75 adds `merger_collect(grow,1979,0,3,3,28,2);` on the CURRENT retained
merger: begin once/drop BASE, collect again from the enriched minimum2 DAG,
then explicitly publish. No second MERGE owner, public slot or implicit final
snapshot is acquired. Failures preserve accepted PUBLIC prefixes rather than
promise ALL/NONE rollback. All five21-test scopes, first host7/7, actual CLI
five methods/25 children and FIRST tiny functional pair PASS; technical/original-
packet/final-document reviews and scoped clean/drained closure PASS.
Ordinal3 counted ONCE at3/5 at that historical closure.
See [Campaign75 evidence](RESULTS.md#seventy-fifth-campaign-ranked-collection-into-the-retained-merger).

Campaign76 adds explicit `merger_collect_neutral(grow,1979,3,3,3,28,2);`.
Strict defaults/old99-key reports stay unchanged; the new100-key summary echoes
nonworsening mode1. Equal-score records stay ties, not profitable moves/commits.
Two new optimal topologies enrich the retained fixture to23N/41E/22M and three
minimum choices. All five final25-test profiles, first CLI5methods/26children,
old75+new76 host15/15 and FIRST functional pair/both packet audits PASS.
Earlier focused TEST-only cap assertions remain preserved. Tiny P1/P4 timings
are not scaling/allocator/biology rankings or full optimizer parity.
Ordinal4 is counted ONCE at4/5 after final review/closure. Neutral walks were only
an unselected follow-up at that closure; Campaign77 records their later selection.
See [Campaign76 evidence](RESULTS.md#seventy-sixth-campaign-opt-in-nonworsening-retained-collection).

Campaign77 adds `merger_walk_neutral(grow,1979,2718,3,3,3,32,2);`: separately
seeded uniform nonworsening choices on each CURRENT topology, not frozen-baseline
topK selection. Complete scans precede every draw/commit; required final Fitch
verifies and ingests only each accepted trajectory's final endpoint. The actual
tiny fixture gives six neutral commits, two revisits and one NEW endpoint:
21N/36E/21M, not guaranteed gain/novelty/convergence. All five full28-test profiles,
corrected actual CLI5methods/27children, mocked22/22 and FIRST finite pair/both
packet audits PASS; earlier focused TEST-only failures remain preserved.
Ordinal5 is counted ONCE5/5 after final review/closure; the SAME goal is COMPLETE,
and no sixth campaign has started.
See [Campaign77 evidence](RESULTS.md#seventy-seventh-campaign-evolving-uniform-nonworsening-walk).

Large measurement artifacts are stored outside Git in the sibling
`../ogi-phylo-results` directory. See the [evidence storage policy](results/README.md)
and [checksum index](results/ARCHIVE.tsv); small summaries/test logs remain tracked.

This repository is becoming **larch3**, a resident phylogenetic workbench.
The `larch3` executable adds the bounded interactive workflow below; the repository
name, existing `ogi-phylo` pipeline targets and their scientific features remain
available. Its resident commands now sample owned trees and drive the existing
bounded retained anchored/whole-tree SPR and Fitch kernels. This is not
arbitrary-DAG SPR, a new optimizer algorithm or a general scientific scripting
language.

Campaign40 adds explicit ordered named-graph merging into one independent
result. All90 Release tests and nine focused tests in each Debug/sanitizer
profile pass. Two real10k controls merge three identical input topologies in
about0.11s each, with exact live direct comparisons, replay and post-input-drop
ownership checks; this is SERIAL execution, not enrichment or an allocator
ranking. Tiny independent tests establish actual8-node/10-edge DAG choices.
Independent packet/final documentation reviews and coordinated handoff pass.
See [Campaign40 results](RESULTS.md#fortieth-campaign-explicit-owned-named-graph-merge),
the [compact evidence summary](results/campaign40-summary.json) and
[its completed plan](PLAN.md#campaign40-explicit-owned-named-graph-merge).
Campaign39's parallel Fitch outputs, Campaign38's native save/projected reload
and Campaign37's copied inventory/name reuse remain historical evidence in
[RESULTS.md](RESULTS.md).

Campaign41 adds one-shot owned sampling batches from a named DAG. All92 Release
tests, ten focused tests in four Debug/sanitizer profiles and four real10k runs
pass independent source/evidence/final documentation review; coordinated handoff
is complete. Four-tree batch
time is~142–146ms atP1/~42ms atP4 in these single observations, not a statistical
or allocator ranking. See [current results](RESULTS.md#forty-first-campaign-owned-one-shot-sampling-batches)
and [current plan](PLAN.md#campaign41-owned-one-shot-sampling-batches).
The coordinated C9 consumer adds real generated effective-token
grammarlets without changing larch3's two-rule command architecture.

Campaign42 adds bounded owned multi-input retained-SPR followed by verified
Fitch assignment. All94 Release tests and11 focused tests in each Debug/
sanitizer profile and first four-child evaluation pass, as do independent
packet/documentation reviews. Coordinated handoff is complete.
See [results](RESULTS.md#forty-second-campaign-owned-multi-input-retained-spr)
and [the current plan](PLAN.md#campaign42-owned-multi-input-retained-spr).

Campaign43 adds selectable streamed assigned-tree Fitch projection and exact
verification, alongside a tiny explicit two-round resident feedback check.
Implementation/source `02ea95f` passes98/98 Release tests and16/16 focused checks
in each Debug/ASan/UBSan/TSan profile, including native, feedback and CLI checks.
The first eight finite point/stream measurements pass. Streamed publication
takes~10.5–10.6s atP1/~3.18–3.22s atP4 versus point~34.8–36.5s/~11.0–11.2s
in these single observations, with exact outputs and additional budgeted cursor
memory. Independent final evidence reviews pass; coordinated handoff is
complete, with1/10 umbrella campaigns complete and the goal still ACTIVE. See
[the completed plan](PLAN.md#campaign43-streamed-final-fitch-and-verification) and
[current verification](RESULTS.md#forty-third-campaign-streamed-assigned-fitch-and-exact-verification).

Campaign44 implements optional one-pass sparse-journal Fitch emission while
keeping two-pass emission and point projection as defaults. All100 Release tests
and17 focused checks in each Debug/ASan/UBSan/TSan profile pass. The first
four-child paired packet passes independent audit with exact full outputs.
For four-job streamed batches, two-pass→journal wall times are9.871→7.402s
(chain P1),2.898→2.170s (chain P4),10.574→7.431s (CDRA P1) and2.932→2.177s
(CDRA P4). These are single paired observations, not statistical evidence or
an allocator ranking. See [the compact summary](results/campaign44-summary.json).
Independent final documentation review and coordinated closure pass; the umbrella
remains ACTIVE and the shared ledger owns counting. Candidate verification now
dominates journal assignment, motivating Campaign45 below. See
[the completed plan](PLAN.md#campaign44-one-pass-sparse-fitch-emission) and
[the emission policy](#assigned-tree-emission-policy).

Campaign45 implements opt-in sparse-event candidate verification on the same
exact Fitch DP and full semantics. Independent source/test/adapter/tool reviews
pass, as do Release101/101, all four focused18/18 profiles, the first finite
paired measurements and independent packet audit. Four-job stream→events
batch times are7.456→6.257s chain/P1 and2.188→1.834s/P4; CDRA7.701→6.365s
and2.252→1.887s. These single ordered observations are not statistics or an
allocator ranking. Independent final documentation review and coordinated closure
pass; the umbrella stays ACTIVE and the ledger owns counting. See [the summary](results/campaign45-summary.json),
[the completed plan](PLAN.md#campaign45-sparse-event-exact-fitch-verification) and
[the event policy](#sparse-event-candidate-verification).
Companion C13 terminal-if/else work belongs to ckit-c/MIR, not the larch3 command
language or its dependencies.

Campaign46 implements optional bulk reference-gap source-leaf projection at
source `aaed02c`. All102 Release tests and19 focused checks in each Debug/ASan/
UBSan/TSan profile pass. The first four-child paired packet passes with exact
full outputs: four-job events→bulk batches take6.459→5.391s chain/P1 and
1.906→1.598s/P4; CDRA6.835→5.488s and1.914→1.600s. These single ordered
observations show~16–20% lower batch walls here, not a statistical guarantee or
allocator ranking. Full science, DP/cursor/event work, user-copy counts and
retained output-current charges remain unchanged. See
[the compact summary](results/campaign46-summary.json),
[the completed plan](PLAN.md#campaign46-bulk-reference-gap-leaf-projection) and
[the bulk policy](#bulk-reference-gap-leaf-projection).
Independent actual-packet/final documentation reviews pass; Campaign46 is
complete and the shared ledger records clean-drained closure. The umbrella is ACTIVE.
Companion C14's one explicit i32 input belongs to ckit-c/MIR, not larch3's
language or dependencies.

Campaign47 implements checked u64 constant `+`, `-`, `*` and grouping in every
numeric command argument through the existing typed interpreter, at source
`a15c7f1`. The first six checks, full103-test Release and thirteen focused checks
in each Debug/ASan/UBSan/TSan profile pass, including numeric/full-feedback and
real-CLI integration. The isolated command-TU build/restoration checks also pass.
The first four-child expression-sampling packet passes with exact canonical
parameters, source/direct-output comparisons, replay/drop and cleanup checks.
Independent final packet/documentation reviews pass; Campaign47 is complete
and the shared ledger records clean-drained closure. The umbrella is ACTIVE. See
[the compact summary](results/campaign47-summary.json),
[the completed plan](PLAN.md#campaign47-checked-numeric-command-expressions)
and [the expression contract](#checked-numeric-command-expressions).
Fitch defaults are unchanged. Companion C15's uniform multiple builtin-i32
parameters remain separate C/MIR work, not a larch3 dependency.

Campaign48 implements source-local immutable numeric constants and explicit
whole-file script submission, preserving default linewise scripts and the REPL.
All105 Release tests and fifteen focused checks in each Debug/ASan/UBSan/TSan
profile pass, along with restored8/8 checks and independent isolated-build/source
restoration audits. The first four-child constants packet passes independent
actual-packet audit. Summary/final-documentation reviews pass and Campaign48
is complete; scoped clean closure/counting are recorded in the active shared ledger.
See [the current plan](PLAN.md#campaign48-source-local-numeric-constant-recipes)
and [constant recipes](#source-local-constants-and-file-submissions).
There are no persistent interactive bindings or new compiler/MIR dependency.
Companion C16's checked signed `/` and `%`, runtime guards and lazy evaluation
remain separate C/MIR work. Release/production qualification remains deferred.

Campaign49 implements source-local typed path aliases and silent check-only file
submissions at source `39b548e`, preserving the same22-binding/read24 bounds and
two-rule frontend. All106 Release tests and sixteen focused checks in each
Debug/ASan/UBSan/TSan profile pass, as do restored9/9 checks and independent
profile/cost/source-restoration audits. The first four-child combined-recipe
packet and independent packet/summary/final-documentation reviews pass.
Campaign49 and scoped clean-drained closure are complete; the umbrella remains
ACTIVE at7/10. See
[the current plan](PLAN.md#campaign49-typed-path-aliases-and-pure-script-checking)
and [typed constant recipes](#source-local-constants-and-file-submissions).

Campaign50 implements explicit setup-file→resident-stdin continuation with
`--stay` at source `674eefe`. All109 Release tests and eighteen focused checks in
each Debug/ASan/UBSan/TSan profile pass, as do restored7/7 checks and isolated
cost/restoration controls. The first eight-process paired CLI workflow passes
with48 matching projected PBs, source preservation, one load and cleanup.
Independent packet/summary/final-documentation reviews pass; Campaign50 and
scoped clean-drained closure are complete. The umbrella remains ACTIVE at8/10. See
[the current plan](PLAN.md)
and [resident continuation](#setup-script-to-resident-stdin).

Campaign51 implements explicit exact validation of1..4 resident graphs at source
`68a7d7f`, parallel ACROSS graph jobs while each existing validator stays serial.
All113 Release tests and twenty-one focused checks in each Debug/ASan/UBSan/TSan
profile pass, as do restored22/22 checks and source/cost/restoration reviews.
The first four-child resident-validation packet, independent packet/
summary/final-documentation reviews and scoped closure pass. Run9 is complete;
at that handoff the previous umbrella remained ACTIVE for its final campaign.
See [the current plan](PLAN.md) and
[semantic validation](#explicit-semantic-validation).

Campaign52 implements independently owned bounded clade extraction with an
explicit `anchored_fragment` kind. Initial source `56a2218` passes four native
checks; compatibility correction `b3560ed` adds explicit external-boundary
payload export without weakening default guards or fragment restrictions.
Targeted12 compatibility checks and the final two native checks pass, as do
source/test reviews. Corrected source passes all116 Release tests,33 unique
Debug checks across two executions and25 focused checks in each sanitizer
profile. Three private cost probes, exact restoration/restored26 checks and the
FIRST four-child clade workflow pass. Independent actual-packet/summary/final
documentation reviews and scoped clean closure pass. The authorized umbrella
is complete at10/10; no eleventh campaign started under that authorization.
See [the current plan](PLAN.md) and
[clade extraction](#independently-owned-clade-extraction). Companion C20 compiler
checks are separate evidence, not validation of this phylogenetic feature.

Campaign53 implements fragment-local fixed-boundary Fitch under a NEW five-
campaign authorization, ACTIVE at1/5 complete. Existing `fitch` now accepts
fragments and preserves `anchored_fragment` PER INPUT/OUTPUT, including mixed,
repeated and empty-UA cases; the other eight fragment-source bans remain.
Independent source/native/CLI/host/profile/cost reviews pass. Coupled source
`8223562` passes all119 Release tests and27 focused checks in each Debug/
ASan/UBSan/TSan profile, with exact restoration/restored28 checks. The FIRST
four-child fragment-Fitch workflow passes. Independent packet/summary/final-
documentation reviews and scoped coordinated closure pass, completing1/5.
C21's five compiler profiles pass separately, not as application science proof.
See [the current plan](PLAN.md) and [resident Fitch](#owned-resident-fitch-batches).

Campaign54 implements explicit shared-atlas multi-extraction at source
`ebc988b`. Independent production/native-source-ABA/CLI/host reviews pass, as
do full Release122/122, thirty focused checks in each Debug/sanitizer profile
and isolated costs/exact-restoration audits. The corrected eligible CLI run
passes three groups/33 tiny children, of which16 are the success matrix. The
FIRST four-child packet passes19 commands/50 response lines per child, with
one atlas and independent survivors after all five input drops. Independent
packet/summary/final-documentation reviews and scoped coordinated closure pass;
the same umbrella stays ACTIVE at2/5. See
[the current results](RESULTS.md#fifty-fourth-campaign-bounded-shared-atlas-multi-extraction)
and [multi-extraction](#shared-atlas-multi-extraction).

Campaign55 implements fragment-local SPR at source `2c7a67c`, preserving the
actual fixed UA and `anchored_fragment` PER REQUEST, including mixed, repeated,
Fitch-assigned and re-SPR inputs. No native kernel, API, command schema, RNG or
search policy changes. Independent source/native/CLI/host reviews pass;
the declared Release scope passes87/87 and each focused profile passes29/29.
The FIRST four-child workflow passes24 valid trials/27 queries EACH with
0 accepted/2 ties/22 worse, and independent source-free survivors. Whole CLI
time is203.50–281.51ms; nested SPR time83.62–137.81ms. These are single unmatched
observations, not a guaranteed speedup or biological improvement. Final
packet/summary/documentation reviews and clean closure PASS; the same
umbrella remains ACTIVE at3/5 complete. See
[current results](RESULTS.md#fifty-fifth-campaign-fragment-local-fixed-ua-spr)
and [owned SPR](#owned-multi-input-retained-spr).

Campaign56 implements checked `merge_clade` publication at source `4ac831c`:
the original complete parent PLUS a complete substituted variant, not a
destructive graft or fragment-kind conversion. Independent source/native/CLI/
host reviews pass; Release89/89 and all four focused31/31 profiles pass.
The first child's successful run exposed an overlapping-timer SUM error in
the HOST checker; the original failed packet stays. Reviewed host-only
correction and a fresh four-configuration attempt2 pass, with SERIAL bridge
88.53–93.42ms inside297.49–367.34ms whole-process observations. Final original-
packet/summary/docs reviews and scoped clean-drained closure PASS; the same
umbrella stays ACTIVE at4/5 complete. See
[checked clade publication](#checked-clade-to-whole-dag-publication) and
[current evidence](RESULTS.md#fifty-sixth-campaign-checked-clade-to-whole-dag-publication).

Campaign57 implements bounded `merge_clades`: one original parent plus one to
three INDEPENDENT complete variants share one atlas/bound merger/snapshot.
Source `9a05773`, grammar `707c6d7` and tests/host `7bb283b` pass independent
reviews; new native checks,27 tiny CLI processes, Release91/91 and each
focused33/33 profile pass. FIRST four-child packet passes35 commands/134
responses each, with three independent additions but ONE atlas/bind/snapshot.
Serial batch97.58–109.67ms nests inside326.67–391.68ms whole CLI. Independent
original-packet, final summary/docs reviews and scoped clean-drained closure
PASS; the five-campaign umbrella is5/5 complete, with no sixth campaign
authorized. See
[shared-owner transactions](#shared-owner-clade-merge-transactions) and
[current evidence](RESULTS.md#fifty-seventh-campaign-bounded-shared-owner-clade-merge-transaction).

Campaign58 adds checked `merge_clades_into`: one or two frozen-parent variants
plus an explicit accumulated BASE DAG, with ONE snapshot instead of the
two-command control's intermediate graph and second snapshot. All merge work
remains serial, including requestedP4. The declared35-check affected profiles
pass; a retained first acquisition exposed an old atlas timing-boundary defect,
repaired without changing the exact checker, then six relevant checks pass in
all five profiles. Fresh SAME-recipe8/8 evaluation passes, observing merge
pipeline186.90–198.09ms control versus111.50–118.64ms fused and tracked copies
2,770,596→1,503,966B. These are single fresh pairs, not statistics or an
allocator/biology claim. Independent original-packet/technical/final-doc reviews
and clean-drained closure pass. The NEW five-campaign
umbrella is1/5 complete; the same goal continues with the next campaign.
See [fused accumulation](#fused-clade-accumulation) and
[current results](RESULTS.md#fifty-eighth-campaign-fused-clade-accumulation).

Campaign59 implements native proper-subset context enrichment and described
numeric precedence. Source review, all five affected43/43 profiles, the fresh
drained12-case native confirmation and independent technical/evidence audit pass.
Final documentation review and clean-drained closure pass; ordinal2 is counted
ONCE,2/5 complete under the same active goal. See
[native context enrichment](#native-proper-subset-context-enrichment) and
[current evidence](RESULTS.md#fifty-ninth-campaign-native-proper-subset-context-enrichment).

Campaign60 implements checked resident `merge_fragment` plus its whole described
syntax and separately described predecessor-dependent semantics. One BASE and
one proper-subset anchored fragment share one merger/snapshot/owned result,
without a controller reservation. Source review, all five affected37/37 profiles
and the FIRST frozen real10k four-child pipeline pass. The original Release
36/37 and focused test-only ownership-oracle failures are retained; no production
repair was needed. Native merge totals74.49–79.63ms include local fragment
attempts2.34–2.54ms and snapshots37.50–39.83ms, all SERIAL1. Independent original-
packet/final-documentation reviews and coordinated clean-drained closure PASS.
Campaign60 is COMPLETE; ordinal3 is counted ONCE,3/5 under the SAME active goal,
which continues to ordinal4. See [resident fragment enrichment](#resident-fragment-context-enrichment)
and [verification status](RESULTS.md#sixtieth-campaign-resident-fragment-context-composition).

Campaign61 implements ordered `merge_fragments` for1..3 explicit fragments with
one BASE/owner/snapshot. Independent source reviews and all five39/39 profiles
pass, as does the FIRST frozen eight-child real10k comparison without failure/
retry. Observed merge82.31–85.04ms batch versus231.89–245.36ms summed singles
comes with copies1,266,630 versus3,799,890B and snapshots1 versus3. One fresh
pair/configuration is not statistics, allocator ranking, within-merge scaling
or new trees; this recipe's native owner peaks are equal across arms. No app
failure or production repair occurred. Independent original-packet/final-
documentation reviews and scoped clean-drained closure PASS.
Campaign61 is COMPLETE; ordinal4 is counted ONCE,4/5 under the SAME active goal.
See [ordered fragment batches](#ordered-fragment-context-batches) and
[current status](RESULTS.md#sixty-first-campaign-ordered-fragment-context-batching).

Campaign62 implements distinct `merge_fragments_final`: all1..3 local fragments
stage before any root matches one final context prefix. Independent native/
resident/grammar/test/host source reviews, all five affected43/43 profiles and
the FIRST frozen eight-child comparison pass without native failure/retry.
BOTH arms have one owner/snapshot/equal quotas/copies/allocations/peaks; observed
ordered83.55–85.31ms versus final82.41–85.66ms is one pair/configuration, not a
statistical speed/allocator/parallelism claim. Independent original-packet/final-
documentation reviews and scoped clean-drained closure PASS. Campaign62 is
COMPLETE; ordinal5 is counted ONCE, completing the SAME five-campaign umbrella
at5/5. No sixth campaign is planned or started. See
[request-final contexts](#request-final-context-fragment-reconciliation) and
[current status](RESULTS.md#sixty-second-campaign-request-final-context-reconciliation).

Campaign63 implements direct `merge_subdag(DEST,BASE,DONOR,SOURCE_EDGE)` for a
closed descendant DAG selected by one real-parent runtime edge. Full DONOR
semantic validation precedes use of its cached parent boundary; all local
alternatives/shared descendants are ingested once without an intermediate
fragment graph. All five affected46/46 profiles and the FIRST frozen two-child
chain/P1 workflow comparison pass without runtime failure/retry. Tiny independent
literal DAG tests establish the stronger alternative/shared-record/boundary
science. Reference preparation+merge146.124ms versus direct93.033ms avoids parent/
fragment materialization here, although merge ALONE is84.642ms versus93.033ms.
This single pair is not statistics, an allocator/DAG-scaling result or a universal
peak claim: direct's native merger peak is30,032B HIGHER. Status is COMPLETE,
ordinal1 of the NEW ten-campaign run counted ONCE,1/10 complete.
Independent packet/final-documentation reviews and clean/drained closure PASS;
this is not full merging parity or DAG optimizer support. See
[direct DAG merge-back](#direct-selected-dag-context-merge-back) and
[current verification](RESULTS.md#sixty-third-campaign-direct-selected-dag-context-merge-back).

Campaign64 implements request-final `merge_subdags_final`: stage1..3 selected
DAGs before attaching any root, reusing full validation only for identical
immutable DONOR pointers within ONE call. Tiny exact A-before-B prerequisite
DAG tests and actual five-group/37-process CLI pass. All five affected49/49
profiles and the FIRST frozen two-child comparison pass, retaining the original
OLD HELP capture-size TEST failure/repair with production unchanged. Three-
singular pipeline261.726ms versus final batch92.751ms includes validation/
snapshot3→1 and removed intermediates, not equal kernel work; selection itself
is slightly slower and largest native owner peak is unchanged. ONE chain/P1
pair is not statistics, allocator/DAG-scaling or parallelism proof. Status is
COMPLETE after reviewed scoped clean/drained closure, ordinal2 counted ONCE,
now2/10 complete. See
[multi-DONOR final contexts](#request-final-multi-donor-dag-contexts) and
[current verification](RESULTS.md#sixty-fourth-campaign-request-final-multi-donor-dag-merge-back).

Campaign65 implements one retained source-free merger builder and historical-
root backfill into later contexts. Native/CLI/resident source reviews and all
five affected58/58 profiles pass; the two original TEST observation failures/repairs remain
recorded, with production unchanged. Exact17N/32E/38M continuation science is now
executed, not merely proposed. FIRST frozen chain/P1 pair also passes: retained
workflow193.102ms versus248.262ms control with three snapshots/validations in BOTH
and BASE1 versus3; RSS is slightly HIGHER, not a memory win. Independent original-
packet/technical audit, final-documentation review and scoped clean/drained closure
PASS; COMPLETE, ordinal3 counted ONCE,3/10 complete. See
[retained builders](#retained-merger-builders-and-historical-contexts) and
[current verification](RESULTS.md#sixty-fifth-campaign-retained-root-intents-and-historical-backfill).

Campaign66 implements OPTIONAL owner-local prepared snapshot layouts through
`merger_publish_prepared`, leaving ordinary publication uncached. Layout IDs
belong to MERGE, stamp BOTH canonical node/edge counts and read live weights;
every output still gets fresh storage/genome transfer/finalization/full validation.
Independent production/test/CLI/host source reviews and all five FIRST65/65
profiles PASS: R18.35/D39.43/A75.66/U48.89/T191.00s, without failure/repair or
source change. Independent technical audit and FIRST frozen equal-three-
publication real10k pair PASS: snapshot123.800→96.748ms, workflow201.265→184.472ms.
Retained merger peak rises531,960B and RSS rises236KiB; this is NOT a memory win
or statistical/general-DAG/allocator result. Independent original-packet audit
PASS; final-documentation review/scoped clean-drained closure PASS. COMPLETE,
ordinal4 counted ONCE, now4/10. See
[prepared publication](#optional-prepared-merger-publication) and
[current verification](RESULTS.md#sixty-sixth-campaign-optional-owner-local-prepared-snapshots).

Campaign67 implements `merger_add(BUILDER,SOURCE)`: complete ordinary DAGs can
join the SAME retained owner as selected fragments, without a transient output.
Native ordinary mutation-projection/cache authority is unchanged; source-free
ownership, historical-root backfill and prepared-plan invalidation compose with
the existing builder. Independent source/tests/host reviews and FIRST affected
ALL five FIRST69/69 profiles PASS R17.75/D37.67/A78.69/U55.21/T187.43s. First
acquisition failed its checker after a successful native child; that packet is
preserved. Checker-only correction permits distinct attempt2, the FIRST COMPLETE
pair, to PASS. Real SPR/Fitch feedback merges into13300N/13301E/17090M with
source-free retained publication. Merge95.219→96.815ms is NOT a speed win;
independent original-packet/final-documentation reviews and scoped clean-drained
closure PASS. COMPLETE, ordinal5 counted ONCE at5/10. See [whole-DAG ingestion](#whole-dag-ingestion-in-a-retained-builder)
and [current verification](RESULTS.md#sixty-seventh-campaign-retained-whole-dag-ingestion).

Campaign68 implements explicit retained staging of compact anchored TREE outputs
through `merger_stage_fragment`. All five FIRST72/72 profiles, the FIRST finite
pair and independent technical/original-packet audits PASS. Source-free handoff
works; retained merge is slightly slower here, not an ingestion speedup.
Final nine-document review/scoped clean-drained closure PASS; ordinal6 counted
ONCE at6/10 complete under the SAME active goal.
See [usage](#retained-compact-anchored-tree-handoff) and the authoritative
[Campaign68 results](RESULTS.md#sixty-eighth-campaign-retained-compact-anchored-tree-handoff).

Campaign69 adds `sample_min_many(PREFIX,SOURCE,SEED,START,COUNT)` and native
`minimum_mutation_plan`/resident `sample_min_trees`. It minimizes STORED mutation
records, including UA edges, not float weights, allele counts or a new Fitch
optimum. Equal optimal edges tie locally uniformly, not uniformly over whole
optimal trees. The new three numbers are decimal uint64 literals; existing
`sample`/`sample_batch` syntax, uniform RNG and response schemas stay unchanged.
One controller-owned cost table serves1..4 joined private output owners; actual
source boundary/full verification/atomic publication/source-free ownership remain.
Qualifying five31/31 profiles and technical review PASS; early uninstrumented
profile runs are explicitly nonqualifying. Finite attempt3 is the FIRST checker-
complete P1/P4 pair after two preserved checker-only failures, not a first-run
claim. The genuine DAG minimum17051 is attained by all three outputs; command
129.525→54.674ms is one observation, not a universal speed/allocator ranking.
Original-packet audits, final-documentation review and scoped clean/drained
closure PASS; ordinal7 counted ONCE,7/10.
See [authoritative results](RESULTS.md#sixty-ninth-campaign-explicit-minimum-mutation-dag-sampling).

Campaign70 supports native minimum-policy source views and fused
`spr_min_many(PREFIX,SOURCE,SAMPLE_SEED,SPR_SEED,START,COUNT,TRIALS)`.
The five numbers are decimal uint64 literals; COUNT1..4/TRIALS1..8, with distinct
selection/search seeds. One executor selects verified views, initializes private
working topologies, retires views/DP, then performs existing retained random SPR
and REQUIRED final Fitch assignment/full owned verification. The source DAG
outlives working borrowers; final outputs survive its drop. No named view owner
or intermediate owned sample graph; old commands/schemas stay unchanged.
All five FIRST39/39 scopes, technical review/FIRST finite pair/packet audits PASS;
final-documentation review/scoped clean-drained closure PASS, counted ONCE8/10.
Intermediate23.9MB owners/12.4MB copies become1.28MB temporary views here; final
Fitch/copies remain and measured whole-workflow time is essentially flat.
Controller peak sums are not high-water comparisons; see the authoritative
[Campaign70 results](RESULTS.md#seventieth-campaign-minimum-source-views-into-retained-spr).

Campaign71 implements bounded complete radius-best search through
`spr_min_best_many(PREFIX,SOURCE,SAMPLE_SEED,START,COUNT,RADIUS,PAIR_CAP)`.
Minimum STORED-record selection feeds private working trees; search then ranks
unit-cost Fitch scores, not edge weights or stored mutation counts. It scans
the entire prescribed lateral neighborhood, rolls back each candidate, and
only then replays a strict best move, ties by `(src,dst)`. `PAIR_CAP` includes
invalid/no-op pairs; an improving but incomplete prefix is FAILURE, never a
published best result. Complete no-improvement is successful work. REQUIRED
fresh Fitch assignment/full verification precedes all-or-none publication;
final independent outputs survive source drop.

The five numbers are decimal uint64 literals, COUNT1..4 and positive radius/cap
with checked ID/journal/history arithmetic. Ordinary complete DAG/tree sources
are accepted; explicit anchored fragments are not. Search caps apply to selected
views, not all alternative DAG nodes. Reports expose aggregate scan/winner facts
and98/29/139-key summary/view/job schemas, no random RNG/trials or resident
candidate journal. Native callers retain the full ordered candidate span.
Source/test reviews and first production build PASS, but FIRST focused execution
finds a TEST-only baseline-UA prediction error: deterministic Fitch chooses
total2/UA1, not the planned2/UA0; the actual winner remains1/UA0. First failure
receipts are preserved; reviewed TEST-only `02976e5` then focused4/4 and FIRST
host9/9 PASS without production changes. All five FIRST broader43/43-check
scopes PASS, then the FIRST frozen tiny P1/P4 pair completes three trajectories
per child with24 pairs/12 scored/15 queries/3 commits. Compact6 mutation records
become3 independently assigned records; source-free validators PASS before
full release to MAIN192B. This is a tiny functional observation, not a scaling
rank. Original-packet author/nonauthor audits, final documentation review and
scoped closure PASS. Campaign71 is COMPLETE, counted ONCE at9/10; this is partial optimizer
parity, not complete larch2 policy coverage. See the
[Campaign71 results](RESULTS.md#seventy-first-campaign-bounded-complete-radius-best-spr).

Campaign72 adds
`spr_min_descent_many(PREFIX,SOURCE,SAMPLE_SEED,START,COUNT,RADIUS,PAIR_CAP,MAX_EPOCHS)`.
It repeats complete radius-best epochs on ONE private working tree, selecting
the minimum source view/initializing ONCE and assigning/validating the final
owned graph ONCE. A complete no-improvement epoch alone establishes convergence.
An epoch limit immediately after an improvement is successful bounded progress,
not a local-optimum claim. A later native failure retains prior private commits
and the current baseline; resident failure still discards ALL staged outputs.
Explicit `baseline_scored`/`score_known` distinguish a known zero score from an
unscored failure. The candidate journal is reused; native callers retain full
epoch reports, while copied resident/CLI99/29/175-key rows expose aggregates
plus LAST only, never variable epoch/candidate rows or borrowed report pointers.

Six decimal uint64 literals, COUNT1..4 and positive radius/cap/epoch bounds use
separate whole syntax/semantic descriptions and checked journal/history spans.
The independent two-site fixture reaches4→3→2→terminal with39 queries,
36 candidate rollbacks/two winner commits; compact stale ancestors still encode5
records and REQUIRED final assignment produces2. A genuine alternative DAG has
stored costs5 versus8, distinct from initial Fitch4. Source-free final outputs,
quotas, aliases, partial failures and once-only command effects have independent
tests. FIRST focused execution retains a TEST-only protobuf-label oracle failure;
reviewed `b2ea03d` corrects only expected absent labels, then focused3/3 PASS.
FIRST actual CLI four methods/23 children, FIRST host8/8, FIRST broad Release
46/46 and focused Debug/ASan/UBSan/TSan15/15 each PASS. Scoped strict flags and
actual object/ELF audit PASS. FIRST frozen tiny chain P1/P4 pair PASS: each child
finishes three trajectories/nine epochs/six commits, score sum12→6 and six assigned
records versus15 compact records. Across the pair, six source-free validators and
full cleanup PASS. Operation7.314338→3.724845ms is ONE functional observation, not scaling.
Author/nonauthor packet audits PASS all102 cells/823 source identities with no
repair/rerun. Final documentation review and scoped clean/drained closure PASS,
so ordinal10 is counted ONCE and the SAME goal is COMPLETE at10/10.
This is partial optimizer parity, not full larch2 policy coverage or
a scaling result. See [Campaign72 results](RESULTS.md#seventy-second-campaign-bounded-repeated-complete-radius-best-descent).

## Larch3 resident workspace

Load a native DAG once, then inspect it repeatedly without reloading:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_SCAN_FOR_MODULES=OFF -DLARCH3_BUILD_REFERENCE=OFF
cmake --build build --target larch3 -j2
build/larch3
```

```text
larch3> load(main, "/data/native.pb");
larch3> objects;
larch3> stats(main);
larch3> stats(main);
larch3> help;
larch3> quit;
```

The grammar retains `load(NAME, "PATH")`, `stats(NAME)`, `help` and `quit`, and
includes these workspace/scientific commands:

```text
const NAME = EXPR;
const NAME = "PATH";
save(NAME, "PATH");
sample(TREE, DAG, SEED, ID);
sample_batch(PREFIX, DAG, SEED, START, COUNT);
fitch(PREFIX, TREE0[, TREE1[, TREE2[, TREE3]]]);
spr(PREFIX, SEED, START, TRIALS, TREE0[, TREE1[, TREE2[, TREE3]]]);
spr_min_best_many(PREFIX, SOURCE, SAMPLE_SEED, START, COUNT, RADIUS, PAIR_CAP);
spr_min_descent_many(PREFIX, SOURCE, SAMPLE_SEED, START, COUNT, RADIUS, PAIR_CAP, MAX_EPOCHS);
merge(OUT, INPUT0[, INPUT1[, INPUT2[, INPUT3]]]);
merge_fragment(DEST, BASE, FRAGMENT);
merge_fragments(DEST, BASE, FRAGMENT0[, FRAGMENT1[, FRAGMENT2]]);
merge_fragments_final(DEST, BASE, FRAGMENT0[, FRAGMENT1[, FRAGMENT2]]);
merge_subdag(DEST, BASE, DONOR, SOURCE_EDGE);
merge_subdags_final(DEST, BASE, DONOR0, EDGE0[, DONOR1, EDGE1[, DONOR2, EDGE2]]);
merger_begin(BUILDER, BASE);
merger_stage(BUILDER, DONOR, EDGE);
merger_stage_fragment(BUILDER, SOURCE);
merger_add(BUILDER, SOURCE);
merger_collect(BUILDER, SAMPLE_SEED, START, COUNT, RADIUS, PAIR_CAP, MAX_MOVES);
merger_collect_neutral(BUILDER, SAMPLE_SEED, START, COUNT, RADIUS, PAIR_CAP, MAX_MOVES);
merger_walk_neutral(BUILDER, SAMPLE_SEED, MOVE_SEED, START, COUNT, RADIUS, PAIR_CAP, MAX_STEPS);
merger_publish(DEST, BUILDER);
merger_publish_prepared(DEST, BUILDER);
merger_retire(BUILDER);
merge_clade(DEST, PARENT, NODE, FRAGMENT);
merge_clades(DEST, PARENT, NODE0, FRAGMENT0[, NODE1, FRAGMENT1[, NODE2, FRAGMENT2]]);
merge_clades_into(DEST, BASE, PARENT, NODE0, FRAGMENT0[, NODE1, FRAGMENT1]);
validate(NAME0[, NAME1[, NAME2[, NAME3]]]);
extract(DEST, TREE, NODE);
extract_many(PREFIX, TREE, NODE0[, NODE1[, NODE2[, NODE3]]]);
begin(RUN, TREE, ROOT0, ROOT1, ROOT2, ROOT3, WAVES, TRIALS, SEED);
advance(RUN);
inspect(RUN);
finish(RESULT, RUN);
clades(TREE, CURSOR, MIN_LEAVES, MAX_LEAVES, SCAN, LIMIT);
retire(RUN);
drop(NAME);
objects;
objects();
```

The retained collection/walk commands accept single decimal uint64 literals,
not expressions/constants; COUNT and MAX_MOVES/MAX_STEPS are1..4. Walk sampling
and move seeds are independent. A READY builder supplies one temporary canonical
source; all walks join before final Fitch/verification and ordered endpoint adds.
PUBLIC accepted prefixes survive later failures; this is not ALL/NONE rollback.
Publish explicitly afterward: no per-step graph owner or implicit end snapshot.
Held admission is inventory (MERGE once)+source OUTPUT+controller+
COUNT×(WORKING+assigned OUTPUT), not multiplied by steps. Native CURRENT-based
admissions are distinct from that full-LIMIT reservation and process RSS.
Walk wire reports actual aggregate+LAST observations, not a full step journal.

Newlines or semicolons terminate commands outside quotes and delimiters;
an open quote or argument list requests continuation with `... ` on a terminal.
Names are identifiers of at most 63 bytes. Load/save accept a quoted path or
bare earlier path-constant name. Quoted paths use double quotes and support
`\\`, `\"`, `\n` and `\t` escapes, with at most 4,095 decoded bytes. Native
plain/gzip file loading uses the existing importer; `load(..., "-")` and
`save(..., "-")` are rejected because stdin/stdout belong to the interpreter.
Earlier expression-capable numeric command arguments accept unsigned decimal literals in
`0..18446744073709551615`, earlier numeric constants, binary `+`, `-`, `*`
and grouping parentheses;
leading zeros remain decimal. Every intermediate is checked, with no unary
signs, assignment, division, hex, exponents or fractions. Existing literal commands
remain valid. Numeric CLI options keep their existing literal-decimal syntax;
expression support is for command arguments, not executable options. EOF exits
cleanly unless a command is unfinished. The workspace holds at most 16 named
graphs plus one retained search; graph/run names share an occupied-name check.

The same typed dispatcher runs scripts and stdin input; no subprocess CLI
pipeline or MIR is involved. For example, save these commands as `inspect.l3`:

```text
load(main, "/data/native.pb");
objects;
stats(main);
stats(main);
quit;
```

```sh
build/larch3 --script inspect.l3
printf 'help; quit;\n' | build/larch3 --script -
build/larch3 --storage cdra --workers 4 --memory-bytes 2147483648 \
  --parser-bytes 16777216 --max-source-bytes 1048576 \
  --max-input-bytes 1099511627776 --script inspect.l3
```

Without `--script`, stdin is the REPL; prompts appear only on a terminal.
Scripts and piped input stop at the first error. Terminal sessions report the
error and accept another submission. A script failure reports the number of
committed commands: earlier effects are not rolled back, and later commands do
not execute. A failed new load preserves existing objects. Output is flushed at
each committed command boundary: an output failure after sampling, advancing,
finishing, Fitch/merge publication, successful saving, retirement or graph drop still reports that command
as committed and retains its effects. A successfully prepared inventory page is one committed
command even if printing its summary or rows fails; later commands do not execute.
The same committed-observation rule applies to `objects` output failures.

Ckit grammarlet refiners produce effect-free syntax and typed-command facts.
Only complete, validated submissions reach application dispatch. Re-refinement
or replay cannot execute an accepted submission twice; deliberately entering the
same command again is a new request. Loaded graphs outlive retired command
source/parse storage. Graph/run handles are workspace-local and generation-
checked; command facts never retain borrowed graph/projection pointers.

### Checked numeric command expressions

Arithmetic is available in ALL existing numeric argument positions: seeds/IDs,
counts, roots, waves/trials and clade-page bounds. Object names stay literal;
numeric expressions can use earlier numeric constants, and load/save path
positions additionally accept a bare earlier path-constant name.
For example, after loading `main`:

```text
sample_batch(trees, main, (2000-20)-1, 3*4, 2+2);
```

This is the same request as literal seed1979, start12 and count4. Multiplication
binds tighter than addition/subtraction; binary operators are left-associative.
Every literal and EVERY evaluated intermediate must fit u64. There is no wrap,
algebraic rescue or short-circuit: `1-2+1` fails at the first subtraction, and
`0*(18446744073709551615+1)` fails inside the group. Unary `+`/`-`, mutable variables,
division, function calls and implicit multiplication are unsupported.
Existing command-specific domains apply AFTER evaluation, including COUNT,
WAVES/TRIALS, MIN/MAX bounds and checked START+job-count ranges. Literal range
errors point to the literal, arithmetic errors to the operator and domain errors
to the whole argument. Syntax/arithmetic/expression-limit/domain failures retain
the existing malformed-command classification and perform no graph work.

Each numeric expression admits at most32 meaningful tokens and grouping depth8,
excluding the surrounding command parentheses. Literals, constant identifiers, operators and grouping
parentheses count; newlines do not. Valid expressions have odd token counts:
31 fits this nominal cap, while the next valid size33 exceeds it. Existing
submission/command/parse-memory limits still apply. There is no extra global
command-token cap, copied command-token array, AST owner or arithmetic API.

Campaign59 makes precedence executable shared grammar data: `+/-/*` token
productions, precedence and left associativity live in syntax descriptions;
separate semantic bindings select checked native add/subtract/multiply leaves.
Both syntax-only recognition and semantic evaluation use the same bounded ckit
engine. A <=32-entry meaningful-to-raw ordinal map preserves newlines and exact
operator spans, while parenthesized operands recursively use that same engine.
No token/depth/fact/rule capacity increases; native operand parsing, arithmetic
policy and general command syntax remain, so this is not full grammar coverage.

The same two pure live refiners still produce sixteen-word, pointer-free facts
for the twenty-one scientific verbs. Syntax splits at most the existing nine top-level
arguments and checks expression structure WITHOUT conversion or folding. Each
existing numeric syntax word packs a checked-u32 begin/end raw-token range;
semantic refinement reads that source-dependent fact, evaluates it and replaces
the same word with its u64 value. Raw newlines and exact source indices survive;
seven numeric `begin` arguments and mixed-name `spr` keep their old layouts.
Workspace dispatch, canonical numeric responses, publication boundaries and
source/graph ownership remain unchanged. No MIR or generic language framework
is introduced.

An open nested expression remains `NeedInput` until its command closes; appending
to an UNCONSUMED submission can reuse unaffected closed-prefix regions while
completing the unfinished tail. It does not edit previously executed effects.
`command_frontend::begin` starts a NEW submission: identical source may reuse
facts but starts fresh effects; changed whole-source replacement conservatively
retires all old parse regions, not only the changed expression. There is no
public middle-edit API. No-op refinement and replay are different from explicit
resubmission. Consumed successful/failed/output-error submissions never re-fold,
reprint or re-execute against replacement names; source retirement does not
destroy independently owned graphs. The language's retained-search
`begin(RUN,TREE,...)` remains a separate scientific command, not that frontend reset API.

The first finite C47 workload executes the actual typed command
`sample_batch(out,source,2000-21,3*4,2+2);`, resolving seed1979/start12/count4 and
IDs12..15. Its real10k input is a TREE with ZERO choices/RNG draws, so four owned
outputs are not topology diversity; independent tiny choice-rich DAG tests own
the scientific/RNG proof. Full live source/direct comparisons, consumed replay,
stale source handles after drop, surviving private outputs and final zero-current
cleanup all pass. Large direct controls share sampler kernels, not an independent
large biological oracle.

Native four-tree batch times are140.284/40.761ms for chain P1/P4 and
138.466/39.151ms for CDRA P1/P4. Whole-child process walls are~0.414/0.316s and
~0.419/0.314s respectively, INCLUDING separate direct controls, proof and cleanup.
Pool1/4 describes requested/prepared workers, not observed overlap or simultaneous
CPU execution. Frontend setup/refinement is not isolated arithmetic/parse cost;
these single observations are not a literal-versus-expression timing comparison,
speedup claim or allocator ranking. See the linked compact packet summary.

### Source-local constants and file submissions

`const NAME = EXPR;` defines an immutable u64 value; `const NAME = "PATH";`
defines a quoted-path value. A sole bare identifier, such as `const input=data;`,
infers either type from an earlier declaration. Grouping and arithmetic remain
numeric-only: there is no concatenation, general string expression or coercion.
Bindings are visible only later in the SAME submission. Names are case-sensitive
identifiers of at most63 bytes, in a separate namespace from named graphs/runs.
Both types share ONE22-declaration limit. Every declaration, including unused
ones, is validated. Duplicate definitions, self/forward/missing references and
assignment reject; there is no shadowing or implicit workspace lookup. Existing
checked arithmetic/domain rules still apply. A path in numeric arithmetic or a
numeric constant in a path position reports the actual identifier USE span.
Declarations produce no output and do not increment `committed_commands`;
declaration-only and empty submissions succeed with0 scientific effects.

Use `--script-mode submission --script recipe.l3` for a file whose lines share
constants. For example:

```text
const seed = 2000-(20+1);
const start = 3*4;
const count = 2+2;
const data = "/data/native.pb";
const input = data;
const output = "/data/new-sample.pb";
load(main, input);
sample_batch(trees, main, seed, start, count);
save(trees_0, output);
objects;
quit;
```

The existing path decoder remains authoritative: backslash/quote/`n`/`t`
escapes, no empty/NUL/invalid escape and at most4095 decoded bytes. Bad literals
report their whole quoted definition span, even when unused. Generic `"-"`
constants are valid, but load rejects literal/aliased `-` at runtime; save rejects
it during semantic refinement at its argument span. Literal paths remain valid.

The default `--script-mode lines` and existing REPL/piped input are unchanged:
constants do NOT survive separately executed lines/submissions, though multiple
declarations/commands can share one line. An open grouped expression continues
the same submission; an ungrouped newline terminates a declaration. Starting a
new frontend submission retires its source bindings, not independently owned
workspace graphs. There are no includes, persistent variables or procedure engine.

Submission mode requires an explicit nonempty file path, not stdin `-`. Missing,
duplicate or invalid mode options and misuse reject before opening that file,
independently of option order. A private4096-byte reader feeds existing
`begin`/`append`, then performs ONE whole-file refine/dispatch; it introduces no
second syntax parser or unbounded file buffer. The WHOLE file shares existing
defaults:1MiB source,256 owners,32768 tokens and16MiB parser memory. For a nonempty
file missing its last newline, ONE counted newline is appended inside the source
cap, even after a final semicolon; empty/already-newline-terminated files add none.

All bytes are read and refined, including text after `quit`. Read/cap/incomplete/
syntax/constant failure anywhere prevents ALL application effects, including an
earlier valid `load`. Once whole-file refinement succeeds, runtime or output
failure retains the exact earlier committed command prefix; this is not a
transactional rollback. A valid `quit` still stops dispatch. The public
`run_stream` API retains its line-oriented behavior.

To check a complete file without running any command:

```sh
build/larch3 --check --script-mode submission --script recipe.l3
```

`--check` takes no value and requires explicit file-submission mode and a
nonempty/non-`-` script path. Misuse or duplicate flags reject before opening the
script. It reuses the SAME bounded reader, counted EOF newline and refinement,
then skips dispatch: success exits0 with empty stdout, no prompt and no
application effects, even for `load`, `save`, `objects` or `quit`. Syntax,
constants and numeric domains are checked throughout the file, including after
`quit`. This is NOT a runtime dry-run: graph names/collisions, referenced files
or protobuf contents, graph eligibility/SPR geometry and runtime budgets are
not checked. Parser/resource/read errors still fail with0 committed commands.

The same two rules and two sixteen-word facts per owner carry the bindings.
Each semantic record observes its immediate predecessor's SEMANTIC fact as a
completed-prefix certificate, then follows full-generation constant-owner links
in word14. An absent producer record BLOCKS; it is not a completed negative
lookup. Source-anchored full name bytes establish equality, not hashes alone.
The bound22 declarations is the existing24-read budget minus own syntax and
immediate predecessor; repeated reads deduplicate across all expressions.
Normal records forward the nearest constant, so binding lookup skips intervening
commands; finding the immediate predecessor still scans bounded source order.
Const semantic tag15 distinguishes u64/path; numeric count5/value6 remain, while
path records clear them and use spans3/4 plus the original literal's FULL
slot32/generation32 owner7. Aliases flatten this anchor without replacing the
previous-binding link14. Load/save normalize into the same3/4/7 path layout.
Before older literal bytes are borrowed, a tracked semantic read observes their
generation-qualified owner; that origin is another of the SAME22 earlier
declarations, so deduplication stays within24 reads. Direct current literals
depend on their own syntax, never their not-yet-produced semantic fact. Dispatch
decodes the graph-owned anchor into the existing4096-byte local buffer before
I/O; no decoded pointer survives in a workspace or binding. Whole-source
replacement retires these anchors, unconsumed append retains valid closed
prefixes, and consumed success/failure replay never resolves replacement paths
or repeats I/O. No public binding API, binding table, injected context facts or
extra rules/facts are added. Prefix closure is
source-ordered and may add real blocked/retry/storage work, not predicted counts.
The coarse carver skips separators/newlines when no owner has started, so public
empty/separator-only input has zero raw owners. Defensive empty-record forwarding
does not manufacture such owners.

#### Campaign49 verification status

At source `39b548e`, all106 Release tests pass143.74s; sixteen focused checks
pass in each Debug/ASan/UBSan/TSan profile (14.84/28.89/20.91/75.31s).
Restored checks pass9/9 in4.95s. Independent profile/build-cost/exact-source
restoration audit passes. The command-TU probe takes2.486870716s/86,324KiB
maximum-child RSS (one TU+archive ONLY); the CLI takes0.544820695s/75,532KiB
(one TU+link). Both use one admitted job, drained/warm conditions and exclude
configuration—not clean-project or runtime parsing costs.

The existing sampling trio's new `path-constants` mode owns one actual source
containing path/numeric declarations, `load(source,input)` and `sample_batch`.
It commits TWO commands together, unlike the old literal/expression/numeric-
constant modes' separately loaded source and one-command batch. Its new
31-column aggregate schema labels combined submission prepare/dispatch/replay
phases and omits nonexistent isolated resident-load time; old three modes and
job/lifecycle schemas remain unchanged. The new driver's controls pre-import a
separate reference before dispatch, compare the full resident source after
dispatch/replay, and preserve direct/output/drop/cleanup proofs.

The first four-native-child packet passes. All four configurations observe226
source bytes, seven regions, twenty rule callbacks and8,041,540 parser graph
live=peak bytes, with reused=invalidated0. All seven fields remain unchanged on
consumed replay. This is graph-owned arena footprint, not incremental path/
lookup cost, process RSS or this mode's separate192-byte wrapper-budget peak.
Native four-output batch times are143.098/41.270ms for chain P1/P4 and
145.246/41.978ms for CDRA P1/P4. Combined load+sample dispatch takes
171.598/70.046ms and175.004/72.255ms respectively. These single observations
are not isolated load timing, a paired literal comparison, a parsing speedup,
observed worker overlap or an allocator ranking. Tiny actual CLI file/check
tests are separate from this native full-source API workload; check mode is not
an acquired child. Independent packet/summary/final-documentation reviews pass;
Campaign49 and scoped clean-drained closure are complete at7/10.

#### Campaign48 verification status

All105 Release and fifteen focused checks in each Debug/sanitizer profile pass;
restored targeted checks pass8/8 in4.61s. The isolated command-TU rebuild takes
2.343244278s/84,188KiB maximum-child RSS (one TU+archive only); the CLI probe takes
0.587884134s/76,344KiB (one TU+one link). Each uses one admitted job, drained/warm
conditions and excludes configuration—not a clean-project or runtime parse cost.
Independent exact-source restoration audit passes.

All four native constants configurations observe96 source bytes, four regions,
eleven rule callbacks and8,041,540 parser live=peak bytes, with reused=invalidated0.
ALL seven fields remain identical after consumed replay. The byte observation is
the graph-owned arena footprint, not incremental constant/lookup cost, process
RSS or the driver's separate384-byte wrapper-budget peak. The96-byte source is
the native full-source API recipe, not the file reader's counted EOF newline.

Native four-output batch times are145.491/41.271ms for chain P1/P4 and
144.674/39.845ms for CDRA P1/P4. These are single observations without a paired
literal acquisition, isolated parsing/lookup cost or timing-win claim. Prepared
worker geometry is not observed CPU/job overlap. Full science/source/direct,
drop/replay and cleanup checks pass; the real TREE still has0choices/RNG draws,
while tiny choice-rich DAG tests establish the independent scientific/RNG scope.

Tiny actual CLI checks exercise whole-file submission separately from the native
full-source workload. Independent actual-packet/summary/final-documentation
reviews pass. Scoped clean closure is recorded in the shared ledger; none of
this creates persistent REPL bindings. See [the compact summary](results/campaign48-summary.json).

### Setup script to resident stdin

Use `--stay` to execute one whole setup file, then continue on stdin in the SAME
workspace. For example, save this as `setup.l3` without a final `quit`:

```text
const data = "/data/native.pb";
load(main, data);
```

```sh
build/larch3 --stay --script-mode submission --script setup.l3
```

After the load, `objects;`, `stats(main);`, sampling and other existing commands
operate on the retained graph. Prompts appear only when stdin is a terminal;
piped stdin uses the same linewise dispatcher without prompts. The setup file
uses the existing whole-file source/parser limits and counted EOF newline.
`--stay` is valueless, requires explicit submission mode and a nonempty/non-`-`
script path, and excludes `--check`. Duplicates/misuse reject before file open,
independently of option order. Old script, check-only and REPL modes are unchanged.

The setup stream closes before stdin begins. Setup read/refinement/runtime/
output failure, close failure or a genuine setup `quit` prevents ALL stdin
execution; earlier committed setup effects are not rolled back. As before, the
whole setup file is refined even after `quit`, so an invalid suffix cannot hide.
Successful handoff reuses the same workspace/frontend. Its first stdin
submission retires setup facts and numeric/path bindings, even on immediate EOF,
but graph/run/result owners and their checked handles survive without reload or
graph copying. `data` above is therefore unavailable in subsequent stdin
submissions; `main` remains a graph name. This adds no persistent variables,
nested file execution or general scripting environment.

Stopped diagnostics count committed commands across setup and stdin; declarations
remain zero-count. A setup load plus one successful stdin `stats`, followed by
a failure, reports `committed_commands=2`. Native `run_stream` has one trailing
defaulted `uint64_t committed_prefix=0`, used ONLY for this diagnostic baseline;
old calls and default0 formatting remain unchanged. Its checked sum never wraps:
an unrepresentable total reports `committed_commands=overflow` with exact
`prior_committed_commands` and `stream_committed_commands` components. This adds
no input/admission cap and changes no dispatch or interactive recovery behavior.

At source `674eefe`, all109 Release tests pass152.85s and eighteen focused checks
pass in each Debug/ASan/UBSan/TSan profile; restored checks pass7/7 in1.81s.
One-job, drained/warm command-TU cost is2.659419619s/86,584KiB maximum-child RSS
(one TU+archive), and CLI cost is0.590755519s/76,416KiB (one TU+link), with exact
source restoration. The first real CLI packet runs eight paired processes over
chain/CDRA×P1P4: all48 projected PBs and recorded work match, sources remain
unchanged, each workflow loads once and cleanup passes. This is actual file→stdin
workflow evidence, not a new scientific kernel, independent biological oracle
or performance/production-readiness claim. See [Campaign50 results](RESULTS.md#fiftieth-campaign-setup-file-to-resident-stdin-continuation).
Independent packet/summary/final-documentation reviews pass; Campaign50 and
scoped clean-drained closure are complete at8/10. Campaign51 implements the
recommended next explicit bounded resident semantic validation below.

### Explicit semantic validation

`validate(NAME0[, NAME1[, NAME2[, NAME3]]]);` checks1..4 existing graphs without
reloading, sampling or creating a result. All five graph kinds and repeated
inputs are allowed; names remain workspace identifiers, not numeric/path
constant substitutions. For example:

```text
validate(main);
sample_batch(trees, main, 1979, 12, 4);
validate(main, trees_0, trees_1, trees_2);
```

The existing exact `validate_semantics` checks payload, adjacency/topological
integrity, all-edge genome consistency and DAG clade leaf-set relationships.
Trees take its no-descendant-set fast path; DAGs use persistent sparse sets,
never an automatic dense fallback. Each job uses its source's ACTUAL frozen UA
genome boundary, including a nonreference assigned UA. This does not establish
merge/sample-name policy, SPR eligibility or biological optimality.
`--workers 1|4` runs independent immutable graphs across planned libogi jobs;
effective workers are bounded by input count. A SINGLE graph's validator stays
SERIAL. Repeats are new jobs, not cached observations. Worker/body-lifetime
counts do not guarantee simultaneous CPU execution, overlap or a speedup.

Validation reuses `--controller-bytes` for one transient runtime and
`--score-bytes` for EACH job's distinct private scratch budget, including repeats.
Workspace admission adds those LIMITS to ALL existing workspace reservations,
including held results and retained-run/future-output quotas. Native admission
instead counts unique source/controller CURRENT charges once, every private
LIMIT and exact aligned runtime control charges. Both use checked arithmetic
and the aggregate cap; their reported reservation values need not match and
are not RSS/address space. The resident wrapper checks workspace node/edge
bounds before work; the unchanged native validator does not newly enforce
`load_options.max_nodes/max_edges`. No source/main/private-result/run budget is
borrowed for scratch.

The const `workspace::validate_graphs` API returns a copied
`resident_validation_report`; native `validation_batch` accepts explicit caller
budgets/options. Both join/drain before returning, with scratch/controller
current charges zero. Source payload, handles, budget histories,
loads/inspections, active runs/views and object quotas stay unchanged.
Cancellation prevents pending job entry, never interrupts a started synchronous
validator or overwrites its outcome. Reports preserve completed siblings and
actual partial metrics; outer errors select the first failed request slot,
otherwise the first cancelled slot. There is no rollback/cache/result owner.

Success prints one nameless `validated` summary, then one `validation_job NAME`
row per input: copied handle/status/problem/time, six private-budget observations
and ALL15 native validation fields, AS RETURNED. These cover tree/node/edge
checks, sparse leaf-set/multiway work and genome branch/leaf/shared-subtree
skips, not reconstructed work. Total private peak differs from scratch-tagged
peak. `reserved_bytes` is the conservative workspace LIMIT plan;
`native_aggregate_reserved_bytes` and `control_bytes` expose native admission
and runtime charges.

All names resolve before any job starts. Failed batches emit no success rows,
commit no validation command and stop the suffix; native APIs still retain
joined diagnostic reports. Full success commits ONE observation before output;
the first row-write/flush failure preserves that prefix and stops later effects.
Consumed success/failure replay never reruns or reprints after source drop/name
reuse; an explicit fresh submission performs a new check. The same two pure
rules/two16-word facts now carry twenty-one scientific verbs: validation uses name
spans1..8/count15 and forwards constant environment14. `--check` checks its
syntax/identifier bounds only, not graph existence/semantics, and starts no jobs.

At source `68a7d7f`, all113 Release tests pass134.98s; twenty-one focused checks
pass in each Debug/ASan/UBSan/TSan profile (17.48/29.68/21.49/77.41s), and restored
checks pass22/22 in7.97s. Source/build-cost/exact-restoration reviews pass;
see [results and cost evidence](RESULTS.md#fifty-first-campaign-explicit-parallel-resident-validation).
The first four-child real10k packet passes all fifteen native-metric comparisons,
distinct CURRENT-versus-LIMIT admission checks and the5→5→4→0 graph lifecycle,
including validation after source drop. It exports no graphs: this establishes
reported work/ownership consistency, NOT full-byte large-source immutability,
independent biology or a speedup. Tiny tests own the stronger payload/science
proofs. Independent packet/summary/final-documentation reviews and scoped closure
pass; the shared ledger owns completed9. No production-readiness guarantee is claimed.

Campaign52 implements the recommended first-class clade extraction below, with
an explicit fragment kind and deliberately restricted boundary/export policy.

### Independently owned clade extraction

`extract(DEST, TREE, NODE);` publishes one exactly verified, unchanged complete
clade from an eligible `sampled_tree` or `fitch_tree`. `NODE` is a CURRENT
sampled-runtime index, not original `source_id`, preorder rank or leaf number;
choose it from that tree's current topology/clade inventory. Existing checked
u64 expressions/constants are accepted, but range/non-UA/eligibility checks are
runtime checks, not a static `NODE>0` rule. Singleton leaves are valid anchors.
For an eligible small tree whose real root is runtime1 and fits the local caps:

```text
extract(part, tree, 1);
validate(part);
drop(tree);
validate(part);
drop(part);
```

The source must be an ordinary reference-UA tree with one UA child, no unary
real internals, unique explicit primary sample names, finite weights and exact
semantics. Loaded/merged DAG kinds, prior fragments and nonreference-UA atlas
sources reject. Extraction preserves original reference coordinates and copied
real payloads. Output node0 is a synthetic UA owning the exact SOURCE-PARENT
genome; real nodes follow the complete source-clade DFS interval. The incoming
source edge becomes its sole UA clade0. An inherited nonreference boundary is
intentional, not a malformed ancestor to erase or rebase.

The new owner is `anchored_fragment`, even if its boundary happens to equal the
reference. C52 originally allowed only observation/validation/release; C53 adds
kind-preserving Fitch and C55 adds kind-preserving local SPR. Its CURRENT
resident operations remain restricted:

| Operation | Fragment support |
| --- | --- |
| `stats`, `objects`, `validate` | Observe/check the actual frozen boundary. |
| `fitch` (C53) | Reassign ancestors with fixed UA; EVERY fragment-derived output remains a fragment. |
| `spr` (C55) | Search locally with the actual fixed UA; EVERY fragment-derived output remains a fragment. |
| `merge_clade` / `merge_clades` / `merge_clades_into` (C56–58) | Check against an explicit eligible parent/current clade(s), optionally add a compatible complete BASE, and publish one separate complete DAG. |
| `drop`, native `workspace::clear()`/destruction | Release the independent owner. |
| `save`, both samplers, merge, `begin`, `clades`, single/batch re-extraction | Reject before effects. |

Source/atlas destruction does not invalidate the fragment. No retained anchor,
borrowed source pointer, insertion authority or reinsertion protocol survives;
independent lifetime does not make a fixed-boundary subset a complete merge or
sampling input. The checked clade-publication bridges recompute compatibility
against its explicit current parent; the fragment itself carries no anchor or
historical reinsertion authority.

EVERY extraction prepares a FRESH, FULL-SOURCE atlas under
`--controller-bytes`, even when a retained run already has a matching atlas.
This foreground preparation/extraction stays serial; P4 is not parallel clade
extraction. `--output-bytes` independently bounds the fragment, finalization
and exact verification scratch. Admission adds BOTH LIMITS to complete existing
workspace reservations, including held results and retained-run/future-output
quotas, with checked overflow/exactMAX handling. No extra seed/score/working/
merge quota is used and no source/private/run budget is borrowed. The source
obeys global workspace node/edge bounds; subtree+synthetic-UA must fit
`--max-search-nodes`, and subtree leaves must fit `--max-search-leaves`.
A small fragment therefore does NOT imply fragment-sized atlas setup cost.

`workspace::extract_clade(destination, source, node, output, report, error)`
copies borrowed destination/value inputs before resetting the report. Caller
output storage must be separate from the report and changes only on success.
The copied report carries attachment/DFS/count/boundary observations, native
atlas/extraction metrics, whole-attempt phase timings, verification status and
controller/output budget histories after cleanup. These are observations, not
borrowed anchors. Full atlas-attempt timing differs from native atlas timers;
full extraction phase timing differs from native extraction subphase timers.
Source payload, actual private source/run budgets, search counters and held
views, loads and inspections stay unchanged. Shared MAIN allocation/peak/copy
history may rise for owner wrappers, even after an admitted failure; run
aggregates that include that main budget may consequently change too.

Prestop rejects before allocation; later cancellation is checked at synchronous
phase/prepublication boundaries, never interrupts a kernel. Failure publishes
no name/owner and destroys partial output without retiring an existing run.
Success publishes ONE independent graph before ONE command commit and the first
response write. Its single `extracted DEST` line has54 copied numeric fields,
including actual output mutation/allele counts and distinct atlas/native versus
whole-attempt timing. First write/flush failure preserves the published graph
and exact committed prefix; sticky consumed replay never re-extracts against a
dropped/reused source or destination. Fresh submission is a new attempt.
The same two rules/two16-word facts use two name spans and one checked numeric
word; `--check` checks syntax/numeric domains only, not objects or clade fitness.
The implementation is isolated in `src/larch3_extract.cpp`, not an enlarged
runtime framework or new parser.

Initial four native checks pass0.34s, with earlier24-check Debug/ASan passes
(19.02/30.99s). The subsequent Release attempt reports107/116 with NINE legacy
proof-export compatibility failures: those fixed-root/anchored callers retain
their UA boundary externally. Correction `b3560ed` introduces the explicit owned
payload API below and migrates four proof callers using their actual active
anchors; old scientific assertions, maps/sidecars and PB bytes remain unchanged.
Targeted12 compatibility checks pass84.60s, and final same-count/different-content
seed plus native checks pass2/2 in0.15s. Final corrected source `b3560ed` passes
all116 Release tests in161.01s. Debug coverage is33 UNIQUE checks:29 initially,
then four omitted helpers in a separate7.37s rerun, NOT one33-test execution.
Focused ASan/UBSan/TSan each pass25/25 in35.07/21.98/81.26s. Source/test reviews
pass. Three private one-TU+archive cost probes use one drained/warm job each;
exact `b3560ed` source restoration, all relinks and restored26/26 checks pass
in8.14s. See [C52 results and scoped cost evidence](RESULTS.md#fifty-second-campaign-independently-owned-bounded-clades).

The FIRST four-child chain/CDRA×P1P4 workflow passes17 committed commands/37 response lines
per child: twelve total extracts and28 validation jobs, with5→5→3→0 graphs.
Both the loaded source AND sampled parent drop before surviving fragments are
revalidated. Fixed runtime anchors12/13/15 on this canonical dataset yield
697/994/118-node fragments with1057/1259/136 mutations and31-entry inherited
boundaries each; those IDs are not universal clade identifiers. Retained fragment
CURRENT charges total1,564,325B for chain and3,854,608B for CDRA, not quota/RSS.
Three fresh global-atlas preparations take~41–42ms versus~4.2–5.1ms for three
serial extraction calls; nested phase timers are NOT additive. These are single
workflow observations, not a timing winner, independent biology or large full-
byte source-immutability proof. Independent actual-packet/summary/final
documentation reviews and scoped clean closure pass, completing10/10.

That post-C52 recommendation is now implemented as C53 under its separately
authorized five-campaign run: fragment-local Fitch uses the already actual-UA-
aware native kernel and preserves the fragment kind. It is not an eleventh
campaign under the completed prior authorization.

### Shared-atlas multi-extraction

`extract_many(PREFIX, TREE, NODE0[, NODE1[, NODE2[, NODE3]]]);` extracts1..4
clades from ONE fresh transient full-source atlas. `PREFIX` is an identifier of
1..61 bytes; outputs are distinct `PREFIX_0` through `_3` as needed. Repeated
nodes and nested/overlapping clades are allowed, but every result owns a DISTINCT
private graph/budget. For an eligible tree with these current runtime indices:

```text
extract_many(parts, tree, 1, 2, 9, 2);
validate(parts_0, parts_1, parts_2, parts_3);
```

IDs are full checked u64 expressions/constants, not truncated u32 or original
source IDs; negatives remain unsupported and source-dependent UA/range checks
stay runtime checks. The original single `extract` API/54-field response and
behavior are unchanged. There is no automatic batching, active-run atlas
borrowing or persistent cache. Native extraction/verification bodies execute
SERIALLY; P4 is not a claim of parallel extraction.

Source eligibility, actual source-PARENT UA import, local subtree+UA/leaf caps
and fragment permissions are the SAME as single extraction. Prior/derived
fragments cannot be inputs, including empty-UA fragments. All outputs remain
`anchored_fragment` and can compose with kind-preserving Fitch/SPR/validation,
not save, merge, sampling or re-extraction. All slots/names/IDs/options and
complete admission are checked upfront: ALL workspace LIMIT reservations plus
ONE `--controller-bytes` and COUNT distinct `--output-bytes` LIMITs. After atlas
preparation, EVERY anchor/local bound is checked before ANY output wrapper is
allocated. No extra source/main/private/run scratch or hidden per-output atlas
is acquired; admitted main descriptor history may still increase.

`workspace::extract_clades(prefix, source, nodes, count, outputs[4], report, error)`
copies prefix/node inputs before report reset. Valid inputs may borrow an older
report; caller output storage is disjoint from the report. Failure leaves the
ENTIRE caller handle array unchanged and destroys ALL staged graphs, including
earlier verified siblings. Source/run views, private histories and counters stay
unchanged. Outputs publish together only after every exact verification and the
final synchronous stop gate; source-drop independence and boundaries remain.

Success commits ONE command before a22-field `extract_many PREFIX` summary and
COUNT38-field `extract_job PREFIX_i` rows. Shared source/atlas/controller metrics
appear ONCE; each job reports its actual attachment/DFS/boundary/counts,
extraction/verification stages and private budget. Unattempted/failed native
report slots are not invented successful jobs. Failure reports retain partial
work/peaks but discarded current0/no live handle. Nested phase timers are not
additive. First write/flush failure retains ALL published outputs and the exact
command prefix; consumed success/failure replay cannot rerun against replacement
names. Fresh submission is a new attempt.

The same two pure rules/two16-word facts carry two name spans1..4, dynamic numeric
count5, four checked range/value words6..9 and constant environment14. Every
numeric expression folds; private constant kind21 stays fixed while appended
command22 uses sparse candidate mask3145727. No parser/core/storage cap grows.
`--check` checks grammar/numeric domains, not objects or clade eligibility.

The initial CLI fixture wrongly kept constants across a completed physical
line; the corrected fixture keeps declarations and unfinished grouped use in
ONE submission, without a production change. Build-overlap attempt2 is retained
as INELIGIBLE orchestration evidence, not a product result; eligible attempt3
passes3 groups in0.27s. At `ebc988b`, full Release passes122/122 in137.72s;
focused Debug/ASan/UBSan/TSan each pass30/30 in42.75/113.73/63.86/225.87s.
Restored30/30 checks pass12.59s. Independent profile/cost/exact-restoration
audits pass. The private extraction probe takes2.192148243s/86,180KiB for ONE
TU+archive; command takes2.798950845s/93,120KiB for ONE TU+archive+CLI link.
Each uses one drained/warm job with exact restoration, not a cold build or
aggregate-RSS measurement. See
[C54 results and cost evidence](RESULTS.md#fifty-fourth-campaign-bounded-shared-atlas-multi-extraction).

The FIRST four-child packet passes19 commands/50 response lines EACH (200
total): four atlases, twelve extraction/verification bodies, twelve Fitch jobs
and24 validation jobs. All FIVE inputs drop before the three assigned survivors
are revalidated; inventories are8→8→3→0. Ordinary scientific/work/ownership
checks agree. Zero large exports still mean no full-payload preservation or
independent optimum proof. Whole-process observations span112.75–127.61ms;
ONE atlas takes12.998–13.829ms inside19.719–22.364ms of batch extraction.
Historical C53 used THREE atlas preparations totaling~40–42ms inside~47.5–50ms
of extraction. This is not a fresh paired comparison, statistical result or
universal win; nested timers are not additive. Independent final packet/summary/
documentation reviews and scoped coordinated closure pass, completing2/5.

### Copied workspace inventory

`objects;` and `objects()` take no arguments and list at most 16 graph rows plus
one optional retained run. Graph rows appear in physical-slot order and contain
copied names, checked handles, loaded-DAG/sampled-tree/merged-result/Fitch-tree/fragment kind,
node/edge/mutation counts and load number. The run row gives its copied
name/handle, phase and source graph handle; it does not advance the run or repeat
its scientific work.

One summary reports shared main current/LIMIT bytes, actual private-result
current/quota, unique run-owned bytes/remaining reservation, total owned/reserved,
aggregate cap and existing load/inspection counters. Main-backed rows say
`budget=main`, not an invented exclusive byte count. Only genuine private-budget
result rows include `private_owned_bytes`/`private_reserved_bytes`. Shared source
and main ownership are counted once, not repeated as each graph's allocation.
As with other resource reports, limits are not allocated bytes, RSS or virtual
address space; the separate ckit parse arena is outside these workspace totals.

The const `workspace::list_objects` API returns a fixed `workspace_snapshot`
value: bounded metadata copying, no dynamic listing storage, graph-payload walk,
inspection-counter increment, tracked graph copy, RNG/scientific mutation or
borrowed-view retirement. It works without a loaded graph or a running search.
There is no pagination, retained listing cache or background job. Copied names
and values remain readable after drop/reuse; their handles still identify the
old observation and become stale when that owner is dropped/retired. Keeping a
listing never extends any graph or run-view lifetime or copies the graph itself.

Each accepted `objects` observation commits once before its first output.
Printing stops at the first write/flush failure, preserves that command prefix
and does not execute later commands. Re-refining/replaying the consumed submission
emits neither its old listing nor a fresh changed-workspace listing, including
after an output failure. Submit `objects` again explicitly to observe current
state. Incomplete submissions still request more input without listing or effects.

### Owned sampling and retained search

`sample` publishes an independently owned, exactly verified TREE, preserving
the loaded source and its load count. Selection is deterministic for the actual
source order, seed and logical ID, and locally uniform at each reached choice;
it is not uniform over complete trees. Verification of a sampled TREE does not
guarantee anchored-SPR eligibility. `begin` additionally checks the sampled tree
and selected clades, including the existing restrictions on names/topology and
local size. An independently owned Fitch tree can also enter `begin`/`clades`,
subject to those same stronger eligibility checks. A loaded DAG or finished
merged result must be sampled first.

`begin` uses exactly four explicit non-UA roots, one group, all-wave publication
(`stride=1`), `WAVES=1..4` and `TRIALS=1..8` per anchor per wave. Roots may repeat.
They are current sampled-tree runtime indices, not original file/source IDs or
unverified indices copied from a different sample. `clades` exposes metadata for
explicit root selection; it does not select roots automatically.
For the eight-leaf choice-rich fixture in
[the native test helper](tests/larch3_science_fixture.hpp), a saved native copy
could be used as follows; roots `1,2,3,1` are specific to that fixture/sample:

```text
load(main, "/data/choice-rich.pb");
sample(tree, main, 1979, 12);
drop(main);
clades(tree, 0, 2, 8, 16, 64);
begin(search, tree, 1, 2, 3, 1, 2, 4, 2718);
advance(search);
inspect(search);
advance(search);
finish(result, search);
retire(search);
drop(tree);
stats(result);
save(result, "/new/path/result.pb");
quit;
```

Each `advance` performs one joined/drained wave on four retained local working
owners and continues their actual RNG states. It does not mutate the source.
Published variants independently embed a chosen fragment into that same frozen
source; they are not simultaneous edits to a global incumbent. Invalid preflight
does not retire the prior transient views. A valid next wave may retire its
previous projection/assigned-output views, so API callers must consume those
views first. Resident command results never extend those borrowed lifetimes.

`inspect` is read-only scientific observation, not another wave. It reports
ready/active/exhausted/failed/finalized lifecycle, planned and completed work,
trial decisions, publication prefixes, failure status and ownership/reservation
summaries. `generation` identifies the checked run handle; `source_generation`
is the separate frozen graph/science generation. Planned exhaustion is not a
runtime failure. An accepted failed wave can retain completed trials and an
exact committed publication prefix even though the command failed: these
scientific prefixes are distinct from the committed-command count.

`finish` requires at least one fully successful wave and no failed wave. It
may finish a successful early prefix before all planned waves run, but it
finalizes the run: premature/repeated finish and later advance are rejected.
The fresh named result has an independent private budget and remains owned
after run retirement or replacement. This is not save-and-continue. At most one
active or failed run exists; `begin` cannot replace it until explicit `retire`
or workspace cleanup. A finalized run may still be replaced directly: cheap
invalid preflight preserves it, but accepted replacement retires it before new
initialization. If that new initialization fails, old run handles/views are
already stale; previously loaded/sampled/result graphs remain. Occupied graph
names are never replaced.

### Clade pages and explicit retirement

`clades` accepts a checked sampled-tree or Fitch-tree handle. `CURSOR` is a raw runtime
node index in `0..N`, not an offset among eligible rows. `SCAN>0` bounds examined
node IDs, while `LIMIT=1..64` independently bounds emitted rows. Scanning stops
immediately at either bound; UA, leaf and filtered-out IDs still count toward
`examined`. Continue from the reported `next_cursor`, which follows the last
examined node, not the last emitted row. An empty nonterminal page is valid and
advances; `CURSOR=N` returns an empty completed page, while `CURSOR>N` rejects.

Rows are copied values in ascending runtime-node order: node ID, stored
`source_id` provenance, attachment parent/edge, half-open preorder interval,
subtree nodes/leaves and fragment nodes. Use `node`, not `source_id`, as a root
argument to `begin`. Only internal non-UA nodes are emitted, with inclusive
`MIN_LEAVES..MAX_LEAVES` (`MIN_LEAVES>=2`, `MAX_LEAVES>=MIN_LEAVES`), additionally
capped by `--max-search-leaves`. Fragment nodes include one synthetic UA and
must fit `--max-search-nodes`. These are structural/local-size checks, not a
promise that a random SPR trial has a valid proposal or improves the score.

Pagination bounds the scan, not whole-command setup. When a valid same-source
run atlas exists, inventory borrows it without advancing the run or retiring
its current wave views. Otherwise each page prepares one temporary atlas under
the existing main budget/source-node/edge caps, including full-source semantic,
tree/name validation and indexing; it is released before copied rows return.
Even an empty page can incur that preparation. There is no persistent inventory
cache, per-row full-source atlas or new inventory budget flag. Output separates
`prepared_nodes`/`prepared_edges`, `prepare_ns`, `reused_atlas`, bounded
`examined`/`rows` and `scan_ns`. `index_bytes` describes index payload, not total
temporary validation scratch, owner peak, RSS or virtual address space.

`retire(RUN)` discards an already joined run in any ready, active, exhausted,
failed or finalized phase. It destroys private working/search/journal/merger
owners, releases the run reservation and invalidates its handles and borrowed
views. Copy needed diagnostics before retirement. Loaded/sample/named-result
graphs, their generations, retained result quotas and the load count survive;
the same tree may start a new run without reloading. A deliberate second retire
before another run takes that name fails, while replaying the original accepted
submission cannot repeat its effect.

Retirement does not implicitly finish, snapshot, roll back or preserve unsaved
private publications. Finish a successful prefix first if a named result is
wanted. A failed search cannot finish, but can be inspected and retired from a
new REPL/typed-API submission; scripts still stop at their first failure. Cleanup
works with a stopped caller-owned cancellation token but does not reset it, and
cannot make unchanged insufficient resource limits feasible. No background
cancellation or try-catch language is implied.

### Explicit graph drop and name reuse

`drop(NAME)` removes one loaded, sampled, merged or Fitch graph from memory, freeing
its name for a later explicit `load`, `sample`, `sample_batch`, `finish`, `fitch`
or `spr`/`merge`. It does not delete
an input protobuf file, cascade to independently owned descendants, retire a run
or roll back prior commands. Run names are not graph names. The exact source of
any retained run is protected until `retire`, including ready, exhausted, failed
and finalized runs, not just an actively advancing run. A rejected protected
drop preserves the graph, run, borrowed views and counters.

Dropping a loaded or merged parent is allowed when only independent sampled
copies remain. Unrelated graph/run handles and the cumulative load counter do
not change. Only the dropped graph's handles and borrowed views expire; never
dereference an old view afterward. Reusing its name/slot issues a new checked
generation, so old handles cannot revive. Occupied names still cannot be
overwritten directly.

A main-budget graph drop reclaims its actual owned storage, but the main
`--memory-bytes` LIMIT remains reserved. Dropping any private output (batch sample,
finished, Fitch or named-merge result) also destroys its budget and releases that
result's `--output-bytes` admission quota.
This can admit another run without clearing unrelated graphs/results; it is not
a promise that process RSS falls by the released quota.

Deletion commits before its output is written. If output then fails, the graph
is already gone and later commands do not run. Replaying that old successful or
failed submission cannot drop a replacement subsequently given the same name;
a genuinely new `drop(NAME)` submission intentionally targets the current name.

All operations remain bounded and foreground-only. There are no background
jobs, arbitrary-DAG SPR, nonfinalizing run
snapshot, source evolution or new optimizer algorithm in this slice.

### Owned resident sampling batches

`sample_batch(PREFIX, DAG, SEED, START, COUNT)` prepares one named source once
and runs1..4 independent sampling/verification jobs on the existing bounded
worker pool. IDs are checked contiguous `START+i`; seed/ID/source order determine
choices independently of scheduling. Prefix1..61 bytes generates fresh names
`PREFIX_0` through `_3`, with no prefix-owned collection. Complete graph kinds
may enter subject to native sampler validation; fragments explicitly reject.
An accepted kind alone is not
anchored-SPR eligibility. Existing serial `sample` remains unchanged.

Every result is an independently owned `sampled_tree`, survives source drop and
can compose with Fitch, merge and save. The actual source-UA boundary is frozen
for preparation AND each job; this is not implicit reference-only sampling.
Native jobs join/drain before ALL outputs publish together, or ALL are discarded,
including successful siblings after a failure. Preflight/stop failure preserves
the entire caller handle array; admitted attempts may increase historical main
descriptor counters even after current charges are cleaned up.

`workspace::sample_trees` accepts a fixed four-handle output array and returns
a reset-per-attempt `resident_sample_report`: source preparation, native batch,
per-ID outcomes/science work and actual controller/output budget observations.
`workers_used` is prepared pool geometry, not observed overlapping bodies or
simultaneous CPU use. There is no within-tree parallelism or minimum-overlap
promise. Cancellation remains cooperative at existing synchronous boundaries.

Admission adds ONE transient `--controller-bytes` LIMIT and COUNT private
`--output-bytes` LIMITs to COMPLETE workspace reservations, counting main once.
Initialization scratch and joined runtime reuse that controller; each output
quota also covers sample/verification scratch. Quotas, current charges, historical
peak envelopes, virtual backing and process RSS are distinct observations.
Native batch ownership metrics precede wrapper discard and include borrowed
source-budget history; final discarded-output current is0.

Success commits ONE command before printing the summary/job rows. Output/flush
failure retains ALL results; failed sampling publishes none. Consumed successful
or failed replay never recomputes or prints fresh state after drop/name reuse.
Explicitly submitting again is a new request. This one-shot API does not transfer
the fixed-slot budgets of `sampling_session` or create a background job.

### Owned resident Fitch batches

`fitch(PREFIX, TREE0[, TREE1[, TREE2[, TREE3]]])` runs one to four independent
fixed-topology reassignment/verification jobs. `PREFIX` is an identifier of
1..61 bytes; outputs are fresh names `PREFIX_0` through `PREFIX_3` as needed,
not a prefix-owned collection. Sources may repeat and may be sampled/Fitch
trees or anchored fragments; sample loaded or merged graphs first. Native
`tree_fitch` validation uses the frozen source-UA genome, not an assumed
reference-only boundary.

Output kind is captured PER REQUEST before work: complete-tree inputs produce
new `fitch_tree` owners; fragment inputs ALWAYS produce new `anchored_fragment`
owners, even with empty UA or after repeated assignment. Mixed/repeated batches
do not apply a batch-wide kind or reinterpret a subset as a complete universe.
Topology, payload/weight bits and leaf genomes survive; ancestral genomes and
canonical edge mutations are rebuilt,
and stale Newick is cleared. This is not unchanged-source sampling validation,
an archival copy, SPR or topology optimization. Outputs survive source drops.
See [the existing Fitch contract](#fixed-topology-tree-fitch-reassignment).

With existing eligible `part` and `tree` objects, for example:

```text
fitch(assigned, part, tree, part);
objects;
validate(assigned_0, assigned_1, assigned_2);
drop(part);
```

Here outputs0/2 remain fragments and output1 is a complete Fitch tree. Each owns
a DISTINCT private output budget/genomes/payload and survives original DAG,
sampled-parent and fragment-input destruction. Inherited UA-only sites remain
active even when no local edge mutates them; UA outgoing changes contribute to
both score and `ua_score`. Fixed topology does not promise score improvement.
Fragment Fitch preserves the eight other bans in the support matrix above;
Fitch itself grants no export, rebasing, ordinary-merge or reinsertion authority;
the separate checked clade-publication bridge requires an explicit parent.

All jobs join/stop before ALL verified outputs publish together, or ALL staged
outputs are discarded, including successful siblings of a failed job. Sources,
load/inspection counters and retained-run science/views stay unchanged. Main
descriptor allocations may increase historical main allocation/peak counters,
even on an admitted failed attempt; cleanup releases current charges/quota,
not historical observations. Run aggregate accounting can reflect that shared
main budget without implying scientific mutation.

The typed `workspace::fitch_trees` accepts 1..4 explicit source/destination
requests, a fixed four-handle output array and `resident_fitch_report`. Any
failure leaves every caller handle unchanged. The reset-per-attempt report
retains native job statuses/work and budgets even when none publish. Output
`current_bytes` is measured after discard/publication; native batch ownership
metrics precede wrapper cleanup and include borrowed source-budget history.
One transient controller LIMIT is reused for serial initialization scratch
then batch runtime; each persistent output has its own `--output-bytes` LIMIT,
including DP/verification scratch. No source budget is used for query scratch.

`workers_used` reports prepared workers. `peak_active_job_lifetimes` observes
overlapping bodies after the first cancellation check through reassignment and
verification, not simultaneous CPU use or parallelism within one tree. No
minimum overlap above one entered job is promised. Cancellation is cooperative
at existing kernel/publication boundaries, not inside a synchronous DP pass.

Success commits one command before printing its summary/job rows; a response
failure retains ALL outputs. Failed batches publish none. Consumed successful
or failed replay never recomputes, prints fresh state or targets replacement
names after drop/reuse; submit explicitly again for a new attempt.

C53 changes workspace eligibility and per-input publication kind only: existing
grammar/facts, native Fitch kernel, public API/report and response schemas stay
unchanged. Complete reservations remain ALL existing workspace LIMITs plus one
controller and one output LIMIT per request. There is no new atlas/working/seed/
score/merge quota or hidden fragment-source allocation. Usual work/journal/cap/
stop failures retain all-or-none publication, including successful siblings.
Fragment geometry does not grow; ordinary whole-tree Fitch gains no new
`max_search` restriction.

C53's first CLI test wrongly expected
zero owned bytes before workspace destruction; its reviewed oracle correction
checks the actual192B main/0B private checkpoint, without changing production
behavior. At source `8223562`, coupled Release passes119/119 in137.21s;
focused Debug/ASan/UBSan/TSan each pass27/27 in18.82/35.52/23.96/86.50s.
Exact source restoration and restored28/28 checks pass9.08s. The informative
workspace probe takes4.182885184s/92,520KiB maximum-child RSS for ONE TU+archive,
one admitted job, drained/warm—not a clean-project or kernel build. See
[C53 results and cost evidence](RESULTS.md#fifty-third-campaign-fragment-local-fixed-boundary-fitch).

The FIRST four-child workflow passes21 commands/49 response lines per child
(196 total), twelve Fitch and24 validation jobs, with8→8→3→0 objects. All FIVE
inputs—the original DAG, sampled parent and three fragments—drop before the
three assigned survivors are checked again. Whole-process observations span
139.14–156.73ms; three fresh GLOBAL atlas preparations still cost~40–42ms.
Joined Fitch takes~32ms atP1/~19–21ms atP4 here, with observed job-body peak3,
NOT CPU-concurrency proof. Nested timers are not additive; no allocator,
general speedup or biological-win claim follows. This zero-export packet proves
reported work/ownership consistency, not large full-byte preservation; tiny
native tests own the independent scientific/payload proof. Packet/summary/final-
documentation reviews and scoped coordinated closure pass, completing1/5.

C54 implements C53's recommended bounded multi-extract using one transient
atlas, upfront distinct private output LIMITs and all-or-none publication above,
not a persistent cache. C55 now implements the recommended fragment-local SPR
below, preserving `anchored_fragment` PER REQUEST. Tiny controls prove strict
selection, actual-UA science and independent survival after input drops; all
eight non-SPR fragment bans remain. In the FIRST finite C55 recipe, dropping
five earlier inputs leaves896MiB reserved; controller32 plus
three working128/output128 pairs admits1696MiB below2GiB, whereas before those
drops2208MiB must reject. Reservations are not allocation or process RSS.

### Assigned-tree genome access policy

The resident executable accepts
`--fitch-genome-access point|stream|stream-events|stream-bulk`;
`point` is the default. For example:

```sh
build/larch3 --workers 4 --fitch-genome-access stream
```

The same choice is the trailing `workspace_options::genome_access` field,
using `fitch_genome_access::{point,stream,stream_events,stream_bulk}`. It propagates
through all three assigned-tree entry points: resident `fitch`, one-shot `spr` publication, and
the retained search created by `begin` (including its later assignments).
The CLI rejects unknown or missing values before opening a script; these
workspace entry points reject invalid enum values before allocation or retiring
a finalized run for replacement. Workspace options are immutable after
construction; this adds no policy-changing command or setter.

This is independent of `working_fitch_leaf_access`: retained direct-score
queries keep their stream-leaf policy, while the compact-snapshot control's
leaf-access guard stays point. Neither guard chooses the assigned-tree genome
projection policy. Existing command shapes, two effect-free refinement rules,
facts, response fields, publication boundaries and replay behavior are unchanged.
The existing native metrics embedded in resident reports carry the new counters;
the command response is not expanded into a metric ledger.

All stream modes use private sparse-genome cursors and lookahead, traversing
ascending sites across tile boundaries. Assignment has O(L) source-leaf cursor payload,
reset separately for the default count and emit passes; journal emission uses
only one assignment pass. Verification adds O(N) candidate
cursors, including the UA, alongside its source-leaf cursors. These are charged
to the existing private query/output budget, not the borrowed source; there is
no full node-by-site matrix, retained projection cache or new quota. Zero-site
streams allocate no projection cursors, but ordinary validation and other
scratch work still apply. Checked sizes, active-site/work caps, explicit private
limits and failure cleanup remain in force. Cursor scratch is released on return;
outputs own their genomes independently and do not retain cursor/source views.

Streaming does not weaken verification: full `validate_semantics`, the frozen
actual-UA boundary, canonical tie/endpoint policy, provenance, payload/weight
bits, every leaf genome and extra sparse-site rejection remain checked. All four
policies must produce the same assigned science; performance improvement is
not required. Point retains the historical projection behavior, but public
metric/job records grow to hold new observations even in point mode—this is
not a claim of zero whole-library metadata or runtime overhead.

Native `fitch_metrics::leaf_projection` covers the actual assignment passes;
`fitch_validation_metrics` separately records `leaf_projection` and
`candidate_projection`. `cells` counts logical projected cells, while
`point_lookups` counts actual point probes. For successful nonzero-site streams,
cursor initializations are2L in default two-pass assignment, L in journal
assignment, L for verification's source leaves and N for the verified candidate.
Advances include initial lookahead and EOF;
entries count records actually returned. Cursor record bytes/capacity/payload
describe explicit scratch, not allocation headers, total budget peak or RSS.
The nested `genome` work is already included once in the enclosing legacy
genome totals, including partial failures; do not add it twice. Legacy assignment
`leaf_lookups` is2LS with two-pass emission or LS with journal emission, for
every projection policy. Actual source-UA point reads and other semantic/policy
work remain separate from these projection counts.

Campaign43's large-data policy measurements use direct workspace/native APIs to
observe these nested counters, not an expanded command response. The separate
tiny feedback check uses the genuine existing typed dispatcher for two explicit
sample/SPR/merge/drop rounds; there is no script loop or new optimizer. Those
native/typed feedback checks now pass in all profiles above; finite policy
measurements and their independent packet review are complete as recorded above.

### Sparse-event candidate verification

`--fitch-genome-access stream-events` selects the native `stream_events` enum.
Source-leaf projection and assignment behave exactly like `stream`, with either
two-pass or journal emission. Only candidate comparison inside the existing
exact verifier changes:

```sh
build/larch3 --workers 4 --fitch-genome-access stream-events --fitch-emission journal
```

The same deterministic DP still visits all active node/site cells and selects
every canonical state. Instead of projecting the candidate at each such cell,
it compares each expected nonreference `(position, base)` event with that node's
private sparse lookahead, without skipping an unmatched entry. Missing, earlier,
later or wrong-base entries reject; every node, INCLUDING UA and nodes with no
expected events, must reach EOF. Mandatory full semantic validation runs first
and rejects redundant reference-valued sparse entries. Payload/text/weight,
every-leaf equality, actual-UA boundary, canonical mutations/ties and raw
extra-site checks remain complete. This is not a sparse DP, reduced semantic
validation, certificate, source cache or replacement verifier.

`candidate_projection.cells` still counts logical processed cells: N*S on
success, or the actual prefix on failure, not a precharged total. New native
`event_comparisons` counts attempted expected nonreference candidate comparisons,
including failed or missing expected events; final EOF guards are excluded.
On success it equals the total sparse entries across candidate nodes. Zero in
point/ordinary-stream/source-leaf roles means that counter is unused, not that
verification was skipped. Active sites can exist with zero expected events;
the full DP and final EOF checks still run.

Successful `stream` and `stream-events` use the same leaf/candidate cursor
initializations, advances, returned entries, cursor payload and genome traversal
work. The new mode removes per-cell candidate projection/comparison work, not
the DP or sparse traversal itself. It adds no cursor storage or node-by-site
matrix beyond `stream`; all scratch uses the same explicit private budget,
caps and cleanup. Zero-site queries allocate no projection cursors and still
perform semantic/canonical/extra-site checks. The new scalar observation grows
public metric/job metadata; neither zero whole-library overhead nor a timing
improvement is promised. Point and two-pass defaults, retained direct scores,
all three forwarding seams, existing command shapes, two refinement rules and command
response schemas remain unchanged.

C45 CLI coverage includes eight real `stream-events` configurations: two emissions,
chain/CDRA and P1/P4. A tiny independently encoded native fixture drives actual
Fitch and retained-run assignment plus two explicit sample/SPR/merge/drop rounds,
checking scalar science, lifecycle and quota cleanup. Independent dense/full
canonical proof belongs to the separate native tests, not those CLI assertions
or the large performance workload. C45 profiles/evaluation and independent
packet/final documentation reviews and coordinated closure pass.

### Bulk reference-gap leaf projection

`--fitch-genome-access stream-bulk` selects native `stream_bulk`: bulk source-leaf
tile projection plus the SAME sparse-event candidate comparison described above.
Point and two-pass remain defaults; both emission strategies work with bulk:

```sh
build/larch3 --workers 4 --fitch-genome-access stream-bulk --fitch-emission journal
```

One private byte-per-position mask template uses the effective tile width
`min(requested width, active sites)`. Each tile initializes it from the ORIGINAL
reference sequence, copies it into existing leaf tile rows, then patches sparse
nonreference entries in order. Tile-bounded exact lookup in active coordinates
handles noncontiguous positions; entries are not silently skipped. The template
is not a UA-genome template: inherited nonreference-UA states and reversions
remain original-reference-relative. Source projection resets every pass, with
the same successful cursor/EOF/genome work, deterministic DP, active sites,
tie policy, canonical outputs and full semantic/event verification.

The extra template allocation and its headers are charged to the existing
private query/output budget; `reference_template_bytes` reports payload, not
the complete charge. No template allocates for zero active sites or leaves.
There is no full node-by-site cache, new quota, source-owned scratch or automatic
fallback. In journal generation, DP/cursor/template scratch releases BEFORE
final graph allocation; two-pass generation retains it through its second emit
pass, then releases it before ordinary finalization. Verification releases its
own scratch on return. Outputs never retain template/source views. Retained
direct working-tree scoring is unchanged and does not use this template.

New source-role projection metrics distinguish completed fills from confirmed
logical work. `reference_fill_cells` and `reference_fill_bytes` advance AFTER a
completed template-copy span; each mask occupies one byte. `cells` advances only
for confirmed reference gaps and validated sparse patches, so an invalid-source
diagnostic can report more filled cells than confirmed cells. `sparse_overrides`
counts validated patches once. On successful bulk passes, logical/fill cells
and fill bytes equal L*S, while overrides equal source-leaf sparse entries per
pass. Point/candidate and non-bulk fill/override/template counters are unused0.
These are synthesized reference fills, not copied-user payload or measurements
of all physical memory traffic. Defensive tests corrupting a frozen source
exercise failure diagnostics, not accepted scientific input.

`tile_projection_ns` is coarse source-helper time per tile for stream, events
AND bulk, including attempted failed work. It is nested inside assignment
count/emit or verification policy time, NOT an additive wall-time component;
cursor setup and other work outside that helper are not included. Point and
candidate roles leave this timer unused0, not zero-work guarantees. New metric
fields grow public records; there are no per-cell clocks. Dense sparse streams
or width1 can trade template-copy/search overhead against scalar work; that is
a separate hypothesis, not a behavior established by the real10k packet.

The first packet's width16 adds16 bytes of observed template/workspace payload
per query and32 bytes of observed peak charge including headers. Each job makes
TWO additional allocations, one for generation and one for verification, with
no retained output-current or user-copy change. The measured batch reductions
above do not eliminate the same full DP, cursor traversal or candidate events;
nested helper timings must still not be added to their enclosing phases.

The real CLI workflow now covers sixteen events/bulk × emission × chain/CDRA ×
P1/P4 configurations, retaining literal tiny-science, two-round source-drop,
retained-assignment and final quota-cleanup checks. Independent dense/full
canonical proof remains native-test scope. Eighteen verbs, two refiners,
responses, publication/replay rules and all three forwarding seams are unchanged.
C46 full profiles, first paired evaluation and independent packet/final
documentation reviews pass; the shared ledger records clean closure.

### Assigned-tree emission policy

The resident CLI additionally accepts `--fitch-emission two-pass|journal`
(default `two-pass`) and `--max-fitch-journal-entries N` (default1,000,000).
The cap accepts unsigned decimal0..18446744073709551615, including leading
zeros. For example:

```sh
build/larch3 --workers 4 --fitch-genome-access stream \
  --fitch-emission journal --max-fitch-journal-entries 1000000
```

The trailing native/workspace fields are `emission` and `max_journal_entries`,
using `fitch_emission::{two_pass,transition_journal}`. They propagate together
through resident `fitch`, one-shot `spr` publication and assignments in a
retained run created by `begin`. Invalid enums reject before effects or retiring
a finalized run for replacement; bad/missing CLI values reject before opening
a script. Emission and genome-access policy are independent. Retained direct
working-tree scores use no transition journal. No command, refinement rule,
response field, publication boundary or replay behavior changes.

Journal mode reserves once for `min(source endpoint score, cap)` records in the
existing private query/output budget. The source score counts actual genome
differences INCLUDING UA edges, not stored mutation/allele records; it is a
feasible upper bound, not necessarily a tight optimum. One real assignment DP
pass records sparse edge/site/concrete-parent/child changes and per-edge counts.
Checked prefix offsets and stable per-edge scatter produce the same canonical
edge-major, position-ascending mutation arrays without sorting or a second DP.
There is no full node-by-site cache, journal growth or automatic fallback.

Current transition records occupy16 bytes, observed through `record_bytes`.
Their payload is additional scratch, not free space: a poor ancestral assignment
can make the witnessed bound large enough to exhaust the private budget before
the optimum is known. A smaller cap can reduce that reservation but fails if
the optimum needs more records. Cap0 is valid and succeeds when the optimum has
zero transitions, even if the source bound is positive. Failed resident batches
still publish none. Journal DP/cursor/template scratch is released before output
acquisition; journal/count scratch is released after scatter, before ordinary finalization.
Outputs retain no journal or borrowed source views.

Full exact verification is unchanged, including semantic, frozen actual-UA,
canonical-policy, payload/weight and every-leaf checks. Verification validates
the emission enum but neither allocates a journal nor applies its generation-only
cap to an already constructed candidate. Default two-pass generation allocates
no transition journal; public metric/job metadata still grows with new fields,
so this is not a whole-library zero-overhead claim.

Native `fitch_metrics::journal` reports `limit`, actual `capacity`, `record_bytes`,
`workspace_bytes`, `entries` and `scattered_records`; these fields are all zero
in two-pass mode. Successful journal entries/scatters equal the exact score;
failed-attempt counters may retain partial work. Actual DP/cell/leaf/cursor work
counts one pass versus two; `count_ns` includes journal generation and `emit_ns`
includes scatter. Sparse record writes are synthesized work, not copied-source
payload. Neither journal bytes nor tracked-copy counters estimate all physical
memory traffic; private budget peaks include allocation headers and other scratch
outside the journal payload metric. The unchanged resident reports already embed
these native observations without a last-operation ledger or expanded response.

### Owned multi-input retained-SPR

`spr(PREFIX, SEED, START, TRIALS, TREE0[, TREE1[, TREE2[, TREE3]]])` searches
one to four independent tree/fragment working owners, then assigns and verifies
each final topology. Prefix1..61 generates fresh `PREFIX_0`..`_3`; IDs are
checked `START+i`, and1..8 trials means VALID proposals per trajectory, not
random pair draws. Sources may repeat. Sample loaded/merged DAGs first; only
sampled/Fitch tree or `anchored_fragment` kinds enter. Actual source validation
still requires one UA edge, unique nonempty explicit leaf names, no unary
internals, finite weights and consistent semantics. Every working owner freezes
its actual source-UA genome, including a nonreference boundary.

The existing joined executor first runs direct-score/stream-leaf retained-SPR,
then compact-snapshot Fitch publication on that SAME runtime. Its snapshot
control retains the separate point-leaf guard; assigned-tree projection follows
the [selected genome-access policy](#assigned-tree-genome-access-policy). Only
strict score decreases commit; ties/worse candidates roll back. Stable slot
capacity covers every valid trial, including rollback tombstones. Nonbinary
nonsuppressing moves can grow live nodes/edges. Initial and final scores are
fixed-UA Fitch OPTIMA, not the input endpoint mutation count. Final assignment
must reproduce the retained final score/UA optimum; even accepted0 can rebuild
ancestral states and canonical mutations. Final `reassignment.source_score`
describes the unassigned final working projection, not the original input.

All jobs join/drain before ALL independently owned outputs publish, or ALL are
discarded, including successful siblings after exhaustion, resource failure or
stop. Kind is preserved PER REQUEST: fragment inputs ALWAYS produce
`anchored_fragment`, even with an empty/reference UA, while ordinary inputs
produce `fitch_tree`. Sources and existing retained-run science/views stay
unchanged. Results survive input drops. Ordinary results can feed Fitch,
eligible retained search, merge and native save under those operations' own
compatibility rules; fragments may feed kind-preserving Fitch/SPR and validation
but still reject BOTH samplers, save, ordinary merge, begin/run, clades and BOTH
re-extraction paths before effects. There is no
implicit merge, new optimizer, background search or resumable batch owner.

Local `--max-search-nodes` (including UA) and `--max-search-leaves` bound the
ORIGINAL input, not every later topology. A nonsuppressing nonbinary move may
grow live nodes by one; stable slots cover every valid trial, including rolled-
back candidates. GLOBAL node/edge caps still bound queries and publication.
Do not infer an input-sized output cap or fragment reinsertion authority.

C55's independent tiny fixed-UA oracle pins a nonreference-boundary four-leaf
fragment with raw endpoint score7/UA1 but initial optimum2/UA0. Seed2718/id12
draws three pairs before the first valid move, strictly improving to1/UA0.
Raw versus already-Fitch-assigned source payloads give compact endpoint counts
6 versus2, yet the same final optimum1. A separate UA-only active site remains
present at score0 through real successful tie/rollback trials; two-leaf and
singleton inputs honestly exhaust. These are tiny scientific controls, not
guaranteed improvement on arbitrary clades or independent large-data biology.

The FIRST four chain/CDRA×P1/P4 observations actually complete8 trials on EACH
of three real10k-derived fragments:24 valid trials/27 queries,0 accepted,
2 ties/22 worse per child. Initial/final optima1057/1259/136 and UA score1
remain unchanged; the31 inherited boundary ENTRIES are not UA score31.
All five earlier input owners drop BEFORE SPR, and all three assigned source
owners drop before validation of the same three independently owned SPR
survivors. No retry/redraw or improvement threshold is imposed. Whole-process
203.50–281.51ms includes load/sample, shared-atlas extraction, initial Fitch,
SPR/final assignment, four validation batches, drops/output/teardown; SPR's
83.62–137.81ms is nested inside it. This zero-export single-observation packet
checks reported work/ownership consistency, not full-byte large-source proof,
CPU overlap, a statistical speedup or new biology. Final C55 reviews and closure
PASS; see [C55 results](RESULTS.md#fifty-fifth-campaign-fragment-local-fixed-ua-spr).

`workspace::spr_trees(prefix, sources, count, seed, start, trials, outputs[4],
report, error)` leaves the entire caller handle array unchanged on any failure.
Its reset-per-attempt `resident_spr_report` owns copied trial moves, exact RNG
states/strict decisions, initial query, phase statuses and work metrics—not
temporary working-owner pointers. `completed_trials` identifies full trial
resolutions; the following journal slot can retain a partial failed/exhausted
attempt. Native phase metrics precede wrapper discard. Prepared pool geometry
and per-phase `min(count,workers)` describe available workers, not observed CPU
overlap or within-tree parallelism.

Admission adds ONE transient controller LIMIT plus
`count * (working LIMIT + output LIMIT)` to COMPLETE current workspace
reservations. Working owns topology/validation/compact projection; each output
LIMIT reuses direct-query scratch then owns assignment/verification/result.
There is no extra `--score-bytes` or merge reserve for this command. After
return, controller/working current charges are0; output current is retained
only on complete publication. Peaks/copies/cumulative work are not rolled back,
and admitted main descriptor history may rise even on failure. Quotas are not
allocated memory or RSS.

Cancellation remains cooperative at existing synchronous boundaries, never
inside a scoring pass. Success commits ONE command before summary/job/trial
output; output/flush failure retains ALL results. A failed batch publishes none.
Consumed successful/failed replay never recomputes, prints fresh state or follows
reused names; only an explicit new submission retries.

### Checked clade-to-whole-DAG publication

`merge_clade(DEST, PARENT, NODE, FRAGMENT);` publishes one independently owned
`merged_result` from an eligible ordinary reference-UA sampled/Fitch parent
and a raw, Fitch-assigned or SPR-derived `anchored_fragment`. `NODE` is that
CURRENT parent's non-UA runtime index, not a source ID or a fragment ID.
Singleton and full real-root replacements are supported subject to native
eligibility. Checked expressions/earlier numeric constants and multiline
`NeedInput` apply; `--check` checks syntax/types/domains, not graph existence
or scientific compatibility. Destination identifiers allow1..63 bytes.

The result contains the ORIGINAL whole parent PLUS its complete substituted
variant, with unchanged outside states. It does not destructively edit the
parent, accumulate grafts into a tree or promise exactly two encoded trees:
canonical DAG sharing may encode recombinations. Successful `added` means
native ingestion, NOT novelty, a unique new topology or score improvement.
Even unchanged/idempotent input records graphs_added2, ordinary add1 and
anchored add1. Zero accepted SPR moves do not establish idempotence, because
Fitch may choose different equal-optimum ancestral genomes from the raw parent.

Every call prepares a FRESH FULL-PARENT atlas, binds a fresh merger, prepares
the anchor THROUGH THAT MERGER, then adds the compatible replacement,
snapshots and fully validates before one publication. Existing native checks
enforce exact reference bytes, cross-store source-parent boundary CONTENT,
attachment/compact-tree structure, finite weights/no unary internals and exact
named-leaf universe/genomes. Atlas `verify` is NOT used to bless optimized
variants: it proves unchanged extraction. No cached atlas, borrowed anchor,
origin proof or persistent capability escapes. Fragment inputs remain fragments
and still reject ordinary merge/sampling/save/run/clades/re-extraction.

`workspace::merge_clade(destination,parent,node,fragment,result,report,error)`
leaves the caller result unchanged on every failure; by-value inputs allow
natural result-variable reuse, not arbitrary overlapping report storage.
Copied phase flags/native work/output counts/private observations describe
actual prefixes, not invented novelty. ALL workspace reservations plus ONE
controller, merger and output LIMIT coexist, with checked exactMAX/overflow
admission. Controller owns the source atlas; merger owns bound maps/checks;
output owns snapshot/full-validation/result. No source/private/run budget is
borrowed. Main wrapper history may rise after admitted work; actual source/
private/run science/views, load/inspection counters and generations stay fixed.

Only GLOBAL graph caps apply here, not original-SPR-input search caps. The
entire bridge is SERIAL (`workers_used=1` even at P4). Fresh atlas validation/
leaf-name sorting, source binding/maps and eager outside scans are source-wide
work, not fragment-sized or parallel merge work. Native/outer phase intervals
nest and must not be added together. Controller/merger current returns0;
failure discards partial output and poisoned native state; success owns all
projected data after BOTH inputs drop. Whole results can be sampled, ordinarily
merged and saved under those operations' own compatibility rules.

Success commits ONE command before its ONE copied117-field response; output/
flush failure keeps the owner and prefix. Failed science commits0 and suppresses
the suffix. Consumed replay never relooks up source/destination reused names;
only a new submission retries. Prestop prevents allocation after cheap admission;
later gates are synchronous, not mid-kernel cancellation. Tiny independent
whole-substitution/canonical-union tests prove science and ownership.

The corrected FIRST complete real10k packet contains four35-command/131-line
CLI children. Each resolves24 valid SPR trials/27 queries with0 accepted,
2 ties/22 worse; checked merging of ONLY improved_0 at parent node12 actually
produces13299N/13298E/17054M=A with tree_fast_path1. These observed equal counts
are not an inference from accepted0 or a novelty/improvement requirement.
The complete result validates after BOTH parent and replacement inputs drop.
Serial bridge88.53–93.42ms includes fresh global atlas13.17–14.80ms,
binding27.49–28.47ms, local add1.97–2.76ms, snapshot36.65–41.63ms and final
validation. Mapping allocation BEFORE ordinary add plus map fill INSIDE it
means mapping/ordinary-add timers partly overlap and cannot be summed as
disjoint; the first host check wrongly did so. Its failed first packet remains
beside the explicitly fresh corrected attempt2, with no production timer
change, overwritten run or score redraw. Zero exports/single observations
limit large proof to copied work/ownership consistency, not full-byte graphs,
independent optima, within-merge scaling or a statistical/allocator win.
Final C56 reviews and closure PASS; see [C56 evidence](RESULTS.md#fifty-sixth-campaign-checked-clade-to-whole-dag-publication).

### Shared-owner clade merge transactions

`merge_clades(DEST,PARENT,NODE0,FRAGMENT0[,NODE1,FRAGMENT1[,NODE2,FRAGMENT2]]);`
accepts ONE to THREE ordered pairs: exactly4/6/8 arguments, destination1..63
bytes. Each pair independently describes PARENT[NODE := FRAGMENT] against the
SAME original parent. Repeated, nested and disjoint compatible clades are legal;
they do NOT form a cumulative multi-graft tree. The result contains original
PLUS those independent complete variants; canonical sharing may encode
recombinations, so neither exactly count+1 unique trees nor novelty is promised.
Native compatibility, kinds/global caps and scientific projection stay C56's;
old `merge_clade` API,117-field response and behavior remain unchanged.

The checked `workspace::merge_clades(destination,parent,requests,count,result,
report,error)` copies1..3 request values after span/count checking. ALL handles/
kinds/current IDs/names and complete admission pass before allocation. ONE
fresh atlas/merger bind prepares ALL merger-bound anchors BEFORE add1, adds in
request order, snapshots/fully validates ONCE and publishes ONE independent
merged_result. A bad third after two successes poisons/destroys the private
transaction: copied successful prefixes remain diagnostic, but no result/name
or partial variant escapes and the caller handle stays unchanged.

Admission adds ONE controller +ONE merger +ONE output LIMIT to all retained
workspace reservations, NOT one output per pair. Accumulated native state can
still reach its private/global bounds. Each addition still scans the ORIGINAL
whole parent for outside occurrence counts; only atlas/bind/snapshot are shared.
Everything is SERIAL1, including at requestedP4. Controller/merger current
returns0, discarded output current0; an owned result survives EVERY input drop.
MAIN wrapper history may rise; source graph/store/private/run science and held
views do not. Prestop is exercised; later gates remain synchronous boundaries.

Copied common work/budgets are printed ONCE in a105-field `merge_clades DEST`
summary, followed by COUNT18-field `merge_clades_request DEST` rows. `added`
counts successful ingestion, not novelty or output count; publication is0/1.
Success commits ONE command before output, and consumed success/failure/output-
failure replay never re-adds/relooks up reused names. Existing constants/u64
expressions/NeedInput/check-only semantics fit the same two16-word refiners.

Independent tiny tests reconstruct each whole variant from original ancestry,
full-reference states/leaf identities and a canonical union oracle, with
ordinary multi-add only secondary. They distinguish frozen from cumulative
nested boundaries, prove count1 science/native-wire equivalence with the old
single API, all-anchor-before-add, real third-add/late-output atomic cleanup,
exact limits, five held-run phases and source-free whole-result consumers.
The FIRST real10k four-configuration packet passes140 commands/536 responses,
one shared transaction and three real additions EACH, graphs_added4/add1/
anchored3/snapshot1. Actual output remains13299N/13298E/17054M=A and validates
after ALL original inputs drop. Three outside scans still examine39897N/39894E
versus1806N/1806E local visits; serial batch97.58–109.67ms is not fragment-sized
or CPU-parallel work. No failed run/retry/redraw, novelty/improvement threshold
or matched allocator/speedup claim follows; zero exports limit large proof to
copied science/work/ownership consistency. Original-packet review passes;
final summary/docs reviews and scoped clean-drained closure PASS, completing5/5.

Prior recommendation, not a sixth campaign: expose existing retained kernels
for1..3 explicit clades and caller-selected checkpoint cadence, reusing owned
working trees/RNG. This remains an optimizer candidate; the merging-first
non-ML parity roadmap above now governs next-work selection. Cadence is
scientific recipe, not just performance; native failure is terminal with no
rollback promise. Named optimized seeds stay deferred.

### Fused clade accumulation

```text
merge_clades_into(joined, accumulated, parent, 12, improved_0, 13, improved_1);
```

`merge_clades_into(DEST,BASE,PARENT,NODE0,FRAGMENT0[,NODE1,FRAGMENT1]);`
accepts exactly one or two ordered pairs. DEST is a free identifier of at most
63 bytes. PARENT must be an eligible ordinary reference-UA sampled/Fitch tree;
NODEs are its current non-UA runtime IDs. Replacements retain explicit
`anchored_fragment` kind and must satisfy the native exact reference, attachment
boundary and named-leaf-universe/genome checks. BASE is a finalized ordinary
complete graph (loaded, sampled, Fitch or merged), never a fragment, and can
equal PARENT. No assumption that PARENT was sampled from or represented by BASE
is made; BASE's actual compatibility is checked by ordinary native ingestion.

The ordered scientific ingestions are PARENT, PARENT[NODE0:=FRAGMENT0], optional
PARENT[NODE1:=FRAGMENT1], then BASE. Each variant uses the SAME frozen parent,
not an earlier substituted variant. One fresh atlas/bound merger prepares ALL
anchors before adding any replacement, performs the anchored additions and late BASE
addition, then snapshots, fully validates and publishes ONE owned merged_result.
Canonical sharing can encode recombinations; there is no exact unique-tree,
novelty or improvement promise. First-equal/minimum-weight behavior follows
this order. Occurrences count these complete input ingestions: they are NOT
required to equal `merge_clades(tmp,parent,...); merge(joined,tmp,base)`, whose
snapshot discards prior occurrence ancestry before reingestion.

The checked C++ `workspace::merge_clades_into` reuses
`resident_clade_merge_request` and returns `resident_clade_merge_into_report`:
one copied `clades` common report and one copied `base` ingestion report, not a
second merger/output report. Anchored successes and BASE's attempted/added/error
are distinct. CLI success emits one common summary and COUNT request rows after
committing ONE command. Constants/checked numeric expressions, NeedInput,
check-only parsing and sticky success/failure/output-error replay are unchanged.

Admission includes ALL retained workspace reservations plus ONE controller,
merger and output LIMIT each; count does not multiply quotas. Global graph caps
apply. Actual accumulated state can still exhaust those limits. All additions,
snapshot and validation are SERIAL1 even at requestedP4; each anchored addition
still scans the whole original parent outside the clade. A bad late BASE or
other failure destroys the whole temporary transaction, preserves diagnostic
prefixes and leaves caller result/names/owners unchanged. Temporary current
returns0; successful independently owned output survives EVERY input drop.
Source/private/run histories and borrowed views remain frozen except legitimate
MAIN descriptor history. Stop gates are synchronous boundaries, not mid-kernel
interruption, rollback or a persistent merge owner.

This bridge does NOT perform generic subset-fragment attachment to all matching
contexts. Campaign59 adds the separate native kernel below, not another
permission that this bridge can relax; full non-ML merging parity remains open.
See [Campaign58 results](RESULTS.md#fifty-eighth-campaign-fused-clade-accumulation)
for the genuine branching tiny oracle, failure controls and paired measurements.

The same campaign migrates `const` declarations into separately authored ckit
syntax alternatives and semantic prerequisite/type/output clauses. Quoted
paths, sole-name aliases and numeric initializers are selected by executable
grammar descriptions, retaining versioned live fact dependencies. Native leaf
handlers still perform checked arithmetic, name/path lookup and value building;
ordinary command syntax remains handwritten bootstrap code; Campaign59 migrates
numeric precedence as described above. The two16-word refinement facts and
existing declaration/expression caps are unchanged. This is a first real
grammar-authoring slice, not full command-
grammar/C coverage or a completed tric port; companion C26 independently
exercises actual cast/value ambiguity through the same shared authoring seam.

### Native proper-subset context enrichment

`merge_dag::add_fragment_contexts(fragment, error)` enriches an owner already
seeded by an ordinary complete input. The finalized compact TREE has synthetic
UA node0 with ONE attachment; its valid owned genome is the explicit fixed
boundary, including empty. There is no persisted graph boundary tag. Reference
bytes match exactly; each leaf has ONE existing nonempty explicit identity and
unchanged absolute genome. Multiple aliases, empty compatibility identities,
conflicting compatibility/sole-sample names and unary real inner nodes reject.
Supplied caches must be consistent, then destination states are rebuilt from
the imported boundary and actual edge mutations, not borrowed cache handles.

The root must cover a proper subset of the full sample universe. EVERY frozen
call-entry real INNER node whose partition has an exactly equal child-clade
sample set receives the root, regardless of its genome. Thus a boundary matching
only one parent does not exclude other contexts with different genomes; emitted
mutations use each actual parent/root pair. Attachments use the stored UA-edge
weight, with native minimum/first-equal signed-zero behavior. No-match,
full-universe and matching-unary inputs fail; there is no UA fallback.

Each real fragment node/internal edge occurs ONCE and each attachment ONCE per
context. UA/outside occurrences and complete/anchored input totals are unchanged;
dedicated fragment counters report actual local work plus the frozen non-UA
node-prefix scan/partition probes. This is not fragment-only total complexity.
Stable record references/bound maps survive growth, inputs need only outlive the
call and independent snapshots survive all source/merger drops. ANY failed call
poisons the merge owner, leaving destruction safe but further use unsupported.

This is a SERIAL native API. Campaign60 adds the checked resident workflow
below, not a change to these native eligibility or occurrence contracts. Future
orphan retention, retroactive matching against later inputs and parallel mutable
merging remain separate parity/performance work. Distinct-alias expansion is a
new preservation extension, not demonstrated native-larch2 parity: native larch2
keeps one scalar/primary identity, as does our ordinary scientific projection. See
[Campaign59 evidence](RESULTS.md#fifty-ninth-campaign-native-proper-subset-context-enrichment).

### Resident fragment-context enrichment

```text
merge_fragment(joined, accumulated, fragment);
```

`merge_fragment(DEST,BASE,FRAGMENT)` accepts exactly three literal object-name
identifiers. DEST must be free and at most63 bytes. BASE can be a loaded,
sampled, Fitch or merged ordinary complete reference-UA graph. FRAGMENT must
retain explicit `anchored_fragment` kind, for example from `extract_many` or its
fragment-preserving Fitch/SPR workflows; an ordinary graph cannot bypass that
check. Native reference/identity/genome/proper-subset/branching/context checks
above remain authoritative. This operation attaches the root to ALL current
matching child-clade contexts, not just a caller-selected parent or the context
whose genome equals the fragment boundary. It is distinct from the checked
complete-variant `merge_clade`/`merge_clades` operations.

The checked C++ `workspace::merge_fragment` ordinarily adds BASE, locally adds
FRAGMENT through `add_fragment_contexts`, then snapshots, fully validates and
publishes ONE independently owned `merged_result`. Its `resident_merge_report`
has `count=2`; successful `added=2` means two ingestions, NOT two complete graphs.
Native `graphs_added=1` describes BASE, while `fragment_successes=1` and separate
local/context counters describe the fragment. UA/outside occurrence history is
not incremented as if a second complete graph had entered. CLI success emits
one `merge_fragment` summary and two `merge_fragment_input` rows; existing
`merged`/`merge_input` and other command schemas stay unchanged.

Admission includes MAIN once, all held graph/run LIMIT reservations and ONE
merger plus ONE output LIMIT. There is NO atlas/controller allocation or phantom
controller reservation, and no intermediate graph/output quota. Global graph
caps apply. The merger, context discovery, snapshot and full validation remain
SERIAL1 even with requestedP4. Context discovery scans the frozen real-node
prefix/partitions, so total work is not fragment-only. Exact compatibility runs
in the native second ingestion: an incompatible fragment can therefore report
the successful BASE prefix, but ANY failure discards all staged state, leaves
result/name/source science and retained-run views unchanged, and retires the
temporary destroy-only owner. Released current charges are observed after
destruction; admitted MAIN descriptor history can increase. Cooperative stop
gates are synchronous phase/publication boundaries, not mid-kernel interruption.
Success survives BOTH input drops and obeys normal slot-generation ABA rules.

The WHOLE new command signature is an executable ckit syntax description with
three captured spans; a SEPARATE semantic description captures own syntax and
the actual immediate source-predecessor command fact before a staging-only
native name/environment handler. Grammar descriptions select command kind and
emit the semantic fact; the leaf receives no delta. Existing two refiners,
two16-word facts, spans/caps, earlier constants, pending/error behavior,
no-work `--check` and once-only/sticky/output-failure replay remain. This is a
real command grammar slice; other bootstrap commands and native leaves do NOT
become a complete scripting-language grammar port. Independent tiny literal
two-parent-genome science and actual CLI checks pass; all five declared affected
profiles pass37/37. The FIRST four-child real10k pipeline also passes, retaining
the unchanged13299N/13298E/17054M=A output after all inputs drop, then sampling
and validating its independently owned survivor. That zero-export check is not
full-byte equality or new biological diversity. Independent original-packet and
final-documentation reviews and coordinated clean-drained closure PASS; see
[Campaign60 status](RESULTS.md#sixtieth-campaign-resident-fragment-context-composition).

The measured fragment attempt is2.34–2.54ms inside74.49–79.63ms total merge,
including37.50–39.83ms snapshot. These are nested single observations, not a
paired speedup, statistical scaling or allocator ranking. The next recommended
candidate is ordered1..3-fragment ingestion with one BASE/owner/snapshot, not
yet selected. Each call would see earlier fragments' newly created contexts,
but never future contexts; deferred orphan matching and parallel preparation/
reconciliation remain separate merging gaps. Multi-distinct-name expansion is a
separate NEW semantics extension, not a native-larch2 feature-parity requirement.

### Ordered fragment-context batches

```text
merge_fragments(joined, accumulated, fragment0, fragment1, fragment2);
```

`workspace::merge_fragments` and `merge_fragments(DEST,BASE,F0[,F1[,F2]])` accept
one to three ordered explicit anchored-fragment inputs. The singular C++ API
delegates count1; its command/schema and ordinary merging stay unchanged. BASE
is added ONCE, then each fragment uses the unchanged native context kernel, then
ONE snapshot/full validation/owned result publishes. Repeated handles are legal:
each contributes local occurrence history once, not a new topology guarantee.
The existing report has2..4 input rows, `count=1+N`/success `added=1+N`, native
`graphs_added=1`/`fragment_successes=N`; complete ancestry is not replayed.

ORDER CAN CHANGE SCIENCE. Each fragment sees its OWN call-entry prefix, including
nodes introduced by earlier fragments but not future ones. Earlier unmatched
input fails immediately; later inputs do not rescue it or receive retroactive
attachments. A literal independent oracle proves both differing successful
attachment sets and the unmatched-first failure. Same-order chained singular
commands compare scientific projection only, not occurrence history, publication
atomicity or identical reservation shape.

All handles are copied and all cheap arity/name/slot/handle/kind/global-cap checks
finish before native initialization, even for a bad last input. The admission
remains every held workspace/run LIMIT plus ONE merge/output LIMIT, NO atlas/
controller/intermediate quota. Invalid spans reject before indexing/count+1;
report count is0 then. Native late failure preserves copied attempted prefixes,
publishes nothing and retires all staged owners; output remains independently
usable after ALL input drops. Stop gates and execution remain synchronous/SERIAL1.

The plural command has THREE executable whole syntax productions and SEPARATE
semantic kind/count/action/output clauses; captured arity, actual predecessor
facts and spans remain authoritative. Five private staged names fit existing
two16-word facts/two refiners without cap growth. New plural response labels keep
the same76 summary/7 input keys; old schemas remain. This is not a completed
scripting grammar port. Source reviews, all five affected39/39 profiles and the
separate eight-group host checker pass. FIRST real10k eight-child comparison
also passes: local work/geometry agree, snapshots3→1 and intermediate graphs
disappear; observed summed merge231.89–245.36ms versus82.31–85.04ms batch is a
single fresh pair per configuration, not a statistical/allocator/parallelism or
biology claim. Native owner peaks are equal for this recipe. Large zero-export
consistency and source-free ownership checks do not replace the stronger tiny
literal order/mutation/genome oracle. Independent original-packet/final reviews
and scoped clean-drained closure PASS; see
[Campaign61 status](RESULTS.md#sixty-first-campaign-ordered-fragment-context-batching).

Campaign62 implements the then-recommended distinct request-final-context mode
below, preserving this ordered mode. Distinct-alias expansion needs an explicit
NEW identity-preservation policy, not silent compatibility-name dropping or a
claim of native-larch2 parity. UShER condensed samples already expand into separate
runtime leaves.

### Request-final-context fragment reconciliation

```text
merge_fragments_final(joined, accumulated, fragment0, fragment1, fragment2);
```

Native `merge_dag::add_fragments_final_contexts` and checked resident
`workspace::merge_fragments_final` support1..3 explicitly tagged compact proper-
subset fragments. One complete BASE seed precedes ALL local validation/boundary
import/canonical nodes/internal edges. Only then does every root match against
ONE final canonical prefix. A later fragment can supply an earlier root's context,
unlike ordered `merge_fragments`; the old ordered API/command remains unchanged.
Attachments add edges, not new leaf sets/partitions, so one reconciliation pass
needs no fixpoint or persistent orphan queue. No-match remains a checked failure,
never a UA fallback. Strict cardinality/branching rules and exact reference/
identity/genome/boundary compatibility remain; no distinct-alias expansion occurs.
Context sets may converge across input orders, but first-equal signed-zero bits,
occurrence history, canonical arrival IDs and resource use are not promised
bitwise order-independent.
In final mode, ALL internal edges are interned before ANY root attachment.
First-equal signed-zero chronology therefore follows stage-then-attach, not
argument-level ordered ingestion. A later argument's +0 internal edge can be
stored before an earlier argument's equal -0 attachment. This source-backed
illustration is NOT an extra executed fixture or a new acceptance gate.

`resident_fragment_final_report` composes ONE common resident report and ONE
native batch report. Rows distinguish stage_attempted/staged from attach_attempted/
attached. Stage success is NOT successful root reconciliation, and attached is
not whole-batch/snapshot/publication success. All-staged/first-unmatched leaves
ALL fragment inputs attempted, staged=N, attach_attempted1/attached0 and common
added1 (BASE only); later rows visibly remain stage-only. Statistics failure can
have all roots attached but batch complete=false. Row stage_ns/attach_ns measure
disjoint active work with NO intervening waiting; common add_ns is their sum.
The outer batch total contains phase work and cleanup; do not double-add nested
phase/row durations. New work reports own actual partial prefixes. Legacy
`merge_metrics.fragment_*` fields stay literally unchanged by the NEW native
operation; the original ordered operation still feeds them through shared helpers.

One resident transaction implementation handles both modes. Cheap checks/copies
precede initialization; full MAIN/held graph/run plus ONE merge/output admission
requires no controller/atlas/intermediate quota. Native failure poisons destroy-
only state; any resident failure/cancellation retires staged owners and publishes
nothing. Successful output independently survives ALL inputs. Actual execution
is SERIAL1 with synchronous boundaries before/after the native batch, not
mid-kernel interruption. Factoring now retires staging scratch BEFORE attachment
even for old ordered callers: lifetime/possible peaks change, not scientific
behavior or the old counter meanings.

The final command has three whole described productions and separate semantic
kind/count/action clauses. Pure keyword-prefix grammar routing selects bounded
whole-description groups, not a handwritten signature parser or larger grammar
cap. Existing facts/refiners/caps/actual predecessor dependencies and replay/error/
NeedInput/check-only behavior remain. New output uses77 summary keys,1+N common
seven-key input rows and N explicit ten-key stage/attach fragment rows; ALL old
49/76-key schemas stay unchanged. This is not a completed scripting grammar port.

Source reviews, strict old context preflight, first new native/resident2/2,
actual36-child CLI and all five affected43/43 profiles pass with NO native failures.
The FIRST eight-child real10k comparison passes168 commands/372 responses and24
external validation jobs, preserving source-free output/sample lifetimes. Both
arms have one owner/snapshot/equal quotas/copies/allocations/owner peaks; observed
ordered83.55–85.31ms versus final82.41–85.66ms is one fresh pair/configuration,
not a speed/statistical/allocator/within-merge scaling or biology result. New
final native batch5.495–6.648ms contains active stage4.065–5.110ms and attach
1.415–1.524ms; phase/row/outer timers are nested observations, not additive sums.
Tiny independent exact arc/partition/genome/mutation controls remain stronger
science than this unchanged large-fragment consistency/geometry/ownership check.
Independent original-packet/final-documentation reviews and scoped clean-drained
closure PASS; fifth ordinal and SAME five-campaign umbrella are COMPLETE at5/5.
See [Campaign62 status](RESULTS.md#sixty-second-campaign-request-final-context-reconciliation).

This was the fifth/final campaign of that completed authorization; its closure
did not automatically authorize a sixth. The separately authorized ten-campaign
continuation now implements the direct proper-subset DAG route below. Persistent
cross-ingestion reconciliation, broader optimizer merge-back and deterministic
parallel preparation/reconciliation, plus continued decoupled grammar coverage,
remain distinct gaps; no alias-preservation policy is silently introduced.

### Direct selected-DAG context merge-back

```text
merge_subdag(joined, accumulated, donor, 13252);
```

Native `merge_dag::add_subdag_contexts` and checked resident
`workspace::merge_subdag` select the closed descendant DAG of ONE DONOR runtime
edge's child. Its parent must be real/non-UA; that actual parent's absolute
genome supplies the boundary and the chosen edge supplies the attachment weight.
Other outside incoming edges are NOT imported as attachments. Every reachable
local node/internal edge/alternative/shared descendant is imported ONCE, not
once per represented tree. There is no intermediate fragment graph or retained
borrowed boundary/source state.

Both resident inputs are ordinary complete reference-UA graphs, not explicitly
tagged `anchored_fragment` objects. Full DONOR semantic validation checks EVERY
incoming path, including nonfirst paths OUTSIDE the selected DAG, BEFORE trusting
the selected parent's cached genome. Finalized/first-incoming load caches are
not sufficient proof. The merge-budget selector uses
O(DONOR nodes + SELECTED edges) scratch, visits source nodes, selected edges and
incoming lists, and sorts selected edge IDs. Local staging also owns a donor-node
map and BASE-sample duplicate guard. Whole-source validation has separate
scratch/work; this is neither a blanket linear nor fragment-only cost claim.
The destination projects one selected path per node, verifies every remaining
selected incoming path exactly, and groups alternatives by child clade. All
alternatives in one clade need the same sample set; distinct clades are disjoint,
and real inner nodes require at least TWO distinct clades. Two alternatives in
one clade do not count as branching.

Selected leaves need unique existing nonempty primary identities and unchanged
absolute genomes. Sharing ONE runtime leaf through alternative paths is allowed;
distinct runtime leaf records repeating an identity are rejected, even with equal
genomes. The selected root must be a proper subset of BASE's sample universe.
Every internal/context edge strictly decreases sample cardinality. Its root
attaches to ALL exact matching child-clade contexts regardless of parent genome;
there is no no-match UA fallback, alias expansion, persistent orphan queue or
new-taxon support. All internal edges stage before attachment; minimum and
first-equal stored float weights retain their existing chronology. Old tree-only
ordered/final APIs and all their schemas/counter meanings stay unchanged.

ONE shared resident transaction adds BASE once, imports the selected DAG once,
then snapshots/full-validates/publishes ONE independently owned merged_result.
Cheap copied handles/kinds/name/free-slot/edge/global-cap/plan/admission checks
precede initialization. BASE and DONOR may be the same owner; admission counts
MAIN once plus ALL held graph/run LIMITs and ONE merge/output LIMIT, with no
controller/atlas/intermediate quota. Global graph bounds apply, not SPR-local
search caps. Failures/cancellation publish nothing and preserve result/name;
native failure poisons destroy-only state. Output survives both input drops.
Execution remains SERIAL1 with synchronous pre/post-kernel cancellation, not
parallel DAG merging or forced mid-kernel interruption.

`resident_subdag_merge_report` composes `.common` and `.subdag`; the latter owns
ONE `.fragment` batch row. Common count2/added2 means BASE plus one fully attached
root, not two whole graphs. Stage-attempt begins before full DONOR validation/
selection/local import; staged is not attached or published. Copied geometry
excludes a synthetic UA from selected_nodes and includes the chosen boundary
attachment in selected_edges. Selection scratch counts selector capacities only,
not validator/local/projection scratch. `selection_ns` is nested in setup;
`alternative_ns` is nested in local. Five native work phases and row stage/attach
times observe the same work: do not double-add them. Common donor add_ns equals
active stage_ns+attach_ns; outer batch time also includes cleanup/statistics.
New operation leaves ALL legacy `fragment_*` fields untouched.

The command is a genuine whole10-atom syntax production with separate semantic
kind/count/action rules, not a handwritten signature branch. SOURCE_EDGE is
deliberately ONE decimal uint64 literal, NOT an expression or constant. Three
names/one literal fit the existing two16-word facts/two refiners/caps. New output
has103 summary keys (ordinary49 +actual batch28 +copied subdag26), TWO common
seven-key input rows and ONE ten-key fragment row; all old49/76/77-key schemas
remain unchanged. This is a bounded grammar slice, not a full language port.

All five affected46-check profiles (31 native+15 actual CLI suites) pass,
including the new three-group/35-process CLI suite. The FIRST frozen finite
comparison has ONLY TWO fresh chain/P1 children: direct runtime-edge13252 on the canonical real10k TREE versus the
existing sample1979/id12 → extract node12 → merge_fragment workflow. Read-only
mapping establishes source edge13252(parent5→child12), NOT raw source edge11.
The selected696-real-node/695-internal-edge/516-leaf/31-boundary/1057-record tree
is a consistency/lifetime/preparation-cost control, not proof of real DAG science.
Executed independent tiny literal alternative/shared-descendant DAG tests supply
that stronger proof. Direct896MiB versus reference1152MiB merge admission reflects
missing intermediate graph LIMITs. Observed reference preparation+merge146.124ms
versus direct93.033ms has different preparation: reference parent44.210ms +extract
17.271ms +merge84.642ms, while direct merge ALONE takes93.033ms and includes full
DONOR validation/selection. Direct avoids8,572,006B retained parent+fragment charges
but its native merger peak rises30,032B and tracked merger/output copies8,064B.
Both final output geometry/current/peak agree; one pair is NOT statistics,
allocator ranking, DAG scaling, universal lower peak or biological improvement.
Original-packet audit passes with a retained descriptor-only correction:
selected edge13252's missing wire weight defaults to+0, not the original
annotation's weight1; original packets remain untouched, with no native rerun.
Final-documentation review and scoped clean/drained closure PASS,
ordinal1 counted ONCE,1/10; the source snapshot was frozen but documentation DIRTY at
acquisition. Campaign64 below implements the then-recommended bounded request-
final multi-DONOR mode with within-call shared validation, preserving singular
semantics; no persistent orphan queue or cross-call validation cache is implied. See
[Campaign63 status](RESULTS.md#sixty-third-campaign-direct-selected-dag-context-merge-back).

### Request-final multi-DONOR DAG contexts

```text
merge_subdags_final(joined, accumulated, donorA, 8, donorB, 6);
```

`merge_dag::add_subdags_final_contexts` / `workspace::merge_subdags_final` stage
ALL1..3 selected descendant DAGs before reconciling ANY root against ONE final
canonical prefix. A later selected DAG can supply an earlier root's context;
singular A-first still fails without that context. Old singular/tree contracts
and103/7/10 schemas remain unchanged. These decimal edge IDs are the individual
DONORs' runtime IDs; the example is a literal tiny fixture, not IDs guaranteed
for arbitrary files. No expression/constant edge argument is accepted.

Repeated identical immutable DONOR pointers share ONE full semantic/reference/
finite validation WITHIN this call, never BASE/prior-call validation. Distinct
owners validate independently even if equal. Every row still performs its own
selection/eligibility/projection/alternative checks and contributes local history
ONCE; repeated requests are not scientific deduplication. Each selector/local
map/sample guard retires after its stage; only owned canonical/source-root IDs
and weights remain pending. The existing proper-subset/unchanged unique primary
identities/equal alternatives/disjoint branching clades/strict-cardinality rules
apply, with no UA fallback or future orphan queue. Context-set convergence is
not bitwise order independence of first-equal weights/history/arrival IDs.

One resident worker checks ALL copied requests/name/free slot/global caps/quota/
stop before initialization, adds BASE once, then one batch/snapshot/full validation/
owned result. Admit MAIN once +ALL held graph/run LIMITs +ONE merge/output LIMIT,
with no controller/atlas/intermediate quota. Failure publishes nothing; output
survives ALL inputs. Execution is SERIAL1 with synchronous cancellation, not
parallel merging or arbitrary-DAG optimizer support.

The composed native report has one actual batch and copied per-selection geometry/
work. First zero-based `validation_input` owns actual validation time/attempt;
reused rows explicitly mark reuse and zero actual validation duration. Shared
validation time is nested in batch validation, selection in setup, alternatives
in local; stage/attach rows contain active work, not waiting. Staged/attached/
global complete/publication are distinct. Do not double-add nested observations.
The described three-production/separate-semantic command fits existing8 captures,
16-word facts and two refiners; new response schemas are82 summary/7 common input/
32 selection/10 fragment keys, preserving ALL earlier schemas.

Independent literal Aac/Babc controls prove exact15N/23E with alternatives/shared
descendants, both successful orders and once-per-request local histories. First
native5/5 and new actual CLI1/1 pass; all five affected49/49 profiles pass after a retained TEST-only
HELP capture repair, host8/8 after a retained stale-control TEST correction.
The FIRST two-child chain/P1 three-in-one versus three-singular comparison passes
without failure/retry: pipeline261.726→92.751ms and process360.192→189.318ms, with
validation/snapshot3→1 and removed intermediates. Selected work stays39897 source
node scans/2088 local nodes/2085 internal edges/3 attachments/39894 context scans.
Largest merger peak13,544,096B and final output geometry/current/peak agree;
allocation SUM1477→531/copy SUM3,824,082→1,290,822B and largest LIMIT1024→896MiB
reflect different transaction/lifetime plans, not an allocator/peak guarantee.
Selection0.443→0.518ms is not a win; batch full-DONOR validation6.605ms is nested
and control's absent distinct validation timer means UNREPORTED, not zero work.
One pair is not pure equal-work kernel/statistical/DAG-scaling/biological proof.
Original-packet/final-documentation review and scoped clean/drained closure PASS,
counting ordinal2 ONCE,2/10; code was frozen but living documentation was DIRTY at acquisition. Recommended
NEXT at that closure was retained cross-ingestion historical-root backfill, not
cap growth. Campaign65 below implements and independently executes the then-
proposed17N/32E/38M versus new-root-only17N/30E/34M continuation without re-adding
old local histories, with idempotent reconciliation. See
[Campaign64 status](RESULTS.md#sixty-fourth-campaign-request-final-multi-donor-dag-merge-back).

### Retained merger builders and historical contexts

```text
merger_begin(grow, base);
merger_stage(grow, donorA, 8);
merger_publish(first, grow);
merger_stage(grow, donorB, 6);
merger_publish(joined, grow);
merger_retire(grow);
```

These edge IDs illustrate tiny literal fixtures, not arbitrary files. ONE
separately named/generation-checked builder seeds BASE once and retains owned
canonical-root/source-root/weight intents. Each stage FULLY validates its DONOR
again; no cross-call source/validation authority or borrowed graph/boundary
survives. BASE/DONORs can drop, scratch retires per stage, and intent storage
grows under the private merge budget rather than a lifetime3 cap. Repeated stages
contribute local history once each. Fixed BASE universe, unchanged primary
identities/genomes, equal alternatives/disjoint branching clades/strict decrease
and min/first-equal weights remain; no UA fallback, new taxa or alias expansion.

Publish implicitly preflights ALL roots before any attachment/cursor writes.
Missing context is successful WAITING: bounded response published0/result=none,
no graph allocation/name, still-usable builder. That valid command executes ONCE;
later staging does not replay it. Once ready, historical roots attach only to
NEW canonical contexts, new roots to the full prefix; old local histories are
not replayed, and repeated reconciliation is idempotent. Dirty/unresolved native
snapshots reject without poisoning. Current canonical/intent counts also catch
legacy growth. READY publish snapshots/full-validates an independent merged_result
without consuming the builder. Prior outputs survive later stages and ALL source/
builder destruction.

One private merge LIMIT remains held and appears in every workspace reservation/
current/global-peak path. Publish additionally admits an output LIMIT, with no
phantom controller/atlas quota. Builder names share graph/run collision checks;
generations reject ABA and retire is always allowed despite cancellation. Cheap
resident preflight preserves the builder; accepted native malformed/allocation
failure poisons until retire. Output-only failure need not poison: READY
reconciliation may persist after later snapshot/validation/cancellation failure,
with no fictitious rollback. Retire destroys native state before observing budget
current0. All native execution remains SERIAL1/cooperative synchronous boundaries.

The FOUR commands are actual whole described syntax with separate semantic
clauses, using existing facts/refiners/caps. Stage EDGE stays one decimal uint64
literal. No fifth inspect command is needed: responses and a conditional19-key
objects `merger` row show copied status/work/budget. Existing13-key objects
header/graph/run schemas remain unchanged with honest global totals. New response
schemas are27 begin/73 stage/74 publish/26 retire keys, with result=none on WAITING.

Independent tests execute A→WAITING, B→15N/23E/23M, then C historical backfill→
17N/32E/38M (new-root-only would miss two arcs/four mutations). Old root histories
stay unchanged; all-root preflight, repeated publications/source drops and
idempotence are checked. All five affected58/58 profiles pass after retained TEST-only
budget-sharing/dense-oracle copy-ledger observation repairs; production unchanged.
FIRST frozen chain/P1 pair passes without acquisition retry: workflow248.262→
193.102ms, process343.193→289.455ms. BOTH arms publish/fully validate DONOR three
times; retained BASE1 versus fresh BASE3 saves repeated BASE ingestion while
adding1.674ms/39894 preflight scans plus the held owner. Native peak rises3,488B,
RSS45,832→45,908KiB is not a memory win, intermediate peak and largest LIMIT1GiB
agree. Copies fall1,463,654B with retained cumulative work counted once, not summed
per live report. Snapshot118.490ms is now largest; context scan alone is not the
next assumed target. One pair proves no statistics/allocator/general-DAG/parallel/
biology advantage. Original-packet/technical audit, final-documentation review and scoped closure
PASS, ordinal3 counted ONCE,3/10; live Markdown was DIRTY at acquisition. After
that actual clean/drained closure, Campaign66 below selects optional snapshot
layout reuse; the historical Campaign65 count is unchanged.
See [Campaign65 status](RESULTS.md#sixty-fifth-campaign-retained-root-intents-and-historical-backfill).

### Optional prepared merger publication

`merger_publish_prepared(DEST, BUILDER);` uses the SAME checked retained publish
lifecycle, all-root reconciliation, output admission and synchronous stop gates
as `merger_publish`. Ordinary publication/API/exact74-key response stay unchanged.
The distinct prepared response has105 keys: the same74 plus31 copied `plan_*`
observations (`plan_bytes`, not `plan_plan_bytes`). Successful WAITING still
executes once, creates no graph/name and reports result=none/plan_attempted0.

Native `snapshot_prepared` reuses only owned canonical order and active source-
edge/parent/child/clade IDs plus mutation total/internal-node count. Retained
buffers are NONscratch MERGE allocations; temporary MERGE build/rank/remap/
has-parent scratch retires BEFORE emission. No output allocator/genome handles,
borrowed source or destination-bound transfer map is retained. `plan_bytes` is
buffer-capacity PAYLOAD, not exact whole-budget charge or RSS; existing merger
current/peak already includes it once, without another LIMIT/accounting scheme.
Old snapshot_plan_bytes remains a temporary-plan observation.

A hit requires BOTH canonical N and stored E unchanged. Node OR edge-only growth,
including changed UA suppression, invalidates/rebuilds. Occurrence-only repeats
and minimum-weight changes can hit: output reads CURRENT weights and preserves
first-equal signed-zero chronology. Every call still allocates an independent
output, writes mutations/strings/samples, freshly transfers destination genomes,
finalizes and fully validates. Dirty/poison/options/destination guards precede
cache access. Partial optional plan allocation discards the incomplete layout
without poisoning; safe retry/uncached fallback remains. Output-only failure can
keep a completed valid layout and usable READY owner; no output publishes.

Copied durations/counters describe CURRENT actual work, not cumulative maxima.
Preparation nests snapshot time; transfer-plan time nests transfer time and seed
checks nest finalization. Do not sum nested views twice. Hits execute zero key/
order/clade/sort/mutation-count work but still write/transfer/finalize afresh.
The actual whole syntax and separate semantic clause consume the last current
semantic slot16/16, with no shared-cap growth, new fact/refiner or whole-language
port claim. Execution remains SERIAL1.

Independent tiny tests exercise exact17N/32E/38M historical backfill, immutable
old outputs, node/edge-only growth, UA suppression, live weight/zero ties,
source-free ownership, real budget failures/fallback, policy/backing variants,
held runs/quotas/ABA/replay and fresh output transfer. Initial focused native5/5,
actual CLI four groups/15 children and host8/8 PASS. All five FIRST65/65 profiles
PASS R18.35/D39.43/A75.66/U48.89/T191.00s without failure/repair; technical audit
PASS. FIRST frozen chain/P1 pair with THREE publications in BOTH arms PASS,
differing ONLY publication spelling: snapshot123.800→96.748ms and workflow
201.265→184.472ms. Prepared builds1/hits2, retains531,928B layout payload and
still writes39894 edges/transfers39897 roots across independent outputs. Owner
peak13,547,800→14,079,760B and RSS45,936→46,172KiB rise; copies2,360,428B stay
unchanged. New preparation15.702ms/emit29.299/write15.925/transfer30.605/finalize
5.160ms are DISJOINT main scopes inside snapshot; transfer-plan and seed-check
are nested views, not double-added. Uncached plan subphases remain UNREPORTED,
not zero. One unchanged TREE pair is
not statistical/allocator/parallel/general-DAG-scaling evidence. Independent
original-packet audit PASS:783 source identities/124 TSV cells/66 commands126
responses/six validators. Living Markdown was DIRTY at acquisition; clean closure
is separate. Final-documentation review and scoped clean/drained closure PASS;
COMPLETE, ordinal4 counted ONCE at4/10. Retained whole-DAG ingestion was the
UNSELECTED recommendation at that closure; Campaign67 below now implements it.

### Whole-DAG ingestion in a retained builder

`merger_add(BUILDER,SOURCE);` adds one complete loaded/sampled/Fitch/merged graph
through checked `workspace::add_merger`, calling existing native `add` ONCE.
This covers larch2's whole alternatives/sample merge-back category alongside
our selected-fragment workflow. It does not add a new optimizer, arbitrary-DAG
SPR, retained anchored-fragment handoff, new taxa/aliases or full merging parity.
Reference bytes, fixed primary sample universe and unchanged leaf genomes remain.
Ordinary add reconstructs from mutations and ignores stale/invalid source caches;
only a VALID nonempty-UA handle proves an unsupported boundary. It is NOT the
selected-DAG full-DONOR semantic-validation path. Fresh published OUTPUT still
receives full validation.

Cheap handle/kind/shape/aggregate/prestop rejection leaves the builder unchanged.
No graph slot, output/controller/atlas LIMIT or descriptor is acquired; all16
graph slots can be occupied. Accepted native compatibility/allocation failure
poisons until retire and retains its honest partial prefix. Successful add owns
the complete scientific projection once, not a snapshot's lost ancestry; SOURCE
can drop immediately. Post-add stop can return failure with added1, not rollback.
New canonical nodes dirty old-root context progress; edge-only growth creates
no new contexts. BOTH N OR stored E growth force the next prepared-layout miss;
occurrence/weight-only repeats can hit with live minimum/first-equal±0 weights.

The copied29-key `merger_add` response combines the existing19 status fields
with source/attempted/added/add_problem/add_problem_offset/add_ns/source_nodes/
source_edges/cancelled/total_ns. Attempted starts just before native entry;
added means the native call returned successfully, not output publication.
Current add time nests total time; old74/105 publication and all other schemas
stay exact. Actual whole syntax has six atoms; independently described semantic
groups11+6 replace the old full16-clause table using EXISTING apply. Only
no_match advances to another group; pending/error/selected action cannot fall
through. Both groups capture the real predecessor and deduplicate versioned
reads, without cap/fact/refiner growth or a handwritten signature branch.

Independent literal AB→WHOLE C reaches17N/32E/38M but differs from selected C in
THREE exact outer weights and complete UA/outside occurrence history. Repeated
whole input, historical two-root backfill, source drops, old outputs, budget/
poison/held-run/ABA behavior and actual compiled semantic-group helper are checked.
Initial native0.06s/resident0.04s/semantic0.01s and actual CLI four groups/15
children0.18s PASS; ALL five affected FIRST69/69 profiles PASS
R17.75/D37.67/A78.69/U55.21/T187.43s. FIRST host6/6 PASS0.800s is retained; a pre-acquisition metadata-
only allowlist correction removes inherited selected_requests, then fresh7/7
PASS1.011s. Scripts/canonical input checks/science are unchanged. First native
fresh feedback run succeeds but its checker confuses native versus workspace
reservation; failed attempt1/no TSV/retained arm not run remain preserved.
Reviewed checker-only `f97b180` uses the exact native formula; fresh host8/8
PASS0.831s. Distinct attempt2 FIRST COMPLETE pair PASS: the SPR trial is rejected
(score17051 unchanged), but full Fitch feedback17051M combines with the original
into a genuine13300N/13301E/17090M DAG, with one sample choice. Retained inputs
drop BEFORE publication; both arms do two ordinary ingestions/one snapshot.
Fresh→retained merge95.219→96.815ms/process2.454→2.468s is not a speed win;
copy1,270,870B/allocations530/native peak13,514,280B and output charges agree.
Prepared build1/hits0 payload532,032B is not whole ownership/RSS; largest merge
LIMIT1024→896MiB reflects source-free lifetime, not a memory/allocator ranking.
ENTIRE-workflow largest admitted LIMIT is1024→928MiB: common SPR928MiB exceeds
retained merge896MiB. SPR/Fitch takes~2.226s/~90% of retained CLI wall, merge
~96.8ms/~4%; the compact anchored handoff recommendation is useful workflow
leverage, not another micro-cache tiebreaker.
Independent original-packet audit PASS all78 cells/789 sources/50 commands98
responses/six validators/19 inventories/four builder rows, including failed
attempt1 preservation. Final-documentation review/scoped clean-drained closure
PASS; COMPLETE, ordinal5 counted ONCE5/10. Current larch2's SPR "fragment" producer returns a FULL tree,
covered by whole add; compact anchored handoff remains OUR local workflow gap,
not a missing literal compact-fragment reference port.
The completed feedback evaluation requires no accepted-move, timing or biology
win; its rejection is a valid search result. Compact handoff is the next
UNSELECTED recommendation; no sixth campaign is selected or started.

### Retained compact anchored TREE handoff

```text
merger_begin(grow, base);
merger_stage_fragment(grow, fragment);
drop(fragment);
merger_publish_prepared(joined, grow);
merger_retire(grow);
```

SOURCE must be an explicit `anchored_fragment`, including legitimate empty-UA
results from extract→SPR/Fitch; ordinary graphs and full-universe fragments do
not gain this permission. Native `stage_fragment_contexts` strictly validates
the SMALL tree using its OWN fixed UA, then retains only owned root/weight IDs.
The boundary reconstructs absolute genomes, not a parent-context filter. Existing
WAITING/backfill, budget/poison, fresh publication and old-output ownership rules
apply to mixed TREE/DAG intents. No output/slot/new LIMIT is acquired by staging.
The new response has49 keys; old schemas remain unchanged. Execution is SERIAL
at the merger, with no whole-tree expansion or borrowed source state. Detailed
verification and measurement status live in [RESULTS.md](RESULTS.md#sixty-eighth-campaign-retained-compact-anchored-tree-handoff).

### Explicit owned named-graph merge

`merge(OUT, INPUT0[, INPUT1[, INPUT2[, INPUT3]]])` ingests one to four named
graphs in the explicit argument order, then publishes ONE new independently
owned `merged_result`. `OUT` is a free identifier of at most 63 bytes. Loaded,
sampled, Fitch and merged graphs may enter, but must satisfy native merge's
complete reference-UA, reference-sequence bytes, sample-universe/identity and
leaf-genome compatibility rules. Unary canonical collapse and other native
unsupported cases still reject; a graph kind alone does not establish eligibility.
Sample the result before Fitch/anchored-SPR operations.

Each argument contributes its CURRENT scientific projection once. Repetition
counts occurrences in the attempt report, not topology diversity; remerging a
prior result does not replay its original input ancestry. The snapshot has no
original occurrence provenance or resumable merge owner. It retains native
dense topology, primary sample identities, genomes, endpoint mutations and
minimum edge weights; equal-weight ties retain the first stored float bits,
including signed zero. Aliases/labels/annotations/Newick/reference IDs are not
an archival preservation contract, and arbitrary input order is not commutative.

`workspace::merge_graphs(destination, handles, count, output, report, error)`
leaves the caller handle unchanged on any failure. It stages a private merger
and output, discards poisoned/failed owners, and publishes only after snapshot,
full semantic validation and the final stop check. Sources, run science/views,
handles, RNG and load/inspection counters remain unchanged. Admitted descriptor
allocation can raise historical main allocation/peak counters even on failure;
cleanup releases current charges/quota, not historical work.

Admission adds `--merge-bytes` plus `--output-bytes` LIMITs to the COMPLETE
current workspace reservation, counting shared main once. There is no additional
controller reserve. The transient merger outlives snapshot/validation and is
destroyed before return; only the output's private budget remains on success.
The reset report retains actual ordered add prefixes, native work and both
budget peaks; merger current is zero after return, output current is zero on
failure. Quota is not allocation; owner-peak sums are historical envelopes,
not simultaneous memory observations. Neither is process RSS.

The entire merge path is currently SERIAL: requested workspace workers are
reported separately from `workers_used=1` after entry (0 on early rejection).
Stop checks occur between synchronous operations, not within add/snapshot/
validation. No P4 merge scaling or responsive background job is implied.
Success commits before response output; a stream failure retains the result.
Consumed successful/failed replay never merges or prints fresh state again,
including after input/output names are dropped and reused.

### Explicit native save

`save(NAME, "PATH")` exclusively creates a new plain native protobuf from any
loaded, sampled, merged or Fitch graph with a reference-UA boundary; fragments
always reject, including reference-UA fragments. The path must not already exist; existing files,
symlinks, FIFOs, devices and stream aliases are not overwritten. Saving leaves
graph ownership, handles, load/inspection counters, scientific state and run
views unchanged, including when a run is failed or finalized. It is synchronous,
ignores the search stop token and does not finish a run or snapshot its evolving
private working trees.

This is the existing native wire projection, not an archival checkpoint:
dense IDs/topology, primary sample identities, mutations/weights and reference
are written. Full aliases, annotations, labels, original provenance/MAT metadata
and genome handles are not preserved. Reload with `load(NEW_NAME, "PATH")`;
do not expect archival equality with the original graph or a resumable session.
The wire has NO UA-genome field. Both native owned-graph and sampled-view
writers now reject an invalid actual UA/handle or a nonempty fixed-UA genome
BEFORE writer scratch allocation or file creation, rather than silently losing
inherited states on reload. Views must map dense node0 to the source's actual
UA; no reference root is assumed. Rejected boundaries have zero encoded/written/
work counters (the timed overload still records elapsed time). Ordinary
reference-UA bytes and exclusive/partial-file failure behavior are unchanged;
there is no rebasing, implicit boundary edge or complete-fragment export.

An explicit OWNED-payload native API supports proof callers that preserve the
boundary OUTSIDE the protobuf:
`save_native_with_external_boundary(graph, seed, path, memory, error[, metrics])`.
Its nonnull valid `root_genome_boundary` must exactly match the actual UA genome
by CONTENT, not merely handle/count, before writer scratch allocation or file
creation. Missing/invalid/mismatching seeds reject. The seed is NOT serialized
or retained; the caller must separately preserve it and supply it through
load/finalize/validation on reload. The PB alone is not a complete fixed-boundary
graph. This is not an unchecked escape or new resident command: default owned/
view save guards and the workspace's ban on ALL fragment saves remain intact.
Ordinary wire bytes, exclusivity and partial-file behavior are unchanged.

The const typed API is
`workspace::save_graph(handle, path, writer_budget, error, native_save_metrics)`.
Its writer budget must be dedicated, empty and external to all workspace/run
owners; it may be reused after the call returns with zero live scratch. The
dispatcher supplies a local 128 KiB limit, transiently admitted in addition to
complete workspace reservations. The writer acquires one 64 KiB staging buffer
plus its allocation header before exclusive file creation, then releases it
on every return. This limit is not allocated graph storage or an RSS cap.

Metrics reset before preflight. Writer allocations/scratch, encoded staging
stores, actual bytes written and write syscalls are reported separately from
unchanged graph-owned counters. `tracked_copy_bytes` is the writer's explicit
copy-counter delta, not a claim that serialization performs no staging stores.

A writer failure can leave a NEW partial file—or a complete file if closing
fails—even though that command is not in the committed prefix. No automatic
unlink, retry or filesystem rollback occurs. A successful save commits before
response output; a later output failure retains the saved file and that command.
Replaying either consumed submission cannot write again, even after its path or
workspace changes; a new explicit submission is a new attempt. There is no
atomic rename, fsync, durability or archival guarantee.

### Explicit resource limits

`--memory-bytes` defaults to 512 MiB of accounted application ownership, not an
RSS cap. `--parser-bytes` separately bounds ckit arena storage (default 16 MiB);
that arena is not included in workspace graph ownership/reservations. Its small
core-owner mapping and ckit worker stacks are outside the arena too. The
frontend's small application owner and loader worker stacks use the main budget.
File mappings and CDRA virtual-address reservations are distinct from owned
bytes and process RSS; these limits do not cap process RSS or total address space.

The flat scientific caps are independent stable budgets, not one resizable pool:

| Flag | Default | Budget scope |
| --- | --- | --- |
| `--aggregate-bytes` | 12 GiB | Conservative aggregate admission reservation |
| `--controller-bytes` | 128 MiB | Retained controller/executor/atlas, or transient sampling/Fitch/SPR runtime and bounded journals |
| `--seed-bytes` | 128 MiB | Each of four seed owners |
| `--working-bytes` | 128 MiB | Each retained or one-shot SPR working/projection owner |
| `--score-bytes` | 128 MiB | Each retained-run scoring owner and each opt-in CURRENT/refresh verification lane |
| `--merge-bytes` | 2 GiB | Retained search merger, or transient named-graph merger |
| `--output-bytes` | 2 GiB | Each batch-sample/finished/Fitch/SPR/named-merge result, including operation scratch |

Aggregate admission counts the main budget LIMIT once, the full live run quotas
and a future finish-output limit, plus every held batch-sample/finished/Fitch/SPR/named-merge
result limit.
Finish transfers its reserved future-output quota to the new result; source
ownership is not counted twice. Retirement releases only the remaining run
quotas; held named-result limits still count when admitting the next run.
Use `drop(RESULT)` to release an unneeded result's private quota independently.
Reservations are not allocations. Stats report unique current
`workspace_owned_bytes` and `reserved_bytes`, not per-object
memory or RSS; inspect's independent owner-peak sum is a conservative historical
upper-bound envelope, not a simultaneous process-memory sample.

Resident Fitch admission adds one transient controller LIMIT plus
`job_count * output LIMIT` to complete current workspace reservations using
checked arithmetic. Four default 2 GiB outputs plus a 4 GiB main already exceed
the 12 GiB aggregate once controller reserve is added: choose smaller explicit
quotas or a larger aggregate, rather than expecting an implicit fallback.

`--max-search-nodes`/`--max-search-leaves` default to 4,096/2,048 per local anchor,
or per ORIGINAL whole input for one-shot `spr`; these are not global DAG-source
bounds. One-shot candidates/results may grow under the separate workspace/API
`max_nodes`/`max_edges` and private memory/work caps. `--attempts` defaults to
1,000 candidate attempts per
valid trial; `--tile-sites` defaults to 16. `--max-active-sites` (default 1,000,000)
and `--max-node-site-work` (default 1,000,000,000) bound Fitch work. All CLI resource
limits must be positive.
`--max-source-bytes` caps one command submission (default 1 MiB), not a whole
streaming script. `--max-input-bytes` caps encoded/decoded native input and spool
bytes (default 1 TiB). `--workers` accepts 1 or 4 for loading, refinement and the
scientific jobs; it does not make command effects concurrent. See
`build/larch3 --help` for the full option list and [PLAN.md](PLAN.md) for current
campaign/evaluation status. No new large-data timing or allocator-win claim is
implied by this command interface.

## Existing scientific workloads

Campaign13 samples independently owned trees from a frozen DAG, using libogi's
planned pool, frame domain and task scope. On the full 588,825-leaf input, four
workers improve extraction-plus-exact-validation batch medians 3.63× / 3.54×
on chain/CDRA, and whole runs 2.17× / 2.15×. Serial source preparation, increased
CPU/RSS and CDRA's larger owned reservations remain explicit in
[the results](RESULTS.md#thirteenth-campaign-deterministic-sampling-and-planned-parallel-batches).
This is parallel independent-tree work, not intra-DAG parallel validation or
concurrent mutation of a merge owner. The
[earlier parallel-work direction](PLAN.md#next-campaign-direction-graph-workloads-and-planned-parallel-execution)
now has a separate bounded fixed-topology Fitch/scoring mode, described below.
Campaign14 evaluates four retained 9,984-leaf sample-ID jobs (three distinct
selections): four-worker reassignment plus
full verification takes 7.54 / 7.58 s on chain/CDRA with copied genomes; whole
runs take 7.65 / 7.70 s. Shared genomes copy less but are slower here. See
[the bounded Fitch results](RESULTS.md#fourteenth-campaign-bounded-tree-fitch-and-parallel-scoring)
for all policies, exact science and resource costs. Full588,825-leaf Fitch has
not been evaluated; site tiling bounds memory, not CPU work.
Campaign15 delivers one bounded scored-SPR round. Four 9,984-leaf candidates take
7.76 / 7.75 s as a four-worker batch on chain/CDRA copied genomes; whole runs
take 13.89 / 14.10 s, including serial normalization. Every random real candidate
is worse, so the incumbent is correctly retained. See
[the scored-SPR results](RESULTS.md#fifteenth-campaign-one-bounded-scored-spr-round)
for exact proofs, all controls and memory/CPU costs.
Campaign16 delivers bounded evolving-incumbent sessions: normalize once, evaluate
three rounds of four candidates, promote strict winners and accumulate them
serially. On the same 9,984-leaf input, copied-genome sessions take 31.06 / 30.59 s
whole with four workers on chain/CDRA, versus 82.73 / 81.75 s with one worker.
Four workers cost 23–25% more CPU. All 12 random real proposals are worse; tiny
independent cases prove two actual promotions. See
[the session results](RESULTS.md#sixteenth-campaign-bounded-evolving-incumbent-scored-spr-sessions)
for exact proofs, reservations and limitations. Bounded anchored fragments are
described below; further validation/merge parallelism remains planned.
Private merge-index diagnostics are useful, not a
prerequisite. Runtime utilities stay libogi-first; mature general additions move
upstream. UShER loading remains serial.

Campaign17 evaluates four bounded clades from the full588,825-leaf source.
Four-worker local batches take0.108 /0.114 s on chain/CDRA shared genomes,
about2.2× faster than one worker. Whole runs take14.52 /15.37 s: source setup
and final snapshot/validation account for over99%. No real proposal improves;
tiny independent cases prove actual anchored publication. See
[the anchored-clade results](RESULTS.md#seventeenth-campaign-bounded-anchored-clade-evaluation-and-merging)
for proof scope, copies and reservations. Reusing a frozen source across bounded
clade batches is implemented by the bounded session API described below;
campaign18 evaluates that retention separately from local search quality.

## Build and test

The current local setup needs CMake 3.31+, the installed GCC-trunk C++26
reflection compiler, libogi, pthreads, Python 3 for verification tools, and
optionally the C zlib library for gzip input. CMake defaults to the development
checkouts reviewed in the plan:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

When updating an existing build, use a new build directory or reconfigure with
`cmake --fresh` and pass your settings with the `LARCH3_` option names.

Override `CMAKE_CXX_COMPILER`, `LARCH3_LIBOGI_SOURCE`,
`LARCH3_CKIT_SOURCE`, and `LARCH3_LARCH2_SOURCE` to use other paths.
The resident executable builds by default against the local ckit checkout;
`LARCH3_BUILD_LARCH3=OFF` preserves a build without that executable/dependency.
`LARCH3_BUILD_REFERENCE=OFF`
builds without the independent larch2 executable and its differential tests.
`LARCH3_WITH_ZLIB=OFF` additionally removes gzip compatibility; combine it
with reference building disabled. Default application builds use libogi's strict
profile and do not link the hosted C++ runtime. The reference utility is a
separate hosted executable using the existing larch2 implementation.

Debug, AddressSanitizer, UndefinedBehaviorSanitizer, and ThreadSanitizer builds
can be selected through `CMAKE_BUILD_TYPE` and
`LARCH3_SANITIZER=address|undefined|thread`. Those development builds retain
the no-hosted-C++-header compile profile but permit the compiler's runtime
linkage for instrumentation; their dependencies are not the default runtime
closure. UndefinedBehaviorSanitizer failures stop execution.

## Loading

```sh
build/ogi-phylo --format native --storage chain --workers 4 input.pb.gz
build/ogi-phylo --format usher --reference reference.fa --validate tree.pb
build/ogi-phylo --format native --storage cdra --memory-bytes 268435456 input.pb
build/ogi-phylo --format native --genomes copied input.pb
```

The reference accepts a raw sequence or a single-record FASTA. Input may be
plain protobuf, gzip regardless of filename, a FIFO, or `-` for stdin. Plain
regular files are mapped. Gzip and non-seekable inputs use bounded buffers and
an anonymous temporary file, which is mapped for the planning/fill passes.
This avoids retaining the complete decompressed input in owned heap storage;
the final graph remains resident in memory.

`--help` lists node, edge, record, encoded/decoded input, temporary-file, and
owned-memory limits. Input files must remain unchanged during the load.

The native importer sorts node source IDs for deterministic dense node handles;
edge runtime order follows source wire order, not archival edge-ID sorting.
It plans all final tables and decodes edge batches into disjoint ranges. Each batch
contains up to 256 edges. Requested workers are capped at 64; small inputs use
fewer workers. Worker stacks are explicitly budgeted at 256 KiB per additional
worker, using libogi thread wrappers. UShER import is currently serial; its
Newick parser is iterative, with indexed condensed-name lookup. Metrics report
requested and actually used workers.

## Storage and semantics

Both import storage policies use libogi `chain` tables with capacity acquired before
materialization. The `chain` policy obtains exact planned backing spans from
the owned-memory budget. The `cdra` policy obtains whole dyadic reservations
from a 4 GiB virtual arena with 4 KiB leaves, then uses a bump allocator inside
each reservation for the normal chain block layout. The CDRA token is released
only after its table is destroyed. This compares coarse backing policies; it
does not establish a general `chain_allocator` replacement.

Growing genome and merge records use fixed-size append-only chunks, obtained
from the same backing pool. Their descriptor arrays can grow without moving
published records. This remains a comparison of backing policies with the same
logical layout, not a claim that CDRA replaces arbitrary chain allocation.
For growing records, `--storage chain` names the exact malloc-backed pool
policy; the append chunks themselves are not internally `ogi::chain`.

Nodes, edges, mutations, alternative alleles, strings, sample names, and clade
annotations have separate stores. Incoming and outgoing adjacency use planned
offsets. Addresses stay stable until graph destruction. Source IDs, original
Newick labels/text, reference identifiers, chromosome strings, all condensed
names, alternative alleles, annotations, and edge-weight bits are retained.
Expanded UShER siblings share immutable mutation/annotation ranges and retain
their source node ID as provenance; runtime handles remain distinct.

The compatibility projection reconstructs sparse compact genomes using the
first mutant allele, matching larch2. It preserves other alternatives in the
source model. Reference letters outside A/C/G/T project to A; the original
reference bytes remain available. Mutation records at the same position use
last-write-wins in this projection. Native sample selection follows the first
name from the last
nonempty source name record while retaining all names. Missing sample labels
use compact-genome text; native duplicates receive deterministic numeric
suffixes. Assignment of these synthetic suffixes can differ from larch2's
unordered iteration when otherwise identical unnamed leaves occupy different
positions; explicit source sample names avoid that ambiguity.

Every successful load checks payload ranges, mutation scalar bounds, one root,
acyclicity/reachability, contiguous clade indices, and duplicate children, then
reconstructs compact genomes. `--validate` additionally runs the exact semantic
validator described below. Parent and reference nucleotide fields are
retained/range-checked, but their contextual consistency is not yet independently
verified. Full ambiguity semantics, appendable dagbin and out-of-core algorithms
remain later campaigns.

Inconsistent source DAGs can produce traversal-dependent compatibility genomes.
For example, larch2's `data/madag/fluC_PB2_10taxa.pb` is an inconsistent-clade
reproducer: its topology and source payloads match, but `--validate` rejects
conflicting incoming genomes. It is a negative semantic fixture, not a
performance-equivalence workload.

## Exact semantic validation

`validate_semantics` in [graph.hpp](include/larch3/graph.hpp) is read-only and
budgeted. It checks actual edge records, payload ranges, adjacency coverage,
node kinds, clade ordering and the supplied topological order; it does not treat
the finalized flag or `edges = nodes - 1` alone as proof of valid structure.
All incoming edges must derive their stored child genome under the documented
first-allele, last-write-wins and reference projection.

A verified tree has one parent per non-UA node and one edge per parent/clade.
Its distinct child subtrees are structurally disjoint, so validation needs no
descendant sets. General DAGs use the persistent exact set engine to check
equal leaf sets within alternatives and disjoint leaf sets across clades.
These validation sets identify runtime leaf nodes, preserving the original
validator's behavior; unique sample names are a separate merge/SPR policy.
Validation's temporary set store uses malloc-backed scratch storage regardless
of the graph's backing policy and is charged to the caller's owned-memory
budget.

Genome checks normalize each edge's effective writes and use read-only point
lookups and exact parent/child differences. They neither copy full inherited
genomes nor add versions to the source store. Shared subtrees can be skipped
exactly; copied-mode or substantially different genomes can still require
long scans. Unsorted mutation lists require sorting, and arbitrary DAG set
unions can visit substantial structure. This removes the dense matrix, not
every workload-dependent cost. Optional `validation_metrics` report the tree
path, checked records, set storage/union work and genome-query work.

`validate_semantics_dense` retains the independent full-copy/bit-matrix oracle
for small tests. Its explicit matrix cap defaults to 64 MiB, in addition to the
caller budget. It is an API-only diagnostic, not an automatic large-input
fallback or the implementation behind `--validate`.

## Shared inherited genomes

`--genomes shared` is the default; `--genomes copied` retains the full-copy
algorithm for comparison. Both expose a store-owned `genome_handle`, ordered
cursor, materialization and exact equality through
[genome.hpp](include/larch3/genome.hpp). Graph nodes hold handles rather than
offsets into one moving flat buffer.

Shared mode uses immutable, exactly interned Patricia branches and encoded
leaves. An unchanged branch reuses its parent's handle; a site change creates
only its changed search path. Reversions remove that site. Different mutation
histories reaching equal states canonicalize exactly. Hash collisions do not
establish equality. Copied mode batches a whole edge's mutations in scratch
before retaining its complete result; it does not create a copy per mutation.

Handles and cursors belong to their store. Published versions remain valid
until that owner is destroyed, with no per-version collection. Failed updates
leave outputs and old versions intact, but may retain unpublished path nodes
until owner destruction. This is an explicit lifetime tradeoff, not a garbage
collector. Materialization is optional and charged to the supplied budget;
hot paths can use ordered cursors instead.

`genome_store::compare` compares sparse `(position, base)` entry sequences;
`begin_difference`/`next_difference` yield ordered differences with explicit
presence flags. Missing entries are not a nucleotide value: the graph adapter
supplies the reference base when producing biological mutations. Same-owner
shared queries align Patricia ranges and skip exactly identical subtrees.
Copied and foreign-store queries use exact cursor fallbacks; neither coincident
foreign IDs nor fingerprints justify a skip. Both owners must outlive a query
cursor. Queries allocate no memory; optional caller-owned work counters report
expanded branches, inspected leaves and skipped subtrees/entries.
`genome_store::lookup` checks a single position without allocation or mutation;
its presence flag distinguishes an absent entry from a stored A code. The
store does not supply a biological reference base on the caller's behalf.

## Incremental merging

```sh
build/ogi-phylo --merge --format native --storage chain --genomes shared a.pb b.pb
build/ogi-phylo --merge --format usher --reference reference.fa a.pb.gz b.pb.gz
build/ogi-phylo --merge --snapshot-each --format native --dump a.pb b.pb
```

The [merge_dag API](include/larch3/merge.hpp) provides `initialize`, `add`,
`snapshot`, and stable owner-local node/edge access. `add` owns its canonical
data: input maps and graphs may be destroyed immediately afterward. Snapshots
own separate graph storage and remain valid after further additions or merger
destruction. Their IDs are not the merger's IDs. Public merge record addresses
and handles do not move as chunks or indexes grow. Serialize owner operations,
including snapshots and additions; diagnostic counters are not concurrent
atomics. Reclamation is destruction of the complete owner.

Merge identity uses exact compact genomes, sample identities and canonical
clade leaf sets, following larch2's scientific projection. Strings are interned
in owned slabs. Input source IDs and clade numbers are not canonical identity.
Equal sequences with different sample names remain different leaves. Duplicate
nodes/edges retain source occurrence counts; duplicate edge and synthesized
root-edge weights keep the minimum. Equal-weight ties retain the first source's
bits, including signed zero, matching larch2. Snapshot ordering is canonical;
bitwise determinism assumes a fixed input sequence when such ties differ.

Inputs must be finalized, subsequently unmodified, semantically valid complete
DAGs with byte-identical references and the same sample-identity universe.
Different topologies on the same taxa are supported. Conflicting genomes for
one named sample, differing/partial sample universes, nonfinite weights, and
canonicalization that creates self-edges or cycles are rejected explicitly.
The reference tool checks reference/sample compatibility around its actual
larch2 merge implementation. It does not silently rename conflicting samples
to their sequences. larch2's canonicalization can itself produce invalid unary
self-edges/cycles; that behavior is not treated as a valid-output oracle.
Unbound fragment/forest union and degenerate unary-history normalization are not
implemented; complete-clade replacements use the anchored API below.

Ordinary `add` projects genomes from mutation records and ignores cached node
genomes, including invalid or stale cached UA handles. A valid nonempty cached
UA is rejected: fixed-boundary fragments must use `add_anchored`. This guard
also rejects a deliberately substituted valid nonempty UA cache. Ordinary merger
initialization and snapshots reject explicit `root_boundary` options.

An unsuccessful `add` poisons the merge owner: destruction is safe, but later
additions/snapshots fail. There is no rollback promise. A snapshot requires a
fresh output graph; failed snapshots can be destroyed and retried into a new
graph without poisoning the merger. Source occurrence counts are the retained
merge provenance, not complete original protobuf records. Chromosome strings,
ambiguity alternatives, annotations and original IDs remain in imported source
graphs; the merged snapshot is a compatibility projection, not an archive.

Shared-owner to shared-output snapshots transfer known genomes into the
output's own store instead of reconstructing them again from emitted edges.
A private, one-snapshot batch memoizes source-branch IDs to destination-owned
IDs and exact-interns each reachable branch once across all output roots.
Empty genomes and encoded leaves are values, not borrowed allocations. The
temporary dense map is charged to the output budget and includes the source's
historical stored branches, not just reachable ones; even trivial imports can
pay that preparation cost. No full genome-member or output-handle vector is
materialized. The map and session die before returning, and the output remains
usable after destroying the merger and source graphs.

Only the private destination-bound path skips reconstruction. Normal payload,
adjacency, clade, root and topology checks remain, with checks for complete
destination handles and an empty UA before publishing the graph. Raw handles
have no owner tags: range checks alone cannot establish provenance; controlled
transfer establishes it. Public loader finalization still reconstructs from
incoming edges, and copied/cross-mode snapshots retain that path. No public
trust flag, automatic allocation-pressure fallback or strategy knob is added.
The extra map can change budget admission/peak; transfer is not a promise of
less memory or faster execution on every workload.

Merging checks alternative incoming genomes and canonical leaf/clade sets
without the optional dense validator. [Persistent leaf sets](include/larch3/leaf_set.hpp)
use exactly interned Patricia branches, canonical union and exact overlap
detection instead of flattening descendant lists at each ancestor. The first
complete sample universe establishes immutable sample-byte lexical ranks;
arrival-order IDs never stand in for this order. Subsequent inputs must name
the same universe. Singleton ranks are encoded directly in handles; branches
and indexes remain owned until merger destruction. Failed unions preserve old
handles/outputs but may retain unpublished branches until that destruction.

Merge construction and general DAG validation use planned multiway union:
check equal alternatives, then combine one set per distinct clade. The
`leaf_set_workspace` explicitly reserves capacity for `unite_many`; calls do
not grow it implicitly. The workspace is reused across a stage and released
afterward. Planning follows the largest distinct-clade count, not the number
of alternative edges. A verified tree still needs no descendant-set workspace.

Multiway construction partitions Patricia prefixes and interns only completed
result branches, reusing intact input subtrees. It does not retain successive
prefix-fold versions or materialize descendant members. A fresh union of n
distinct singletons needs n-1 branches for n>=1; already interned canonical
results add none.
The binary `unite` API remains available. Both operations report exact overlap,
including repeated equal operands; failed publication leaves prior handles
and output arguments usable, but staged branches can remain owned.

The reusable workspace reserves at most 64 root-ID slots per planned operand
(63 rank bits plus the active frontier). At 2,738 operands that is 1,401,856
payload bytes, plus a separate operand-handle buffer and bounded stack frames.
All allocations are budgeted/scratch-tagged. Zero/one-operand calls need no
frontier storage. The workspace retains no input/store pointers, and can be
reused after those owners die; results belong to their set store, not scratch.

Set union and ordering reuse shared subtrees, including when sorting clade
partitions. On caterpillars, retained set branches grow with changed trie paths
rather than the sum of descendant memberships. Arbitrary unions can still visit
large structures: this is not a universal linear-time graph algorithm or a
solution to all extreme-scale memory limits. Snapshot planning caches each
edge's clade and remapped endpoints once, then sorts integer keys. Genome
ordering and both mutation count/write passes use the subtree-aware operations.
Canonical snapshots place leaves directly using the existing dense lexical
sample ranks, keeping UA first and comparing only internal nodes. Counts,
rank bounds, unique destinations and coverage are checked. Numeric interner
IDs never substitute for sample/genome/partition order.

Internal IDs use a fixed bottom-up merge sort with the same exact comparator.
The key-preparation reference buffer becomes disjoint sorting scratch once the
rank builders finish; no new allocation, budget admission or fallback policy is
added. The original reference-index remap stays valid until ordering completes.
Scratch and ranks are released before active-edge/output allocation. A failed
comparison discards the private partial order without poisoning the merger or
changing previously published snapshots.

Snapshot-local rank plans select genuinely repeated internal genome keys and
partition keys used in tied-genome groups. Selected keys are ordered with exact
comparators; cached ordinals are used only when both operands are selected,
with exact fallback otherwise. Leaf-only genomes and unrelated dictionaries
are not ranked. Snapshot consumers conservatively compile a key batch only when
every eligible reference belongs to a repeated ID group. Partial coverage takes
the direct path before exact ranking or rank-array allocation, while the
private generic helper still supports partial ranks. Numeric grouping remains
budgeted and timed. This policy can reject useful partial reuse; it targets
complete repeated motifs rather than claiming optimal automatic selection.
Selection, construction and result buffers use the snapshot
output budget, which may differ from the merger budget. Plans are discarded
after each attempt and rebuilt after additions or repeated snapshots: there
is no persistent cache or borrowed source/snapshot pointer to invalidate.

The resulting graph still receives normal structural validation and independent
owned genome reconstruction. `--validate` remains optional on ordinary merge
snapshots and now uses the scalable exact validator.

## Preparing the real 20B workload

The optional hosted converter loads the original MAT with larch2 and saves plain
native protobuf directly. It does **not** use a utility's implicit one-input
merge, trim or binarization. Preparation is separate from timed application work:

```sh
python3 tools/convert_20b.py \
  --converter build/ogi_phylo_convert_reference \
  --verifier build/ogi_phylo_verify_native \
  --input /home/ogi-agent/matsen/larch/data/20B/20B_start_tree_no_ancestral.pb.gz \
  --reference /home/ogi-agent/matsen/larch/data/20B/ref_seq_noancestral.txt.gz \
  --directory build/workloads/campaign4 --prefix 20b \
  --manifest results/campaign4-convert-20b.json
```

Use fresh output/manifest paths. Original inputs are never overwritten. The
driver retains hashes, source/build/binary identities, resource caps and native
process measurements. The independently loaded larch2 graph also produces a
streamed binary inventory; the strict verifier compares every mapped node,
sample, genome entry, edge endpoint/clade, weight bit and projected mutation,
not just hashes or totals. This is the existing first-allele scientific
projection, not an archival MAT conversion: MAT-only annotations, condensed
groups, original numbering/Newick and mutation `ref_nuc` are not preserved by
the reference native saver.

`--subtree-leaves N` explicitly chooses the largest complete existing clade at
or below that cap (source-index tie break), retaining original ancestral states
and adding a reference-to-subtree-root anchor. It is a derivative benchmark,
not a replacement for full-data acceptance. The 20B dataset has 588,825 samples;
its name does not mean twenty billion records.

## DAG tree sampling

```sh
mkdir -p build/samples
build-campaign13/ogi-phylo --format native --storage chain --genomes shared \
  --workers 1 --sample-trees 4 --sample-seed 1979 --sample-start 0 \
  --sample-workers 4 --memory-bytes 4294967296 --sample-job-bytes 536870912 \
  --sample-save-prefix build/samples/run input.native.pb
```

Sampling accepts one input, separately from ordinary merge/SPR modes. Native or
UShER inputs use their normal loading rules. `--workers` controls native decoding;
`--sample-workers` controls independent extraction AND exact-validation jobs.
Both jobs and worker count are explicitly bounded. Four outputs remain live
through join/reduction even with one worker. A multi-output run cannot use
`--dump`; a single-output dump has the usual stdout/stderr split. Native/map
exports are optional, exclusive and included in the CLI's complete time.

The [tree_sampler API](include/larch3/sampling.hpp) exactly validates a source
once, then borrows its frozen graph. It must not change during sampler use.
Sampling/verification take caller-local observations and scratch; they do not
write source query metrics or share a mutable MergeDAG/working-tree owner.
One source edge is selected per reached clade, including UA alternatives. This
is locally uniform, NOT uniform over complete represented trees, weighted or
minimum-parsimony sampling. Aliased names do not collapse runtime leaves.

Reproducibility is defined for the same frozen runtime graph, seed and logical
sample ID, independent of scheduling/worker count. Nodes are visited breadth
first and clades in their finalized ascending order. The SplitMix64 state starts
at `seed ^ mix(id + 0x9e3779b97f4a7c15)`; each draw adds that constant before the
standard avalanche (multipliers `0xbf58476d1ce4e5b9`, `0x94d049bb133111eb`, shifts
30/27/31). Reject draws below `(-bound)%bound` before modulo. Singleton clades
consume no draw. Arbitrary source ID/alternative reorderings may change choices;
sample IDs are never derived from worker IDs. Signatures are diagnostics, not
scientific-equivalence proofs.

Outputs own selected node/edge/genome data, weights and ordered mutation/allele
payloads. Initially each copies the complete source text/sample/annotation
tables, including unused entries; this cost is reported, not hidden. Stale
Newick is cleared. Shared/shared extraction uses the existing private owned
genome transfer, importing every selected node; other combinations reconstruct
normally. Exact verification proves full tree embedding, reached-clade and
runtime-leaf coverage, payloads and ALL node genomes, plus semantic validation.
Outputs survive source/sampler/executor destruction; their budgets must outlive
them. Failed fresh outputs must be discarded before retrying.

`sample_batch` uses planned libogi pool/frame-domain/task-scope storage, not
hosted STL scheduling. Each active job needs a distinct private budget/output;
the non-atomic budgets cannot be shared with another job or the controller/
source budget. Admission sums unique source/control live charges, planned
aligned control roots (including allocation headers) and private job LIMITS.
This conservative reservation is not allocated memory. The CLI's `--memory-bytes`
is the aggregate cap; `--sample-job-bytes` caps each output plus its scratch
(default 128 MiB). Executor resources are released before returning. Separately
reported live bytes are actual retained sums; SUM of individual peaks is only
a conservative peak envelope, NOT observed simultaneous high-water. Queue
capacity/bytes are work-ring BYTES, not slots. Planned/reserved/metadata totals
include transient executor roots; they are not retained-live measurements.
CDRA reserves 4 GiB per graph pool, so source plus four outputs needs 20 GiB VA
even when owned storage is much smaller. `virtual_arena_bytes` also includes
the executor planner's virtual queue bytes (reported by `sampling_queue_bytes`),
including in chain mode. This is planned address-span accounting, not a
graph-arena-only total, a process-wide VA measurement or another mapping.

Accepted tasks are joined before stopping the pool or releasing frame/root
storage. Logical job failures do not cancel independent siblings; successes
remain valid and the returned error picks the lowest failing logical ID, then
original slot. Optional caller `ogi::stop_token` cancellation acts at phase
boundaries, not mid-kernel, and its stop-state owner must outlive the call.
Cancelled/failed outputs are not published as verified successes.

Exports are `run.sample-ID.pb` plus `run.sample-ID.map`. Native output is the
existing scientific projection, not an archive of annotations/alternate names.
The map preserves source RUNTIME provenance: eight magic bytes `OGISMAP1`, then
little-endian u64 seed, logical ID, node count, edge count, followed by node and
edge source-runtime IDs in output-runtime order. It contains no pointers and is
not a stable cross-snapshot identity format. The independent
`ogi_phylo_verify_sampling --source INPUT --candidate OUTPUT --map MAP --seed N --id N`
checks actual bytes, complete source embedding/genomes and the seeded choices.
Benchmark proof exports occur outside its timed no-export recipe; requested
normal CLI exports remain inside `total_seconds`.

Sampling metrics separate source load/preparation, executor preparation, batch
wall time and per-ID work. Per-ID durations summed over parallel jobs are NOT
disjoint wall-time components. `sample_ID_genome_seconds` measures private shared
transfer preparation/import/cleanup only; copied/cross-mode reconstruction is
inside `sample_ID_finalize_seconds`, so a zero transfer time does not mean no
genome work. Per-ID workspace is maximum selection/transfer-map payload,
excluding headers and finalizer/verification scratch (covered by budget peaks).
Payload-copy bytes describe logical copied records/tables, not measured hardware
traffic; tracked copies sum each budget ledger once. Top-level `nodes`, `edges`
and `leaves` sum all retained outputs. The legacy source loader's
`source_payload_copied_bytes` is a separate direct-text-copy observation, not
necessarily included in its budget's tracked-copy ledger; it must not be
silently assumed a subset or added twice. New sampled payload copies are
included in their private ledgers. The CLI recomputes aggregate owned-live,
peak/scratch, allocation and tracked-copy ledgers AFTER optional exports, as it
does per-ID ledgers, so export scratch/allocations are included. Admission and
planned/backing/metadata/index/VA fields retain the pre-export batch snapshot.
Timed recipes disable exports.
Top-level output sums are marked by
`sampling_output_totals_are_summed=1`; `baseline_*` describes the one source DAG,
not an older sampling implementation. Failed exports may leave new partial
files; existing files are never overwritten.

Sampling is parallel independent-tree extraction/validation. It does not perform
ancestral reassignment; the separate Fitch mode below does. Intra-DAG parallel
validation, concurrent mutation of a merge owner and a scored SPR optimizer
remain explicit subsequent campaigns.

### Persistent sampling sessions

```sh
build-campaign21/ogi-phylo --format native --storage chain --genomes shared \
  --workers 1 --sample-trees 4 --sample-waves 4 --sample-start 0 \
  --sample-seed 1979 --sample-workers 4 --memory-bytes 12884901888 \
  --sample-job-bytes 2147483648 enriched.native.pb
```

Explicit `--sample-waves` selects `operation=sampling_session`; ordinary
sampling without this flag keeps its existing behavior. `--sample-trees` now
specifies reusable width, not total jobs. Width and waves are each 1..64, total
jobs are at most 4,096, and logical ID is `start + wave*width + slot`. Shape and
ID overflow are rejected before opening the input. Only one total job permits
`--dump`. Seeds, choices, scientific output and existing exclusive
`.sample-ID.pb/.map` exports are unchanged.

The [sampling_session API](include/larch3/sampling_session.hpp) prepares one
immutable source and one planned pool/frame-domain/runtime. Every wave joins
its private extraction/verification jobs before returning. `last_wave()` graph
views remain valid until the next valid `run_wave()` retires them; consume or
export them first. The CLI exports every wave before retirement. Only width
output graphs/budgets remain live, including with one worker. Source and its
budget outlive the session; persistent private budgets outlive their outputs.
Keep any borrowed cancellation stop-state owner alive for every future wave
that can use it; cancellation tokens do not extend that owner's lifetime.
Pointer-free wave/job journals survive retirement. There is no evolving source,
shared mutable graph/budget, unbounded stream or change to the sampling policy.

Session `nodes`, `edges`, `leaves` and `sampling_count` describe ALL produced
jobs, including retired outputs (`sampling_output_totals_include_retired=1`).
`sampling_retained_*` describe only the final live wave. Per-ID scientific
observations retain the ordinary names. Per-ID owned peaks/allocation/copy
counters are CUMULATIVE for that slot, not summable independent job ledgers.
`allocation_delta` / `tracked_copy_delta_bytes` describe that use's kernel;
`export_allocation_delta` / `export_tracked_copy_delta_bytes` separately describe
optional export. `sample_ID_kernel_*` and API journals are pre-export snapshots;
ordinary `sample_ID_owned_*` and terminal `session_slot_N_*` include exports.
Aggregate owned/peak/scratch/allocation/copy totals visit every persistent
budget exactly once, including setup scratch and all exports. Independent peak
sums remain conservative envelopes, not simultaneous measurements or RSS.

`planned_bytes`, `reserved_bytes`, `metadata_bytes`, `acquired_index_bytes` and
`acquired_virtual_arena_bytes` describe lifetime acquisitions: source once,
executor once, and each emitted graph once. `index_bytes` and
`virtual_arena_bytes` describe retained source/final-wave/runtime storage.
Per-wave batch geometry repeats the frozen source/runtime for diagnostics and
must NOT be summed as new acquisitions. CDRA still reserves 4 GiB per graph
pool: source plus four current outputs is 20 GiB graph VA, not 68 GiB from all
seventeen graph lifetimes. Planned queue VA is reported separately and included
once. This is not a process-wide address-space observation.

`source_stage_seconds + session_waves_seconds + export_seconds +
controller_seconds` partitions whole time. Waves contain retirement and joined
dispatch, not exports; per-wave exports are also reported. Source/executor
preparation are one-time nested initialization observations, and summed per-ID
durations are not wall-time components. Failed exports can leave partial new
files, never overwrite existing files, and do not bypass verified-output checks.

[Campaign21 measurements](RESULTS.md#twenty-first-campaign-persistent-parallel-sampling-sessions)
cover sixteen full-size samples of the actual enriched 20B DAG. Four-worker
session whole medians are 22.37 / 23.16 s on chain/CDRA, versus 35.84 / 36.23 s
for four fresh four-sample batches, including exact validation in every job.
All sample/map bytes match, with all 588,825 leaves in every sample. Runtime
reuse requires libogi's completion-publication lifetime repair `d7f1a37`.
These are warm-cache development observations, not a universal backing ranking;
owned peak envelopes increase modestly and output payload copies remain large.

### Source-backed sampled-tree views

```sh
build-campaign22/ogi-phylo --format native --storage chain --genomes shared \
  --workers 1 --sample-trees 4 --sample-waves 4 --sample-view \
  --sample-workers 4 --memory-bytes 12884901888 \
  --sample-job-bytes 2147483648 enriched.native.pb
```

`--sample-view` explicitly selects a persistent source-backed session. The
default remains independently owned sampling. The typed
[sampled_tree_view](include/larch3/sampling_view.hpp) owns planned source-ID,
inverse-remapping and adjacency tables, but borrows immutable node/text/sample/
annotation, mutation/allele and genome payloads from the frozen source. Source,
its budget and every payload owner MUST outlive every view and consumer. Neither
source mutation nor reallocation is allowed. A view is not a `graph`, has no
implicit graph conversion, and cannot silently enter mutating Fitch/SPR APIs.
Its references and provenance addresses remain stable until retirement.

The ordinary seed/ID stream, BFS order and choices are unchanged. The source is
exactly validated once; every view then undergoes an exact structural, reached-
clade, source-leaf and keyed-choice projection check. Payload/genome equality is
by borrowing the same immutable records, not by pretending to rerun full genome
validation: view projection genome counters and semantic-validation time are
zero. Every view-only job also performs a complete read-only consumer over
topology/provenance, selected text/sample/annotations, weight bits, mutations,
all alleles and ALL sparse node-genome entries. Its counters/signature are
diagnostics, not scientific proofs. `--sample-consume` enables that same consumer
for owned samples; it is automatic in view modes and allocates no scratch.

Add `--sample-materialize` to explicitly emit the STORED selection into a fresh
independently owned graph, with no second RNG or resampling. The session verifies
that graph completely and consumes its owned payload; outputs survive destruction
of their view/source. `--sample-materialize` requires `--sample-view`. Optional
ordinary `--sample-save-prefix` exports the existing native/map pair in this
bridge mode. View-only mode rejects that flag and `--dump` before opening input:
neither operation secretly materializes a view. Use the explicit direct writer
below when a view should produce native files without owning a graph.

`--sample-view-map-prefix PATH` works in either view mode and exports only
exclusive `PATH.sample-ID.map` files in the existing `OGISMAP1` format, directly
from stored view provenance. It creates no protobuf and never runs the sampler
again. Use a different prefix from an owned bridge export. Direct view maps can
be compared byte-for-byte with canonical independently owned sample maps.
`sampling_view_maps_exported` counts these maps separately from
`sampling_exported_jobs` (all requested native/map pairs); all requested exports belong
to CLI whole time and the same private slot budget, after journal capture.

View and optional owned graph use DISTINCT owning storage pools under ONE
combined `--sample-job-bytes` private quota per stable slot. There is no shared
mutable budget across workers. Current and lifetime-acquired geometry count
both pools exactly once, while budget ledgers visit that slot once. View index
bytes are zero (its topology/remap records are not a genome index). CDRA reserves
4 GiB per pool: source plus four views uses 20 GiB graph/view VA; keeping four
materialized outputs alongside those views uses 36 GiB, plus planned queue VA.
These are planned address spans, not RSS or process-wide VA measurements.

`sampling_output_mode` is `owned`, `source_view` or `view_materialized` when a
new view/consumer mode is requested. Existing per-ID sampling counters describe
selection; view payload-copy bytes are zero. `materialization_*` reports the
explicit bridge's emission/transfer/finalization and copied payload. The
bridge's selection counts, RNG draws, examined-edge count and signature are
INHERITED recipe provenance, not additional draws/scans during materialization.
Count that selection work once; stage timers and allocation/copy deltas describe
actual new work. The view
and materialization stage retained-byte/allocation/copy deltas share the ONE
private ledger; they are not separate budgets or stage peaks. `view_*` and
`materialized_graph_*` distinguish pool geometry; existing per-ID geometry sums
both. `projection_validation_*` records the view check. Existing `validation_*`
is that same check in view-only mode, or full owned verification in bridge mode;
do not sum the duplicate view-only observations. Consumer/materialization and
verification times are separately nested per-job work, not disjoint parallel
wall times. Journals and reusable-slot retirement/failure/cancellation rules
are unchanged; finish every borrowed consumer/export before the next valid wave.

Campaign22 evaluates all three modes with the same full read-only consumer on
sixteen enriched20B samples. See [RESULTS.md](RESULTS.md#twenty-second-campaign-immutable-source-backed-sampled-tree-views)
for proofs, timing ranges and resource tradeoffs. The standalone
`tools/benchmark_sampling_view.py --help` documents preparation/measurement
arguments; it binds campaign21's complete canonical proof manifest. View-only
timing does different ownership/verification work, not identical owned sampling.

### Native export directly from sampled views

```sh
build-campaign23/ogi-phylo --format native --storage chain --genomes shared \
  --workers 1 --sample-trees 4 --sample-waves 4 --sample-view \
  --sample-workers 4 --memory-bytes 12884901888 \
  --sample-job-bytes 2147483648 \
  --sample-view-save-prefix build/samples/direct enriched.native.pb
```

`--sample-view-save-prefix PATH` requires `--sample-view` and rejects
`--sample-materialize`, ordinary `--sample-save-prefix` and `--dump` before
opening input. It exclusively creates `PATH.sample-ID.pb` and
`PATH.sample-ID.map` for every verified view, before the next wave retires it.
The directory must already exist. An optional `--sample-view-map-prefix` may
export another map at a DIFFERENT prefix; identical prefixes and empty prefixes
are rejected before input. Filesystem aliases are still protected by exclusive
creation, not path canonicalization.

The [native writer](include/larch3/save_native.hpp) accepts an explicit
`sampled_tree_view` overload. It reads stored BFS selection/provenance, remaps
edge endpoints to dense view IDs, and borrows selected immutable records. It
does not resample, materialize a graph, transfer genomes or copy the complete
source text tables. Native/map bytes are identical to independently owned
sampling and explicit view materialization for the same source/seed/ID. This
is the EXISTING native projection: dense IDs, primary leaf identities, ordered
mutation/allele payloads, weight bits and reference, not an archival encoding
of every source label, annotation or sample alias. Files remain usable after
the view/source is destroyed; they are not memory-mapped pointer snapshots.

All modes still run their normal verifier and complete read-only consumer when
requested; direct export does not silently substitute validation work. Sampling
jobs run on the existing libogi workers. Export defaults to serial controller
work after each joined wave; bounded parallel export is explicitly opt-in below.

Native and provenance writers each use one reusable 64 KiB staging buffer,
charged sequentially to the SAME private slot quota as the view/optional graph.
The path scratch is charged there too. This avoids semantic payload ownership
copies, NOT byte staging or kernel I/O copies: `encoded_bytes` counts bytes
assigned to the writer buffer; `bytes_written` counts successful writes, and
`tracked_copy_bytes` is the explicit ownership-copy ledger, not all CPU stores.
The scratch charge includes the allocation header. No new quota or dependency
is introduced.

Whenever a native/map pair is requested, per-ID `native_export_*` reports
serialized node/edge/mutation/allele counts, encoded/written bytes, write calls,
buffer/requested scratch charge, allocation/copy deltas and elapsed seconds.
`map_export_*` reports equivalent byte/buffer/delta observations; `export_seconds`
is the complete per-ID pair phase including path preparation. Aggregates
`sampling_native_exported_jobs`, `sampling_native_export_bytes` and
`sampling_map_export_bytes` sum all requested pairs, including retired views.
In the default serial mode, `native_export_seconds` and `map_export_seconds`
are nested components of whole `export_seconds`, not additional wall time.
With parallel export these aggregates are SUMMED per-job work instead and may
exceed joined export wall time. Separate map-only
exports are counted by `sampling_view_maps_exported` and whole export time,
but not by paired-map bytes/time. No-export output keys are unchanged.

The kernel journal is captured BEFORE export. Existing per-ID
`export_allocation_delta`/`export_tracked_copy_delta_bytes` include all requested
session exports; current private-budget peaks and allocation totals include
writer/path scratch even after it has been released. A failed export can leave
new partial files, including a completed protobuf if its paired map fails.
Existing files are never overwritten. This is not an atomic pair transaction,
an `fsync` durability guarantee or an out-of-core container format.

Failed native-pair attempts still emit their per-ID byte, buffer, allocation
and elapsed-time observations. `native_export_complete` and
`map_export_complete` identify completed pair members; `export_complete` is
false if ANY requested export for that ID fails (including an extra map-only
export after a completed pair). `sampling_export_failed` and
`sampling_export_failed_job` identify the failed export, with per-ID
`export_error_code`/`export_error_offset`. These are not sampling-kernel failures:
a session can correctly report a succeeded joined job and a failed export.
Partial attempt counts are not a completed-pair aggregate or a successful run.

Campaign23 evaluates byte-identical sample-and-export paths on the enriched20B
DAG. See [RESULTS.md](RESULTS.md#twenty-third-campaign-direct-sampled-view-native-serialization)
for all timing ranges, copy/storage tradeoffs and proof limits. The
`tools/benchmark_sampling_export.py` helper separates preparation and measurement;
timed native/map files are compared only after all timing children finish.

### Bounded parallel sample export

```sh
build-campaign24/ogi-phylo --format native --storage chain --genomes shared \
  --workers 1 --sample-trees 4 --sample-waves 4 --sample-view \
  --sample-workers 4 --sample-export-workers 4 \
  --memory-bytes 12884901888 --sample-job-bytes 2147483648 \
  --sample-view-save-prefix build/samples/parallel enriched.native.pb
```

`--sample-export-workers N` accepts 1..64 and defaults to 1, retaining the
existing serial path and output schema. Values greater than 1 require an
explicit sampling session (`--sample-waves` or `--sample-view`), a native/map
pair prefix and EXACTLY the same worker count as `--sample-workers`. This first
parallel campaign reuses the already-planned sampling pool; it does not silently
create another pool or provide an independent export concurrency limit. Used
workers are bounded by the wave width. An extra `--sample-view-map-prefix` is
rejected in parallel mode before input is opened; map-only exports remain
available on the unchanged serial path. Ordinary owned and explicitly
materialized sessions use `--sample-save-prefix`, while direct views use
`--sample-view-save-prefix` as above.

Each successful sampling wave joins completely before export starts. Native/map
pairs then run independently on the SAME libogi executor, with one private
writer/path workspace per active slot under its existing job quota. The source,
views/graphs, prefix, budgets and caller-owned outcome records remain alive
until every accepted export has joined and its deferred frame destruction has
drained. Only then may the next wave retire its owners. The executor's queue,
stacks, frame and scope backing are acquired and charged once, not once per
phase. The width-bounded export outcome buffer is charged to the controller
before admission, only when parallel export is requested. No new private quota,
payload copies, hosted C++ facilities or dependency is introduced.

The typed [session API](include/larch3/sampling_session.hpp) opts in with
`sampling_session_options::export_workers` and writes caller-owned
`sampling_export_job` records through `export_wave`. Finish one successful
export before requesting the next wave; a premature retirement or repeated
export is rejected without retiring the current owners. Invalid export
preflight does not consume the wave. An accepted failed/cancelled export is
terminal, retaining partial outputs for inspection/destruction. Cancellation is
cooperative at pair boundaries, not interruption of synchronous writes or an
atomic native/map transaction. Ordinary I/O failure does not cancel siblings.

Parallel mode reports EVERY joined slot's `sample_ID_export_status`,
`export_error_code`/`export_error_offset`, completion flags, byte/time counters
and private-budget deltas, including successes beside a failed pair. The
existing `sampling_export_failed` Boolean and `sampling_export_failed_job`
identify the deterministic earliest FAILED logical ID, falling back to a
cancelled ID only when no job failed, not the first task to finish. A rejected
preflight reports global preflight error fields without inventing joined
per-slot outcomes (`session_wave_N_export_started` is false). Previously
existing files are never overwritten; new partial
files and completed siblings remain. No later wave runs after such a failure.
Kernel success remains distinct from export failure.

Existing `session_wave_N_export_seconds` and whole `export_seconds` are joined,
disjoint wall time. Per-job pair/native/map seconds are nested job work, not
additive wall components across concurrent jobs. Parallel-only
`sampling_export_times_are_summed=1` labels the aggregate native/map times;
`sampling_export_work_seconds` sums per-job pair work. Each wave also reports
`session_wave_N_export_work_seconds`, requested/used export workers, submitted,
succeeded, failed, cancelled and aggregate admission. Whole-run
`sampling_export_submitted`, `sampling_export_succeeded_jobs`,
`sampling_export_failed_jobs` and `sampling_export_cancelled_jobs` keep counts
distinct from the legacy failure Boolean. Normal post-export private/session
budget observations include all writer scratch and deltas; kernel journals
remain pre-export snapshots.

Campaign24 measures the SAME16 direct-view native/map pairs with P4 sampling
and E1/E4 export on the enriched20B DAG. Whole medians are23.996→16.738s chain
and32.009→20.282s CDRA; joined export medians11.351→4.989s and9.267→8.131s.
Wide timing ranges and slow observations remain included; this is not a
guaranteed speedup or allocator ranking. E4 adds one944B retained controller
allocation, with unchanged graph-copy counts and conservative owned peaks.
See [the parallel export results](RESULTS.md#twenty-fourth-campaign-bounded-parallel-per-slot-native-export)
for exact-byte proofs, CPU/RSS, phase/work distinctions and limitations.
`tools/benchmark_sampling_parallel_export.py` separates preparation/measurement
and compares timed artifacts only after all timing children finish.

### Sampled-view working-tree SPR consumer

```sh
build-campaign25/ogi-phylo --format native --storage chain --genomes shared \
  --workers 1 --sample-trees 4 --sample-waves 1 --sample-start 12 \
  --sample-view --sample-workers 4 --sample-spr --sample-spr-moves 4 \
  --memory-bytes 12884901888 --sample-job-bytes 2147483648 \
  --sample-spr-save-prefix build/samples/edited enriched.native.pb
```

`--sample-spr` opts into a bounded, unscored random-SPR workload after each
joined sampling wave. It implies a sampling session; ordinary sampling and
export behavior are unchanged without it. The same workload accepts an owned
sample (omit `--sample-view`) or an explicitly materialized view (add
`--sample-materialize`). All three modes fully consume their initial samples.
`--sample-spr-moves N` accepts 0..64, default 4; zero exercises initialization,
validation, snapshot, verification and consumption without an edit. The SPR
seed defaults to 2718, separately from the unchanged sampling seed. Each sample
uses `scored_spr_seed(spr_seed, logical_sample_id)` and the existing bounded
random-step proposal stream, with `--sample-spr-attempts` proposals per accepted
move (default 1000). This is neither a scored/Fitch search nor a claim of
uniform sampling over tree topologies.

Each SPR job initializes a separate mutable `working_tree` directly from the
verified sample or its read-only source-backed view; it never materializes a
view as an intermediate graph. Working IDs follow the selected sample's dense
runtime IDs, not the frozen DAG's IDs. Existing payload/genomes remain borrowed
and immutable while the working topology changes. After the requested edits,
the job validates its topology, emits an independently owned final snapshot,
verifies that snapshot's complete topology/weights/names/reference/genomes,
validates its mutation semantics and fully consumes it. Snapshot construction
still intentionally owns/copies its output; avoiding the initial sample
materialization does not make the entire pipeline zero-copy. A successful
snapshot may outlive the sample, view, working owner and source.

The typed [SPR consumer API](include/larch3/sampling_spr.hpp) uses caller-owned
`sampling_spr_job` records, fresh snapshot graph objects and bounded exact move
transcripts. `sampling_session_options::spr_enabled` requires `spr_wave` before
the next sampling wave may retire its owners. `spr_wave` reuses the SAME
prepared libogi sampling pool, queue, stacks, frame domain and scope backing;
it does not create a second pool. Each active job's sample, working topology
and snapshot share its existing private quota. The CLI allocates only the
width-bounded record/object/transcript storage in its controller budget before
admission. The local working owner is destroyed before the joined call returns.
The CLI then reports all outcomes, optionally saves final snapshots and
destroys those snapshots before the next wave. API callers likewise destroy
private-budget snapshots before retiring a session's sampled owners AND before
destroying the session itself. Independent
payload ownership does not extend the budget's lifetime; a standalone typed
job can retain its snapshot longer when its caller-owned budget outlives it.

All accepted jobs join and drain deferred destruction before any caller reads
outcomes. Independent failures do not suppress successful siblings; each
`sample_ID_status` remains the sampling outcome, and `sample_ID_spr_status` is
the distinct SPR outcome. An accepted failed/cancelled SPR wave is terminal;
partial snapshots are destroy-only, with no retry/rollback promise. Cancellation
stops admission or a not-yet-started synchronous SPR job, not an already running
initialization/edit/snapshot kernel. Invalid phase preflight preserves the
current sampled owners and caller records. The exact per-move records and RNG
states are proof observations, while consumer signatures are diagnostics.

`--sample-spr-save-prefix PREFIX` exclusively creates
`PREFIX.sample-ID.spr.pb` after all kernel outcomes have been reported. This
optional serial I/O is separate from SPR compute timing. It cannot combine
with initial sample-pair/map exports, parallel export or `--dump`; invalid
combinations are rejected before input is opened. Existing files are never
overwritten, and a write failure can leave a new partial file. A file failure
does not turn a successful SPR kernel into a failed kernel. No fsync, atomic
publication or original sample provenance map is implied for edited trees.

Per-job `sample_ID_spr_*_seconds` separate initialization, edits, working-tree
validation, snapshot, verification and complete consumption. Their `total`
includes working-owner destruction. Per-wave `session_wave_N_spr_seconds` and
whole-run `sampling_spr_seconds` are joined wall time; `*_spr_work_seconds`
sum nested job work and can exceed wall time with multiple workers. The total
wall partition adds source preparation, sampling waves, joined SPR, ordinary
export (zero in this mode), optional `spr_export_seconds` and controller work.
Move fields include all accepted endpoints, created/removed edge IDs and
suppression details, independently of task scheduling.

Private/session budget live values, cumulative counters and conservative peak
envelopes include SPR allocations under those same quotas. Sampling job journals
remain pre-SPR observations (`session_job_journal_precedes_spr=1`); the ordinary
per-job live report after SPR includes its retained final snapshot, before
optional file writing. Existing sampling arena geometry stays scoped to
source/sampled owners/runtime (`sampling_geometry_excludes_spr=1`). Separate
`sampling_spr_acquired_working_*` and `sampling_spr_acquired_snapshot_*` fields
sum acquired geometry across jobs, including released arenas. These are history,
not simultaneous high-water or RSS. Both SPR retained arena counts are zero at
the CLI's final report, because all working owners and final snapshots have
already been destroyed. No allocation/copied-byte counter is an estimate of
all ordinary CPU stores or file serialization work.

Campaign25 evaluates four same-ID enriched20B samples and four SPR moves each.
P4 whole medians are16.698→12.916s chain and16.619→12.689s CDRA, owned→direct;
tracked copies fall81.29%, conservative owned peaks33.55% /35.06% and median
RSS about34.6%. SPR-only time stays close: independently owned snapshot work
remains, and serial direct SPR is slightly slower. The view may die after
working-tree initialization; the immutable source and required budgets may not.
See [the sampled SPR results](RESULTS.md#twenty-fifth-campaign-source-backed-spr-initialization-and-parallel-sampled-tree-jobs)
for all timing ranges, phase work, lifetime/proof scope and resource costs.
`tools/benchmark_sampling_spr.py` separates exact preparation from no-export
compute measurements; consumer signatures are not its independent science proof.

### Direct working-tree merge-back

`merge_dag::add(const working_tree&, error&)` ingests a live validated SPR
topology directly. It projects exact endpoint differences into merge-owned
genomes and imports canonical sample/leaf-set/partition/edge keys, without
constructing a temporary independently owned `graph`. Keep the working tree,
its private budget and frozen source alive and unchanged until the synchronous
add returns. The merger retains no borrowed input payload; later independent
merge snapshots can outlive all inputs.

The contract matches `working_tree.snapshot` followed by ordinary graph add:
reference UA only, identical reference coordinates and sample universe,
sample/genome agreement, first-stored equal-weight ties (including signed
zero), multiplicities and poison-on-add-failure. The input working tree is not
edited, but exact topology validation uses its private budget for temporary
checks and updates its mutable diagnostics. Source mutation or concurrent use
of that working owner/budget during ingestion is forbidden. Existing graph
ingestion retains its mutation-record projection semantics. No shared mutable
merge owner, generic graph adapter or hidden snapshot is introduced.

The experimental bounded driver compares both paths:

```sh
build-campaign26/ogi_phylo_spr_merge --mode direct --storage chain \
  --genomes shared --workers 4 enriched-native.pb
# Use --mode snapshot for the intermediate-snapshot control.
# Optional --save-prefix PREFIX writes PREFIX.merged.pb and PREFIX.moves.tsv.
```

Defaults are four source-backed samples (IDs12..15, sampling seed1979), four
accepted random SPR moves per sample (keyed seed2718,1000 attempts/move), and
one serial decoder. One prepared libogi runtime serves sampling and private
variant preparation; both phases join before deterministic serial merge-back.
Private working trees remain alive through ingestion. These are unscored random
moves, not Fitch scoring, optimization or cumulative source evolution.

Explicit defaults are2 GiB source,2 GiB per private slot,4 GiB merger,4 GiB final
output and128 MiB controller, admitted against24 GiB aggregate. Limits are not
observed RAM. `spr_merge_total_seconds` covers input/load/finalization, source
validation, runtime preparation, sampling, private preparation, serial adds,
final independent snapshot, semantic validation and complete consumer. Reporting,
optional exclusive file export and final owner/runtime teardown are outside
that timer; external process wall includes them. Snapshot controls additionally
construct and verify each intermediate graph, so the two paths do different
ownership/validation work. Summed per-job elapsed work is not joined wall.
The explicit `consume_graph` read-only consumer accepts finalized DAGs with
nonnegative node/edge identities; the older `consume_sample` keeps its tree-only
shape restriction. Neither diagnostic digest replaces semantic validation or
actual-output proofs. Unique-owner budget peaks are conservative sums, not
simultaneous RSS; arena geometry is not an additional budget charge. Native
output is scientific projection, not archival protobuf retention or
transactional durable storage.

Ordinary `ogi-phylo --merge --merge-save PATH` also exclusively saves its final
native snapshot after compute/validation timers, useful for independently
checking these variants through the established graph ingestion path. Defaults
without this option are unchanged. Existing output files are never overwritten;
an I/O failure may leave a newly created partial output.

The completed enriched20B comparison (four samples/four moves each) finds about
26.4% lower whole time at P1 and6.2% at P4,40.7% fewer tracked copied bytes and
about40% lower P4 median RSS across chain/CDRA. Serial ingestion itself is about
18.5% slower at P4; skipping intermediate snapshot/verification work supplies
the net saving. This includes final MergeDAG construction and is not the earlier
snapshot-only12–13s pipeline. See [the direct merge-back results](RESULTS.md#twenty-sixth-campaign-direct-working-tree-mergedag-ingestion)
for all observations, exact-output proofs and remaining costs.

## Score-only Fitch on retained working topology

The explicit [working_fitch.hpp](include/larch3/working_fitch.hpp) API
`score_working_tree` computes exact concrete A/C/G/T unit-cost Fitch score and
its fixed-UA edge component directly on a live SPR `working_tree`. It constructs
no graph, ancestral genomes or mutation records. Borrowed source/topology owners
remain alive and unchanged through the synchronous call. Supply a scratch budget
distinct from both input owners; all scratch is released before return and input
records, diagnostics and budgets are unchanged, including on failure.
Working-tree node/edge admission caps use authoritative `live_node_count()` /
`live_edge_count()` accessors, not the resettable public diagnostic counters.

The source UA genome is inherited and fixed, including a nonreference anchored
boundary; original reference coordinates/projection remain unchanged. Sites come
from leaf genomes plus that boundary. Ancestral-only sites that cannot affect the
minimum may therefore be omitted compared with mutation-based reassignment.
The UA component follows existing Fitch's unconstrained-subtree-optimum mask
policy, not a separate minimization of boundary changes among all tied optima.
The tiled bottom-up pass includes UA node-site work, with explicit site/work and
scratch limits. This is neither weighted scoring nor ancestral reassignment or
incremental cached scoring. Existing `tree_fitch` output/verification APIs remain
available when an independently owned assigned tree is needed.
The returned minimum does not update working ancestral states; explicitly
reassign chosen publications before claiming optimal assigned output. Direct
working-tree merge ingestion is not a substitute for that reassignment.

The bounded experimental driver compares score-only with explicit snapshot ->
existing reassignment -> exact verification controls, using the same sampled
views, private retained SPR variants and prepared libogi runtime:

```sh
build-campaign27/ogi_phylo_working_fitch --mode direct --storage chain \
  --genomes shared --workers 4 bounded-native.pb
# --mode snapshot selects the materialized control.
# --save-prefix PREFIX explicitly exports proof files after scoring timers.
```

The campaign is bounded to tiny/real10k-scale work, not dense full20B scoring or
biological search. The longer-term [execution architecture](PLAN.md#longer-term-execution-architecture-views-private-proposals-late-publication)
retains fragment locality while moving toward source-backed views, private
score-only proposals, late materialization and bounded publication pipelines.
That rolling pipeline, anchored working-view composition and cumulative source
evolution are future work, not automatic consequences of coroutine dispatch.

The completed four-candidate real10k comparison has P4 whole medians
10.77→1.93s chain and10.54→1.97s CDRA, with93.70% fewer tracked copied bytes
and75.71% /72.85% lower median RSS. Direct scoring wall scales3.50× /3.25×
from one to four workers. This compares scalar queries with complete owned
reassignment/verification, not a fivefold pure-kernel speedup. Both paths use
7,150 sites here; direct per-query workspace is about30.6% larger, while avoiding
eight owned graphs reduces aggregate memory. See [the score-only results](RESULTS.md#twenty-seventh-campaign-bounded-score-only-fitch-on-retained-working-trees)
for all measurements, independent proofs and retained test-timeout history.

## Reversible retained SPR trajectories

The explicit `working_tree` trial API in [spr.hpp](include/larch3/spr.hpp)
supports one pending edit: `begin_trial` / `random_trial`, then `commit_trial`
or `rollback_trial` with its opaque owner/serial token. Read-only scoring and
snapshots can inspect the candidate; ordinary edits are blocked while pending.
Rollback restores active topology, sibling order, weights and draw inventory
exactly. Appended stable IDs remain inactive tombstones, never recycled. Tokens
must not outlive their owner. Plan capacity for attempted valid trials, including
rejections. Commit/rollback need no allocation; this is not persistent history,
nested transactions or concurrent access to one mutable working tree.

[retained_spr.hpp](include/larch3/retained_spr.hpp) composes this with a
bounded strict-improvement loop. Score the initial incumbent, then eight valid
proposals by default; ties/worse restore the incumbent. Exhausting the bounded
draw search is an explicit failure, not a shortened successful trajectory.
Score failure unwinds the pending edit; earlier committed improvements remain
private. Stops are observed between synchronous trials. Each worker owns its
tree and scoring budget, using the same prepared libogi executor across phases.
The kernel inherits the frozen UA, including an explicit nonreference boundary;
the complete-workload driver uses reference-UA inputs and ordinary full merge.

```sh
build/ogi_phylo_retained_spr --mode direct --storage chain \
  --genomes shared --workers 4 bounded-native.pb
# --mode snapshot materializes/reassigns/verifies every score as a control.
# --save-prefix PREFIX exports proof artifacts after measured resource capture.
```

Four trajectories (IDs12..15, sample seed1979, proposal seed2718) start with
zero unscored moves. Nine scores per trajectory mean one baseline plus eight
valid trial topologies, not eight pair draws. Direct rejects create no graph or
ancestral output. BOTH modes explicitly snapshot, reassign and verify every final
chosen tree, then merge serially and consume an independently owned snapshot.
Frozen working ancestors are not mistaken for newly optimal ancestral states.
The driver reports trajectory-only versus final publication/merge and whole
timing separately. This is a bounded topology-search workload on tiny/real10k,
not an incremental scorer, rolling pipeline, source evolution or full20B search.

The completed four-trajectory/eight-trial real10k comparison has P4 whole medians
112.44→29.65s chain and111.72→29.89s CDRA (about3.8×), with88.40% fewer tracked
copies. Whole peak memory/RSS are essentially unchanged because BOTH paths retain
the same final assigned graphs. These particular32 proposals are all worse, so
this measures rejection-heavy execution, not improved biological search quality.
See [the retained-search results](RESULTS.md#twenty-eighth-campaign-reversible-retained-spr-trajectories)
for exact proofs, all observations and publication/trajectory boundaries.

## Streaming leaf-state projection

The explicit `score_working_tree` overload accepts
`working_fitch_leaf_access::{point,stream}`. The existing overload and CLI
defaults remain point lookup. Streaming allocates one private sorted genome
cursor/lookahead per active leaf and advances it across ascending site tiles,
projecting reference plus sparse observations into leaf masks. The full internal
Fitch DP, topology/site validation, fixed-UA policy and exact score are unchanged.
It copies no genome payload and keeps no dense leaf×site or CSR fact cache.
Cursor scratch is explicitly budgeted and released with the query, including
failures; zero-site queries need none. The frozen source remains read-only.

```sh
build/ogi_phylo_retained_spr --mode direct --leaf-access stream \
  --storage chain --genomes shared --workers 4 bounded-native.pb
# --leaf-access point selects the exact point-lookup control (the default).
# --mode snapshot cannot combine with streaming; final chosen publication
# still uses ordinary snapshot/Fitch reassignment/verification in both paths.
```

Metrics retain logical `leaf_lookups = leaves * active_sites` and separately
report actual leaf point probes, cursor initialization/next/entry counts, private
genome visits and cursor record/capacity/workspace bytes. With nonzero sites,
stream consumes every sparse leaf entry and observes EOF once per leaf; UA still
uses point access. Projection (including cursor begin/lookahead) and complete
internal reduction have separate coarse phase timers inside the combined DP
timer; cursor allocation/zeroing is charged to discovery. This is a bounded access-policy
alternative, not incremental scoring or an assumed speedup; cursor storage can
increase query workspace substantially.

Campaign29 compares both direct access policies on the same four retained
real10k trajectories. P4 whole medians improve28.60→16.59s chain and
28.87→16.80s CDRA (about42%); trajectory wall improves3.06× /2.99×.
All scores, decisions and published bytes agree. Each streamed query adds
3,035,136B of cursor payload (304B ×9,984 leaves); total query workspace rises
about7.67×, while whole owned peaks/copies and RSS stay essentially unchanged.
Mandatory final chosen reassignment/verification still takes about10.5s,
63% of streamed whole time. See [the streaming results](RESULTS.md#twenty-ninth-campaign-bounded-streaming-leaf-state-projection)
for retained ranges, phase/work attribution and independent proofs. This is not
an allocator ranking or full20B scoring result. Next recommend borrowed anchored
retained search with genuinely compact chosen-fragment publication; the current
full-source snapshot path is not already a bounded fragment implementation.

## Borrowed anchored retained search

`working_tree::initialize(const anchor_handle&, ...)` owns only a clade's local
mutable topology and planned trial slots, borrowing immutable source payloads
and genomes. Local UA0 is fixed to the original source parent's genome.
`boundary()` and copied `anchor_provenance()` are authoritative owner state,
independent of resettable diagnostics. The atlas/handle may die after this
initialization; the frozen source graph and its budget must outlive the working
owner and queries. Provenance alone is not a merger-bound anchor capability.

The separate [compact snapshot API](include/larch3/compact_snapshot.hpp)
copies reference and active original fragment payload only, reconstructing
destination genomes without a full source-history import map. Its remap scales
with local stable slots, including tombstones. Outputs own their data; synthetic
UA/grafts have no source text payload and global Newick is omitted. Existing
working snapshots/default scoring APIs are unchanged. Explicit
`working_fitch_mode::compact_snapshot` controls support the same fixed boundary.

[anchored_retained.hpp](include/larch3/anchored_retained.hpp) composes owned
extraction or borrowed initialization, bounded strict-improvement trials and
one compact chosen reassignment/verification on distinct private budgets. The
prepared libogi executor joins/drains every accepted job before serial merging.
Initial stored-assignment score, baseline minimum and chosen minimum are distinct
observations; reassignment gains are not automatically topology improvements.

```sh
build/ogi_phylo_anchored_retained --roots 2770,4163,6936,8212 \
  --initialization borrowed --leaf-access stream --storage chain --workers 4 tree.pb
# --initialization owned selects the independently extracted seed control.
# --save-prefix PATH adds 22 exclusive proof files after timers/accounting.
```

Nonreference UA genomes are not encoded in native protobuf: proof exports pair
each fragment with its sparse `boundary.tsv` seed and source attachment map.

This experimental driver publishes ALL four chosen fragments through existing
serial `add_anchored`, including unchanged ties, to compare equal complete work;
it does not change optimizer publication defaults. Source/atlas/merger binding
and outside-source scans remain global costs. Source generations stay frozen,
and cross-boundary SPR, out-of-core loading, cumulative edits and a rolling
controller are not provided by this slice.

Campaign30 verifies four capped clades on the full588,825-leaf source, with
413 final profile tests and exact owned/borrowed output proofs. Whole P4 medians
are15.68→15.95s chain /16.63→16.51s CDRA, owned→borrowed: no uniform speed win.
Joined local work is0.099→0.097s /0.106→0.094s, under1% of whole time.
Borrowing removes801,526B of seed copies; final snapshots/global source and
merger setup still dominate. See [the anchored retained results](RESULTS.md#thirtieth-campaign-borrowed-anchored-retained-spr-and-compact-late-publication)
for ranges, bounded coverage and memory tradeoffs. The recommended persistent
repeated-anchor retained session is delivered below.

## Persistent repeated-anchor retained sessions

[anchored_retained_session.hpp](include/larch3/anchored_retained_session.hpp)
adds a bounded frozen-source controller: one atlas, merger and prepared libogi
executor serve fixed private working incumbents across joined search waves.
Stable trajectory IDs select the initial keyed RNG stream. Later waves continue
the actual final state, re-score the incumbent and check the preceding minimum;
they never initialize from the reassigned publication. The standalone retained
kernel still rekeys by default; explicit `continued` accepts even raw zero.

Each slot retains its own seed/working/scoring budgets. Borrowed initialization
needs no seed graph; owned initialization keeps its seed alive because working
genomes borrow it. The original source and its budget outlive the session;
source and controller budgets must differ, preserving executor owner isolation.
Checked `waves × trials` reservations include rolled-back stable-ID tombstones.
Permanent pointer-free journals distinguish wave/event IDs from trajectory IDs.
Global `graphs` limits cover source/merger work; separate `max_nodes` and
`max_leaves` bound each local active topology, not its inactive stable slots.

Consume projection/assigned views before the next valid `run_wave`: that call
retires them, while working incumbents and journals survive. Invalid phase or
admission preflight preserves views. Joined search/publication failure adds no
inputs for that wave and terminates the session. Serial merge failure preserves
its exact committed prefix and also terminates the owner; there is no rollback
or retry promise. Each successfully completed wave is a safe boundary for an
independently owned merged snapshot. `snapshot_merged` is one-shot finalization:
it closes the session even when finalizing a shorter successful prefix.

```sh
build/ogi_phylo_anchored_retained_session --roots 2770,4163,6936,8212 \
  --execution persistent --storage chain --workers 4 tree.pb
# --execution fresh-prefix reconstructs and fully scores prefixes 1/2/3/4.
# --save-prefix PATH exports 47 exclusive useful-wave proof artifacts.
```

The experimental driver runs four waves of four trajectories and eight trials.
Every chosen fragment publishes serially, including ties: one frozen source plus
sixteen chosen graph occurrences. This does not change strict-improvement search
or the older optimizer defaults. Fresh-prefix controls perform 360 score queries
versus 144 useful queries in persistent execution; their 216 repeated queries,
source reloads and prefix snapshots are explicit work, not a kernel comparison.
Both executions reserve the same 32 trial slots per trajectory. Proof exports use
a separate capped budget and excluded wall time; no-export timing does neither.
Source generations stay frozen. Cumulative source editing, cross-boundary moves,
incremental scoring, full20B dense Fitch and an unbounded scheduler are deferred.

Campaign31's full20B four-wave pipeline takes median16.66 /17.39s on chain/CDRA,
versus65.38 /68.26s for fully rescored fresh prefixes: about3.93× for this complete
workflow, not an isolated scoring-kernel or allocator win. All useful histories
and actual chosen/merged bytes match. The same four clades cover1,435 of588,825
leaves; no real strict winner appears in128 trials, while tiny proofs exercise
four strict improvements. See [the retained-session results](RESULTS.md#thirty-first-campaign-persistent-repeated-anchor-retained-sessions)
for resource tradeoffs, retained failures and verification scope. Next recommend
a bounded16-clade trajectory schedule with only four live working owners,
implemented by the grouped schedule below.

## Bounded multi-clade retained trajectories

`anchored_retained_session_options::groups` explicitly opts into a group-major
root schedule; its default is still one group. `width` bounds live private
working owners, while `waves` is per trajectory. All roots/attachments and the
complete event/trial journal are checked before dispatch. `current_group()`,
`slot_trajectory()` and `active_anchor()` distinguish reusable physical slots
from permanent trajectory identity. Job/wave records carry global wave, group
and local trajectory-wave IDs.

The next valid group-boundary call retires consumed outputs and ALL old working/
seed owners before initializing replacements. New trajectories use their own
configured RNG start; later waves continue their exact state. Invalid admission
preserves prior views/history. Failed replacement is terminal, with no invented
jobs or rollback. One source/atlas/merger/prepared libogi executor persists; the
merger remains serial and source generations stay frozen. Pointer-free histories
survive slot reuse. Physical-slot budgets preserve cumulative counters/high-water
marks, while acquired arena history counts retired owners separately from live
storage. One-shot finalization produces an independently owned merged graph.

```sh
build/ogi_phylo_anchored_retained_groups \
  --roots 2770,4163,6936,8212,2141,318,177,10326,109794,146334,33690,268521,76202,560825,164037,469489 \
  --workers 4 --storage cdra build/workloads/campaign4/20b.native.pb
```

The campaign CLI fixes16 trajectories, four live slots, four eight-trial waves
each:512 valid trials and576 direct queries, followed by one
snapshot/validation/consumer. The default `--publication-stride 1` publishes64
chosen variants. `--save-prefix` exports179 proof artifacts at this stride
from a separate128MiB budget, with export wall explicitly excluded. Initial
proof graphs are immutable source extractions, not evolved/assigned seeds.
Nested/repeated roots are independent variants, not cumulative source edits.

Campaign32's same512-trial workload takes median30.58→22.56s chain and
31.18→22.82s CDRA at P1→P4; joined waves improve2.25–2.30×. It covers9,765
unique full-source leaves (1.6584%) with at most four live working owners.
All search histories and actual outputs agree across workers/backings. See
[the grouped results](RESULTS.md#thirty-second-campaign-bounded-multi-clade-retained-trajectories)
for phase/resource costs and scientific limits. Campaign33 implements the
explicit checkpoint policy below; all-waves remains the default.

### Explicit publication checkpoints

Set `anchored_retained_session_options::publication_stride` before admission.
Its default is1; any positive API stride is supported, with the final wave of
every trajectory always published before owner reuse. The fixed four-wave CLI
accepts1 through4. For example, add `--publication-stride 4` to the command above
to publish only each trajectory's final choice.

Both policies execute the same512 trials/576 queries with identical search,
RNG and final working/assigned choices. Stride1 publishes64 variants and yields65
merger occurrences including the source; stride4 publishes16 and yields17.
These are intentionally different DAG recipes, not a general equivalent-result
speedup claim. The Campaign33 tiny union differs, while real10k/full20B happen
to serialize identical canonical unions despite different occurrence counts.
Final-only publication can omit useful intermediate variants and remains an
explicit caller choice.

Non-checkpoint records expose `publication_requested=false` and
`publication_phase=not_requested`: search succeeds without projection,
assignment, publication jobs, output views or merge commits. Do not infer
publication success from the legacy status field alone. A skipped wave has an
empty `last_publication()` batch; search/RNG still advance. Invalid admission
preserves prior consumers. Joined cancellation/failure and terminal committed
prefixes remain explicit. Finalizing a prefix includes only actual published
checkpoints, not silently materialized unpublished incumbents.

Stride4 proof exports contain83 artifacts instead of179. The finite Campaign33
acquisition checks both policies on tiny, real10k and full20B sources, including
independent tiny ordinary full-variant merges. See
[Campaign33 results](RESULTS.md#thirty-third-campaign-live-frontends-resident-larch3-and-publication-checkpoints)
for the actual paired measurements, memory scopes and limits.

## Fixed-topology tree Fitch reassignment

```sh
build/ogi-phylo --format native --fitch --fitch-workers 4 \
  --memory-bytes 4294967296 --fitch-job-bytes 536870912 \
  tree-0.pb tree-1.pb tree-2.pb tree-3.pb
```

This separate mode reassigns ancestral states and scores each input TREE; it
does not resample a DAG or perform SPR/search. Each input slot is one logical
job ID, and all inputs/independently owned outputs remain alive through join.
`--fitch-workers` controls those jobs, not native decoding (`--workers`). UShER
input also works with its usual reference and serial importer. `--dump` requires
one input; Fitch cannot combine with merge, SPR or sampling modes. Ordinary
`--validate` is redundant here: full verification is mandatory in Fitch jobs.

The public [fitch.hpp](include/larch3/fitch.hpp) exposes `tree_fitch` borrowing
an exactly validated frozen tree. Initialize serially before publication; the
source/owner outlive calls. Reassignment and verification require caller-private
budgets DIFFERENT from the source's budget. Output budgets outlive outputs.
Runtime order, topology/clades, original node/edge provenance (including aliases
or negative values), reference/text/sample/annotation payloads and weight bits
are retained. EVERY leaf genome is unchanged. Only ancestral states and edge
mutation records change; stale Newick is cleared. Records remain stable, outputs
survive sources/executors, and failed unpublished outputs must be destroyed
before fresh-output retry. There is no public finalization bypass.

Scoring is concrete A/C/G/T unit edge changes, not stored edge weights or full
ambiguity semantics. Reference projection matches reconstruction: A/C/G/T in
either case, all other bytes to A. UA stays fixed to reference by default;
the explicit anchored-boundary API below fixes it to the source parent's
genome instead. Its outgoing
edge changes ARE INCLUDED in total score and also reported separately. For a
hard multifurcation, subtree-optimum masks contain bases supported by the most
child optimum masks; local cost is degree minus maximum support. A binary fold
is not equivalent (A,A,C,C polytomy costs two, not one).

Top-down reconstruction prefers the parent's base ONLY when it belongs to the
UNCONSTRAINED subtree-optimum mask, otherwise the lowest A<C<G<T mask state.
This larch-style tie policy can differ from preferring parent among all
edge-inclusive conditional optima. The resulting full score is nevertheless
globally minimal with fixed UA. Leaves and topology are fixed, not optimized.
Source score counts actual endpoint-genome differences, not old mutation records.

All source mutation positions are discovered, including no-ops, overwritten
records and internal-only transient sites. `--fitch-tile-sites` defaults to 16;
effective width is min(requested width, discovered sites). One byte per
node/tile-site stores masks then assignments, with separate bounded counters,
site bitmap/list and edge counts. In default two-pass emission, the first DP
pass counts exact output sizes; the second emits position-sorted, one-allele
endpoint changes. The native API and resident CLI also offer the optional
[one-pass sparse journal](#assigned-tree-emission-policy). New mutation
records contain actual parent, projected reference with `has_reference=true`,
one child allele and empty chromosome. Old mutation metadata/alternatives are
not archival reassignment output. Ordinary graph finalization reconstructs
owned genomes. Full source text/sample/annotation tables are copied initially.

`--fitch-max-active-sites` defaults to 1,000,000 and
`--fitch-max-node-site-work` to 1,000,000,000, the checked ONE-PASS N×active-sites
bound. Either cap may be zero to admit zero-site work only; tile width must be
positive. With default emission, reported cells/tiles count TWO actual DP passes;
each node/site or edge/site is counted once per complete bottom-up/top-down
pass, not again for the other traversal. Verification work is separate. Tiling bounds memory, NOT
CPU. The standalone pipeline above retains its historical point/two-pass
defaults; the native API and resident CLI additionally offer the
[streamed genome-access policy](#assigned-tree-genome-access-policy) and journal
emission. Streaming alone does not remove the second assignment pass, and neither
policy removes full verification. Full20B Fitch is not this campaign's gate.

Planned libogi pool/frame-domain/task-scope jobs perform reassignment AND exact
verification/full semantics. They borrow frozen inputs and use distinct private
output budgets/stores, finite frames, charged/aligned roots, queues and stacks.
Input budgets/graph geometry are deduplicated independently; no non-atomic
budget is shared by active jobs. Admission includes unique source/controller
live charges, private LIMITS and control roots—not allocated bytes. Live totals
are actual retained sums; summed independent peaks are a conservative envelope,
not simultaneous high-water. Planned/backing/metadata include released runtime
roots. Virtual span includes the queue even for chain, plus 4 GiB/graph for CDRA:
four sources plus four outputs reserve 32 GiB of graph arenas, not that much RSS.
The default private cap is 128 MiB; multiple jobs may require an explicit larger
aggregate `--memory-bytes`. No silent fallback changes the selected policy.

Accepted tasks are joined/drained before pool stop/frame/root destruction.
Logical failures retain successful siblings; error selection is lowest failing
logical ID then slot. Optional caller cancellation acts at phase boundaries,
not inside synchronous kernels. Owners, inputs, budgets and stop state must
outlive the batch. Source preparation stays serial; this is independent-tree
parallelism, not intra-tree/site parallelism or a parallel scored SPR loop.

`--fitch-save-prefix PATH` exclusively creates `PATH.fitch-ID.pb` and `.map`.
Native save is a scientific projection, not an archive. The map is eight magic
bytes `OGIFMAP1`, LE u64 logicalID, sourceN, sourceE, outputN, outputE, then node
and edge source-runtime IDs in output-runtime order. Fitch currently preserves
runtime order, so mappings are identity; archival source_id is NOT this map.
The independent `ogi_phylo_verify_fitch` accepts
`--source TREE --candidate OUT --map MAP --id N`. It checks actual bytes with a
separate four-state Sankoff recurrence, every
genome/mutation/leaf/topology/clade/weight/sample and fixed-UA optimum.
Sampling's unchanged-ancestral-genome embedding verifier applies BEFORE Fitch,
not after intentional reassignment. Post-Fitch checks prove the new contract.

`fitch_source_stage_seconds` is the serial setup envelope; input/load/owner
validation are subscopes. Batch wall time includes worker verification/join/stop;
per-ID phase sums are work observations, not disjoint wall components. Optional
exports are in total time, excluded from timed recipes. CLI aggregate and per-ID
owned/copy/allocation/peak ledgers are recomputed after exports; backing/index/
metadata/VA/admission retain the batch snapshot. Payload-copy bytes describe
copied old tables/records, not synthesized mutation bytes or hardware traffic;
budget tracked copies already include those payload copies once. Legacy source
direct-text copies remain a separate observation, as in sampling.

## One bounded scored-SPR round

```sh
build/ogi-phylo --format native --scored-spr --scored-spr-workers 4 \
  --memory-bytes 8589934592 --scored-spr-job-bytes 536870912 tree.pb
```

This separate single-input mode composes the existing algorithms: exactly
Fitch-normalize one frozen incumbent, evaluate four independent one-move SPR
candidates from that SAME incumbent, retain a strict improvement if present,
then merge back serially. Unchanged incumbent remains a contender. Equal scores
retain it; equal improved minima choose the lowest logical candidate ID, never
execution order. With no improvement the merge adds incumbent only once; it
adds the selected tree only on improvement. This is neither exhaustive/local-
optimal search, uniform proposal sampling nor incremental parsimony scoring.
An honest no-improvement result is useful. Full20B scored search is not a gate.

`--scored-spr-candidates` defaults to4, `--scored-spr-max-attempts` to64,
`--scored-spr-seed` to1979 and worker count to1. Each logical ID derives an
independent initial RNG state from campaign seed: add
`0x9e3779b97f4a7c15*(ID+1)` modulo2^64, then the SplitMix64 xor30/multiply
`0xbf58476d1ce4e5b9`, xor27/multiply `0x94d049bb133111eb`, xor31 mixer.
Within a candidate, pair draws use the existing xorshift64* SPR stream over
initial runtime IDs. Every attempted pair and before/after state is retained;
rejections consume draws. Stop at the first accepted move. Exhaustion is an
explicit no-candidate outcome, not a resource failure or a hidden redraw.

The public [scored_spr.hpp](include/larch3/scored_spr.hpp) exposes candidate,
planned batch and strict selection operations. Callers may supply prescribed
pairs (without RNG advancement) and stable disjoint preallocated proposal logs.
API option `seed` is already-keyed initial state; CLI campaign seed is not that
field. Only ordinary invalid-graph apply results are proposal rejections.
Resource/science/overflow failure or cancellation invalidates round selection;
successful siblings remain owned but are not silently called a complete search.
Cancellation is between synchronous phases, not inside DP kernels.

Inputs must meet the existing working-tree contract: exactly one UA child, no
unary inner nodes, finite edge weights and unique nonempty explicit leaf names.
This is narrower than Fitch's general TREE contract. Unsupported inputs are
rejected, not relabeled or topologically normalized. Each worker validates its
private working tree, snapshots and verifies ALL pre-Fitch node genomes and
full semantics. It destroys that working owner BEFORE initializing Fitch on
the independent snapshot. After reassignment it verifies the new optimum,
deterministic ties, fixed topology/reference/leaves and canonical mutations.
Do not use unchanged-ancestor source embedding as a post-Fitch invariant.

SPR snapshots use stable WORKING node/edge IDs as provenance, including the
appended graft and suppressed-parent tombstones. Those are not old archival
source IDs. Fitch preserves the snapshot's provenance and runtime order.
Changed SPR edges use existing unit weights; Fitch minimizes concrete unit
changes, not those stored weights. All candidate snapshots/outputs own storage,
retain stable records and may outlive source/executor, with budgets kept alive.
Destroy partial failed outputs before fresh retry.

Workers use actual planned libogi pool/frame-domain/task-scope primitives, not
hosted STL. Each has a private work/snapshot budget and a distinct Fitch-output
budget. Proposal records are allocated before publication; workers do not touch
their allocation budget. Source and normalized incumbent budgets differ as
required by Fitch. Serial merge receives a fresh budget capped to aggregate
minus all other retained budget currents. Default job quota is128 MiB; explicit
aggregate capacity is normally needed for four pairs of quotas, even when actual
allocation is much smaller. No silent backing/algorithm fallback changes work.

Metrics distinguish retained live sums, conservative sums of independent budget
peaks, private LIMITS/admission, acquired backing/history and live-stage virtual
arena bounds. Released working arenas are history, not retained live VA. Failed
working initialization may not publish complete pool geometry in existing SPR
metrics; its actual budget live/peaks still count. Serial preparation/normalization,
candidate work/verification, reduction and merge-back are distinct stages;
parallel per-job duration sums are not disjoint wall components. Native proofs
are scientific projections, not archival metadata roundtrips. See the completed
[campaign15 acceptance record](PLAN.md#completed-campaign15-one-bounded-scored-spr-candidate-round)
for exact bounded inputs, proof requirements and evaluation recipe.

## Bounded scored-SPR sessions

```sh
mkdir -p build/session-run
build/ogi-phylo --format native --genomes copied --scored-spr-session \
  --scored-spr-rounds 3 --scored-spr-candidates 4 --scored-spr-workers 4 \
  --memory-bytes 8589934592 --scored-spr-job-bytes 536870912 \
  --scored-spr-merge-bytes 536870912 \
  --scored-spr-save-prefix build/session-run/proof tree.pb
```

This mode exactly Fitch-normalizes the input once, then evaluates each round's
candidates from the same immutable current incumbent. Defaults are three rounds
and four candidates per round; the CLI round bound is 1..64. All configured
rounds execute even after no improvement. Equal scores retain the incumbent;
equal improved minima choose the lowest logical candidate ID. A strict winner
becomes the next incumbent. Failure or cancellation ends the session, rather
than silently dropping contenders. No-improvement is not a convergence claim.
The existing `--scored-spr` mode remains one round with its original defaults,
seed derivation and behavior. Either new numeric session flag also enables
session mode; existing candidate, attempt, worker and Fitch controls apply.

Session streams use zero-based rounds and logical IDs:
`scored_spr_seed(scored_spr_seed(campaign_seed, round), logical_id)`.
Thus an unchanged incumbent still receives a different round's stream, and
descriptor or execution order cannot change a candidate's proposals. Each
candidate retains every attempt, rejected draw and RNG state. Exhaustion remains
an explicit no-candidate result. The original SPR eligibility and exact
pre-/post-Fitch validation contracts above apply throughout.

The synchronous [session API](include/larch3/scored_spr_session.hpp) provides
`initialize`, `run_round`, incumbent access, last-round views, persistent journals
and `snapshot_merged`. Callers can supply distinct logical IDs and prescribed
pairs per round. Source graph, source budget and controller budget outlive the
session. Graphs and budgets stay in stable owner slots; promotion changes the
incumbent pointer. The last round's source and candidate views remain valid until
the next `run_round` invocation. Finish all proof consumers before calling it;
that invocation retires nonincumbents before publishing new work. Historical
round/candidate records and complete proposal storage remain stable and contain
no expired graph pointers. The final snapshot uses a fresh, distinct budget and
owns its output independently; keep that budget alive if it outlives the session.

One serial merge accumulator adds the normalized initial incumbent once and each
strict winner once. Equal, worse and exhausted rounds add nothing. Promotion and
the completed-round journal publish only after a successful merge addition.
An unsuccessful addition poisons the accumulator under the existing merge
contract: the prior incumbent and earlier committed journal remain accessible,
but the session terminates and cannot produce a merged snapshot. No rollback or
retry guarantee is implied. Successful sessions take one final accumulated
snapshot and perform full semantic and leaf validation.

`--scored-spr-merge-bytes` defaults to a fixed 512 MiB quota. Aggregate admission
reserves that LIMIT alongside candidate quotas and all other retained owner
charges; actual live metrics count the accumulator's growing CURRENT usage.
Final output and proof exports receive fresh quotas admitted against retained
current storage. Persistent slot budgets retain cumulative allocation/copy
counters and independent peaks across reuse. Reports count each budget once,
distinguish live arenas/indexes from acquired and released history, and label
conservative stage/peak bounds separately. Failed working initialization may
leave geometry observations incomplete; its actual budget live/peaks still count.

With `--scored-spr-save-prefix PATH`, exports are `PATH.normalized.pb/.map`,
`PATH.round-R.incumbent.pb/.map`, and each scored candidate's
`PATH.round-R.candidate-ID.snapshot.pb`, `.spr.tsv`, `.fitch.pb` and `.fitch.map`.
Each round also writes `.proposals.tsv` and `.selection.tsv` under its
`PATH.round-R` prefix. `PATH.session.tsv` records predecessor/new generations,
scores, selection, commit outcome and errors; `PATH.merged.pb` is the final
accumulated DAG. Initial and round proofs are exported before owner retirement.
These are scientific projections, not archival metadata roundtrips. See the
[completed campaign16 plan](PLAN.md#completed-campaign16-bounded-evolving-incumbent-scored-spr-sessions)
for the bounded scope, independent proof requirements and evaluation recipe.

## Bounded anchored-clade jobs

```sh
mkdir -p build/anchor-run
build/ogi-phylo --format native --storage chain --genomes shared --workers 1 \
  --anchored-spr --anchor-jobs 4 --anchor-workers 4 \
  --anchor-min-leaves 256 --anchor-max-leaves 1024 \
  --memory-bytes 8589934592 --anchor-job-bytes 134217728 \
  --anchor-merge-bytes 2147483648 \
  --anchor-save-prefix build/anchor-run/proof input.native.pb
```

This separate single-input mode requires an eligible TREE: one UA child,
one parent per real node, no unary inner nodes, finite weights and unique
nonempty explicit primary sample names. UShER uses its normal reference and
serial importer. `--workers` controls native decoding; `--anchor-workers`
controls independent local jobs. Use worker counts 1 and 4 with the same four
jobs to compare serial and parallel execution; both retain the same four
private graphs per job. This mode does not run global Fitch on the full source.

Without `--anchor-node`, selection scans source runtime IDs in ascending order
for disjoint complete clades in the requested leaf range (defaults 256..1024).
Repeat `--anchor-node N` to name explicit roots, including repeated or nested
clades. These are runtime indices, not archival `source_id` values. Available
selected entries cycle when fewer roots than jobs are supplied or found;
absence of an eligible automatic clade is an error. Job and worker bounds are
1..64, with defaults four jobs and one worker. `--anchor-generation` defaults
to 1, `--anchor-seed` to 1979 and `--anchor-attempts` to 64. Each logical job
uses `scored_spr_seed(campaign_seed, logical_id)`, independent of scheduling.
`--anchor-job-start` defaults to zero; job IDs are start plus slot. It also
permits fresh ordinary invocations to reproduce a session's proposal streams.

The [anchored API](include/larch3/anchored.hpp) provides an immutable
`anchored_source` atlas, generation-bound `anchor_handle` values, exact
extraction/verification and `anchored_batch`. Atlas initialization validates
the complete source and builds one source-sized DFS/rank plan. Subsequent
extraction uses a complete contiguous clade interval and fragment-sized
scratch. Node 0 is a synthetic boundary UA; the remaining nodes follow the
source clade's DFS order. Real payloads, exact leaf genomes, original reference
coordinates and source edge weights are retained. The original incoming edge
becomes the sole UA-to-fragment-root edge. Stale Newick is cleared.

An anchor binds the atlas, source generation, clade root, original parent,
incoming edge and exact interval. For merge-back, initialize an empty
[merge owner](include/larch3/merge.hpp), call `bind_source(atlas)` once,
then obtain its handles with `merge_dag::prepare_anchor`. Binding ingests the
complete source once and retains its runtime-to-canonical maps. Handles made
directly by the atlas support extraction and verification but cannot be
committed to a merger. Foreign, stale or differently bound handles fail.
The immutable source, atlas and their budgets outlive the bound merger,
handles and active jobs. Extracted graphs own their data independently;
their budgets must outlive them, including any later proof consumers.

The explicit `load_options::root_boundary` pairs a borrowed genome store with
a store-owned handle. Null keeps the existing reference-UA behavior. A nonnull
store fixes UA to that exact genome, including an empty genome; finalization
imports its own copy. Seed handles, positions and canonical states are checked
against the ORIGINAL reference. Fitch and working-tree initialization check
the supplied seed once and derive later query seeds from their frozen source
or base. Caller query options cannot change that boundary. No reference
rebasing occurs: sparse absence and emitted `mutation.reference` still use the
original projected reference base.

Local Fitch includes the incoming boundary edge in its score and separately
reports its changes. Its active sites are the union of source mutation sites
and sparse boundary sites, including states inherited throughout the fragment
with no edge mutations. Leaves and the synthetic parent's genome stay fixed;
the real fragment root and other ancestors may change. The result is a local
optimum for that topology with the exterior parent fixed. It is not an
unrestricted global-Fitch score comparison. `--anchor-tile-sites` defaults to
16; `--anchor-max-active-sites` and `--anchor-max-node-site-work` default to
1,000,000 and 1,000,000,000. The latter bounds one-pass node×site work,
including the synthetic UA; reassignment performs two DP passes. Tiling bounds
scratch, not CPU work.

Each job owns four distinct graph budgets: extracted fragment, normalized
fragment, pre-Fitch SPR snapshot and reassigned candidate. It exactly verifies
extraction, normalizes and verifies locally, then evaluates one accepted SPR
move within its bounded proposal stream and verifies the candidate. The
normalized result wins score ties; a candidate replaces it only with a lower
score. Publication requires the selected score to be strictly below the
ORIGINAL fragment's endpoint score, including its incoming edge. Exhausted
SPR proposals can still leave an improved normalization. Equal or worse
results add nothing. Any job failure or cancellation prevents controller
merge publication; independently successful outputs remain owned. Cancellation
is between synchronous phases, and all accepted tasks are joined before
stopping the pool or releasing planned frame/control roots.

`add_anchored(handle, replacement)` adds the independent complete variant
`source[anchor := replacement]` of the SAME frozen generation. Multiple,
repeated, nested or disjoint anchors do not accumulate edits into an evolving
source. Every variant retains the original outside genomes, topology and
weights, the exact anchored leaf subset and the original parent attachment.
The fragment root may change. Owner sample ranks and unchanged descendant
sets preserve outside ancestor identities. These additions have the same
canonical DAG and occurrence-count meaning as ordinary ingestion of each
equivalent complete variant. Calls are serial. Failed additions poison the
owner; destruction is safe, but further additions/snapshots fail without a
rollback or retry promise. Read-only anchor preparation does not poison it.

The first implementation eagerly scans all source nodes and edges for EVERY
anchored addition to increment unchanged outside occurrences exactly. Genome
projection and candidate storage are local; outside counting costs
O(source nodes + source edges) per added variant. Reports distinguish local
visits, complete scans, actual outside increments and equivalent complete-input
counts. Source/atlas preparation and binding, private job work, serial local
merge/counting, one final full snapshot/validation and whole time are separate
observations. Per-job duration sums are work, not disjoint wall-time phases.
This is bounded local evaluation with explicit serial costs, not an evolving
generation optimizer or parallel mutation of a merger.

Planned libogi pool/frame-domain/task-scope resources and all four private
LIMITS per job participate in admission. `--anchor-job-bytes` caps EACH graph
budget, default 128 MiB; four jobs reserve sixteen such quotas even at one
worker. `--anchor-merge-bytes` reserves a separate fixed merge quota, default
2 GiB. Unique source/atlas/controller CURRENT charges count once. The API
caller reserves any external merge quota separately; the CLI does so before
dispatch. Actual retained live bytes, conservative sums of independent peaks,
and acquired graph/working/runtime backing are distinct. Released working
arenas and executor resources are acquired history, not retained storage.
CDRA reserves 4 GiB per graph or working pool regardless of its current owned
charge; aggregate admission is neither an RSS nor a process-address-space cap.

With `--anchor-save-prefix PATH`, exclusive exports include
`PATH.job-ID.fragment.pb`, `.normalized.pb`, `.anchor.map`, and, when scored,
`.snapshot.pb`, `.fitch.pb` and `.spr.tsv`; `PATH.jobs.tsv` records selections
and `PATH.merged.pb` contains the final complete DAG. Native protobuf does not
encode a nonreference UA genome. Reloading a local fragment therefore requires
its external source/anchor boundary context: pass that seed through loading
and `finalize_graph`, then use it for standalone exact validation. A fragment
protobuf alone is insufficient. Maps retain runtime provenance; SPR snapshots
use working IDs, not archival source IDs. Exports remain scientific projections
and may leave a new partial file on failure. Requested exports are included in
complete CLI time; timed recipes can omit them.

The independent [native verifier](tools/verify_anchor.cpp) consumes the complete
source, anchor/map and actual fragment/normalized/candidate exports. It checks
source embedding, the fixed boundary, separate four-state Sankoff assignments
and parent-only SPR replay. [The evidence harness](tools/benchmark_anchor.py)
prepares bounded real full-variant checks and full-source local proofs before
its frozen P1/P4 measurements; full-source runtime final-DAG validation is not
an independent full20B larch2 merge comparison.

## Persistent frozen-source clade sessions

```sh
mkdir -p build/anchor-session
build/ogi-phylo --format native --storage chain --genomes shared --workers 1 \
  --anchored-spr-session --anchor-waves 4 --anchor-jobs 4 --anchor-workers 4 \
  --anchor-node 2770 --anchor-node 4163 --anchor-node 6936 --anchor-node 8212 \
  --memory-bytes 8589934592 --anchor-job-bytes 134217728 \
  --anchor-merge-bytes 2147483648 \
  --anchor-save-prefix build/anchor-session/proof input.native.pb
```

The example roots refer to the retained original20B tree, not arbitrary input
files. Sessions require explicit source runtime roots; automatic clade selection
remains available in ordinary `--anchored-spr` mode. Repeated `--anchor-node N`
options name exactly one root per slot, and that fixed list repeats every wave.
`--anchor-waves` selects session mode and defaults to four waves there. Width
(`--anchor-jobs`) and waves are each1..64, with at most4096 total jobs. Repeated,
nested and disjoint roots retain the same complete-clade meaning as ordinary
anchored jobs. Global job IDs are
`job_start + wave * width + slot`, with checked overflow; the existing
`scored_spr_seed(seed, global_id)` makes grouping and scheduling irrelevant.

For a different explicit root at each wave/slot, replace the fixed list with
repeated `--anchor-schedule-node N` options. Supply exactly `width * waves`
entries in wave-major order: entry `wave * width + slot` binds that job to its
source runtime root. A four-wave width-four session therefore takes sixteen
entries while reusing four slots. The flag selects session mode regardless of
argument order. Mixing `--anchor-node` and `--anchor-schedule-node`, missing or
extra schedule entries, and global-ID overflow are rejected before input loading.
There is no automatic schedule selection or search. Every entry binds to the
same frozen `--anchor-generation`; the root schedule does not evolve the source
or change strict-improvement or scored-collection publication rules.

The [session API](include/larch3/anchored_session.hpp) borrows one immutable
source and its budget, owns one atlas and one bound serial merger, and prepares
the source only once. Its default `anchored_root_schedule::repeated` takes
`width` entries through `roots`/`root_count`; explicit
`anchored_root_schedule::wave_major` takes `width * waves` entries. Initialization
copies the root list and prepares every generation-bound handle before dispatch;
`anchors(count)` exposes that entire list. It owns four graph/budget phases per
reusable slot.
`run_wave` joins the planned batch, retains its outcomes/proposals in bounded
pointer-free journals, then serially publishes strict-original-score winners.
The next valid call retires and reconstructs the prior wave's graph objects,
after consumers finish with `last_wave` views. Private budget objects do not
move or reset: their allocation/copy counters and high-water observations
remain cumulative. Invalid next-wave specifications do not invalidate those
prior views. Prescribed proposal streams are borrowed only synchronously.

Source generation, reference, attachment, exact subsets and fixed sample ranks
never evolve. A later job does NOT start from an earlier winner. Every addition
means an independent full `source[anchor := selected]` variant of the same
frozen source, including when the same root appears repeatedly. This amortizes
source/atlas/bind and finalization costs; it is not an evolving optimizer,
smarter SPR search, concurrent merge mutation or dense whole-source Fitch.
The eager O(source nodes+edges) outside-occurrence scan still occurs per winner.

A failed or cancelled batch publishes none of that wave. Earlier successful
waves remain published. Cancellation is checked before serial publication;
once publication starts it is noninterruptible. A partial serial add failure
records precisely which jobs committed and poisons the session. There is no
rollback, retry or successful final-snapshot promise after terminal failure.
Only a complete successful session can make its single final independently
owned snapshot and semantic validation. The source and its budget outlive the
session; final output and its distinct budget can outlive it.

Admission includes unique source/controller CURRENT charges, all four private
LIMITS per slot and the retained merge LIMIT. Final output uses a distinct fresh
budget admitted against all retained CURRENT charges. Global resource totals
visit every persistent budget once, not once per wave. Serial atlas setup also
admits a conservative TREE validation/index workspace envelope before allocating
it; this reservation is not an allocation charge. The API's default aggregate
admission is8 GiB; callers still supply the source/controller budget and roots.
Per-job budget prefixes are historical cumulative slot observations; their
explicit allocation/copy deltas describe that individual use.
`session_slot_SLOT_PHASE_` reports the final
sixteen unique slot ledgers for width four. `session_controller_`,
`session_merge_`, `session_final_` and `session_export_` complete CLI accounting.
`session_export_` summarizes multiple sequential fresh budgets, not one
persistent owner: limit, peak and scratch peak use their maxima, allocation/copy
history sums, and retained current is zero after each export phase.

Acquired planned/reserved/index/VA history includes retired graph generations
and released working/runtime resources. Retained indexes and arena bytes count
only live source, atlas, merger, final-wave slots and final output. A separate
conservative stage maximum bounds simultaneous logical arena use; neither
acquired history nor admitted LIMITS are observed RSS or process VA. Whole time
partitions into source setup, wave totals, final snapshot/validation, leaf check,
exports and controller overhead. Dispatch/commit/retirement and per-job times
are nested observations, not additional disjoint phases.

Exports keep the existing `PATH.jobs.tsv`19-column grammar and
`PATH.job-GLOBAL_ID.*` local artifacts. Each successful wave is exported before
its slots can retire. The timing-free `PATH.waves.tsv` records wave, generation,
first_job, job_count, completed (boolean), committed (count), merge_graphs_before,
merge_graphs_after, error_code and error_offset. There is one final
`PATH.merged.pb`. All paths are exclusively created; failures may retain new
partial evidence but never overwrite existing files. Timed runs omit exports.
Scheduled sessions retain these exact artifact grammars: each job's actual
anchor and generation already appear in the job ledger, anchor map and journals.
Only scheduled stdout adds `anchor_root_mode=wave_major_schedule` and
`anchor_schedule_entries`; `anchor_requested_entries` and
`anchor_distinct_requested` then describe the entire supplied schedule. Fixed
root sessions retain their existing stdout and artifact set.

For a four-wave width-four session, four fresh ordinary invocations with
`--anchor-job-start 0`,4,8,12 reproduce exactly the sixteen local jobs, using
the same fixed root list or each wave's four-entry schedule slice. They
prepare/finalize four times and each starts a separate merger with the source.
Their final DAGs therefore cannot be merged together as an occurrence-count
oracle for the session: that would count the original source four times.
The exact oracle is one original source plus every independently reconstructed
winning full variant, as used by the campaign evidence tools.

[Campaign18 measurements](RESULTS.md#eighteenth-campaign-persistent-frozen-source-clade-sessions)
cover sixteen jobs on the retained 20B source: P4 sessions take 15.77 / 16.41 s
on chain/CDRA versus 60.72 / 63.42 s for four fresh invocations, with 73.5% fewer
tracked copied bytes and essentially unchanged live memory/RSS. Neither real
dataset produces a strict winner; real DAG enrichment remains a next feature,
not an outcome of these optimization sessions.

### Exploratory scored-variant collection

Add `--anchor-collect-scored` to the persistent-session command above to collect
valid scored SPR variants even when their scores equal or exceed the source
score. The flag selects session mode, including when combined with
`--anchored-spr`; argument order does not change this. Explicit roots, bounded
waves, keyed proposal streams, private graph quotas and the final exact semantic
validation remain required. The API equivalent is
`anchored_session_options::publication_policy =
anchored_publication_policy::collect_scored_variant`. The default remains
`strict_improvement`; ordinary anchored jobs and optimization defaults are
unchanged.

Collection publishes the scored candidate output (`.fitch.pb`), not necessarily
the optimizer's selected graph. `selected_candidate`, `selected_score` and
`improved` still describe strict score optimization, so a job can report
`improved=0`, `selected_candidate=0` and `committed=1`. Successful explicit
proposal exhaustion publishes nothing, even if normalization alone improves
the source. Failed or cancelled batches still publish none of their wave;
partial serial-add failures retain exact committed flags and poison the session.
No failed job is silently treated as successful exhaustion.

The existing19-column `PATH.jobs.tsv` retains its grammar and optimizer fields;
`committed` records the actual publication. Collection additionally creates
`PATH.publications.tsv`, with exactly `id`, `wave`, `policy`, `kind`, `score`,
`committed`, `artifact` columns. It records every attempted job in global-ID
order, including exhausted/uncommitted jobs. Policy is `collect_scored_variant`;
kind is `none`, `normalized` or `scored_candidate`, and the corresponding
path-independent artifact is `none`, `.normalized.pb` or `.fitch.pb`. The kind
and score describe publication intent; only `committed=1` confirms an addition.
A failed/cancelled wave has no eligible intents. Artifacts are exported only for
successful waves, as before, and all paths remain exclusive. Strict sessions
do not gain a publication ledger or collection-only scalar fields.

Collection stdout adds `anchor_publication_policy`, per-job
`anchor_job_ID_publication_kind` / `_publication_score`, and `anchor_` / `session_`
counters for `publication_eligible`, `published_better`, `published_equal`,
`published_worse`, and `skipped_exhausted`. Published score tiers compare actual
commits against each job's original score, not its normalized score. Existing
merge diagnostics report canonical growth, duplicate records and source
occurrence counts; collection does not promise distinct candidates or growth
on every addition.

Every publication is still an independent `source[anchor := candidate]` variant
of one frozen source, never a cumulative edit or evolving incumbent. One source
plus sixteen published candidates means seventeen ingested input occurrences,
not necessarily seventeen distinct represented trees: MergeDAG can combine
compatible paths. This deliberately crude workload enriches test DAGs; worse
scores are reported explicitly, without a biological-plausibility claim or a
replacement of strict optimization semantics.

[Campaign19 results](RESULTS.md#nineteenth-campaign-exploratory-anchored-variant-collection)
retain the full 20B enrichment and a verified downstream sample. Sixteen
candidate inputs add 98 canonical nodes and 1,331 edges, preserving all
588,825 leaves. P4 whole medians are 16.74 / 17.50 s on chain/CDRA; the
strict controls take 15.65 / 16.44 s but publish no variants. Added cost is
chiefly enriched-DAG validation, with about 118 MB higher owned peak envelopes.
These crude variants are a workload, not a biological or optimization gain.

[Campaign20 results](RESULTS.md#twentieth-campaign-explicit-heterogeneous-anchor-schedules)
extend this to sixteen distinct disjoint clades, covering 9,794 leaves (1.663%
of the source), while retaining four reusable private slots. The topology-only
[frozen schedule](results/campaign20-anchor-schedule-plan-20b.json) records each
root's generation, attachment, source interval and local size. The planner in
`tools/anchor_schedule_evidence.py` selects this explicit workload structurally,
before proposals; it is not a runtime search policy. Scheduled P4 whole medians
are 17.99 / 18.57 s on chain/CDRA, with 115 additional canonical nodes and 2,076
edges. All sixteen collected candidates are worse than their original scores.
The repeated-four-root controls do different local work and produce a different
DAG; these times do not establish an equivalent-work speedup. One downstream
full-size sample, retaining every leaf, passes independent verification.

## Exploratory tree SPR

```sh
mkdir -p build/spr-run
build/ogi-phylo --format native --genomes shared \
  --memory-bytes 8589934592 \
  --spr-moves 10 --spr-seed 1979 --spr-attempts 1000 \
  --spr-snapshot-every 5 --spr-validate-every 1 --spr-merge \
  --spr-move-log build/spr-run/moves.tsv \
  --spr-save-prefix build/spr-run/variant input.native.pb
```

SPR mode accepts one input; UShER additionally needs `--reference`. It cannot be
combined with the ordinary `--merge`/`--snapshot-each` mode. It always validates
the base and emitted snapshots, independently of the optional loading flag
`--validate`. Moves and reconciliation are serial; `--workers` only controls
initial native decoding.

The [working_tree API](include/larch3/spr.hpp) borrows a frozen base graph,
including its genome store. That base must outlive the working owner and its
queries. The source must have exactly one UA-to-tree-root edge, one parent per
non-UA node, no unary inner nodes, finite edge weights, and nonempty, exactly
unique primary sample names. The primary name is the explicit compatibility
sample when present, otherwise the first stored sample. Name comparisons use
complete bytes, including embedded NUL; missing names are not synthesized or
renamed. Duplicate names are rejected even when their genomes agree.
Polytomies are supported directly; the input is not silently binarized.

`apply` names the pruned subtree and the child endpoint of the destination
branch by stable working IDs. It rejects the UA, pruning the current tree root,
destinations inside the pruned subtree, and binary-parent sibling/removed-parent
no-ops. Regrafting above the tree root is supported. Pruning from a binary
parent suppresses that parent and bridges its remaining child; a multifurcating
parent remains. Initial IDs equal base runtime IDs. New IDs never recycle;
removed records become tombstones, and record addresses stay stable. Failed
edits leave active topology and the result argument unchanged, but allocation
failure may retain inactive staged slots/capacity. The owner can be retried.

`working_tree::initialize` accepts an optional `spr_capacity_plan` with
`additional_node_slots`. It reserves both ID inventories before filling them;
the CLI supplies the requested accepted-move count. Suppressed parents still
require an appended graft ID, so plan appended slots rather than net live-node
growth. A zero or exhausted hint falls back to ordinary budgeted growth, and
failed staged edits can consume extra slots. This avoids initial inventory
relocation/copying when sufficiently planned; it does not preallocate all
node/edge pages or promise allocation-free edits. Record addresses stay stable.

All pre-existing working-node genomes stay fixed, including earlier grafts.
A new graft inherits the destination parent's genome at creation; regrafting
above the root therefore uses the UA's state (reference by default, or the
explicit fixed boundary in anchored use). Changed edges are
replaced by new unit-weight edges, while untouched weight bits remain intact.
Snapshots rebuild mutations from exact endpoint states. This preserves sample
genomes but does not infer new Fitch states or optimize parsimony, likelihood,
or sampling weights. Existing node labels/annotations remain provenance, not
new clade annotations inferred for the changed topology.

When the actual immutable base genome store and snapshot output store are both
shared, snapshots reuse the private owned batch transfer described above.
Working-tree genome options do not select this path: the working tree borrows
its genome handles from the base and owns only topology. Every active node's
handle is imported, including the actual UA (which need not have runtime ID
zero), and suppressed or failed-staging tombstones are omitted. Remap and
transfer workspace charge the output budget, even when all owners use separate
budgets; the remap is released before finalization and the map before return.
Copied and cross-mode outputs retain public reconstruction. Snapshots keep
their independent lifetime, full common validation and exact mutation passes.

`--spr-seed` defaults to 1979. `--spr-attempts` bounds proposals per accepted
move (default 1000); proposals sample the current live-ID inventory and reject
invalid source/destination pairs without selecting tombstones. Rejected
proposals advance the RNG. Exhausting
the bound reports an error without applying that step. Zero moves are allowed
for a validate/snapshot-only run.

`--spr-snapshot-every K` emits every K accepted steps plus the final step;
zero means final only. `--spr-validate-every K` adds periodic complete
working-topology checks; zero disables those extra traversals. Every emitted
snapshot still receives exact topology/weight/sample/all-node-genome
verification against the working owner and full semantic validation of its
mutation transitions. `--spr-merge` incrementally adds the original graph and
each emitted variant to a MergeDAG, then validates the final merged snapshot.
These are exploratory random topology variants, not a scored SPR search.
The 8 GiB owned-memory cap above leaves headroom for the full 20B pipeline; it
is not a required allocation or an RSS ceiling. CDRA's four simultaneous owners
can reserve 16 GiB of virtual address space even when resident/owned storage is
much smaller. Keep any external address-space cap above that reservation.

Snapshots own all their graph storage and may outlive both base and working
owner. Their dense IDs differ from working IDs; node/edge `source_id` records
the working ID. Original sample/label/annotation arrays and reference are
copied, new grafts have no invented sample metadata, and stale Newick is cleared.
Snapshot allocation failures can be destroyed and retried into a fresh graph.

With the example above, the native outputs are `variant.step-5.pb`,
`variant.step-10.pb` and `variant.merged.pb`; `.merged.pb` is written only with
`--spr-merge`. The move log contains accepted steps and their working IDs.
Logs and native outputs are created exclusively, so use fresh paths on a
repeat run. Native output is plain protobuf regardless of filename. The
[save_native API](include/larch3/save_native.hpp) uses a budgeted 64 KiB
output buffer and retains dense topology/clades, primary sample names, reference,
mutation alternatives/chromosomes and weight bits. It is a scientific/native
projection, not an archival export of MAT-only `ref_nuc`, Newick, node labels,
annotations or all alternate sample names. A failed write can leave a new
partial file; existing outputs are never overwritten.

## Resource and timing metrics

The CLI emits TSV metrics. `--dump` emits a compatibility graph inventory to
stdout and sends metrics to stderr. Complete load time includes opening,
decompression/spooling, planning, materialization, structural checks, and
compact-genome reconstruction. Optional exact semantic checks and dumping are
timed separately or excluded from load time.

Merge mode additionally reports input load, canonicalization/add, snapshot and
complete `total_seconds`. `--snapshot-each` includes its extra materializations
in snapshot and total time. `workers_used` is the maximum actual input decoder
count; `merge_workers_used` is currently one. Inputs are loaded/added/destroyed
in sequence; the final snapshot coexists with its merger.

SPR mode separately reports input/load/initialization, accepted/rejected
proposals, local/ancestor work, periodic topology checking, variant snapshots,
exact snapshot verification, merge, final validation and export. Its total time
includes requested logging and exports. Live counts exclude tombstones; slot
counts include retained removed/unpublished records. The borrowed base, working
owner and final snapshot coexist, with a MergeDAG additionally live when
requested. `validation_tree_fast_path` and validation set/query counters explain
the final validator path; a merged DAG can require sets even when every emitted
variant is a tree.
`spr_working_index_bytes` reports retained live-ID inventory capacity and is
included in the aggregate `index_bytes`. `initial_merge_seconds` includes
merger initialization plus the first add, excluding log setup. It overlaps
`merge_seconds`; the two are not additive phases.
`spr_planned_additional_node_slots` records the initialization hint;
`spr_inventory_growths` counts successful post-initialization buffer growths
(one per buffer), and `spr_inventory_copied_bytes` counts those relocations,
including capacity retained by an edit that later fails. Initial fill and
unrelated snapshot/genome copies are not inventory-growth copies.

`leaf_multiway_*` counters separately report calls, operand handles, consumed
frontier descriptors, new branches (including staged failed work), and maximum
frontier payload capacity. `leaf_union_calls/visits` retain their binary-only
meaning; descriptor visits are not the same work unit as binary recursive calls.
`validation_leaf_multiway_*` describes the final semantic validator. Workspace
is transient scratch, not retained `index_bytes`; all workspace/operand backing
is nevertheless included in owned memory. Snapshot subphase/work counters are
reported separately from total merge/snapshot time and must not be added twice.

`owned_peak_bytes` covers requested backing/scratch storage, allocation
headers, CDRA metadata and claimed capacity, explicit worker stacks, and zlib
allocations. It is not an RSS ceiling: mapped input pages, allocator/runtime
bookkeeping, the main stack, and OS page tables are separate. Input and spool
caps bound file-backed resources. `virtual_arena_bytes` distinguishes CDRA's
address-space reservation from its claimed capacity.

`string_payload_copied_bytes` counts source text copied into final tables.
`tracked_copy_bytes` additionally counts instrumented scratch growth and
compact-genome copying; it is not a hardware memory-traffic measurement.
`planned_bytes`, `reserved_bytes`, and `metadata_bytes` describe table backing
and its allocator/container overhead, while owned peak also includes other
resources. Linux `peak_rss_kib` observes the complete process.

In merge mode, backing/index/virtual fields describe the live merger plus final
snapshot; `merge_owner_*` fields isolate retained merge storage. Virtual peak
also includes source/intermediate snapshot overlap: CDRA may reserve 8 GiB
concurrently, or 12 GiB with `--snapshot-each`, without those bytes being RSS.
Genome counters distinguish logical entries from copied entries, persistent
branches, index capacity and reuse. `source_genome_logical_entries` counts all
input versions, while final logical entries describe the snapshot.

Leaf-set metrics separate `logical_leaf_memberships` (summed over distinct
canonical complete sets) from physical branch payloads and index capacity;
singleton leaves do not allocate branch records. Union/comparison visits and
shared skips describe actual structural work. `leaf_members_enumerated` counts
explicit set cursor output; the merge path does not enumerate whole sets.
Genome query counters aggregate key construction, internal-node sorting and
both count/write passes over successful snapshots, with skipped entries counted
on one side of equal pairs. Their success-only scope is preserved.
`snapshot_clade_assignments` counts edge plans across snapshot attempts;
`snapshot_plan_bytes` is maximum observed simultaneous base-plus-key,
base-plus-live-ranks/reused-sort-workspace, or base-plus-edge plan payload,
including partial attempts but excluding headers.
Key arrays are released before edge/output construction; their separate maxima
must not be added as if they were live together.
`scratch_owned_peak_bytes` includes allocation headers
and overlapping growth of tagged temporary importer/genome/merge/finalization
buffers. Retained index growth, explicit worker stacks and codecs are accounted
in total owned memory, not this scratch subset. Snapshot genome/structure times
are subsets of snapshot time, not additional complete-operation costs.

Both merge and SPR reports expose `snapshot_calls/failures`, directly placed
leaves/internal nodes, exact versus cached comparisons, eligible/candidate/selected key
references, clade searches/probes and mutation count/write totals. The new
`snapshot_{key,order,clade,edge_sort,mutation_count,emit,mutation_write}_seconds`
separate phase-boundary durations, and the key/order/count/write genome-work
groups separate query costs. New phase counters include attempted failed work;
the older aggregate `snapshot_seconds` and query/finalization counters still
cover successful snapshots. They need not equal attempted-phase sums after
failure. `snapshot_genome_seconds` (SPR: `merge_snapshot_genome_seconds`) still
means final genome reconstruction, not all genome-related work.

`snapshot_sort_calls/passes/comparisons` count helper invocations, started merge
passes and sorter-comparator calls, including failed work. The comparator may
take identity, cached-rank or direct semantic paths; existing category/work
counters distinguish them. Zero/singleton calls need no passes or scratch.
`snapshot_sort_primary_writes` and `snapshot_sort_auxiliary_writes` count array
slot writes, including merged tails; their sum is total ID movement.
`snapshot_sort_copyback_writes` is a subset of primary writes, not another term
to add. Local temporaries and allocation initialization do not count, and
`tracked_copy_bytes` retains its earlier meaning. `snapshot_sort_workspace_bytes`
is the maximum reused payload touched by sorting, not a new allocation or
retained index. The plan peak observes its actual overlap with live rank arrays;
historical key-plan and sort-workspace maxima must not be added together.

`snapshot_transfer_calls/failures/roots` describe attempted shared-to-shared
batches and root imports (including UA). Transfer failures count preparation
or import errors, not later finalization errors; `snapshot_failures` covers
the latter. `snapshot_transfer_source_branches`, `map_slots` and `map_bytes`
(with the same `snapshot_transfer_` prefix) are maxima; `zeroed_bytes`,
`branches`, `memo_hits`, `intern_attempts`, `intern_hits` and `new_branches`
are cumulative attempted work. Distinct branch visits include partial failed
work, while exact intern attempts may fail before adding a branch. Workspace
payload excludes allocation headers, which remain charged in owned/scratch.

`snapshot_transfer_seconds` includes preparation/allocation/zeroing, imports,
direct output-handle assignments and temporary-map cleanup on every exit.
`snapshot_transfer_plan_seconds` is its
planning subset, not another phase to add. `snapshot_seed_check_seconds`
separately times attempted private seeded-handle checks; structural checks
retain their existing scope. Reconstruction-only genome time is zero on this
path, not the replacement's total cost. Copied/cross-mode snapshots report
zero transfer/seed work. `snapshot_output_genome_branches/branch_bytes/index_bytes`
are destination-only retained values for the last successful snapshot in any
mode, not sums across snapshots or historical maxima. Actual live transfer
workspace contributes to plan/scratch/owned peaks, not an added historical
maximum. Existing copy-counter meanings are unchanged.
The snapshot plan excludes finalizer-owned temporary arrays; charged
scratch/owned peaks include their actual overlap with the still-live map.

Working-tree variant construction reports a separate `spr_snapshot_*` family;
the unprefixed `snapshot_*` family in SPR output still describes the merger.
`spr_snapshot_calls/failures/attempt_seconds` include attempted snapshots and
guard rejections. Fixed `mutation_count`, `emit`, `mutation_write`, `finalize`
and inclusive `transfer` seconds are disjoint phases within attempted time;
transfer planning is a subset of transfer, while seed checks, reconstruction
and common structure are inside finalization. Count/write work includes failed
attempts. Legacy combined genome work and successful snapshot time, completed
`spr_snapshot_genome_seconds/structure_seconds`, and last-output storage remain
success-only. Transfer work/bounds and last-output fields otherwise have the
same SUM/MAX/LAST SUCCESS scopes described above. `spr_snapshot_plan_bytes`
observes simultaneous remap/map payload; it excludes finalizer-owned scratch,
which remains charged to global owned/scratch totals. Baselines without these
fields have blank comparison cells, not invented zeroes or inferred phases.

Merge ingestion has a shared `merge_add_*` report in ordinary merge and SPR.
`calls/successes/failures/attempt_seconds` include failed work and unusable-owner
rejections; attempted time includes temporary cleanup. The nine fixed phases
are disjoint within attempted time, not subdivisions of an assumed genome-only
bottleneck:

| `merge_add_*_seconds` | Existing work timed |
| --- | --- |
| `setup` | Checks, reference handling, local/clade workspace |
| `projection` | First-parent mutation projection and genome interning |
| `alternative` | Scan every edge; reconstruct/check nonfirst incoming states |
| `samples` | Names, text interning and sample registration |
| `ranks` | First rank build or later compatibility reuse |
| `canonical` | Coupled bottom-up leaf/clade/partition/node canonicalization |
| `edges` | Universe check and canonical edge interning |
| `cycle` | Existing acyclicity check, including its fast path |
| `statistics` | Existing final summaries/publication |

All new ingestion work fields are cumulative attempts, not retained storage.
`projection_*` and `alternative_*` count actual entered `edges`,
`mutation_records`, `allele_values`, `shared_updates`, `copied_materializations`
and `copied_builds`. A malformed range counts its entered edge; a failing
record/allele validation counts the examined item. Empty edges inherit without
an update or copied batch. Copied builds occur per nonempty edge, not per
mutation; multiple/zero alleles and repeated writes keep their existing meaning.
`alternative_scanned_edges` counts the whole scan, while `alternative_checks`
counts exact comparisons only after successful nonfirst reconstruction. Trees
therefore have zero actual alternative checks, not necessarily zero phase time.
`genome_intern_attempts` counts first-path calls after successful projection,
excluding UA and alternative checks, not new canonical genomes.

The remaining counters describe entered samples/generated names, rank builds/
reuse, bottom-up nodes (including UA), clade-edge visits, edge-interner calls,
cycle-check calls and retained leaf-set entries visited by statistics. On a
successful complete add, first applications are N−1, nonfirst applications
E−(N−1), and clade-edge visits E. Payload visits count each edge-referenced
occurrence, including aliased input ranges, not unique table entries. Partial
failure can separate attempted calls from completed work.

Legacy `merge_seconds` still sums successful `add_ns` at its original boundary;
other legacy partial counters/record occurrence counts/minimum weights retain
their original behavior on failure. This adds no rollback: an entered failed
add poisons its owner, older independent snapshots survive, and retry requires
a fresh owner. The initial merge span includes initialization and first-add
work, overlapping the aggregate rather than being another cost to add. Source
node genome handles are not ingestion authority: mutations drive first-parent
reconstruction, and nonfirst incoming states still receive exact checks even
when `finalized=true`. No new trust flag or stronger biology policy is added.
Old executables without the new family have blank paired cells, not invented
zeroes. Ordinary load emits no ingestion family; SPR without merging emits
zero ingestion work. Instrumentation overhead must be measured, not described
as an algorithm speedup.

`merge_add_leaf_reuse_hits` and `merge_add_leaf_reuse_fallbacks` count actual
bottom-up leaf path entries, including partial failures. A fallback enters
normal singleton/leaf-set/partition/node construction before it can fail. A
hit selects a previously constructed canonical leaf record owned by this
merger, preserving occurrence/duplicate updates at the original bottom-up
point. Availability alone determines reuse: valid aliased identities may hit
within the FIRST addition. Unique-sample first inputs have no hits, but still
pay the additional eight-byte sample-record field and its chunk/backing charge.
These SUM work counters are not retained-cache bytes or eligible lookup misses.
On a complete successful observation their sum equals reached leaf samples;
after partial failure sample collection may have advanced farther than leaf
construction. Rejected poisoned/uninitialized-owner calls do no leaf work.

Owner-leaf reuse does not adopt source genome handles or skip first-parent
projection, alternative reconstruction/equality, sample/genome conflicts,
rank/universe checks, internal clade/partition/disjointness or edge/cycle
checks. Recipe publication follows successful normal node interning, not
sample registration. A later failure still poisons the owner, with no retry
or rollback promise. The extra sample field grows its private record from
16 to 24 bytes; actual charged storage includes chunk rounding and allocator
geometry, so unchanged memory/admission is not promised. Campaign10 already
reports the earlier 37 ingestion fields; ONLY the two new reuse fields are
blank when comparing against that frozen executable.

`merge_add_rank_sort_*` describes the initial lexical-rank helper only: `calls`,
`failures`, `passes`, `comparisons`, `primary_writes`, `auxiliary_writes`,
`copyback_writes` and `workspace_bytes`. Work/calls/failures are saturating SUM;
workspace is MAX touched bytes. The helper sorts `ordered` using the already
allocated, unpublished `sample_ranks` as disjoint scratch, then the caller fills
the same inverse ranks. No allocation, lifetime, scratch-tag or budgeted-copy
change accompanies that reuse. Workspace is neither a new allocation nor extra
charged scratch; it describes only the required prefix, not spare capacity.

Calls count actual helper entries, including zero/singleton entries with no
sort work. Pre-helper allocation failures and later compatibility checks do not
invoke sorting or count as sorter failures; failures mean helper false returns.
Partial helper work is observed before propagating failure. Primary writes
include copyback as a subset; primary+auxiliary counts movement but excludes ID
initialization and inverse-rank publication. Rank count is the initial unique
interned identities, not cumulative source leaf occurrences (aliases can differ).
The existing rank phase still includes allocation, initialization, sorting,
inverse fill and cleanup, not isolated sort time. Rank construction is one-time
per successful owner. Campaign11 baseline already reports the prior 39 ingestion
fields; ONLY the eight new sort fields are blank there. Baseline heap comparison
counts are not measured and must not be inferred from its rank envelope.

`snapshot_key_plan_bytes` is maximum simultaneously live key-plan payload,
including helper scratch and caller arrays, but excluding allocation headers.
It is transient, not retained `index_bytes`; it is already covered by charged
owned/scratch peaks. Key-selection comparisons and preparation time are real
costs, not excluded warm-cache setup. When all internal references share one
genome ID, both rank builders are bypassed; a single repeated candidate among
otherwise unique IDs is rejected by the coverage gate before compilation.
Missing metrics from older benchmark
baselines remain empty, not zero.

Candidate counters describe repeated groups found by the numeric pass;
`snapshot_{genome,partition}_key_coverage_rejections` counts partial batches
deliberately sent to direct comparison. Selected counters describe accepted
rank-construction work, including attempts that later fail. A successful
coverage rejection publishes empty ranks and zero selections; its grouping
payload/cost remains reported.

## Differential checks and benchmarks

```sh
python3 tools/compare_loaders.py \
  --ogi build/ogi-phylo --larch2 build/ogi_phylo_larch2_reference \
  --format native --storage cdra input.pb.gz

python3 tools/benchmark_loaders.py \
  --ogi build/ogi-phylo --larch2 build/ogi_phylo_larch2_reference \
  --format native --storage chain,cdra --workers 1,4 \
  --rounds 5 --output ../ogi-phylo-results/run.tsv input.pb

python3 tools/benchmark_merge.py \
  --ogi build/ogi-phylo --larch2 build/ogi_phylo_larch2_reference \
  --operation merge --format native --storage chain,cdra \
  --genomes copied,shared --workers 1,4 --rounds 3 \
  --output ../ogi-phylo-results/merge-run.tsv a.pb b.pb

python3 tools/benchmark_frontier.py \
  --baseline ../ogi-phylo-baseline-campaign3/build/ogi-phylo \
  --current build/ogi-phylo --larch2 build/ogi_phylo_larch2_reference \
  --operation merge --format native --storage chain,cdra --genomes shared \
  --output ../ogi-phylo-results/frontier-run.tsv a.pb b.pb
```

For UShER add `--reference reference.fa`. The output parent directory must
exist. Benchmark output and its identity manifest are created exclusively;
choose a new path for each collection. The benchmark validates complete graph
equivalence first, warms each configuration, alternates execution order, and
retains every measured run. Comparisons check labels, genomes, mutations,
weights, endpoints, clade grouping, multiplicity, and actual DAG sharing using
an exact bijection. Ambiguous comparisons have an explicit work bound and fail
as unproven if it is exhausted. Retained source extras have separate importer
tests because larch2's compatibility graph does not contain those fields.

The native `ogi_phylo_measure` launcher supplies an independent fork boundary
before measuring the loader, preventing the Python driver's RSS history from
inflating small child-process observations. Manifests retain input, reference,
source, compiler, binary, build, and command identities. The larch2 native
loader uses its existing default thread pool; its results are labeled
`default`, not an equal-worker-count control. Warmup/cache and host conditions
must accompany any performance interpretation.

Generate deterministic larger inputs without adding datasets to git:

```sh
mkdir -p build/workloads
python3 tools/generate_workloads.py --format native --leaves 100000 \
  --output build/workloads/native-100k.pb
python3 tools/generate_workloads.py --format usher --leaves 20000 \
  --output build/workloads/usher-20k.pb
```

The generator writes expected-count/hash metadata and a reference FASTA
sidecar. These synthetic inputs complement real fixtures; they do not establish
performance on datasets larger than RAM.

The generator also accepts native `--workload inheritance|repeated|alternatives|overlap|fanout`,
`--inherited-sites N` and topology/weight `--variant 0|1|2`. These add cumulative
changes, recurrent positions/reversions, long unchanged inheritance and
compatible quartet alternatives. Use the merge harness's `--operation load`
with one input to isolate genome representation. It retains all reported
metrics, flushed raw observations and a source/input/build identity manifest.
`--source-id-seed N` bijectively permutes nonterminal source IDs for ordering
regressions. The frontier harness compares a separately built frozen checkout
(campaign 3 uses `1588d15`) with the current executable, requiring byte-identical
canonical dumps as well as semantic equality. `--larch2` adds the independent
scientific oracle; without it the manifest explicitly labels baseline equivalence
only. Outputs, raw JSONL, manifests and failure identities are created exclusively.
