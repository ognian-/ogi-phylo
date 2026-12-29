# Larch3

Larch3 optimizes phylogenetic trees with drift-enabled subtree pruning and
regrafting, a shared history DAG, and exact chart and grammar enrichment.
The command line and REPL use the same native optimizer.

## Build

The initial build profile targets Linux on x86-64. Use CMake 3.31 or newer
and a GCC toolchain with the C++26 reflection support required by libogi.
Install libogi with `OGI_BUILD_MEMORY=ON` and `OGI_BUILD_IO=ON`, then build
and install ckit against that libogi installation. Set `CMAKE_PREFIX_PATH`
to both installation prefixes when configuring Larch3.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER=/path/to/g++ \
  -DCMAKE_PREFIX_PATH='/path/to/libogi;/path/to/ckit'
cmake --build build
```

Use `LARCH3_LIBOGI_SOURCE` and `LARCH3_CKIT_SOURCE` to select source checkouts
when building the dependencies alongside Larch3. Use `LARCH3_SANITIZER` when
building with matching instrumented dependencies.

The source build uses libogi and ckit with the Linux C/POSIX runtime and
compiler support libraries. Gzip decoding is provided by libogi. Python is
optional. It runs the independent joint replay script and the tests enabled
by `LARCH3_PUBLIC_PYTHON_TESTS=ON`.

## Optimize

Start with a native Larch3 protobuf tree. Give each run a new output directory
with a valid UTF-8 path so the reported artifact paths can be read from JSON.

```sh
build/larch3 optimize --source founder.pb --out new-run
```

By default, the OS schedules the optimizer across the CPUs available to the
process. SPR uses this CPU count as its worker budget. Memory limits and the
64-worker limit of an individual SPR search can reduce the active width. Shared
SPR assigns workers to concurrent searches and reserves a CPU for the DAG owner
when possible. Chart repair and publication have serial work.

Use `--threads N` to cap SPR parallelism, or `--cpus A,B,C,D` to pin the
historical four-CPU configuration to distinct physical cores. The REPL accepts
the thread cap as the final argument. The `--no-affinity` flag and REPL keyword
`unpinned` also select the default placement.

```text
optimize("founder.pb", "new-run", 4);
```

Set `--plateau-spr-seconds`, `--seconds`, and `--memory-mib` to select the
drift search window, total wall-clock budget, and tracked memory allowance.
Run `build/larch3 optimize --help` for the defaults. Exit code 0 denotes a
qualified plateau in the declared finite enrichment menu. Code 3 reports a
checked bounded result, and code 2 reports failure. `RESULT.json` records
the CPU budget, affinity mode, stop reason, and paths to the checked artifacts.
`LEDGER.jsonl` records the worker widths, source admissions, and search stages.

### Experimental optimization options

The command line exposes separate controls for proposing repairs, widening
the search, scheduling jobs and storing the exact chart. For example, run

```sh
build/larch3 optimize --source founder.pb --out trial \
  --repair --repair-portfolio --sparse-chart --paired-seeds
```

* `--repair` adds a separately metered replacement job after each paid job.
  It tries to realize a single original column with one change and repair
  other columns disrupted by that choice. `--repair-loss-rows N` tries one
  to three displaced demands independently, starting with the largest
  weighted loss. The default is one.
* `--repair-portfolio` combines at most eight disjoint strict repairs and
  checks their joint price before publication. It requires `--repair`.
* `--wide-releases` adds a two-edge pass with flattening cost increases
  of 9 through 20. Use `--chain-releases` for the subset of nested releases
  with at most four potential pair rows. Choose one of these flags.
* `--path-releases` adds an indexed search for three to six edges on a
  path between changes at the same original site. It requires `--repair`.
  `--path-work N` controls the path pass (default 500,000,000 work units).
  Its repair subtask can use up to four fifths of this allowance.
* `--clade-exchange` keeps a bounded set of checked candidates, including
  ties. It tries combining choices at equal named clades. Only a whole
  tree with independently checked assignments can enter the live owner.
  Supply up to six additional trees or DAGs with repeated `--donor PATH`
  and optionally include the current DAG with `--exchange-source`.
  These inputs must agree on named observations and reference.
  `--plateau-spr-seconds 0` skips the initial SPR phase in this mode.
* `--paid-first` runs paid depths zero and one and the optional indexed
  path pass before the regional job.
  For a matched comparison, pass `--paired-seeds` to **both** policies.
  This ties regional seeds to the regional attempt count.
* `--sparse-chart` stores differences from reference masks in the owner
  and regional charts. It can reduce memory and work on sparse inputs. Dense and
  small inputs can pay extra indexing costs.
* `--adaptive-chart` selects dense or sparse storage from the observed
  terminal occupancy and estimated memory costs. Use either this option
  or `--sparse-chart`. Dense storage remains the default.

To try donor exchange immediately with a saved founder and two donors, run

```sh
build/larch3 optimize --source founder.pb --out exchange-run \
  --clade-exchange --donor second.pb --donor third.pb \
  --plateau-spr-seconds 0 --adaptive-chart \
  --repair --repair-portfolio --path-releases
```

These options are off by default. A qualified plateau covers the selected
finite menu. Check the job receipts for skipped, incomplete and capped work.

## Joint optimization and global certification

Use `joint` to alternate native tree search and proof generation on one
fixed set of named observations. Start from a TREE and give the run a new
directory. Each donor can be a TREE or a DAG on the same reference and
observations. The experimental controller uses one search worker.

```sh
build/larch3 joint --source founder.pb --donor second.pb --out trial \
  --seconds 300 --rounds 2 --search-seconds 90 --memory-mib 4096
```

The controller checks each new best tree and uses its per-site changes to
guide proof discovery. After independent verification, the proof can
reorder path repairs and regional search. Use `--unguided` for the
score-ordered control. The default skips initial SPR. See
`build/larch3 joint --help` for the available budgets and search options.

* `--rounds 0` skips search slices. The default is two rounds, with a
  maximum of 16 for shared grammar runs and eight for ordinary runs.
  `--proof-candidates N` permits up
  to N extra attempts on trees with different per-site costs, including
  ties. The default is one. Set it to zero to certify only incumbents.
  Among eligible trees the controller prefers lower TOTAL, breaking ties
  by distance from already priced profiles. Use `--diverse-proofs` to
  try distance first even when a tree costs more.
* Repeat `--prior trial/proof-000000` to import earlier evidence. Each
  folder must contain `source.pb`, `proof.txt` for S and, when needed,
  `witness.pb` for W. The originals are copied and replayed. A verified
  source or witness can also supply search material.
* `--seconds` covers the whole run, including native replay. Proof work,
  verification work and search time have separate per-attempt caps.
  Search may stop early to leave time for proof replay and publication.
  The memory allowance applies per worker phase. Up to 128 MiB of
  controller state can remain live during search.

`RESULT.json` reports the maximum verified global lower bound, minimum
verified upper bound, gap and contributing proof folders. Exit 0 means the
verified bounds meet. Exit 3 means bounded or unresolved. Exit 2 reports
an error. A local plateau alone cannot close a global gap.
`best_checked` describes the exported `witness.pb`. Its score can differ
from the verified upper bound when a proof used another attainment or
the final tree ran out of verification time.

The controller verifies receipts in fresh native workspaces. To check the
reported interval again in separate processes, use the Python helper from
the source tree or the installed `share/larch3` directory.

```sh
python3 tools/larch3_joint_replay.py trial --larch3 build/larch3
```

This checks the proof evidence and its agreement with the ledger and
summary. For an individual ordinary receipt, run its saved `verify.l3` from
its own proof directory with a trusted Larch3 executable. G4 receipts use
the native verifier described below.

### Keep a shared grammar

The experimental `--shared-grammar` mode accepts a native TREE or DAG as
the source and needs at least 2048 MiB. It holds a single search owner
across slices. Each fresh proof receives the last settled Source and an
independently scored witness. Only replayed all-topology certificates
change the global interval.

```sh
build/larch3 joint --shared-grammar --source founder.pb --donor second.pb \
  --out shared --memory-mib 4096 --seconds 300 --rounds 2 --search-seconds 90
python3 tools/larch3_joint_replay.py shared --larch3 build/larch3
```

Look up `grammar.snapshot` in `shared/RESULT.json`. To start another run
from that directory, pass `--grammar-snapshot shared/grammar-000001` with
the actual directory name, `--shared-grammar`, the original `--source`
and a new `--out`. Keep the old directory unchanged. A valid commit
contains `COMMIT.txt`, `source.pb`, `witness.pb` and `trace.jsonl`. A cold
start verifies the files, observation basis, witness membership and chart
score. It starts a new epoch with the specified budgets. It does not
resume the previous menu cursor or infer donor history from a merged DAG.
Use `--prior` or `--prior-g4` separately to bring forward proof evidence.

To coordinate the physical labels of two donor trees, use a fresh output
directory and one of these experimental modes.

```sh
build/larch3 joint --shared-grammar --source founder.pb --out paired \
  --coordinate-donors shared --donor first.pb --donor second.pb
build/larch3 joint --shared-grammar --source founder.pb --out generated \
  --coordinate-donors complement --donor first.pb --coordinate-work 500000000
build/larch3 joint --shared-grammar --source founder.pb --out priced \
  --coordinate-donors priced --donor first.pb
