# Larch3

Larch3 searches for low-parsimony phylogenetic trees and proves lower bounds
on the best possible score over **all topologies**. TOTAL counts unit changes
with freely assigned internal states. It includes the edge from the fixed
reference at the universal ancestor (UA). A zero verified gap proves optimality.

## Build and install

Use Linux x86-64, CMake 3.31 or newer, Ninja, Git and a GCC toolchain with the
C++26 reflection support required by libogi. A standalone build uses installed
Ckit and libogi packages when available. Otherwise it fetches pinned Ckit,
which fetches libogi. Set `CMAKE_BUILD_PARALLEL_LEVEL` to bound nested builds.

~~~sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER=/path/to/g++ -DBUILD_TESTING=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
cmake --install build --prefix /path/to/larch3-install
~~~

For an offline build use `-DLARCH3_FETCH_CKIT=OFF` and set `CMAKE_PREFIX_PATH`
to installed packages, or set both `LARCH3_LIBOGI_SOURCE` and
`LARCH3_CKIT_SOURCE` to local checkouts. Installed libogi needs the IO and
memory components. `LARCH3_SANITIZER` selects matching instrumentation.
The program uses the Linux C/POSIX runtime. Build, test, search, proof
generation and replay require neither Python nor an external solver.

## Solve and check

Start with a native Larch3 protobuf tree or history DAG. Use a fresh output
directory with an existing parent. Run `larch3 COMMAND --help` for options.

~~~sh
build/larch3 solve --source founder.pb --out result
build/larch3 verify --solution result
~~~

A successful `solve` writes `RESULT.json` and a checked literal tree in
`witness.pb`. Exit 0 means the endpoints agree. Exit 3 preserves a verified
interval with a gap. Exit 2 means the operation failed. A partial working
directory without the final summary is incomplete. `verify` exits 0 on
successful replay, including for a bounded result.

The controller reserves work for independent verification. A small initial
proof can establish optimality before tree search. Otherwise verified
site prices and remaining per-site excess can prioritize search. The
optimizer returns unused time to certification. With a short search window
the controller can skip SPR and work directly on the input grammar.
For panels above 4,096 named leaves the automatic producer starts with
a projected partition. The controller gives that producer the remaining
proof allowance. With at least 24 billion proof units and no prior, it
reserves at least half the remaining search time for proof and verification.

The default `solve` budgets are 420 seconds, four SPR workers, 4096 MiB of
tracked memory, 12 billion proof work units and 24 billion verification
units. `--seconds` sets an overall time allowance with cooperative deadline
checks. File operations and cleanup can add time. `--memory-mib` controls
tracked working storage. Thread stacks, mapped input pages and process
overhead also contribute to RSS. Work counters use different units by
stage. `RUN.json` records the search allocation and the separate counters.

The solution contains the original `source.pb`, the checked tree,
`certificate/` and any initial or supplied `evidence/`. Move these together
with `RESULT.json` to replay on another machine. The verifier checks the
proofs, the tree and its named observations against the founder. It rebuilds
the interval and compares the saved summary, including hashes. It ignores
search logs and timings. `lower_owner` and `upper_owner` identify which
artifacts support each endpoint. `witness_total` and `actual_UA` describe the
saved literal. If an independent proof supplies a tighter attainable upper
endpoint, `upper_bound` and `upper_actual_ua` describe that endpoint instead.
The latter can be null when the proof establishes only the total.

Reuse a previous certificate for the same observations and fixed reference
with `solve --prior DIR`. The supplied receipt is copied and replayed before
its information can affect the search. Use `--donor PATH` to explicitly
offer another tree or DAG to the optimizer.

### A longer automatic search

~~~sh
larch3 solve --profile frontier --source founder.pb --out result
larch3 verify --solution result --seconds 1200 --memory-mib 8192 --verify-work 120000000000
~~~

`--profile frontier` starts with one input. It defaults to 2,400 seconds,
8,192 MiB of tracked memory, four SPR workers, 768 billion proof units
and 120 billion verification units. Explicit limits take precedence.
Exit 3 means the verified interval is still open. Check `witness_total`,
`lower_bound` and `gap`. Time limits, workers and memory affect the result.

The solver uses checked site guidance when available. With at least
300 seconds allocated to optimization, a single tree with at least
256 nodes can use a longer SPR search, two waves of alternative
founders and a bounded retry of skipped reconnections. On a tree above
12,000 named leaves with at least 300 optimization seconds, the automatic
profile can repair two descendants independently, exchange their
distinct clades and run another repair menu on the result.
Specifying a TBR budget, supplying donors or requesting `--refine`
keeps the standard optimizer. Panels above 4,096 named leaves retain
the projected proof path.

On a large founder with at least 1,080 seconds left, the controller
reserves at least 360 seconds for proof and verification and can give
up to seven eighths of the remaining time to optimization. The SPR,
independent repairs and exchange share that deadline. Look for
`split_founder` in `RUN.json` and `split` in `optimization/RESULT.json`.

Given sufficient time and work on smaller panels, up to sixteen calls
share the proof and replay budgets. A wide interval favors deeper
incidence exploration. Nearer the upper bound the controller can
strengthen paid projections first, expand a promoted bank, add guards
and use compact integer search. It tracks the fractional packing
value separately from the rounded lower bound. After little progress
it can try a capacity exchange or retain previously useful parents
for new projection combinations. Only replayed proofs count toward
the returned bound. A failed stage with no counters is
charged its full allowance. If a short opening leaves no bank and no
completed solve, the controller can retry it once with the remaining
budget. `RUN.json` records the stages and the selected index. The
winning directory becomes `certificate/`. Earlier verified
`step-N/` directories are optional checkpoints. They can be removed
after the final solution has been verified.

For a wide gap on a tree with 128 to 1,024 leaves, a cold frontier
solve can compare the early and challenger partitions on the same
optimized witness. Both trials share the solve budget. Inspect
`early_floor`, `challenger_floor`, `screen_work`, `screen_verify`
and `screen_ns` in `RUN.json`. The chosen search starts afresh on
the witness. A challenger with a gap between roughly 5% and 10%
can reprice the validated rows once without the old active set.
With at least 200 billion producer units remaining it can grow
two rounds from those prices, run a separate portfolio, then
reopen the bank for a one-round capacity exchange.
After a wide interval stalls, the controller can switch to ordinary
portfolio pricing and then use four-sweep refits while the fractional
packing or verified lower bound advances.

With enough work for a second branch, the controller can return to
the stalled parent and try a different projection search. It merges
compatible inequalities from the two checkpoints, reconstructs cut
dependencies, removes duplicates and prices the union. Unpaid rows
can become useful in the merge. The stronger checked endpoint survives
even when the second arm or merge runs out of work.

The `winner` index identifies the selected campaign proof.
`checkpoint` identifies the last bank accepted for continuation.
If the two differ, find the latter in `step-N/`. When they agree,
use `certificate/`. Each stage records its `parent`, any second parent
in `donor`, whether the bank was `restored` or `saved`,
and whether a load hit its work limit
(`restore_limited`). A repeated checkpoint can end a search without
replacing a useful earlier bank. `repeated_from` identifies a matching
earlier stage when available. Missing indices are JSON null. A match
to the input bank can set `repeated` with no earlier stage.
The controller uses the stored digest only for detecting repeats.
Reusing a checkpoint still requires reconstructing its contents.
A merge records both `prior_proof_sha256` and `donor_proof_sha256`
in its own `RESULT.json`. The output proof stands on its own.

To extend a certificate produced on a literal tree, use a fresh output.
The original observations and fixed reference must match.

~~~sh
larch3 solve --profile frontier --source founder.pb --resume result/certificate --out longer
larch3 verify --solution longer --seconds 1200 --memory-mib 8192 --verify-work 120000000000
~~~

This mode keeps the certificate's source tree and skips optimization.
It accepts an automatic certificate with no separate plan or witness.
It checks the previous proof even when `discovery.bin` is missing.
If there is too little budget to continue, `retained_prior` in
`RUN.json` records that the checked input certificate was kept as
`certificate/`. In that case the stage index does not select a new proof.
Use `--prior` to run a new tree search with verified evidence.
Keep `source.pb`, `witness.pb`, `certificate/`, `RESULT.json`
and any `evidence/` together.

### Optional search controls

- `optimize --founders --founder-arm split` starts two repair
  paths from one input. For a saved tree use `--refine` instead
  of `--founders`, with optional `--literal-start`. Both paths
  share the `--founder-work` allowance. The alternate path uses a
  complementary scout when available and reverses the order of
  repairs. A tie can still have different child partitions.
  Inspect `split` for the two paths and the outcome of each exchange.
- `optimize --founder-arm horizon` uses independent SPR founders.
  For prepared literal trees use `--refine --donor OTHER.pb` and
  optionally `--literal-start` to preserve checked internal assignments.
  `--founder-horizon` sets the comparison point from 1 to 4, default 3.
  The separate `--family-work` budget defaults to 12 billion. Check
  completion before comparing horizon scores.
- `refit --resume CERT --rounds 1 --sweeps 4 --nominate all --out NEW`
  holds prices fixed across 1, 2 or 4 incidence sweeps per fit.
  The alternative `first` and `direct` policies keep at most 64
  proposals per batch. Sweeps imply incremental growth. In automatic
  certification `--depth-sweeps 1|2|4` implies `--portfolios`.
  Add `--release` to try freeing saturated capacity. In `refit`,
  use `--rescan` with `first` or `direct` to check omitted rows
  for violations after the smaller fit.
- `certify --dual-shapes` implies `--portfolios` and excludes
  `--depth-sweeps`. It searches state contrasts for pairs and
  weighted triples, with a second menu for four-site extensions.
  `refit --resume CERT --dual-shapes --rounds 2 --fast --incremental
  --out NEW` prices the union on the full bank and runs two rounds
  of modular cut discovery. Use `--star-shapes` in place of
  `--dual-shapes` in a refit to search for shared and private
  changes on panels of up to six sites. These shape modes require
  one input and exclude `--sweeps` and `--projections` in a refit.
- With `refit --rotate 1 --selective --directional`, add `--portable`
  to explore four larger support chains across blocks and test donor
  recovery on all four debit vetoes. With `--projections --mixed
  --complements --rounds N`, it adds up to 32 pairs of disjoint local
  connector supports per fit.
- `certify --resume CERT --paid-projections --out NEW` probes the
  paid closure of a discovery checkpoint before a full restart. Only
  replayed improvements count. Use `--operands --stagger-widths` on
  a separate growth call to vary projection widths 27 through 32.
  `--operand-reserve 1|2|3` selects current payment, participation
  history or near-slack priority. `--mutation-cursor N` continues a
  width schedule from an explicit offset. `--mutation-period N`
  sets its period.
- With `certify --operands`, use `--bundle-slots N` (1 to 4,096)
  to prioritize interacting pairs and triples for new projections.
  The limit counts distinct supports per round. Supports needed by
  current payments take priority. If those alone exceed the cap, the
  search keeps ordinary ranking for that round. The underlying bank
  remains intact. Inspect `discovery.widths.bundle_peak`,
  `bundle_overfull` and `bundle_work`. This option excludes
  `--operand-reserve` and `--paid-projections`.
- Add `--edited-partners` to `--operands --stagger-widths
  --bundle-slots N` to vary the members of interacting pairs.
  With `--operands --pilot-rounds N` on a resumed certificate,
  `--refresh-challengers` samples checked integer assignments
  around the growth batch. Inspect `discovery.widths` for the
  work spent, the peak root packing and surviving assignments.
  Complete survivors can also trigger guard pricing. Elimination
  of the sampled assignments alone earns no bound. During operand
  restoration, cut storage grows geometrically when memory permits.
  The frontier controller can reserve up to three quarters of a
  grant for a large restore or a single retry.