```

`shared` requires exactly two TREE donors with the same observations.
`complement` takes one TREE, or uses the source when it is a TREE and
there is no donor. It generates a companion by exchanging the outer leaf
of each disjoint rooted triplet with the second leaf of its cherry.
The general source can be a DAG when the donor trees are explicit.

`priced` uses the same inputs as `complement` and prices both possible
exchanges per rooted triplet. A pass from the leaves to the root and
back computes the whole-tree score with just that triplet changed,
allowing the ancestral states to adjust. Prefer the larger saving. On
a tie, prefer more potential savings over the four possible parent
states at each site, then the original second-leaf exchange. The ledger
counts exchanges of the first leaf in `reversed` and strictly profitable
single changes in `improving`. The sum of those positive improvements
in `singleton_gain` is diagnostic. Joint savings require chart scoring.

All three modes minimize the two literal scores together subject to equal
states along the common prefix of identical child partitions. Child
order is immaterial to matching. Below a disagreement, the subtrees are
priced independently. At each site the calculation visits paths from
nonreference tips and accounts for uniform reference subtrees in bulk.
The stored labels affect which productions can
combine. Subsequent chart scoring can reassign all internal states.
The run keeps the supplied trees as `unpaired-*.pb` and reads the new
`donor-*.pb` files through ordinary admission. Inspect the `coordinate`
ledger entry for independent and paired scores, shared vertices, exchanges,
work and peak scratch bytes. Add the summary's `coordinate_work` to other
work charges. Its separate positive finite limit defaults to 500 million.
Exhaustion stops admission. Portfolio and online work modes exclude this option.

* The resident chart keeps cumulative work and combination counts.
  `--grammar-combinations N` lowers its one-million combination limit.
  `--slice-jobs N` yields after N producer jobs in a slice. Deep searches
  first use additional inputs for clade exchange to avoid an expensive
  up-front union.
* `--paths-after N` puts indexed path search after N other jobs on each
  fresh producer menu. Specify 0 through 13, with larger positions clipped
  at the end of the menu. The usual shared menu without external donors
  runs five other jobs first. An improved grammar can restart the menu
  before a delayed job runs. `--paths-after off` omits this producer and
  disables a complete plateau claim. Use positive shared search rounds.
  `--path-work` bounds one path job. An early path can run repeatedly.
  For a bounded experiment on a fresh output directory, try

  ```sh
  build/larch3 joint --source tree.pb --out early --shared-grammar \
    --unguided --rounds 4 --slice-jobs 2 --paths-after 0 --path-work 1000000
  ```
* `--paths-after adaptive` starts with a full path visit. On each new
  producer menu a path gain of at least two allows one consecutive
  follow-up at the front. After two path visits in a row, or immediately
  after a weaker path result, one ordinary job gets priority. The most
  recent settled path gain of at least two shortens the next path grant
  to one fifth of `--path-work`, rounded down with a minimum of one unit
  beyond the optional `--path-step`. A smaller gain restores the full
  ceiling. Online work limits can reduce either grant. Read `path_position`,
  `previous_path_gain` and `path_ceiling` on each job, and `allowance` on
  paths. Slicing preserves the current order. Restoring a snapshot starts
  with a fresh controller. For example, try `--paths-after adaptive
  --path-work 5000000` on a shared grammar with positive rounds.
* `--path-step N` checks the best strict single repair just before the
  first charge that would cross N units. Use a positive N below
  `--path-work`. A successful check writes `prefix-000001.pb` for job 1
  in its search directory. The job number increases across slices.
  A gain of at least two ends the job early. A smaller gain or no offer
  resumes the same in-memory traversal, keeping the index, profiles,
  repair allowance and cursor. An unchanged winner reuses the saved tree.
  This suspension lasts within a call. Restoring a grammar starts a new
  search. A step within a 5M job shares the 5M repair allowance, so a
  separate 1M run can visit different openings.
* `--online-work B` reserves a single budget for an unguided shared epoch.
  Use positive rounds and a budget between 96 and 120,000,000,000 units, with enough
  work to bootstrap and check the initial snapshot. A typical run is

  ```sh
  build/larch3 joint --source tree.pb --out stepped --shared-grammar \
    --unguided --rounds 8 --slice-jobs 1 --online-work 64000000 \
    --paths-after 0 --path-step 1000000 --path-work 5000000 \
    --proof-total-work 3000000 --verify-total-work 7000000 --proof-preflight
  ```

  Each lifetime pool is enforced before consuming the corresponding
  metered work. Integer division reserves B/6 for intake and snapshot
  hashes, B/12 for chart work, B/24 for membership, B/48 for checked
  producer publication and B/96 for trace work. The default total proof
  and verification allowances are B/16 and B/8. Explicit totals may sum
  to at most half of B. Producers receive the remainder. By default
  unused balances stay reserved. The run can end early if less than twice the last
  snapshot intake charge remains in that pool. A limit before a usable
  snapshot can fail the call. Check the last durable commit.

  By default the online menu stops before regional or exchange work.
  Two optional switches require `--online-work`.

  * `--online-regions` enables metered regional search and exchanges.
    Regional jobs receive up to half the remaining producer balance.
    Exchange jobs can draw up to 60 billion remaining units. A partial
    sequence can retain checked offers. A budget stop leaves the
    plateau unresolved.
  * `--online-release` includes those jobs and can transfer unused work
    between intake and producers at slice boundaries. It budgets for
    the remaining slices plus one snapshot at the last measured price.
    Intake can borrow at most half of the unspent producer balance at
    each transfer. Paid work and both proof reserves stay fixed.
    The replay helper checks each `online-transfer` and job allowance.

    This mode also accepts `--rounds 0` for initialization or a final
    proof, and allows explicit or coordinated donors. Coordination draws
    from the remaining intake reserve. Its `coordinate_work` appears
    separately from `profile_work` and counts once toward `online_used`.

  To defer proof attempts until the best checked tree is available, set
  `--final-proofs` to a comma-separated list of up to eight production
  and verification work limits. For example, to try three budgets on a
  saved winner using one grammar, run

  ```sh
  build/larch3 joint --source winner.pb --out final --shared-grammar \
    --unguided --rounds 0 --online-work 64000000 --online-release \
    --final-proofs 128000/1000000,256000/2000000,384000/4000000
  ```

  With positive rounds, search precedes the attempts. Each limit has
  one to twelve decimal digits and starts with a nonzero digit. The list
  sets both proof reserves. Its combined cost may consume at most half
  the online budget. Omit separate per-attempt and total proof and
  verification limits, `--proof-preflight`, `--proof-reserve` and
  `--proof-refresh`. Each attempt has its own ledger entry. A failed
  attempt consumes work and preserves previously verified bounds.

  Use a single founder or restored grammar. Extra donors require
  `--online-release`. The online constructor is `--construct tbr`.
  Omit prior imports, other constructors, root actions, extra proof
  candidates, SPR, G4 or detached repairs. Keep older certified receipts
  separately. `online_used` includes the shared bootstrap, completed
  and failed metered attempts and internal verification. Inputs acquired
  before the call, external replay and wall time are separate. The replay
  helper checks work arithmetic against the ledger and snapshot sizes.
* `--request-work N` bounds a named construction and, separately, its
  conditional site query. Both are advisory. `--unguided` disables the
  named producer, grammar cut nominations and site ordering.
* Even with `--rounds 0` or `--unguided`, a verified score better than
  the available tree can trigger reconstruction. `--recovery-work N`
  limits each reconstruction method. A positive `witness_gap` means the
  exported tree still costs more than the verified upper bound.
* A pending chart has no commit. Its checked tree can still be priced
  against the last committed Source. One remaining search slice can try
  indexed repair on a strict improvement if chart work is exhausted.
  `grammar.total` is the minimum over the committed DAG. It can exceed
  the exported tree's TOTAL and the verified upper bound.

For shared runs the replay helper additionally checks commit hashes,
source bindings and the exported tree's score and actual UA. These
checks do not reconstruct the optimizer's history or prove that one
grammar contains another.

### Forecast ordered tree responses

The native temporal forecaster evaluates ordered binary trees after pure
refinement. It reports the starting score, two predicted continuation
scores and the range of terminal prices over tied first moves. It caches
ordered subtree messages and completed quotes for one alignment per call.

```sh
cat >trees.txt <<'END'
forecast1 3 3 2
AAA
CCC
CAA
ACC
0 1 3 2
0 1 3 2
END
build/larch3 joint --forecast trees.txt --deeper --work 500000000 --bytes 536870912
```

A `forecast1 TIPS SITES TREES` file begins with the reference and TIPS
sequences of SITES uppercase IUPAC DNA letters each. Tip IDs start at
zero. Each tree contains TIPS−1 child pairs. The pair at zero-based
position i creates internal node TIPS+i from two earlier IDs. Use each
node except the root exactly once as a child. Site and child order matter
for tie resolution. The second tree in the example repeats the first to
demonstrate reuse.

The optional limits in the example are the defaults. The input mapping
has a separate 512 MiB limit. `--deeper` widens the second search when
the first paid move stalls. `low` and `high` report the best and worst
terminal scores among the tied first moves. The default `terminal`
follows the first one. Consume the output only for status 0 with
`forecast_stop`. All quotes are advisory. A forecast alone grants
neither grammar membership nor a proof.

### Construct a tree from a forecast

To try a physical rearrangement before the usual search, run

```sh
build/larch3 joint --source tree.pb --out trial --shared-grammar \
  --construct wide --construct-passes 2 --construct-work 500000000 \
  --construct-retain --rounds 0
```

Construction starts from the committed witness. Each pass proposes one
tree. Larch3 assigns internal states on the original columns, writes a
literal TREE, checks the price on readback and offers it to the shared
chart. Further passes require a strict committed improvement. The default
is one pass, the maximum is 16. The proposal work limit covers all passes.
Chart repair, profiling, proof and verification have their own limits.
`--construct-retain` requests a proof on the earlier owner before
admission and can spend additional proof work. Keep both receipts if
the earlier owner supplies a stronger lower bound.

| Policy | First tree and continuation |
|---|---|
| `ordered` | On a binary tree take the earliest best eligible interchange and its best eligible reply. |
| `lookahead` | Compare replies across all ties for the first eligible move. |
| `wide` | Search all paths of up to two strictly improving nearest-neighbor interchanges on a binary tree. |
| `band` | Keep strict first moves within three points of the largest gain. Reserve two further reply scans by pricing newly adjacent interchanges. |
| `propagate` | Extend the adjacent reply test by one edge where the conditional Fitch profile changes. |
| `band-only`, `band-direct`, `band-uniform` | Use the same binary band with no reserve, the largest remaining first gains, or a deterministic uniform sample. |
| `ordinary` | Resolve a single ternary in stored order, then take up to one ordered interchange. |
| `resolve` | Try all three resolutions with that same continuation. |
| `direct` | With a single ternary, compare all binary completions that remove at most one existing clade, including five-arm exchanges. |
| `refine` | Use wide on binary input. On fans try eight deterministic binary layouts, including comb and balanced reductions in stored and shuffled orders. |
| `cross` | On each layout used by refine, also exchange the outer pairs of arms across every adjacent pair of internal edges. Keep the cheaper result, favoring wide within a layout on ties. |
| `window`, `larger` | Reconnect every five-arm or six-arm local window by exact subset search. Resolve fans once in stored comb order. |
| `shift` | In addition to single five-arm changes, carry up to two different equal-score profiles along each directed edge and price a second disjoint five-arm window. |
| `neutral` | Explore an equal-price five-arm donor that changes a conditional state profile. |
| `alternatives` | Price interchanges on the current witness and transfer a selection to other derivations of the shared grammar. See below for the limits and fan options. |
| `tbr` | Cut an edge and search for new attachment points on both components of the current witness. |
| `active`, `active-band`, `active-wide` | Offer a neutral tree and run propagate, band or wide on that exact tree even when the incumbent still attains the chart minimum. |
| `auto` | Choose wide on binary input, direct for a single ternary and refine for larger or multiple fans. |

To generate a donor separately, run

```sh
build/larch3 joint --construct-donor tree.pb cross proposal.pb 500000000 536870912 120000
```

The last three limits are work, bytes and milliseconds. Use a fresh
output path. Status 0 with `status=offered` publishes a strict proposal
or an explicitly requested equal-price donor with `reason=neutral`.
For active policies a shared pass can emit two files, one per stage.
Both stages draw from the same construction balance. A limit during the
second preserves the first admission. A new pass requires a strict chart
improvement. Standalone active proposals combine the stages in memory
and export one tree, possibly the unchanged neutral choice.
A shape mismatch or no gain gives `status=skip` and no file. Invalid
input or an exhausted limit returns 2. A proposal alone carries no
grammar or certificate rights.

### Move both ends of a connection

Use tree bisection and reconnection (TBR) on the shared chart witness.
To allow three successive offers with a cumulative work allowance, run

```sh
build/larch3 joint --source tree.pb --out trial --shared-grammar \
  --construct tbr --tbr-positions 32 --construct-passes 3 \
  --construct-work 500000000 --unguided --rounds 0
```

The scan resolves fans by pairing neighboring children in stored order,
carrying an odd last child to the next level. Unary branches are ineligible.
The fixed reference becomes a leaf for the duration of the search. Each cut
can move either attachment, or both. Conditional Fitch masks are cached in
both directions on every edge. A forced mismatch count can exclude a whole
subtree of attachments. A selected tree is reassigned on the original sites
and checked before publication. Shared runs offer only strict improvements
over the literal, including any gain from resolving fans. A new scan follows
a strict chart improvement.

`--tbr-positions K` keeps up to K alternative positions per side, in addition
to the original position when still useful. The default is 32. Rank by
forced mismatches against the opposite component's observed states, then
by cost against its old attachment and finally by directed edge order.
Set K to zero to search for the best strict improvement without truncation.
This covers one TBR neighborhood on the selected resolution of the witness.
It supplies no global lower bound.

`--tbr-smaller` applies K only on the side with fewer attachment positions.
Ties cap the child side. The other side keeps all positions that pass the
safe screen. At K=0 both sides remain exhaustive.

`--tbr-reuse` reserves 64 MiB from the memory budget for directed Fitch
messages shared across passes of a single call. Reuse requires the exact
same reference and deviation masks in leaf-rank order on the variable
columns. Internal rows match by both child identities in either order.
The bank reclaims obsolete rows when necessary. Large domains fall back
to a fresh scan. The ledger reports `reused` including terminals,
`bank_hits` for internal rows, lookup probes and allocated bank bytes.
The extra indexing work can exceed the saving on small inputs.

To share a hard work allowance between construction, continuation and
verification, run for example

```sh
build/larch3 joint --source tree.pb --out trial --shared-grammar \
  --unguided --rounds 4 --slice-jobs 2 --paths-after 0 --path-work 5000000 \
  --construct tbr --tbr-positions 32 --construct-passes 3 --tbr-reuse \
  --construct-work 80000000 --online-work 256000000 --online-release \
  --final-proofs 3000000/12000000
```

Each `tbr-reserve` requests room for a donor and two readbacks at the
last measured intake cost. With release enabled, intake can draw at most
half the unused producer balance. A zero grant ends construction. A scan
draws from the remaining construction allowance and unspent producer work,
leaving at least one producer unit. The controller charges actual use,
including partial scans, once as `construction_paid` inside `online_used`.
At the first search transfer it budgets for at least three intakes, subject
to the transfer limit. Both proof allowances stay reserved. Omit
`--construct-retain` with `--final-proofs`. If chart repair remains pending,
distinguish the checked literal from the most recent committed grammar.

To reprice a tree separately, supply a fresh output path, K, work, bytes
and milliseconds in order.

```sh
build/larch3 joint --tbr-donor tree.pb proposal.pb 0 500000000 536870912 120000
```

Exit 0 with `status=complete` writes the best tree including a tie. A resource
limit returns 2 with `status=limit` and publishes no tree. On a completed
scan, `pairs` counts attachment combinations including repeated topologies.
`pruned` counts exclusions by safe bounds, `skipped` counts combinations
lost to the shortlist and `evaluated` counts comparisons attempted. The
three counts sum to `pairs`. Cut and attachment ordinals refer to edges
after resolution, with added edges numbered after the original ones.
The maximum unsigned 64-bit value means no change.

### Search from other grammar derivations

To try the two best witness positions on nearby source trees, run

```sh
build/larch3 joint --source tree.pb --out trial --shared-grammar \
  --donor other.pb --construct alternatives --nni-mode ranked \
  --nni-positions 2 --nni-slack 2 --nni-sources 128 --rounds 0
```

The constructor prices every nearest-neighbor interchange (NNI) on the
witness. In `ranked` mode it takes the cheapest K positions, breaking
ties by traversal order, and tries those positions on each eligible
source. Positions use preorder in stored child order with two choices
per internal edge. `aligned` visits the smaller child first, breaking
ties by minimum leaf name. `random` selects K positions using `--seed`,
`all` prices every position and `incumbent` uses only the witness.

The default is `ranked` with K = 4 and slack 2. Slack limits the excess
of each repriced source over the repriced witness. The source cap
(default 4096) counts physical derivations in stored order before
deduplication and filtering. Look for `truncated=true` in the
construction event when further derivations remain. The witness is
priced separately and counts toward `unique` and `eligible`.
`novel` counts distinct improving NNI trees absent from the witness
scan. A shared pass offers only a strict improvement, subject to the
usual admission checks and cumulative `--construct-work` limit.

These modes require binary trees. To include fans, use `refine`
(aligned), `refine-incumbent` or `refine-all`. Each resolution pairs
adjacent children in stored order, carrying an odd last child to the
next level. This preserves existing clades and may itself improve the
literal witness. Slack uses the resolved price. Unary branches remain
ineligible. A shared pass skips an unsupported witness.

To export the selected tree separately, use a fresh output path

```sh
build/larch3 joint --alternative-nni grammar.pb witness.pb proposal.pb \
  aligned 2 4 4096 788039 500000000 536870912 120000
```

After the mode, supply slack, K, source cap, seed, work, bytes and
milliseconds. The grammar and witness must agree on reference and named
leaf observations. This command does not check witness membership.
Exit 0 with `status=complete` writes the repriced winner even on a tie.
`truncated=1` means the source cap limited the search. A resource limit
returns 2 with `status=limit` and publishes no tree. A completed search
provides no global lower bound.

### Keep two search positions in one grammar

Pass `--cursor TREE` once or twice to start from specific physical trees
on the shared grammar. For example, to admit a second tree first, then
alternate the two positions for four slices of up to two jobs each, run

```sh
build/larch3 joint --source first.pb --donor second.pb --shared-grammar \
  --cursor first.pb --cursor second.pb --out paired --unguided \
  --rounds 4 --slice-jobs 2 --paths-after 0 --path-work 5000000
```

Each input must be a complete named derivation with the same observations
and reference. Larch3 copies and prices it and checks membership in the
opened grammar. Use `--donor` to admit a missing tree before pinning it.
Internal states can be reassigned. Cursors require positive rounds and
zero SPR seconds. Producer jobs on these trees run without a witness guide.

Each cursor keeps its own menu and moves to a strictly cheaper local tree
when the shared chart has settled an accepted or already represented
offer. An improvement can be useful on one cursor even if the global
incumbent stays cheaper. Both positions contribute to one chart and one
proof history. Exhausting a cursor menu gives no plateau certificate.
Inspect `cursor-init` in the main ledger and `cursor` in the search
ledgers for literal paths and scores. On a new process, pass the desired
trees again after restoring the grammar. Menu offsets are local to a run.

The default `--cursor-policy alternate` takes turns in input order.
With two positions, `--cursor-policy race` and `--cursor-policy gain`
each try position 0 then position 1. For subsequent slices, `race`
chooses the cheaper local tree. The `gain` policy subtracts each
position's last local reduction from its current price, floors that
prediction at zero and chooses the lower prediction. Both break ties
in favor of position 0. For a fixed schedule, replace the policy with
`--cursor-plan 0100`, using one digit per round. Replay checks these
choices and each slice's `cursor_before`, `cursor_after` and `cursor_gain`.

To decide once after observing both positions, use `--cursor-model TOKEN`
with two cursors, `--slice-jobs 2` and at least three rounds. Omit
`--cursor-policy` and `--cursor-plan`. The first two slices run in input
order. The controller gives every remaining slice to the position with
the better predicted terminal outcome. Both positions contribute to
one grammar throughout.

The token starts with `v1,`, followed by an intercept and eleven signed
integer coefficients separated by commas. Absolute values are limited
to one billion. Use a common positive scale. Each feature subtracts
position 1's measurement from position 0's, then clips the difference
to ±1,000,000. The first feature is the local tree price after the probe.
For each of the following five measurements, use job one then job two
within that position's probe.

1. Local tree price reduction
2. Strictly improving quotes (`repair_strict`)
3. `repair_open`
4. `repair_quotes`
5. `debit`

Jobs without a measurement contribute zero for that field. A positive
linear prediction selects position 1. A negative prediction selects
position 0. A zero prediction or incomplete probe selects the cheaper
current local tree, favoring 0 on ties. For example,
`--cursor-model v1,0,1,0,0,0,0,0,0,0,0,0,0` commits to the cheaper
position after the probes. The replay helper reconstructs both probes
from their job ledgers and checks the decision, absolute `cursor_margin`
and `cursor_negative` sign. The forecast has no authority over tree
verification or proof acceptance.

Add `--cursor-review N` to reconsider the decision every N slices after
the initial two probes. This requires a cursor model and
`1 ≤ N < rounds - 2`. For example, with eight rounds and
`--cursor-review 3`, the first choice controls rounds 3–5. Before
round 6 the controller compares the most recent two-job slice at each
position, then assigns rounds 6–8. The displaced position keeps its
last paid measurements. A partial slice triggers the same cheaper-price
fallback at review. Search records include `cursor_reassessed` so replay
can verify the timing separately from the forecast.

#### Estimate remaining gains and stop early

Use `--cursor-horizon TOKEN` with two cursors, `--slice-jobs 2` and
3–16 rounds. Choose only one of `--cursor-horizon`, `--cursor-model`,
`--cursor-policy` and `--cursor-plan`. After the first two slices, the
controller estimates how much each position can improve the latest
committed grammar score over the remaining jobs. The higher expected gain
wins. Ties favor the cheaper local tree and then position 0. Use
`--cursor-review N` to repeat the decision on the schedule above.

An optional `--cursor-stop N` ends cursor search when **both** expected
gains are at most N millionths of a parsimony point. N is an integer from
0 through 10¹⁸. Omitting the flag disables voluntary stopping. A missing
commit or an incomplete two-job slice at either position forces a local
price race and disables stopping for that decision. Early stopping leaves
the winner and configured final proof attempts in place. It makes no
claim about optimality or exhaustion of the search space.

For example, with a fitted token stored in `model.txt`, run

```sh
build/larch3 joint --source first.pb --donor second.pb --shared-grammar \
  --cursor first.pb --cursor second.pb --out horizon --unguided \
  --rounds 8 --slice-jobs 2 --cursor-horizon "$(cat model.txt)" \
  --cursor-review 3 --cursor-stop 1000000
```

The token starts with `v1,` followed by 216 comma-separated signed
decimal integers, each with absolute value at most one billion. Its
maximum length is 2,594 bytes. Supply four groups in the order 2, 4, 6
and 12 remaining jobs. Each group contains 27 probability weights then
27 conditional gain weights. Larch3 uses the largest group horizon at
most twice the remaining rounds. For the example above the first
decision uses 12 jobs and the second uses 6. Work and time limits
can shorten the actual run.

Each group scores both positions using the following ordered features.
Clip each feature to ±1,000,000 after computing differences.

1. A constant 1 and the position index (0 or 1).
2. Latest committed TOTAL, then each local score minus that TOTAL, own
   position first.
3. Ages of the two positions, own first, in complete slices since each
   last ran. After the opening probes the ages of positions 0 and 1 are
   1 and 0.
4. The most recent slice at this position, followed by the other
   position's most recent slice. For each slice give all five fields of
   job one, then all five of job two. In order these are local reduction,
   `repair_strict`, `repair_open`, `repair_quotes` and `debit`.
   An absent field contributes zero.

Clamp the probability dot product to [0, 1,000,000] and the conditional
gain dot product to at least zero. Multiply, divide by 1,000,000 and
round down. The main ledger records both products as `return0` and
`return1` in each `cursor-decision`, alongside their inputs and the
decision to continue or stop. The replay helper reconstructs the
predictions from the paid slices and prior commit. Inspect
`cursor_stopped` and `cursor_decisions` in `RESULT.json` even if a
subsequent proof closes the gap.

### Choose a portfolio of grammar branches

Use a supplied forecast to decide which branches to run and when to
stop. Each purchase gets its own joint search, output directory and
proof ledger. For example, with four two-job slices, use five score
positions per trajectory.

```sh
build/larch3 joint --portfolio model.txt new.pb 2 --bellman --insurance \
  --shared-grammar --source founder.pb --donor prefix.pb --out trials \
  --rounds 4 --slice-jobs 2 --unguided