- `certify --resume CERT --compare-admission --out NEW` compares four
  compact repair policies with a cumulative trial cap and rechecked
  prefixes. For a single `--fixed-bank` run, `--admission` accepts
  `all`, `first`, `light` or `diverse`. The latter two consider the
  cost of dependencies. Every surviving point must satisfy the full
  bank. Relaxation feasibility alone does not establish a tree.

## Optimize a tree

~~~sh
build/larch3 optimize --source founder.pb --out search
build/larch3 optimize --source search/witness.pb --donor sibling.pb \
  --refine --out polished
~~~

The default search combines drift-enabled subtree pruning and regrafting
(SPR), adaptive shared-DAG chart evaluation, and bounded tree bisection and
reconnection (TBR). A chart represents alternative clade productions.
A proposed tree must pass a whole-tree check before it can become the
saved witness. Donors must have identical named observations and reference.
`--refine` skips the initial SPR and plateau search. `--tbr-passes 0`
disables reconnection. The default K32 search considers up to 32 positions
per side. Its seven calls share a cap of 500 million reconnection work
units. This includes an early proposal between SPR and enrichment and
additional probes of retained alternatives when the chart stalls.

The leading SPR trajectory gets a longer run when time permits. Repeated
neutral descents without an escape release time for independent searches.
The optimizer can retain distinct checked donor trees from those searches
and try them on the shared grammar. Large trees can instead exchange
named clades and repair the resulting paths without building a full union.
Inspect `leader`, `handoff` and `passes` in the optimizer's `RESULT.json`.
The search ledger records the individual worker decisions.

The defaults are 360 seconds, four SPR workers and 4096 MiB. The OS schedules
the workers. `--threads` sets a cap. Use `--cpus A,B,C,D` to pin four SPR workers
to distinct cores, or `--no-affinity` for the default placement. Set
`--plateau-spr-seconds N` to limit the SPR window. Replay is deterministic,
while time-limited search can vary with CPU availability. Exit 0 signals a
completed search and 3 a bounded search with a checked witness. Neither
proves global optimality. Inspect `RESULT.json` for the score, search stages
and stop reason.

To search for donors from one literal founder, run

~~~sh
build/larch3 optimize --founders --source tree.pb --out family
~~~

This mode reserves a longer SPR window and keeps distinct checked trees,
including tied or stalled workers. Each round tries four repairs from
the same frozen parent and up to two continuations from other parents.
Named clades are recombined and the resulting literal is independently
checked. The `founders` section in `RESULT.json` records lineage,
producer, score, elapsed time and exchange outcomes. Defaults are 2,400
seconds, up to 900 seconds for SPR, 16,384 MiB and zero TBR passes.
Use `--seconds`, `--plateau-spr-seconds`, `--memory-mib` and
`--tbr-passes` to change them. This path excludes `--refine` and
`--donor`.

To control the initial descent, `--leader-seconds N` requests at least
four seconds and must fit inside the requested SPR window and below the
overall limit. The granted time can be shorter. `--leader-pulses N`
allows 1 to 1,000 neutral pulses and `--scout-waves N` allows 0 to 8
follow-up waves. Zero skips the scouts. Setting any of these options
enables the bounded schedule with defaults of 16 pulses and two waves
for omitted counts. The worker ledger records the lease and the cost
of each retry at a smaller width.

To test a specific child partition from a second literal tree, use

~~~sh
build/larch3 optimize --refine --founder-arm horizon --source leader.pb \
    --donor scout.pb --replace-rule 1 --founder-horizon 3 --out replacement
~~~

`--replace-rule N` selects a one-based rank among the differing partitions
of shared leaf sets. Differences surviving zero-change contraction come
first, then smaller leaf sets. This comparison requires one donor.
Only the selected shared partition switches to the donor. Direct repair
remains eligible to win. Inspect `family.replacement` for the chosen
partition and compare the two paths at the same completed horizon.

To compare parent selection on an identical checked tree, run each arm
with its own output directory.

~~~sh
build/larch3 optimize --refine --source leader.pb --founder-arm single --out serial
build/larch3 optimize --refine --source leader.pb --founder-arm diverse --out diverse
build/larch3 optimize --refine --source leader.pb --founder-arm all --out unfiltered
build/larch3 optimize --refine --source leader.pb --founder-arm live --out live \
    --ablation-work 8000000000
build/larch3 optimize --refine --source leader.pb --founder-arm protected --out guarded
build/larch3 optimize --refine --source tie.pb --founder-arm single --literal-start --out continued
~~~

Each arm starts with fixed-topology state assignment. The single arm
advances the best checked literal after each repair. The diverse and
all arms freeze the parent for a round. The diverse arm selects complementary
clades by named leaf membership before exchange. The all arm offers
the unfiltered menu. For a fresh SPR opening use `--founders` in place
of `--refine`. These comparisons exclude external donors and TBR.
Use `--founder-rounds N` (1–6, default 6) and `--founder-work N`
(default 30 billion, with one fifth reserved for the clade audit).
The work cap applies to controlled repair, selection, exchange and
accounting. The overall time cap also covers the opening and publication.
Compare actual work, process CPU time and completed rounds.

The live arm keeps a sequential trajectory running alongside siblings
from a frozen parent. For exchange it prioritizes trees offering different
child partitions of the same named leaf set. Each controlled event
records cumulative search work in `work_at` and the best checked score
in `best_at`. The protected arm additionally reserves up to the largest
observed direct round's work and elapsed time for the next round.
It prunes redundant exchange parents by named child partitions.
The reserve is an estimate. A more expensive round can still stop early.
With `--refine --founder-arm single`, add `--literal-start` to continue
from the supplied tree and its internal labels in input order. The
opening still checks that this assignment attains the best score on the
input topology. Optional `--ablation-work N` gives live or protected extra
diagnostic work under the same wall deadline. It repeats the first
verified repair exchange once per parent, removing that parent only.
These trials cannot change the chosen witness. Inspect `ablation.complete`
and include `ablation.work` separately in total cost.