build/larch3 joint --portfolio-replay model.txt feedback.txt 2 --bellman --insurance
build/larch3 joint --slot-signal founder.pb prefix.pb offer.pb new.pb
```

The first command buys up to two branches. Each starts from the same
source, common donors, that action's extra files in order and the arrival
`new.pb`. The usual six-donor limit includes the arrival. Larch3
freezes the common literals on the first purchase. Search and proof
limits apply per branch. The output directory must be new. Look for
`action-N/RESULT.json` and replay that directory with the usual helper.
The portfolio reports a winning branch by checked total. It never merges
proof endpoints across branches. Exit 0 means the policy completed,
including when every branch remains unresolved. Exit 2 means failure.

Use whitespace-separated fields and unsigned decimal integers. Both
files are limited to 4 MiB each. The model contains the following records
in order.

* `portfolio1 ACTIONS DONORS STAGES MATCH` declares 1–64 actions,
  1–64 hypothetical donor scenarios, 1–9 stages and 1–STAGES initial
  score positions to match. A scenario describes a possible arrival
  across **all** actions. Live use requires STAGES equal to one plus
  the number of rounds.
* Give one positive weight per scenario. The sum must fit in 64 bits.
* For each action give `COST INSURANCE_RANK COUNT [FILE ...]`. Cost
  is positive. Rank one has first priority and zero opts out. COUNT
  is 0–8 in the format. Zero adds no extra files. Use paths without
  whitespace relative to the working directory or absolute paths.
* For each scenario, then each action, give `SLOT SCORE_0 ... SCORE_LAST`.
  Use zero for an unavailable slot. Predict the grammar score on arrival,
  then at each search barrier. The last position always represents the
  checked terminal score. If a branch stops early the remaining positions
  repeat that score. With zero rounds only the terminal score is used.

The replay command takes one `PROOF SLOT SCORE_0 ... SCORE_LAST` record
per action in model order. PROOF is 0 or 1. Replay simulates decisions
using only the selected records and opens no action files. It cannot
certify any score or lower bound.

By default the first call minimizes expected score and later calls seek
the largest expected additional saving per unit of estimated cost.
`--bellman` plans the first two calls together by expected best score,
breaking ties by expected calls. Use a cap of at least two for this
policy. The pilot estimates the value of its feedback under the model,
which can be inaccurate with partial observations. `--insurance` may
spend one remaining call after predicted score gains run out if no
purchased branch has a verified lower bound. Put these flags before the
usual joint settings.

The optional slot signal is a hash of the arrival's top partition and
positions of newly available child splits. Comparison uses the installed
parents' physical genomes. It requires compatible TREE literals with at
most 64 tips. Use all-zero slots to skip the measurement, including for
snapshot restores. The scheduler filters by available slots, then keeps
the longest common score prefix consistent with any remaining scenario.
An empty slot match drops the slot restriction. The `support` field is a
bit mask, `mass` the summed weight, and `stalls` counts observations
requiring fallback. `work` meters the policy kernel. Slot work is separate,
as are the per-branch ledgers and the cost of constructing the model.

**Steer tied decisions with proof and risk predictions.** For a
`portfolio2` model, append two unsigned 64-bit integers to each scenario
and action trajectory, giving the estimated proof utility and the risk
of a poor score. Feedback uses the original format. Supply
`--joint-steering` alongside the portfolio flags to use this advice.
Without it, the same model can serve as a score-only control.

The scheduler averages the two predictions over the remaining scenarios.
After matching on the original score criterion and, for the Bellman
pilot, expected calls, it prefers higher proof utility until some
purchased branch has a checked lower bound. It then uses lower risk and
menu order to resolve ties. A final insurance purchase still requires a
positive rank. It orders eligible actions by higher utility, lower risk,
smaller insurance rank and menu order. Advice never grants proof credit.

### Combine repairs within each root alternative

Use `--root-work N` to try this producer before the ordinary requests in a
shared search slice. It takes the checked incumbent, the committed DAG and
the donors, including deferred donors. A contact adds a child partition
to a particular parent slot with the same named leaf cover. The producer
can switch to a root that initially costs more if compatible repairs on
that root together cover the difference.

```sh
build/larch3 joint --shared-grammar --source founder.pb --donor second.pb \
  --out repaired --root-work 60000000000 --rounds 2 --seconds 300
python3 tools/larch3_joint_replay.py repaired --larch3 build/larch3
```

Each pass uses at most N work units and half the remaining search time.
It skips pending grammars and repeated requests on the same incumbent
and generation. Only a strictly better, reassigned and checked TREE goes
to the grammar writer. The ledger records a `root_repair` event, followed
by any admission and proof attempt. A pass with `no_strict_gain` skips
witness publication. Only independently replayed proofs affect the
global bounds.

* `--root-degree 1|2` sets the number of contacts tracked together in the
  chart. The default is 2. `--root-contacts N` allows 1–4 in a repair
  (default 4). Combinations beyond the chart degree are heuristic.
* `--root-combinations N` limits partial combinations (default 1,000,000).
  `--root-trials N` limits repriced proposals (default 512, range 1–65,536).
  Check `truncated` for either limit. The best eligible chart row remains
  available even when a proposal limit is reached.

For a fixed comparison, use a literal TREE as source and up to six TREE
or DAG donors. The second command allows unrestricted named clade exchange
within this pool. Both use a default work allowance of 60 billion.

```sh
build/larch3 joint --root-repair --source founder.pb --donor second.pb --out repair
build/larch3 joint --root-exchange --source founder.pb --donor second.pb --out exchange
```

These two standalone commands return 0 for a checked `witness.pb`, 3 for
a resource stop and 2 for invalid inputs or failure. Each requires a new
output directory. `RESULT.json` reports the score, UA contribution and work.
Repair also writes advisory `trace.json` with root baselines, forecasts
and actual prices. A checked TREE supplies no global lower bound.

### Expand a promising contact set

Add `--root-expand N` to `--root-repair` or to a shared run with
`--root-work`. This optional second pass keeps the marks that appeared
in measured improvements. It tries up to N additional marks that share a
parent slot or a child partition with one of those marks. Use N from
0 to 65,536. Zero prices the original marks together. Omitting the flag
skips the pass.

```sh
build/larch3 joint --shared-grammar --source founder.pb --donor second.pb \
  --out expanded --root-work 60000000000 --root-expand 16 \
  --root-order direct --root-contacts 4 --rounds 2
python3 tools/larch3_joint_replay.py expanded --larch3 build/larch3
```

The pass selects a pivot that occurs often in pairs with a gain above
the sum of the measured singleton gains. It falls back to frequency in
improving proposals. At every partition the pivot may be used or bypassed.
The chart allows up to `--root-contacts` minus one other marks, even when
the pivot is absent. This option takes a contact limit of 2–4.

* `--root-order direct` counts adjacent seed marks. `random` uses `--seed`.
  `contraction` ranks by measured gains in triples and quartets.
  `spectral` uses six iterations on the sparse mark-by-pair matrix.
  `residual` scores the remaining triple interactions after fitting pair
  effects and divides each contribution among its neighbors at that
  endpoint. These experimental rankings fall back to direct counting
  when the signal is unavailable.
* The chart reuses unmarked rows outside the affected partitions in the
  current request. Use `--root-cold` to recompute the second chart from
  scratch. The solver retains the better of the two actual tree prices.
* `--root-expand-work N` limits the extra search within the overall
  root budget (default one billion units). If that smaller cap stops
  expansion, the first layout remains available. The outer budget
  must still cover tracing, checking and writing the result.
* Read `expansion` in the root event or standalone result for the stop,
  costs and reuse counts. In the trace, `expansion.frontier` lists the
  conditional supports and their actual marks. A non-null
  `expansion.winner` indexes the new winner in that list. The original
  `winner` and `exact_row` always describe the first pass.

### Steer expansion with grammar history

Use `--temporal` with `--root-repair` or with shared `--root-work`. This
opt-in experiment records contacts across successive root calls in the
same controller. A new process starts with empty history, including after
a restore. The usual admission checks and global proof verifier still apply.

```sh
build/larch3 joint --shared-grammar --source founder.pb --donor early.pb \
  --donor later.pb --out history --rounds 4 --slice-jobs 1 \
  --root-work 100000000 --temporal --root-prefix-work 100000000 \
  --root-probes 256 --root-expand 3 --root-order temporal --root-gate temporal
python3 tools/larch3_joint_replay.py history --larch3 build/larch3
```

* `--root-probes N` emits at most N explicit pair comparisons (0–65,536,
  default 256). Zero disables pair analysis. A completed degree-two
  first chart supplies exact prices for every **optional** pair in its
  grammar. Degree one reports unavailable pairs. The interaction equals
  the two singleton prices minus the baseline and the pair price.
* `--root-prefix-work N` pays for one additional observation of the writer
  before admitting the last of at least two donors. It uses its own cap
  and submits no tree. Pending, exhausted or deferred donor sequences
  can skip it. The reported aggregate root work includes the prefix.
* `--root-order temporal` uses remembered complementary and competing
  contacts to choose neighbors. It falls back to direct counts when
  candidate history is absent.
* Shared `--root-gate` selects which tree to submit when the expanded
  candidate strictly beats the first pass. The default `expand` takes
  that gain. `base` keeps the first pass. `direction` uses the next named
  request's preferred branch. `temporal` also uses the reference-edge
  contribution, branch margin and remembered interactions. The preview
  uses at most a quarter of the root allowance, also limited by
  `--request-work`. The later request is computed on its actual owner.
* `predictive` requires `--root-model TOKEN`. A token is `v1,` followed
  by an intercept and 28 comma-separated signed integer weights of
  magnitude at most one billion. A positive dot product including the
  intercept selects the expanded candidate. The training scripts in
  `docs/atg` export these tokens. No fitted model is enabled by default.

Inspect `temporal` in the root event for the pre-admission features,
the best conditional price and the selection. With a gate,
`expansion.winner` is null if the first pass was retained. The trace
also records lineage keys, prior history and the sampled probe prices.
These diagnostics can be large. Keys and predictions only guide the search.

### Retain neutral productions

Use this opt-in experiment to add a checked tree that uses exactly one
previously missing contact and ties the unmarked minimum, including the
reference edge. The current tree can stay unchanged while the grammar
acquires a different combination of productions.

~~~sh
larch3 joint --shared-grammar --source A.pb --donor B.pb --donor C.pb \
  --out retained --rounds 4 --slice-jobs 1 --root-work 100000000 \
  --retain 3 --retain-batch 3 --retain-panel 32 --retain-degree 3 \
  --retain-order triple --retain-work 100000000
~~~

* `--retain N` permits 1–8 attempts overall. At most `--retain-batch M`
  attempts precede each search round (1–8, default 1). The controller can
  finish early. Each attempt can submit one literal to the shared writer.
  Normal proof, resource and admission checks still apply.
* Each attempt samples up to `--retain-panel K` contacts (1–128, default
  32) using stable identities and `--seed`. Degree 2 prices single contacts
  and pairs. Degree 3, the default, also detects gains hidden from every
  pair. Narrow the panel if the chart reaches its width or product cap.
  `--retain-work` defaults to 100 million units per attempt. Writer and
  proof work have separate budgets.
* `--retain-order` accepts `direct` (local ID), `random`, `pair`, `triple`
  (default), `temporal` and `predictive`. The last requires
  `--retain-model TOKEN` and abstains if the best score is nonpositive.
  The token has the same integer format as `--root-model`, with a
  **different feature order and target**. Train each model separately.
* `--retain-plan '0,-,*'` forces the highest-ranked eligible contact,
  then measures without submitting a donor, then uses the policy.
  Ranks are zero-based. Missing ranks cause a skip. Omitted entries use
  the policy. A forced rank can override model abstention.
* With predictive ordering, `--retain-focus ties` lets the history model
  reorder the leader's group only when all 12 current features match
  and at least one history feature differs. Supply a current-only
  `--retain-base TOKEN` with zero history coefficients as well as
  `--retain-model TOKEN`. The base model decides whether to abstain.
  `motion` also requires a change in a matched pair's mixed effect,
  and `flip` requires a strict change of sign.
* For a frozen diagnostic, use `joint --root-repair --retain 1` with
  `--source`, optional donors and a fresh `--out`. Omit other root tuning
  flags. A verified donor yields status 0. No selection or a resource cap
  yields status 3. Check `RESULT.json` before using any trace.

Shared runs record each attempt in `LEDGER.jsonl`. A completed pricing
pass writes `retain-NNNNNN.json`. Check the event's `complete` and
`verified` flags, then the associated writer commit, for the actual
outcome. A score forecast, a trace or a retained tree cannot establish
a global lower bound.

### Choose producers under a shared work allowance

~~~sh
larch3 joint --shared-grammar --source A.pb --donor B.pb --donor C.pb \
  --out routed --rounds 4 --slice-jobs 1 --route auto --route-work 12000000 \
  --retain 3 --uphill 1 --uphill-close
~~~

`--route-work` pays for routing, repair, retention, uphill proposals,
exchange, named requests and conditional pricing across the whole run.
Search, profile intake, grammar admission, recovery and proofs still
have their own limits. The controller can keep searching after the
producer allowance runs out. Omit `--root-work`, `--root-expand`,
`--temporal`, `--retain-work` and `--uphill-work` when routing.

* `--route auto` uses current site costs, remaining work and recent
  progress. A fitted `--route-model` selects a schedule at the first
  decision. Automatic mode defaults to one retention and debit one.
* Fixed schedules are `base` for ordinary repair, `expand` or `wide`
  for three or up to 65,536 extra neighbors, and `exchange` for the
  unrestricted union search. Use `--route retain --retain N` to try
  neutral retention before repair, or `--route uphill --uphill K` to try
  a jointly improving proposal first. Omit unrelated tuning flags.
* Check the `route` decisions and individual producer events in
  `LEDGER.jsonl`. A `route_skip` records a repeated attempt on an
  unchanged grammar. `RESULT.json` reports `route_work` and
  `route_remaining`. A selected policy alone establishes no improvement.

### Compare widening and exchange with a conditional rank probe

~~~sh
larch3 joint --shared-grammar --source A.pb --donor B.pb --donor C.pb \
  --out ranked --rounds 4 --slice-jobs 1 --route rank --route-work 12000000 \
  --rank-work 3000000 --rank-panel 8 --rank-hub interaction
~~~

The first decision prices an ordinary two-contact chart. It selects a
partner and measures how the gains of other contacts overlap when that
partner is available. The router uses the signed spectrum, the number
of competitive root replies and estimates of union size. It can choose
wide expansion, exchange or abstention. Abstention leaves ordinary
named requests, search and proof attempts available.

* `--rank-work` bounds the probe **inside** the lifetime route allowance.
  `--rank-panel` ranges from 2 to 12, default 8. `--rank-hub votes`
  (default) counts profitable additions. `interaction` first rewards
  gains exceeding the sum of the two separate gains.
* `--route rank` uses a heuristic unless supplied with a fitted
  `--route-model r1,...` or `r2,...` token. The first choice sets the schedule.
  Without a gate, an incomplete probe causes the rank policy to abstain.
* A measured `route` event contains `rank`. Its `work` is included in
  decision work. A first wide call with `reused_rank` continues from
  the paid chart. Its charge excludes the shared prefix. Matrix entries
  and fitted scores are signed decimal strings.
* For a frozen diagnostic, run `joint --root-repair --rank-work N`
  with a literal source, optional donors and a new output directory.
  Read `RESULT.json` at `rank`. A completed measurement returns 0,
  even without a useful partner. A cap returns 3. This mode emits no
  tree or certificate.

### Delay a producer or buy a measurement selectively

~~~sh
larch3 joint --shared-grammar --source A.pb --donor B.pb --donor C.pb \
  --out deferred --rounds 4 --slice-jobs 1 --route wait-wide --route-work 12000000 \
  --rank-work 3000000 --rank-watch
~~~

`wait-wide` and `wait-exchange` leave the first search slice to named
requests and ordinary search, then use the specified producer on the
current committed grammar. `abstain` skips the producer throughout.
For these three schedules and fixed `wide` or `exchange`, omit both rank
options for an unmeasured run. With `--rank-work`, the first pilot runs.
`--rank-watch` requires at least two rounds and repeats the pilot at the
next eligible decision after a complete first pilot. Each pilot uses
at most `--rank-work` from the same lifetime allowance. The second
`rank.watch` reprices the original contacts by persistent identity.

A fitted `r2` model can choose any of the five schedules. An optional
`--rank-gate g1,...` screens the five choices using ordinary site and
grammar features. The pilot runs only if the two best affordable
scores are within the configured threshold. A capped purchase keeps
the cheap choice if still affordable and otherwise abstains. Inspect
the first `route.gate` record for the scores, margin and purchase.

### Discover contacts with zero immediate gain

~~~sh
larch3 joint --shared-grammar --source A.pb --donor B.pb --donor C.pb \
  --out discovery --rounds 4 --route discover --route-work 12000000 \
  --neutral-mode slots --neutral-panel 8 --neutral-triples 8 --neutral-rotate
~~~

The discovery producer preserves the best two-contact reply and
checks a larger panel exactly. `slots` reserves up to two places for
contacts with zero conditional gain, preferring distinct slots on
the partner's parent. `random` uses a seeded blind reservation and
`positive` fills the panel with profitable contacts alone. The panel
size ranges from 2 to 12 and defaults to 8. Independent triples can
find gains even without a profitable pair. Set `--neutral-triples` to
0 through 64, default 4. With a positive limit `--neutral-rotate`
also tries alternate children at a common parent.

Two more modes first price a positive-only fallback. `parent` fills
spare places with neutral alternatives under the same parent. `context`
checks which of up to 24 local neutral contacts become profitable together
or alongside a retained voter, conditional on the optional partner. It
reserves at most two places for those targets. Both use the same chart
and publish only a checked strict improvement in a routed run.

For a frozen comparison use `joint --root-repair --neutral-mode slots`
with the source, donors, output and optional `--root-work`. Inspect
`neutral` in the result or the shared `root_repair` event. Only checked
improvements can enter the joint writer. Global bounds still require
independently verified proofs.

### Measure grammar changes and repair after a named request

~~~sh
larch3 joint --shared-grammar --source A.pb --donor B.pb --donor C.pb \
  --out access --rounds 4 --route discover --route-work 12000000 \
  --neutral-mode slots --access-work 3000000 --access-rounds 1 \
  --access-panel 40 --post-request new
~~~

`--access-work` pays for each observation from the lifetime routing allowance.
The first observation precedes production. Further observations follow
production, a named request when attempted and each search. `--access-rounds`
defaults to all routed rounds. A completed `access-*.json` records prices
with zero, one or two optional contacts for each named root and their
minimum. `--access-panel` bounds partner measurements (1–64, default 32).
Mark numbers are local to the observation. Join contacts by their two
identity words on the same input basis.

Omit `--post-request` for measurement alone. `new` tries a singleton
absent from the preceding complete catalog, `single` allows any singleton,
and `pair` allows up to two contacts. `--access-request-only` skips the other
measurements and precludes `new`. `--access-screen` uses relaxed per-site costs
to omit marks that cannot improve the installed score. Affected root prices
are marked as censored. Only the optional envelope prices are preserved.

For guided shared runs, `--proof-priority changed` gives newly introduced
child covers priority in proof discovery. `shuffle` uses the same number
of seeded control nominations. `obligation` keeps the standard nominations
and reorders competing cuts using their measured costs and distance to
the current cutoff. `obligation-shuffle` uses the same ranking allowance
and a seeded order. Comparison work comes from the proof allowance.
All these options are experimental. Only verified proof receipts can
establish global endpoints.

To try a single repair after the first request and hold work for a
final proof, use a fresh output directory and choose limits for your data.

~~~sh
larch3 joint --shared-grammar --source A.pb --donor B.pb --donor C.pb \
  --out joint-reserved --rounds 4 --slice-jobs 1 --proof-candidates 0 \
  --route exchange --route-work 12000000 --access-work 3000000 \
  --access-screen --access-request-only --access-rounds 1 --access-panel 40 \
  --post-request single --proof-work 5000000 --proof-total-work 30000000 \
  --verify-total-work 7500000 --proof-reserve
~~~

`--proof-total-work` limits fresh automatic proof production and new
guidance across the run. `--verify-total-work` limits their replays.
Each is optional. They exclude imported proofs, G4, prior price scaling,
search, intake and file handling. The per-call caps still apply.
`--proof-reserve` requires both totals and at least one shared search
round. After the first proof it holds one production allowance and a
replay estimate based on previous costs. Deferred attempts trigger one
final proof on the best checked tree if the interval is open and time
remains. Replay can still run out of work. Compare `best_checked.TOTAL`
with `upper_bound` in `RESULT.json` to see whether certification kept up.

The shared command above also supports these experimental options.

* `--proof-preflight` skips production of a fresh ordinary proof when
  the remaining replay allowance cannot even cover the mandatory file,
  identity, reference and census checks. The current conservative minimum
  is 257 plus six times the number of original sites. The per-call and
  cumulative limits both apply. The test respects any final proof reserve.
  An allowance at or above the minimum can still run out. Every admitted
  proof must pass the usual independent replay. Imported proofs and G4
  keep their existing budgets.
* `--proof-compact` asks the existing verifier to establish a sufficient
  unconditional conflict cover directly when that cover accounts for the
  entire lower bound. Eligible fresh proofs can omit unused cutoff and
  weighted evidence. This can reduce replay work and change the guide
  used for subsequent search. It leaves prior receipts alone. A failed
  replay supplies no endpoint.
* `--compact-proofs` can shorten a fresh combined v2 proof when the
  cheap or full-domain block evidence already supports the claimed
  lower bound and both structural and weighted floors are strictly
  weaker. The producer omits the unused banks and dependent cutoffs,
  retaining the original solution for guidance. Ineligible proofs keep
  their full evidence. The verifier and budgets are unchanged. A failed
  verification gets no automatic retry. Check `compact_status` in the
  proof event. Use this option separately from `--proof-compact`.
* `--access-gate novelty` buys the singleton measurement when a new
  production introduces a root alternative or a missing contact.
  `--access-gate transfer` also requires the sum of per-site cost increases
  across the request to reach the number of such contacts, at least one.
  `--access-gate loss` skips the structural comparison and requires at
  least four units of site cost increase. These gates require guided
  exchange with the screened request-only single settings shown above.
* `--access-explore 100000` with a gate samples 10% of complete declines
  by a seeded draw in parts per million. The default is off. Gate work
  and sampled quotes consume the route budget. Any gate can miss an
  improvement. Consult the `access_gate` events for the decision and cost.

### Refresh an improved witness and reuse singleton charts

The following experimental configuration retains work for final proof
replay, verifies improvements separately and tries exact single-contact
repairs after guided requests.

~~~sh
larch3 joint --shared-grammar --source A.pb --donor B.pb --donor C.pb \
  --out refreshed --rounds 4 --slice-jobs 1 --proof-candidates 0 \
  --route exchange --route-work 300000000 --access-work 30000000 \
  --access-screen --access-request-only --post-request single \
  --access-incremental --proof-work 5000000 --proof-total-work 30000000 \
  --verify-total-work 120000000 --proof-reserve --proof-refresh \
  --proof-compact --proof-keep-guide --proof-refresh-guide
~~~

* `--proof-refresh` applies once there is a verified lower and a best
  literal that improves the certified upper or supplies a missing upper.
  The new receipt verifies the witness and the distinct-state floor.
  The stronger earlier lower retains its own proof. See `lower_proof`
  and `upper_proof` in the result. A refresh skips stronger lower-bound
  discovery and can reduce guidance. It can still exhaust either budget.
* `--proof-keep-guide` lets guided compact runs rank moves using structural
  evidence from the original full proof. With guided `--proof-refresh`,
  `--proof-refresh-guide` can also retain up to 16 MiB of structural data
  and recompute priorities on new witnesses. Only successful replay can
  activate guidance. Neither option changes verification requirements.
* Choose `--access-singleton` for fresh single-contact pricing or
  `--access-incremental` for reuse across requests. Both require
  `--access-screen --access-request-only --post-request single` and
  exclude heuristic gates. The price curve has two entries, for zero
  and at most one optional contact. Pair prices are absent. An incomplete
  attempt can never publish a repair. Cache creation consumes work and
  can be skipped under tight limits.

### Spend the remaining proof budget on the lower endpoint

~~~sh
larch3 joint --source A.pb --out discover --shared-grammar \
  --rounds 16 --slice-jobs 1 --search-seconds 16 --seconds 420 \
  --proof-candidates 0 --proof-work 20000000 --proof-total-work 65000000 \
  --verify-total-work 120000000 --proof-compact --proof-reserve \
  --proof-refresh --proof-discover
~~~

`--proof-discover` requires shared grammar, witness refresh and both
lifetime work limits. Once the final witness has had its turn, an open
verified interval can trigger at most two further proof attempts. The
scheduler uses the previous block coverage, the current tree, the size
of the problem and the first attempt's verified gain. A failed replay
cannot replace an endpoint. Neither discovery pass affects the search.
`--proof-discover-ordinary` added to the same command buys ordinary
proofs as a control, including a different profile when affordable.

In `RESULT.json`, `discovery_gain` is the net increase in the verified
lower bound. `discovery_work` counts the scheduler's part of production.
For the full cost, sum `work` and `verify_work` on the `discovery` proof
events. These costs already appear in the lifetime meters.

### Plan physical donors for one parent

~~~sh
cat > parent.txt <<'END'
c2 2 2 2 1
1 0
1 0
1 1
1 1
0 2 0
1 0 1 0
0 1 1 1
END
larch3 companions --input parent.txt --volume-extra 1
~~~

The header gives the slot, label, target and request counts. Each
label lists a nonempty sorted set of installed values per slot, encoded
as a count followed by the values. Each request gives a zero-based slot
and a missing value. Each target lists a value per slot. In version
`c2`, append a sorted label set to every request and target. A zero
count allows any label. Version `c1` omits these sets entirely.

The planner minimizes the number of donor vectors needed to expose
the requests and make each target available at one eligible label.
With `--volume-extra 0` it then minimizes the sum of the label-specific
products of slot sizes at that count. With `1` it may use one more
donor. The JSON contains local vectors, one label followed by one value
per slot. The caller must materialize and check the corresponding trees.
This operation makes no change to the DAG and supplies no parsimony
certificate. Exit status 3 means no complete plan within the limits.
Use `larch3 companions --help` for resource settings.

### Try contacts that cost more in isolation

~~~sh
larch3 joint --root-repair --source A.pb --donor B.pb --donor C.pb \
  --out bundles --uphill 1 --uphill-panel 32 --uphill-order residual \
  --uphill-trials 3 --uphill-close --uphill-work 100000000
~~~

An anchor must cost 1 to `--uphill K` extra changes when forced alone
against the unmarked grammar, with K at most 65,535. The solver prices
exact uses through triples on a bounded panel. Only a **strictly
improving complete tree** can pass. The standalone command returns 0
with a verified witness, 3 on no result or a resource stop, and 2 on
invalid input or an error. It establishes no global proof.

* `--uphill-panel` selects 1–128 marks, default 32. For larger catalogs
  `--uphill-source supports` uses a charged pair pilot. `hash` skips the
  pilot. For a frozen grammar, `--uphill-marks 0,3,7` replaces sampling
  with explicit local IDs. Omit `--uphill-source` in that case.
* `--uphill-order` accepts `sum`, `dedup` (default), `greedy`, `residual`,
  `shuffle`, `best` and `conditional`. The first five shortlist up to
  `--uphill-trials` anchors (1–8, default 3). `best` selects the cheapest
  qualifying minimal bundle directly and keeps one anchor. `conditional`
  uses the measured overlap of savings at a common partner to select
  up to three anchors for joint testing.
* `--uphill-close` optionally reprices up to three shortlisted anchors
  together with one common partner. It reserves work for publication.
  Check `uphill.closure` for the attempted support and the final
  `verified` and `total` fields for the outcome. The standalone work
  allowance defaults to 100 million units.

### Price several changes together

The following experimental settings keep the older single proposal as
the first trial when it exists. They allow up to four compatible named
clades in one replacement. Singles, pairs, triples and quartets share a
trial allowance and a single immutable incumbent. A losing pair can still
participate in a winning triple.

```sh
build/larch3 joint --shared-grammar --source founder.pb --out bundles \
  --contacts 4 --bundle-trials 16 --bundle-order signed --bundle-pricing bank \
  --request-work 300000000 --shape-work 100000000