## Certify or replay a score

~~~sh
build/larch3 certify --source founder.pb --witness search/witness.pb --out proof
build/larch3 verify --certificate proof
build/larch3 verify --source proof/source.pb --proof proof/proof.txt \
  --witness proof/witness.pb
~~~

Omit `--witness` when certifying a single source. The optional witness must
be a literal tree on exactly the same data. The producer saves pinned inputs,
`proof.txt` and a verified summary. `certify` uses the same exit conventions
as `solve`. For a single receipt check `lower_available` and `upper_available`
before interpreting either endpoint. Supply a matching `--plan PATH` to
certify a particular plan or to check a receipt's plan pin. An explicit plan
keeps control of proof production.

The automatic search starts from a verified structural bound. Where the
proof supports refinement, it generates constraints on small projections,
reprices a packing of inequalities, tries integer cuts and can split into
integer cases. Each stronger candidate must pass separate native replay.
An incomplete search retains the last verified proof. Use `--no-improve`
for the initial method alone. The defaults are 60 seconds, 1024 MiB,
12 billion production units and 24 billion verification units. Increase
these together for large instances. A previous certificate can also be
continued with `certify --resume DIR --out NEW_DIR`.

~~~sh
build/larch3 certify --resume proof --out extended \
  --seconds 180 --memory-mib 4096 --work 60000000000 --verify-work 120000000000
build/larch3 verify --certificate extended --seconds 180 --verify-work 120000000000
~~~

For a fresh automatic proof, `--starter-work N` limits the first search
after copying the inputs. `--starter-seconds N` includes intake and can use
up to two thirds of the time limit. Both values must be positive and fit
the outer limits. By default an improving search gives this stage one
third of the time and one fifth of the work, with up to 100 million units
guaranteed for a small budget. Omit these flags with `--resume` or `--plan`.
The summary reports the checked starting bound in `starter_lower` and
the allocations in `starter_work_limit` and `starter_time_ns`.

Use `--starter classic|early|challenger` to compare partitions on the
same fresh input. Classic runs the original schedule. Early reserves
work for an initial structural partition. Challenger varies the seeds,
shortlists and witness scoring in that schedule. The automatic choice
is early for 128 to 1,024 leaves, at least 1,536 active sites, at least
2 billion starter work units and enough memory for the width comparison.
Outside that range both short schedules fall back to classic.
`starter_policy` records the request, including `portfolio` and
`restart-race`, or `automatic`, `plan` or `resume`.

For a fresh automatic search, `--portfolio` tries classic, early and
challenger in one process. It gives each up to one fifth of the production
work, verification work and time. The best checked opening continues with
the remaining allowances and a donor selected from the other openings.
The highest lower bound wins. Ties favor a tighter checked upper bound,
then gain per work and the last fractional packing. A failed stage
consumes its full work allowances.
Only the selected directory is published. Inspect `portfolio` for the
opening scores, per-stage work and selected paths through the search.
Use a generous budget on large inputs, for example

~~~sh
build/larch3 certify --source tree.pb --out portfolio --portfolio \
  --work 150000000000 --verify-work 120000000000 --memory-mib 4096 --seconds 1200
build/larch3 verify --certificate portfolio --seconds 600 --verify-work 120000000000
~~~

To compare restart strategies on an automatic certificate with a
`discovery.bin`, use

~~~sh
build/larch3 certify --resume previous --out continued --restart-race \
  --work 128000000000 --verify-work 120000000000 --memory-mib 4096 --seconds 4800
build/larch3 verify --certificate continued --seconds 600 --verify-work 120000000000
~~~

Each of four pilots gets up to two ordinary pricing rounds and one
eighth of each work and time allowance. The best checked interval wins.
Ties favor gain per work, lower estimated next-round cost and then the
last fractional charge. Every pilot counts toward the total. The winner
continues from its own output with the remaining budget. Inspect
`restart_race` for the individual stages and the published proof.
Branch options apply to the continuation. Leave donor, attribution,
early challenger and manual restart controls off during the race.

For a two-route comparison, replace `--restart-race` with
`--adaptive-restart`. The current state gets up to half the budget,
the proof-only challenger up to an eighth. Both stop after at most
two ordinary rounds. A trailing route can get one extra eighth when
its latest checkpoint is current and its estimated next round can
change the decision using at most as much work as the leader's next round.
The estimate includes intake, discovery startup and the last
completed round. A rising fractional charge adds half of any increase
in round cost. A tie favors the restored route. The winner gets the
remainder after all attempts, including verification. See
`restart_race` in the output for the estimates and decision.

Use `--completion-restart restart` or `--completion-restart keep`
to test a more expensive rows-only pilot. It gets up to half of each
budget and stops after one ordinary round. Full restoration starts
from the original input with the remaining budget. After its first
round, `keep` lets it continue in place if its bound at least matches
the rows pilot. Otherwise the best checked result can restart from
its own checkpoint. The `restart` mode always stops at that decision
point. Its tie breaker uses estimated startup and pivot costs.
An interrupted first round gives a cost floor with no observed gain.
All pilot work counts toward the command limits.

For a single search, `--root-integral` tries one full-bank root
exclusion when the fractional charge including any checked modular
bonus exactly reaches the current integer bound. The attempt costs
at most 32 billion work units. It normally uses up to half the
unreserved work. If the last pricing round already cost more than
the remaining unreserved work, it can use that whole remainder.
Inspect `discovery.root_work` and `root_proved` separately from
the final branch search. Only the verified endpoint has standing.

To try one restart policy, use `--restore proof|rows|basis|full` on
resume. The proof policy ignores the checkpoint. Rows retains validated
inequalities. Basis also keeps packing and numerical support and starts
from a smaller active set when possible. Full is the existing default.
Check `discovery.restored` to see whether a checkpoint was used.
The `restore_keys` count reports available binding columns. A nonzero
`restore_restarted` means the first fit installed that basis. The
solver can reuse a checked packing even without a usable basis.
For a single checkpoint restart, `--restore-percent N` allows 1 to 100
percent of remaining discovery work for loading and selecting state.
The default is one third, represented by zero in the report. This
option excludes proof-only restarts and restart races. A failed
load charges actual work. Unspent work returns to discovery.
`restore_remaining`, `restore_limit`, `restore_work` and `restore_ns`
describe the load. The subsequent fit has its own `restore_fit_work`.
These counters overlap total work. The frontier controller can use
half the remaining discovery work on a promoted bank and retry once
with a three-quarter share after a work-limited load.
Add `--pilot-rounds N` (1 to 64) to stop after at most N ordinary
rounds without a final integer search. Pilot runs can finish earlier
if the search stalls, closes the gap or runs short of resources.

On resume, use `--donor OTHER_DIR` to try supports from another partition
on the same observations and reference. The first pricing round reads
only `OTHER_DIR/proof.txt` (up to 64 MiB), checks the frame and identity,
and recomputes proposed projections and tip costs on the current input.
The recipient keeps its own proof, partition, prices and restart data.
Inspect `discovery.donor_status` (`unused`, `rejected`, `limited`, `partial`
or `priced`), `donor_added` and `donor_work`. Donor proposals may be
skipped or redundant. Allow at least one pricing round for this option.

For a separate refit, add `--donor-batch 32|128|512|adaptive`. The fixed
values cap a single batch. Adaptive starts with 32 proposals and reprices
the remaining supports between refits. It considers work, progress and
the number of new rows receiving positive weight. It stops early to
leave room for ordinary separation. This is the portfolio continuation
policy. Without a batch option, donor proposals join the first ordinary
round. Inspect `donor_refits`, `donor_paid`, `donor_first_lower` and
`first_round_lower` to distinguish the first donor fit from the next
ordinary round. A zero work counter means that stage did not finish.

On broad inputs `--compose unions` joins triples with other triples and
six-site groups, then tries a one-site exchange. Use `--compose anchor`
for a single-site growth comparison. `--guards` searches for a compatible
family of zero-priced binary sites around one or two other sites. When
a checked literal tree is available, the difference between its site
costs and the relaxation helps prioritize pairs. These searches only
suggest new projections. Check `compose_*`, `anchor_*` and `guard_*` for
work, proposals and additions.

`--early-challenger` enables guards and tries one compact integer
search when a checked charge first comes within a quarter point of
the current bound from below, including equality. It uses up to a
quarter of unreserved work and time, at most 24 billion work units
and 127 nodes. A survivor must satisfy even the omitted constraints
before it can guide a guard refit. Use `--branch-percent 0` to omit
the final integer search while keeping this probe. Check
`early_attempted`, `early_limited`, `early_point_work` and
`early_gain_work`. These last two counters measure discovery work to
the first survivor and first higher candidate. A zero means the event
was not observed. Use the verified certificate for the actual bound.

Use `--probe observe` for pre-action measurements with ordinary
pricing, `--guards` or `--early-challenger`. Three experimental
schedules select their own guard policy. Use them individually
without guard or challenger flags.

| Option | Action |
|---|---|
| `--probe refit` | Use guards and try an extra fractional refit at the trigger. |
| `--probe deferred` | Keep ordinary growth until a full-bank survivor activates guards. Allow one integer probe at the trigger. |
| `--probe temporal` | Use charge movement, paid and binding turnover, point lifetimes and repair costs to choose among ordinary growth, guards, a refit and an integer probe. |

For a comparison without final branching, add `--branch-percent 0`.
All four modes pay for collecting the same witness counts and fit
features. `discovery.temporal.frames` records choices before the
next action. A limit can stop that action. A second frame on the
same pass can follow an immediate intervention. Use `count` and
`dropped` to check coverage. Frame work starts at discovery and
excludes `certify_work`. Frame lower bounds are provisional.

For a controlled experiment, use `--activation MODE --branch-percent 0`
on the same input with the same limits for each mode. This includes
ordinary guards and observation logging. Omit other probe and guard
controls. At the first qualifying fit, the search ranks previously
unpaid rows before taking one action.

| Mode | Additional action |
|---|---|
| `none` | Continue ordinary pricing. |
| `same` | Refit the unchanged bank. |
| `frozen` | Insert fractional guards and spend only the capacity left by existing payments. |
| `refit` | Insert fractional guards and reprice the extended bank. |
| `integer` | Try a short integer search and use a fully checked surviving assignment for repair. |

`discovery.activation` counts up to four previously checked assignments
and four rounded hints separately. The direct ranking sums violations.
The residual ranking removes support size, slack and age effects and
uses the leading mode across assignments. Both are advisory. The
fingerprint covers the pre-action bank, assignments and prices.
`trigger_work` includes the preview. Costs and hits are reported for
the top 64 rows of each ranking. Mass, means and spectral share use
millionths. If `evaluated` is false the next payment slate was unavailable.
If `intervention_complete` is false, any observed slate can come from
a later ordinary round, for example when no new guard was accepted.

To collect an earlier assignment, run `--probe harvest --branch-percent 0`
on the parent in a separate invocation. It tries an integer search at
the first qualifying fit. On finding a full-bank survivor it attempts
to checkpoint the assignment and stops before adding guards. Resume
that output with `--activation`. A live assignment must pass a fresh
check at intake. The experiment then waits through at least one ordinary
fit so new rows can disagree with the old assignment. Check
`early_point_work` on the parent and `checked` on the child. An early
limit can leave no assignment to compare.

With `--targeted`, broad searches also explore the neighborhoods of
paid projections at widths four, six and nine and try additional panels
of five to seven tips. The `focus_*` and `panel_*` counters report the
work and additions. For a diagnostic run, `--attribute` stops after
the first fit and a comparison of projection generators at its prices.
This comparison includes targeted projections, both composition strategies
on broad inputs and any requested donor. Omit `--guards`, `--compose`,
`--donor-batch`, `--portfolio` and `--revalidate` in this mode.
It holds the active bank fixed, counts shared offers and refits with all
new projections and with each family omitted. New tip panels and cuts
are outside this comparison. Check `attribution.complete` and each fit's
`converged` and `limited` flags before comparing charges. Each fit has
a limit of 4,096 pivots and a share of the remaining work. Only the
ordinary verified result counts toward the bound.