python3 tools/larch3_joint_replay.py bundles --larch3 build/larch3
```

* `--contacts N` sets the batch's contact limit from 1 to 4. It requires guided
  shared search. `--bundle-trials N` defaults to 16 and allows 1–4096 layouts.
  The work cap may stop the batch earlier. A batch produces at most one
  checked TREE for admission. Omit these flags for the original producer.
* `--bundle-pricing bank` reuses exact subtree responses within the batch.
  The bank has a 64 MiB ceiling and can fall back to direct scoring.
  `direct` disables reuse. `check` compares cached and cold TOTAL and UA.
  This prices edits on one literal exterior. A later grammar repair can
  discover a different combination.
* `--persistent-mib N` lets `bank` or `check` retain responses across
  requests in the same process. This replaces the batch ceiling. The
  controller reserves N MiB from `--memory-mib` for the whole run and must
  have at least 1,152 MiB left. A restored session starts cold. Use this
  when the incumbent changes little between requests. A new basis or a
  full bank can discard cached rows. The ledger reports hits on earlier
  requests, resets, live bytes and the work spent matching observations.
* With `--persistent-mib N --adaptive-profiles`, the first request on a
  changed incumbent uses a local bank. The next request on that same
  incumbent populates the persistent bank. Later repeats can reuse it
  after exact checks. The N MiB reservation stays in force. See
  `reuse_policy` and `reuse_age` in the request events. This option is
  independent of the root repair chart.
* `--bundle-order signed` prioritizes estimated site savings after charging
  displaced one-change supports. `direct` orders the structural candidates,
  `random` uses the run seed, and `exposure` considers mutations on displaced
  edges. These scores order trials. Every selected tree is reassigned
  independently on all original sites. Inspect `request-*.json` for the
  tried layouts, prices, winner, attachment and affected sites.
* With three or four contacts, `--bundle-order pilot`, `contraction` and
  `spectral` sample up to 256 compatible triples on up to eight original
  coordinates. The pilot ranks by exact cost on the sample. Contraction
  favors contacts shared by improving triples. Spectral iterates the
  pair-by-contact Gram operator before decoding a real triple. The latter
  two retain signed ordering if there is no positive signal. The pilot
  consumes request work. A null pilot price means the layout was
  unmeasured. These experiments never supply proof premises.
* With signed ordering, `--preserve-clade` changes the experiment when the
  proposed omission concerns an existing clade and both branches remain
  open at the cutoff. It tries subtree reattachments that retain the clade.
  This replaces the ordinary batch for that request. The original cut
  remains available to proof search. Equal-score offers can be expensive
  to absorb into a deep chart.

To check cross-request reuse and the spectral order together, run

```sh
build/larch3 joint --shared-grammar --source founder.pb --out discovery \
  --rounds 3 --contacts 4 --bundle-trials 16 --bundle-order spectral \
  --bundle-pricing check --persistent-mib 64 --shape-work 100000000
python3 tools/larch3_joint_replay.py discovery --larch3 build/larch3
```

The controller can stop before another request is useful. Compare
`persistent_hits` with `bank_hits` in the request events. The former counts
hits on rows from earlier requests and the latter includes within-batch hits.

### Verify a common topology across proof blocks

`--shape-work N` buys one shared rooted-triple proof on the initial settled
grammar after donor handling. Up to 64 disjoint original coordinates are
grouped into blocks of one to three. Every block must use the same induced
shape on three named tips. The verifier checks all three possibilities.
Other coordinates retain their singleton floors. A preferred shape can
guide batch construction. It imposes no restriction on the optimizer.

`--coverage-work N` enables a separate exhaustive check on at most 12
named tips. It computes the binary minimum inside and outside the grammar.
A complete result is cross-checked against unrestricted refinement and can
yield an attaining TREE. Costs can grow exponentially. Each method gets
its own production cap and uses `--verify-work` independently. An unfinished
check leaves earlier verified endpoints intact. Both options also work with
`--rounds 0`.

The proof ledger identifies these folders by `format` equal to `g4-v1`.
Use `--prior-g4 DIR` to import one into a new shared run. To check a single
folder containing `source.pb` and `proof.txt`, pass the directory, work
limit, byte limit and milliseconds in that order. A successful replay
prints JSON and exits 0.

```sh
build/larch3 joint --verify-g4 bundles/proof-000001 1000000000 1073741824 60000
```

### Extend a verified certificate

The discovery commands below are optional. Each reads an existing
certificate, build a candidate with finite work, byte and millisecond
limits, then recheck its serialized bytes before publishing to a **new**
file. Use `status=verified` and `published=1` to recognize a new file.
A resource stop can exit successfully with `status=unresolved` and no
file. Keep the original proof.

**Extend a structural projection.** Start from an ordinary v2, v3 or v5
receipt named `S` with structural blocks. This example assumes that the
source itself supplies the upper witness.

```sh
mkdir wider
cp original/source.pb wider/source.pb
build/larch3 joint --widen wider/source.pb original/proof.txt wider/proof.txt \
  16 24000 5 120000000000 4294967296 480000
```

The first three numbers cap the number of blocks per projection (2–16),
groups examined per pass, and discovery rounds (1–64). The last three
cap work, bytes and milliseconds for the whole command. If the receipt
uses a separate witness, also copy `witness.pb` and pass its path as the
last argument. A weaker attempt can return `status=verified published=0`
with the old lower bound. A tie may publish a different packing.

A published file is an ordinary v5 receipt. Check it with
`topology_verify`, import the directory with `joint --prior wider`, or
supply it as the starting point of another widening call. The numerical
prices used to choose projections cannot certify an endpoint.

**Price shared shapes in the same packing.** Use `--widen-shapes` with
the same arguments as `--widen`. This adds inequalities from small sets of
named tips. It works directly from the structural receipt's observations.
It needs no separate G4 package. For example, to focus on up to 200
six-tip projections per pass, run

```sh
build/larch3 joint --widen-shapes original/source.pb original/proof.txt combined.txt \
  16 24000 5 120000000000 4294967296 480000 --panels 6 200
```

Omitting `--panels` tests up to 512, 256, 48 and 6 projections of four,
five, six and seven tips per pass, respectively. If present, supply
`--panels TIPS COUNT` after the optional witness. The count must be between
1 and 1,000,000. The work, memory and time limits still apply to the entire
command. `shape_panels` counts projections examined, `shape_candidates`
counts proposed weighted supports, `shape_added` counts admitted rows and
`shape_widest` is the maximum support size offered in original sites.
Only rows retained in the verified receipt can contribute to its bound.

On each projection, Larch3 scores up to 64 sites on every common rooted
tree with the fixed reference edge. It packs the resulting inequalities
against the same original site capacities as the other proof rows. A
version 5 receipt with `kind=q` requires a verifier supporting this row
kind. Both widening commands can restart from such a receipt. Keep the
receipt with its original source and any witness for independent replay.

**Verify a pair of projections.** Hybrid versions 5 and 6 accept
`kind=r index=BONUS n=N d=D terms=LEFT:RIGHT`. The two increasing,
zero-based row numbers identify verified unconditional projections with
unit site weights, at most 32 sites each and positive integral excess.
The verifier builds a bipartite graph of their observed states, including
the fixed reference. Each distinct pair contributes one edge. The positive
bonus may be at most the graph's cycle rank, equal to edges minus vertices
plus connected components. Add it to the two excesses. A site shared by
both projections pays **twice** against its capacity.

**Verify three projections together.** Versions 5 and 6 also accept
`kind=t index=BONUS n=N d=D terms=A:B,A:C` with `A < B < C` under the
same premise restrictions. Give each projection its own block of
columns, one per observed state. For every distinct observed triple
including the reference, place a one in its three state columns and
zeros elsewhere. The positive bonus cannot exceed the number of rows
minus the rank over GF(2). Add the bonus once to the three excesses.
Each site pays once per containing support, up to three times.

**Combine two cycles through one projection.** Versions 5 and 6 accept
`kind=u index=BONUS n=N d=D terms=A:B,A:C` with three distinct projection
ordinals and `B < C`. A is the center. The verifier computes the cycle rank
of the A–B graph and repeatedly removes vertices of degree below two. It
withholds every remaining A state from the A–C graph before computing
the second rank. This prevents charging a repeated center state twice.
The verifier tries both orders. Each rank must be positive in an accepted
order. The bonus must be at least two and at most their sum. Site
multiplicities and premise requirements are the same as for `kind=t`.

**Require a common split of a repeated projected state.** In versions 5
and 6, `kind=f index=R n=N d=D terms=A:B,A:C` uses the ordering and unit
premises of `kind=u`. Both arm cycle ranks must be positive, one must be
one, and R is their sum. The verifier checks whether a single duplicated A
state could resolve both tight pairs. Within each candidate state, observations
sharing B or C must use the same copy. If every candidate fails, R=2
charges each premise once with bonus two. For R>2 the multipliers are
3, 2 and 2 respectively, and the bonus is 2R.

**Check a conditional site cost.** In versions 5 and 6, a `kind=h` row
has `index=W` and terms `A:SITE` with a common unit projection ordinal A
and nondecreasing one-based sites from that projection, each at most twice.
At its floor, the projected Hamming tree may have zero or one unobserved
word. The verifier checks all possible connected completions. It counts
forced transitions after deleting the listed edge colors, then those
after deleting only the twice-listed colors, on the same completion.
W must be a positive lower bound on this sum above the corresponding
single-site floors. Multiply the premise by W, add the listed sites at
their multiplicities, and increase the resulting excess debit by W.

When a projected network search hits its enumeration cap, the verifier
can also use a metered attachment chart on up to 512 distinct observed
words in at most eight components. Its local visit cap is 30,000.
These checks require no extra command-line flags. Use a build supporting
both features to replay proofs that rely on them.

**Search for complementary site conflicts.** Use `--widen-conflicts` with
the same arguments as `--widen-shapes`. This mode keeps up to six price
vectors over three rounds. It adds incompatible site pairs and rounded
triangle inequalities, and splits each shape budget between two price
vectors. The defaults are 256, 192, 96 and 48 panels per round for four
through seven tips. For a small trial use `--panels 4 1`. The pair
separator has a separate cap within the same overall work limit. Only a
strictly higher verified integer bound publishes a file. On a tie keep
the original receipt.

**Target integer solutions of a previous relaxation.** Use
`--widen-counter` with the same arguments as `--widen-conflicts` and
append `--points FILE` last. The ASCII file begins with
`POINTS1 COUNT SITES`, then COUNT rows of SITES unsigned 32-bit values
in original site order. Include invariant positions. Each coordinate
represents a candidate excess over that site's distinct-state floor.
Supply 1–64 rows in at most 64 MiB.

The separator prefers combinations of candidate inequalities violated
by different input rows. The points can guide discovery even if they
are infeasible or duplicated. Excluding every supplied point does not
prove a higher lower bound. Only an independently verified integer
improvement publishes a new file.

To keep the full inequality bank across calls, supply
the following options in order just before `--points FILE`.

```text
--bank-out NEW [--bank-in OLD] [--projections FILE LIMIT MODE [--target N D]]
[--rounded FILE] [--warm FILE] [--modular PASSES LIMIT] [--parity PASSES LIMIT]
[--separate-projections PASSES LIMIT] [--diversity PASSES WIDTH STARTS]
[--archive FILE LIMIT [--archive-out FILE]] [--growth PASSES WIDTH STARTS SEED]
[--exchange-growth PASSES LIMIT] [--connectors [--probe-connectors LIMIT]
  [--regrow-connectors CHECKS SEED RESERVED] [--networks WIDTH LIMIT WORK
  [--screen-networks CHECKS]]]
[--equiv LIMIT]
[--compact-out FILE [--compact-in FILE] [--reactivate LIMIT]]
[--carry] [--devex] [--pivots COUNT] [--converge] [--residue-threshold]
```

Use a fresh bank path separate from the proof output. With bank export,
zero rounds are allowed for inspection or repricing. A `BANK1` file
contains integer rows and the recipes to regenerate them. Resume against
the same input receipt. The loader reconstructs the rows and compares
the entire file before use. Bank export can succeed on a tie. A bank is
advisory and cannot replace a receipt.

To reprice a pool of historical projections with the bank, supply
`--projections` with a regular file up to 64 MiB in this format.

```text
PROJECTIONS1 SITES COUNT
Q TIPS WIDTH DEBIT RANK0 ... RANKlast SITE1 FACTOR1 ... SITElast FACTORlast
```

Give COUNT rows. COUNT and LIMIT must each be 1 through 65,536. Give
4–7 increasing zero-based leaf ranks, with the reference ranked last.
Next give 2–64 increasing one-based sites with factors 1 through 65,535.
Use zero for automatic debit or supply the exact debit. Larch3 rebuilds
every row before selection, rejects incorrect claims and removes exact
duplicates. Mode `all` keeps up to LIMIT in file order. `violating`
prioritizes rows excluding new assignments. `combined` also admits
rows tight on a surviving assignment, reserving a slot for a tight-only
row after coverage when space permits. All chosen rows enter one
packing. Use zero rounds to isolate the effect of this import.

With `--target N D`, seek an unrounded total charge of at least N/D,
including the base. Both integers must be positive, except that
`--target 0 1` retains positive support of the full refit. The sparse
passes penalize added rows, then reweight the penalties using the first
fit. Larch3 checks rational charges before selecting support and keeps
prior rows. A failed sparse fit can fall back to the full refit.
Check `target_reached`, `target_fallback` and `target_kept`. A smaller
bank may restrict future discovery. Save the original bank and strongest
verified proof independently.

To import rounded cuts, supply `--rounded FILE` with a regular file up
to 64 MiB. The header followed by one pair of lines per cut has the form

```text
ROUNDED1 SITES COLUMNS BASE PRIMITIVES COUNT
K DIVISOR N PRIMITIVE_INDEX0 MULTIPLIER0 ...
R RHS 1 WIDTH COLUMN0 SIGNED_VALUE0 ...
```

Use 1 through 65,536 cuts. Indices are zero-based and strictly increasing
in each line. They address the primitive order after projection selection.
Only primitives can be combined. Each multiplier is positive and less
than the divisor. The importer reconstructs each integer consequence
and rejects a mismatch of its debit or any coefficient. A cut proposal
alone makes no change to the certified interval.

To restart the fit, supply `--warm FILE` with a regular file up to
64 MiB referring to the bank after imports and before discovery. Choose
one of the following headers with COUNT corresponding records.

```text
WARM1 SITES COLUMNS BASE PRIMITIVES CUTS COUNT
M ROW NUMERATOR DENOMINATOR

BASIS1 SITES COLUMNS BASE PRIMITIVES CUTS COUNT
B ROW COLUMN
```

Indices start at zero. Rows number all primitives before all cuts.
Give 1–65,536 strictly increasing row IDs with positive rational weights
on the original inequalities, or 1–2,048 basis rows and columns each
in strictly increasing order. The latter specifies two sets. The solver
reconstructs weights by modular elimination and bounded rational
reconstruction. Singular or out-of-range systems may need explicit
weights. In either mode the packing and every capacity are checked
exactly. A basis can include zero masses and must have positive support.
The numerical fit may fall back to the checked support. Inspect
`warm_used` and `warm_restarted` separately.

The following discovery passes also run with zero ordinary rounds.
They require bank export and share the work and memory limits.

* `--modular` takes 1–16 passes of up to 1–200 cuts each. It seeks
  sparse integer consequences modulo 2, 3, 5 and 7.
* `--parity` takes 1–16 passes of up to 1–200 additional cuts each.
  It tracks dependencies among primitive rows over the binary field,
  including long combinations. Each selected consequence is rebuilt
  from its full integer ingredients. Either cut family can run alone.
* `--separate-projections` takes 1–16 passes of up to 1–4,096 proposals
  each. It prices pairs, weighted triples and four-site guards using
  the current fit or a surviving full point.
* `--diversity` takes 1–32 passes, a maximum width of 2–32 sites
  and 1–4,096 starts per pass. It seeks groups that separate many
  terminal genotypes. Search uses the reference and up to 127 leaves.
  A bank recipe `P 5 DEBIT WIDTH SITE1 1 ... SITElast 1` uses increasing
  one-based sites. Replay recomputes the full projected count and
  checks that the proposed excess fits after all singleton floors.
  Proofs use ordinary v5 weight rows. No sampling information is needed
  by the verifier.
* `--growth` uses all named leaves and the reference. Supply 1–128
  passes, a maximum width of 2–32 and 1–65,536 starts per scan.
  It groups equivalent columns and uses a separate random stream per
  starting pattern. Seed zero starts in pattern order and retains the
  strongest violated prefix. A positive unsigned 64-bit seed rotates
  starts and can also retain shorter prefixes at widths 3 and 6.
  A live full point adds a second scan. Empty passes can be followed by
  later discoveries.
* `--exchange-growth` takes 1–16 passes of up to 65,536 new proposals
  each. It searches extensions and single-site substitutions of paid
  all-terminal `P 5`, `P 6` or `P 7` rows. Combine it with a checkpoint containing
  those rows, or allow multiple passes alongside growth so later fits
  have positive-weight supports to search.

Use `POINTS2 COUNT COLUMNS` with the full width of the bank to include
occurrence coordinates after the site excesses. The same row and size
limits apply. Each widening step checks these vectors against the bank
and excludes stale points from pricing. Inspect `point_initial`,
`point_live` and `point_eliminated` to decide when to regenerate them.
`--converge` continues pricing the warm support while it improves, then
opens all rows of the current solve. It raises the numerical pivot cap per solve from
4,096 to 16,384. Work, time and memory limits still apply. Convergence
alone supplies no certificate. Only a checked rational packing and
its verified integer bound count.

With bank export, `--carry` transfers the numerical basis between
consecutive fits in this invocation. This includes zero-mass basic
variables. Inspect `carry_restores` and `carry_fallbacks` for successful
and rejected transfers. A `BANK1` file retains the recipes across
invocations. Use `--warm` for a separate checked restart. `--devex`
enables a pivot rule that estimates squared edge lengths. `--pivots`
overrides the per-fit cap with 1–131,072. All three are opt-in.

**Prove a residual cost threshold.** Put `--residue-threshold` immediately
before `--points FILE`. If the exact binary residue search reaches its
4,096-state cap, this option tests a separate parity obstruction. For a
checked rational packing of value L, let g be the distance to the next
integer, with g = 0 for integral L. Reduce the right-hand side modulo two
against all columns with price at most g, including slack variables.
If it lies outside their span, at least one costlier variable is required.
The minimum price above g is then a valid additional charge. A partial
residue search earns nothing. The counters `threshold_checks` and
`threshold_hits` report attempts and successful obstructions.
Current verifiers reconstruct this test from a v5 receipt. Earlier
verifiers can leave a claim that needs this test unresolved.

**Strengthen all-terminal projections.** With `--connectors`, Larch3
prices the observed genotypes in the unit Hamming graph. It combines
the contact-cover lower bound on missing genotypes with the component
distance bound, taking the larger floor. Each stronger `P 5` becomes a
`P 6` row with the same site labels and the increased debit. An imported
bank must first reproduce its original bytes. The affected rounded cuts
keep their multipliers and receive updated right-hand sides. Inspect
`connector_scans`, `connector_raised`, `connector_extra` and
`connector_cuts`. These counts describe the bank. Only selected charges
can raise the proof. A bank with `P 6` requires a reader supporting that
recipe. A published receipt uses ordinary v5 weighted projections.

With both `--exchange-growth` and `--connectors`, add
`--probe-connectors LIMIT` for 1–1,000,000 exact projection probes per
pass. This tries single deletions and insertions on paid projections
before the usual exchange scan. It can find valuable rows even when
the distinct tuple count gives no excess. Both searches share the
exchange offer cap. The work meter includes all probes, including misses.

**Regrow part of a projection.** With connector exchange, use
`--regrow-connectors CHECKS SEED RESERVED` after any `--probe-connectors`.
Pass 1–1,000,000 extension checks per batch and an unsigned 64-bit seed.
Reserve 0 through LIMIT − 1 exchange offers for the ordinary substitution
scan, where LIMIT is the second argument of `--exchange-growth`.
A pass keeps a random subset of each paid projection, cycling through
50%, 70% and 90% by pass. At each step it tries the cheapest representative
of each nonconstant site pattern, offering violated rows and extending
one promising support even across a prefix that pays nothing. The width
limit is 32. Regrowth runs first, followed by any insertion and deletion
probes, then ordinary substitutions. All use the same exchange cap.
`regrow_starts`, `regrow_checks` and `regrow_offered` count the new work.
The seed affects discovery only. Every offered debit is reconstructed.

**Check small networks.** After `--connectors` and any exchange probes,
`--networks WIDTH LIMIT WORK` tests whether the terminal components
can all be connected with the remaining budget for unseen genotypes.
Supply width 2–32, a total of 1–1,000,000 probes across the invocation
and a positive per-probe work limit. The enclosing work, time and memory
limits still apply. The initial bank is tested first. New batches can
use any remaining probes. Each batch orders eligible supports by the
smallest nonnegative slack on a surviving `POINTS2` vector or a
`POINTS1` site hint, breaking ties by ordinal. With no such price the
support goes last. Search considers 3–12 components and up to ten
unseen genotypes. Every completed exclusion raises the floor by one.
A cap or interrupted level contributes nothing.

The `P 7` recipe keeps the same ordered sites and stores the increased
excess. A reader must recompute the cheaper contact and distance floors
and then establish every extra unit. Dependent rounded cuts are repriced.
Published receipts use the ordinary v5 weighted projection verifier.
Inspect `network_probes`, `network_probe_work`, `network_stops` (local
work exhaustion), `network_capped` (incomplete network search),
`network_raised`, `network_extra` and `network_cuts`. For full points,
`network_hits` counts newly violated projection and point pairs,
`network_missed` counts distinct excluded input ordinals and
`network_mask` gives their bit mask. Exclusions by cuts are separate.

Append `--screen-networks CHECKS` immediately after the network arguments
to screen up to 1–1,000,000 ordered supports. The optional screen examines
compatible pairs of hidden contacts and separated four-component networks.
Only nominated supports consume exact probes. Screening can miss improvements.
Every increase still requires a completed exact exclusion. Inspect
`network_screened`, `network_nominated`, `network_screen_skipped` and
`network_screen_tight`. Both `network_screen_work` and `network_probe_work`
are included in `network_work`.

**Substitute equivalent sites.** With `POINTS2`, add `--equiv LIMIT`
for 1–65,536 offers across the input points before the first fit. This
option also works without `--connectors`. It searches existing all-terminal
projections for cheaper columns with identical state partitions on the
named tips and reference, allowing allele renaming. A repeated pattern
uses distinct representatives. Only substitutions that exclude a live
point are offered. The original rows stay available. New supports pass
ordinary recipe validation and consume their own site capacities.
Compare `equiv_scans`, `equiv_offered`, `equiv_kept` and `point_live`.
Place any warm restart on the resulting row ordinals.

**Refit a subset while keeping the full bank.** Add `--compact-out FILE`
to retain the latest and best paid rows, zero-mass basic decisions and
their primitive ingredients. This enables in-process basis carry. The
first fit uses the whole bank unless `--compact-in FILE` is supplied
with its matching `--bank-in`. A saved index lists zero-based ordinals
in increasing order, primitives first, tied to the SHA-256 digest of
the full canonical bank. Each file has a 256 MiB limit.

```text
ACTIVE1 BANK_SHA256 ROWS COUNT
A ORDINAL
```

All prior recipes stay in `BANK1`. Each new batch starts active. On
import, every `POINTS2` survivor of the indexed rows is tested against
every dormant row, restoring all exclusions and their dependencies.
`POINTS1` lacks the auxiliary coordinates for this test. Both modes
can use `--reactivate LIMIT` to reprice dormant rows after each main fit,
restore up to 1–65,536 fractional violations and run at most one extra
fit before pruning. Omit this option to disable fractional restoration.
Convergence applies to the fitted subset. A full-bank solve can still
recover a stronger packing.

`compact_loaded` and `compact_kept` give input and output counts.
`active_rows` sums row counts over all fits. `compact_exact` counts rows
recovered by integer checking and `compact_hits` counts excluded survivors.
`compact_priced` and `compact_restored` count fractional violations and
restorations over the run. `compact_work` is part of discovery work.
The full bank, optional margins, active index and receipt publish
individually to fresh paths in that order. Check `compact_published`
separately. Only the receipt is required for verification.

```sh
build/larch3 joint --widen-counter source.pb prior.txt improved.txt \
  16 24000 0 300000000000 4294967296 1200000 \
  --bank-out next.bank --bank-in previous.bank \
  --exchange-growth 8 1024 --connectors --probe-connectors 12000 \
  --compact-out next.active --compact-in previous.active --reactivate 256 \
  --devex --pivots 65536 --converge --points points.txt