With discovery enabled, `--branch-percent N` reserves a percentage of the
work and time remaining after the first fit for integer separation and
checkpointing. Set it to 0 to disable branching, or 100 to go directly
from the first fit to integer search. The automatic policy protects 25%
for selected small panels and 45% when they have a saved branch. Other
panels may try branching with the resources left over. A reported
`branch_percent` of zero means no protected share. Check `branch_work`,
`branch_ns` and `branch_timeout` for actual use. A limit reached while
restoring the bank or making the first fit can prevent branching entirely.
These controls keep the overall work and time limits in force.

The default integer search starts with the full bank. Once an unfinished
branch log fills its 8 MiB allowance, the next search with a completed
fit switches between full and compact banks. Select `--branch-bank full`
or `--branch-bank compact` to fix the strategy. Compact search retains
paid rows, basis rows, nearby constraints and their dependencies. It can
keep every row on small inputs. Surviving assignments must satisfy the
omitted constraints too. Violations trigger a repair. A compact checkpoint
can remember the enlarged set of rows. On resume, `branch_recalled`
counts rows recovered in addition to the mandatory selection.
The verifier checks
the final proof in the ordinary certificate format. Inspect
`checkpoint_nodes`, `checkpoint_bytes`, `checkpoint_advanced`,
`checkpoint_saturated`, `branch_switched` and `branch_repairs` for progress.
The checkpoint counters describe the last writer. Check that
`checkpoint_current` is true before using them as the size of the
saved prefix. An interrupted attempt can keep an older prefix instead.
The compressed log can resume an older uncompressed log.

For integer search, `--basis-reuse measure` reports solves, pivots,
restarts, solves with a pivot, replayed nodes and prefix truncation
by depth in `discovery.depth_profile`. Depths are bin starts.
`--basis-reuse siblings` also caches parent bases for the second
child. `--basis-reuse both` selects compact search and also tries to
map the basis when the row bank grows. A failed numerical check
falls back to a fresh basis. The independent proof checks still
apply. The counters for saving and restoring bases are included
in the search work bill.

`--basis-reuse paired` solves eligible right children twice with one
common set of column representatives. The parent basis drives the
search. The preceding basis supplies an independently checked comparison.
Both solves count toward the work and pivot limits. Compare
`paired_parent_work` with `paired_previous_work` only over
`paired_equal`, where both bases installed and both converged to the
same checked objective. The `paired_exclusions` subset instead measures
the cost of two successful exclusion checks on the same box after
both bases installed. `closed_parent_work` and `closed_previous_work`
measure numerical fit work for that subset. Neither comparison gives
proof credit to the second solve.

`--prefix standard` keeps the usual 8 MiB search log. `--prefix large`
allows 32 MiB. `--prefix compact` shares repeated multiplier values
within an 8 MiB log. Each setting enables the depth profile. Saved
splits describe the remaining open boxes and every exclusion must
pass replay. All log formats share the 64 MiB checkpoint allowance
with other hints. Older readers may skip newer hints. Standalone
proofs require no checkpoint.

Add `--revalidate` for adaptive or compact branching to reuse leaf
payments across changes to the retained rows. The solver checks the
previous matrix against the new one and recomputes each mapped payment.
A payment that falls short reopens its box. The counts
`revalidated_leaves` and `discarded_leaves` can include visits to the
same box after successive repairs. The proof remains self-contained.

For long integer searches, `--branch-scale N` (1 to 64) multiplies the
ordinary node and pivot limits within the same overall budgets. Use
`--leaf-cache` to enable revalidation and cache checked payments during
compact repairs in a single process. This can cost more than it saves.
Compare `skipped_work` with `cached_work`. The latter includes storage
and validation. `duplicate_leaves` counts confirmed revisits during a
repair. `distinct_leaves` includes the initial prefix and fresh closures
of each search, so summing it across resumes can count the same box
more than once. No cache travels with a checkpoint or proof.

For an open solution, use the directory named by `lower_owner` under the
solution as the first certificate to continue. Supply the newest directory
to the next pass even when the lower bound is unchanged. The solver
retains the independently checked proof on ties. Search can still have
found useful new constraints.

Structural searches may save an optional `discovery.bin` alongside the
certificate. It stores active and dormant inequalities, restart data,
earlier price and assignment information, search positions and unfinished
integer branches. Resume reconstructs the bank against the verified inputs
and rechecks reused leaves. Reading and writing this file consumes the
search budget. Missing, damaged or incompatible history allows a restart
from the proof alone. Verification ignores this file. You may omit it when
distributing a proof. The `discovery` section in the producer's `RESULT.json`
reports restoration, new rows, branch reuse and any limits encountered.
Only a completely verified proof can change the reported global interval.
Probe history can add optional point and repair counters to a newer
checkpoint format. Older checkpoints remain readable. A missing
history starts these advisory counters at zero.

### Reprice a saved bank or combine two partitions

~~~sh
build/larch3 refit --resume proof --out fixed
build/larch3 verify --certificate fixed
build/larch3 refit --resume fixed --donor other --mode transfer --out merged
build/larch3 refit --resume fixed --donor other --mode joint --rounds 1 --out joint
build/larch3 verify --joint joint --verify-work 120000000000 --seconds 1200
~~~

Each input directory must contain a complete certificate with structural
and weighted premises, its source and any pinned witness. Use two ordinary
certificates from separate searches on identical named observations and
reference. Source trees may differ. All output directories must be new.

* With one input, `refit` rebuilds the entire `discovery.bin` bank, including
  dormant rows. Without a checkpoint it uses just the v5 or v6 proof recipes.
  Explicit `--bank FILE` or `--donor-bank FILE` replaces the corresponding
  checkpoint with a canonical BANK1 catalog. Every coefficient must match a
  fresh reconstruction. Inputs with invalid checkpoints fail. Use `--cold`
  to drop the initial basis and payment hints while keeping the rows.
* `--catalog` writes the final canonical matrix and recipes to `NEW/BANK1`.
  To test a batch against a frozen parent, pass its expanded catalog with
  `--append FILE`. Supply the entire BANK1 file. The old primitives and
  cuts must prefix their respective sections in original order. At least
  one additional row is required. The command reconstructs all rows,
  checks the complete encoding, moves old cut payments and saved basis
  keys past inserted primitives and checks the carried packing.
  `--append` excludes `--bank`. Both `--catalog` and `--append` require
  a single partition without rotation. Pair the catalog with the
  original `--resume` parent. Its projection ordinals refer to that
  parent's weight catalog, which can grow when a new proof is written.
  Use the new directory's checkpoint for subsequent continuations.
  Catalogs are optional search data.
* `transfer` is the default with a donor. It translates matching structural
  blocks by original sites and observed tip classes, checks weight and cut
  dependencies and rebuilds all usable inequalities on the first input.
  `shapes` restricts the additions to shape projections. Inspect the dropped
  counts in `RESULT.json`. A single-bank output retains the original proof
  if its lower bound is stronger. The bank is saved for continuation when
  it fits the 64 MiB checkpoint limit. Check `saved_state` before resuming.
* `joint` shares site capacity once and keeps the two sets of occurrence
  variables independent. It requires positive payments from both banks.
  The output contains two v5 receipts and a versioned `JOIN.txt`. Verify
  the directory as a whole. Separate ceilings or independently certified
  lower bounds cannot be added. The joint verifier checks every raw site
  debit, counts the fixed floor once and rounds the total once. It accepts
  two or more parts. The producer currently combines two at a time.
  Add `--allow-single` to retain an outcome when only one partition
  earns payment. In that case the result is an ordinary proof, with
  `sole_part` equal to 0 for the first input or 1 for the donor. Use
  `verify --certificate` for this output. A requested joint history
  still includes both partitions. Without this option, zero payment
  on either side stops the joint request.
* `--rounds N` requests up to N extra rounds of incidence and shape
  separation. Each local search receives the shared site prices and its
  own occurrence prices. Every round rebuilds the new rows and refits the
  full bank. Reported active, dormant, awakened and basis counts describe
  the first fit. `round_pivots` and `round_pricing_work` count further
  fits. `new_paid` counts directly paid new primitives on the final slate.

Defaults for `refit` are 240 billion work units, 120 billion verification
units, 4,096 MiB and 1,200 seconds. Override them with `--work`,
`--verify-work`, `--memory-mib` and `--seconds`. Exit 0 means the final
proof replayed. A failed operation exits 2 and leaves no new proof
directory. Numerical convergence is a diagnostic on this bank. Only
the checked rational packing or the retained proof determines the bound.

### Price histories, rotation and reuse

~~~sh
build/larch3 refit --resume proof --fast --history --out prices
build/larch3 refit --resume proof --fast --incremental --history --rounds 2 --out grown
build/larch3 refit --resume proof --fast --rounds 2 --projections --out trials
build/larch3 refit --resume proof --rounds 2 --projections --contacts --out contacts
build/larch3 refit --resume proof --rounds 1 --projections --mixed --complements --catalog --out mixed
build/larch3 refit --resume proof --append mixed/BANK1 --fast --history --out repriced
build/larch3 refit --resume proof --rotate 1 --selective --directional --fast --out screened
build/larch3 refit --resume proof --rotate 1 --selective --fast --history --out selected
build/larch3 refit --resume proof --rotate 2 --deduplicate --rounds 1 --out alternative
build/larch3 refit --resume proof --donor alternative --deduplicate --history --out shared
build/larch3 refit --resume proof --donor alternative --mode joint --history --out private
~~~

* `--fast` tries a numerical restart even when rounding the exact
  payments left a little slack on a formerly binding column. The solver
  checks the reconstructed basis and falls back on failure. Cached reduced
  costs screen decisions between exhaustive scans. A separate residual
  check tests all original inequalities. This can save substantial work
  on unchanged banks. With new rows it can also change the pivot path
  and increase work. Compare `pricing_work` and `round_pricing_work`
  separately.
* `--incremental` requires `--rounds N`. Only new rows need construction
  after each extension of a checked bank. Within this invocation it
  tries to reuse the numerical basis inverse after adding rows on one
  or both sides. It checks the translated basis and can fall back to
  the ordinary pricing path. Compare `reuse_attempts`, `reused`,
  `reuse_fallbacks` and `round_pricing_work`. Only the checked packing
  and independently verified proof can establish a lower bound. On a
  later invocation the restart still reconstructs the numerical basis.
* `--history` writes `HISTORY.tsv`, with original blocks and sites,
  primitive and cut dependencies, transfer mappings, full prices, exact
  capacity remainders and sparse payments for each completed fit.
  `RESULT.json` includes the frame count, work, bytes and SHA-256.
  Histories are for analysis only. Verification and continuation do not
  require them.
* `--projections` requires one bank and `--rounds N`. It gives inherited
  site hints a separate projection menu. The hints can propose rows.
  Add `--contacts` to reserve space for rare incident edges and test
  completions of promising pairs to triples under different contrasts.
  Alternatively use `--mixed` to keep the pair offers and fill available
  triple slots with contact completions. Add `--complements` to diversify
  the latter half of the shortlist over several feasible price vectors.
  Inspect `mixed_vectors`, `mixed_changed` and `hint_limited` to see how
  much work the extra search performed.
  Every inequality is independently rebuilt before pricing.
* `--rotate N` takes one bank, prices it and proposes up to N disjoint
  site exchanges on a shortlist of blocks. An optional positive
  `--seed S` varies the shortlist. A fresh certification checks the
  proposed partition, then compatible rows transfer from the original.
  This builds a donor and can return a weaker bound. Preserve the parent.
  Its score is `donor_prior`, and `prior` is the new opening. Acquisition,
  including the opening check, counts toward `work`. With `--history`,
  the initial parent fit goes into `PARENT.tsv`. The transferred bank
  starts a separate history with its own occurrence coordinates.