```

**Recover dormant all-terminal projections.** Supply `--archive FILE LIMIT`
to scan one regular file of up to 64 MiB after the first fit. Include
1–1,000,000 rows with widths 2–32 and increasing one-based sites.

```text
DORMANT1 SITES COUNT
WIDTH SITE1 ... SITElast
```

The scan rebuilds each distinct debit from the current observations.
Active rows are flagged. For dormant rows, exact violations by surviving
`POINTS2` vectors take precedence, ordered by count then summed deficit.
The next key is fractional deficit. Its eligibility threshold is
`1e-8`. A `POINTS1` file enables only fractional ranking for this scan.
A limit of zero records diagnostics only. A positive limit up to 65,536
admits rows and triggers a refit before the other passes. To check a
new set of survivors on a later invocation, supply the archive again.

For a signed history of that first fit, append `--archive-out FILE`.
Choose a fresh path separate from the bank and proof. Each output
publishes separately without replacing an existing file. Bank and
history can exist even when no stronger receipt was produced. Check
`bank_published`, `archive_published` and `published` independently.

```text
MARGINS1 SITES UNIQUE POINT_COUNT LIVE_MASK LP_CONVERGED
R ORDINAL DEBIT ACTIVE SELECTED HIT_MASK LP_BITS WIDTH SITE1 ... SITElast DEFICIT0 ...
```

Each row gives the first zero-based input ordinal, reconstructed debit,
active and selection flags, exact live hit mask, and LP deficit as the
unsigned integer bit pattern of an IEEE binary64 value. Signed deficits
are debit minus payment for every full point, including stale ones.
Bit zero refers to the first point. With site-only points the count
and masks are zero. The history is capped at 256 MiB. The reported
`archive_work`, `growth_work`, `exchange_work`, `parity_work` and
`carry_work` are components of discovery work. Total work also includes
fitting, checking and writing. For example, to combine native searches
with a previous bank and a history file, run

```sh
build/larch3 joint --widen-counter source.pb prior.txt improved.txt \
  16 24000 0 160000000000 4294967296 440000 \
  --bank-out next.bank --bank-in previous.bank --parity 3 16 \
  --archive dormant.txt 64 --archive-out margins.txt \
  --growth 12 16 180 19 --exchange-growth 4 2048 \
  --carry --devex --pivots 65536 --converge --points points.txt
```

**Link several quartet panels.** Begin with a G4 shape directory. Use a
fresh copy so that the original ledger remains unchanged. This example
selects the first seven named tips.

```sh
mkdir linked
cp bundles/proof-000001/source.pb bundles/proof-000001/proof.txt linked/
build/larch3 joint --quartet linked linked/quartet.txt 7 mixed 5000000000 536870912 120000
build/larch3 joint --verify-quartet linked linked/quartet.txt 5000000000 536870912 120000
build/larch3 joint --shared-grammar --source founder.pb --out continued --prior-quartet linked
python3 tools/larch3_joint_replay.py continued --larch3 build/larch3
```

Choose 4–7 foreground tips by count, or give that many distinct
zero-based ranks in bytewise name order as a comma-separated argument,
for example `1,3,7,0` on a source with at least eight names. The order
in the list determines panel coordinates. Every unprojected observation
still contributes to the singleton floors.

| Mode | Allowed payments |
|---|---|
| `single` | One block per row |
| `plain` | Also allow one block pair chosen by its guaranteed gain |
| `pressure` | Also allow one pair chosen by reduced cost |
| `loose` | All block pairs, no messages |
| `mixed` | All block pairs and shared-triple messages |

Except in `loose`, the solver can transfer signed prices across panels
that share a triple. It checks all fifteen rooted shapes per quartet and
accounts for each block's total payments before rounding. The reported
`quartet` is the extension alone. The field `lower` takes the larger of
that result and the input shape proof. Use `--prior-quartet` for directories
with `quartet.txt`. A ledger entry tagged as plain G4 must omit that file.
A verified lower bound applies to all topologies. Claiming a global minimum
also requires an attaining upper bound on the same observations.

## Prepare a founder

Import an UShER MAT with its reference in the REPL. Both files may be gzip
compressed.

```text
load_usher(founder, "tree.pb.gz", "reference.txt.gz");
save(founder, "founder.pb");
optimize("founder.pb", "new-run");
```

For a native Larch3 DAG, select a minimum-score founder with `chart_free`.

```text
load(source, "source.pb");
chart_free(founder, source);
save(founder, "founder.pb");
```

Run named scripts with `larch3 --script PATH`. Use `--script-mode submission`
to check the whole script before execution, and add `--check` to validate it
without performing commands. In submission mode, `const` can name a path or a
checked integer expression used by later commands.

## Certify a topology score

`topology_certify(SOURCE[, WITNESS], WORK, BYTES[, MILLIS])` computes an
interval for the minimum TOTAL over all topologies on the named observations
with the Source reference fixed at the universal ancestor. A Source DAG
provides an upper endpoint when a derivation is scored. An optional literal
tree `WITNESS` supplies another upper endpoint after its observations,
reference, and score are checked. When both proved endpoints agree,
`globally_optimal=1` certifies the optimum. A bounded interval retains the
best proved endpoints when the proof budget runs out.

Save stdout to keep the complete receipt. For example, run the following
script with `larch3 --script-mode submission --script certify.l3 > proof.txt`.

```text
load(S, "source.pb");
topology_certify(S, 12000000000, 1073741824, 40000);
```

In a new process, load the same Source under the same name and replay the
receipt under independent limits. If the receipt uses a literal witness,
load it and pass its object name after `S`.

```text
load(S, "source.pb");
topology_verify(S, "proof.txt", 24000000000, 1073741824, 80000);
```

Use positive finite integers for `WORK`, `BYTES`, and the optional deadline
`MILLIS`. The report includes charged work, peak owned bytes, the stop reason,
and which endpoints are available. Replay reports `verified` when the saved
endpoints have been checked, `unresolved` when verification leaves an
endpoint outstanding, and `invalid` for malformed or incompatible evidence.

Large Sources with a completed complementary partition can spend remaining
work on nested Hamming shells and disjoint site conflicts. The search tries
moving sites in both directions. Each complete partition supplies a separate
lower bound, and the strongest completed bound survives interruption.
Version 4 receipts include the selected coordinates, conflict groups and
shell radius. The verifier reconstructs distances and rechecks every group
from the original observations. Versions 1 through 3 remain replayable.
Allow extra time for the quadratic scan over distinct projected genomes.

On eligible smaller inputs, automatic certification also keeps competing
block widths through metric pricing. The ordinary structural proof is
sealed before the extra search. A better partition can replace it.

Version 5 receipts extend a structural proof with a proposed combination
of weighted site inequalities, shared shapes, structural clauses, block
and genotype occurrence costs, integer cuts and optional modular evidence. The same
`topology_verify` command reconstructs these rows from checked premises,
tests the shared capacities and recomputes the bound with exact arithmetic.
The verifier requires only the receipt and its pinned inputs.

Version 6 enables replay of a separate integer branching proof over the
same reconstructed inequalities. For target `hybrid_lower`, a cheaper
tree could spend at most `B = hybrid_lower - 1 - distinct_floor` excess
units. Every site excess and every block occurrence excess lies in
`[0,B]` by the block accounting identities. The verifier splits one
integer range at a time and requires both children. Each leaf supplies
a positive denominator and a sparse nonnegative combination of integer
rows. The verifier checks the worst residual cost over the entire box,
including any negative coefficient at its upper endpoint. Every leaf
must exclude cost B or less. Incomplete trees, overflow and resource
stops give no new bound. The experimental producer lives in
[`docs/atg/bundles_integer.py`](docs/atg/bundles_integer.py).
Widening still takes version 5 input.

### Pack paths under tight projections

Versions 5 and 6 also accept `kind=p` hybrid rows. Set `index` to the
one-based site to charge. The comma-separated `terms` field has three
parts in order.

1. List the required supports in strictly increasing order of the pairs.
   Use `0:r` for zero-based weight row r (an integral unit projection)
   and `1:s` for a one-based singleton site s.
2. List the paths as `(2+u):v`, writing the computed decimal integers.
   Terminal 0 is the fixed reference and terminal i+1 is the named
   observation of rank i. All endpoints must be distinct. Each pair
   must differ at the charged site.
3. Optionally add one `0:mask` for each support in order. A nonzero
   decimal mask identifies the paths that depend on the support. Bit
   zero means the first path. This form accepts at most 64 paths.
   Without masks every path can use every listed support.

For example, `terms=1:1,1:2,2:5,4:6,5:7,6:8,0:5,0:3` names two
singleton supports, four paths and two masks. A tight support forces
the path between equal terminal words to carry their word throughout.
For each path pair, replay reconstructs chains of constant paths that
separate them using only the supports assigned to either path. If one
support has positive integer slack, its marked paths can be dropped.
Replay computes the resulting inequality, including its slack charges,
before any integer cut or leaf payment. An unused row supplies no
increase in the reported lower bound.

## License

Larch3 is distributed under the [MIT License](LICENSE). See
[third-party notices](THIRD_PARTY_NOTICES.md) for dependency licenses.