* `--rotate 1 --selective` compares a shortlist of exchanges to keeping
  the parent. It checks the affected block floors and charges the
  gross contribution of paid rows and dependent cuts lost in transfer.
  A rejected swap leaves `no_change` true. In that case the parent
  is the only partition, `HISTORY.tsv` covers its fits and any requested
  growth rounds continue there. With an accepted swap, `lost_rows` and
  `lost_cuts` are predictions for the selected alternative. The command
  checks the protected floors in the actual opening and reconciles the
  predictions with `unmapped_paid` and `unmapped_paid_cuts`. A mismatch
  stops the run before publication. With no change
  these loss estimates refer to the best rejected swap, if any.
* Add `--directional` to `--rotate 1 --selective` to test portable
  inequalities in the original partition before acquiring a donor.
  Limited probes check gains or paid substitutes. A candidate with
  excessive lost payment must also recover the original charge in
  a smaller solve on the proposed partition. Compare `return_work`,
  `rescue_work`, `return_hits`, `return_ties` and `no_change`. The
  reported probe charges are diagnostics. Only a verified certificate
  establishes the output bound.
* `--deduplicate` indexes transferred recipes after coordinate translation
  and remaps references to equivalent resident rows. It retains distinct
  aliases when an ingredient needs them. Use with transfer, shapes or
  rotation. The joint solver keeps separate occurrence coordinates.

### Optional automatic searches

~~~sh
build/larch3 certify --resume proof --out wide --portfolios --branch-percent 0 \
  --work 80000000000 --verify-work 120000000000 --memory-mib 4096 --seconds 1200
build/larch3 certify --resume proof --out edited --operands --early-challenger \
  --branch-bank compact --branch-percent 40 --work 48000000000 --seconds 1200
~~~

`--portfolios` explores overlapping incidence groups that earned payment
directly or through cuts. A second generator searches for projections
across distinct state contrasts. Both retain new rows across refits.
`discovery.portfolios` distinguishes offers, admissions and later payments.
The existing singular `--portfolio` runs a race between initial partitions.

`--operands` extends or edits projections used in paid combinations,
retains some nearly tight inequalities, and checks repairs around integer
assignments. `--strong` spends part of an enabled branching budget on
trial child solves. A trial can influence the split, but only checked
child proofs can close a branch. Inspect `discovery.operands` and
`discovery.strong` for work and outcomes.

To isolate the split policy on the same saved operand bank, run

~~~sh
build/larch3 certify --resume edited --fixed-bank --out ordinary
build/larch3 certify --resume edited --fixed-bank --strong --out trials-strong
build/larch3 certify --resume edited --compare-splits --split-work 4000000000 --out comparison
~~~

These runs require a valid checkpoint. Both ignore earlier split trees
for this comparison, recompute root advice and reserve the search for
branching. An output that carries the original checkpoint still has its
original split history for a later ordinary resume. The default
compact search may restore omitted rows of that same bank. Use
`--branch-bank full` to start with every row. Compare the full matrix
and starting subset hashes in `discovery.fixed_bank` along with the
checked exclusion counts. An excluded assignment alone cannot certify
an increase in the global lower bound.

`--compare-splits` validates the bank once and compares five policies
with independent search states and a shared initial root fit. They are
ordinary branching plus root-only and deeper trial solves, each with
and without reuse of successful child proofs. The optional
`--split-work N` limits each arm within its own share of the remaining
budget. See `discovery.comparison` for separate work, verification,
survivor and limit counters. A new bound requires a completed proof.
The output uses the least costly verified improvement, or retains the
input if none verifies. For an individual policy choose `--fixed-bank`
with `--root-trials` or `--strong`. Add `--resolve-children` to repeat
the selected child solves instead of reusing their trial closures.

`--compare-repairs` uses five independent compact searches to compare
ordinary branching against strong branching with a renewed or cumulative
trial budget, each with and without revalidating a saved prefix after
the working bank grows. Use `--split-work N` to cap each arm. For a
single compact policy use `--fixed-bank --strong` with
`--cumulative-trials`, `--revalidate` or both. The cumulative limit
holds all trial solves across repairs to one third of the original
branch work allowance. Revalidation checks the prefix against the
enlarged bank before any certified exclusion is retained.

Use these controls with one automatic search. They exclude explicit
plans, restart races, activation, scheduled probes and donors.
`--portfolios` also excludes `--operands`, targeted search and composition.
Existing policies are unchanged when these options are omitted.

## Workspace and input preparation

Import an UShER MAT with its reference in the REPL. Both files may be gzip
compressed.

~~~text
load_usher(founder, "tree.pb.gz", "reference.txt.gz");
save(founder, "founder.pb");
~~~

Select a minimum-scoring tree in an existing DAG with `chart_free`.

~~~text
load(source, "source.pb");
chart_free(founder, source);
save(founder, "founder.pb");
~~~

Run a file with `larch3 --script PATH`. Use `--script-mode submission`
to check the whole script before execution, and add `--check` to validate
without executing. Named submissions support `const` paths and checked
integer expressions. The workspace also provides the underlying `optimize`,
`topology_certify` and `topology_verify` commands. For example, save stdout
from the following submission as `proof.txt`.

~~~text
load(S, "source.pb");
topology_certify(S, 12000000000, 1073741824, 40000);
~~~

Check it in a new workspace with the original source name.

~~~text
load(S, "source.pb");
topology_verify(S, "proof.txt", 24000000000, 1073741824, 80000);
~~~

The positional limits are work, bytes and optional milliseconds. A literal
witness may follow `S` in both commands. REPL results distinguish verified,
unresolved and invalid evidence.

## License notices

See [LICENSE](LICENSE) and [LICENSE.research](LICENSE.research).
