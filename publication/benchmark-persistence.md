# Matched sibling fits and saved search progress on d10

[benchmark-persistence.sh](benchmark-persistence.sh) tests two questions from
[R10](TEMPORAL.md#what-to-test-next). Does a parent basis lower the cost
of solving the same sibling box? How much compact integer search does a
second process actually recover from a saved prefix?

Both experiments start at the pinned R7 `deeper/s2/run` checkpoint.
Its 954 records include 460 closed leaves. Its receipt independently
verifies **613–629**. A new lower bound of 614 would advance this
continuation. Only 629 improves the historical global lower bound of 628.

## Run

~~~bash
R7=$HOME/github/ogi-phylo-results/larch3-banks.eLMNkfgH
BIN=/path/to/larch3
OUT=/path/to/unused-directory
publication/benchmark-persistence.sh --binary "$BIN" --r7 "$R7" --out "$OUT" \
    --regimes boxes,prefix --cpus 0,2,4,6 \
    --box-work 22000000000 --work 200000000000 --resume-work 22000000000 \
    --branch-scale 64 --verify-work 120000000000 --seconds 6000 --memory-mib 4096
sha256sum --quiet -c "$OUT"/{pins,outputs}.sha256 "$OUT"/*/s*/files.sha256
~~~

Select available CPUs or omit `--cpus` for a single unpinned worker.
The script assigns whole arms round-robin in the order recorded in
`order.tsv`. Use `--regimes boxes --policies paired` for a single
diagnostic. Use `--regimes prefix --prefixes standard,compact` for a
two-writer comparison. The menus accept subsets and alternate orders.
Each run needs a fresh output directory and fixed executable and scripts.

Every producer is a fresh `certify --resume` process with
`--branch-bank compact --branch-percent 100 --revalidate` and the same
scale. The multiplier affects branch node and pivot limits. Producers
also have separate caps for work, verification, time and memory. Compare
actual work within each regime. The caps alone do not ensure equal spend.

## Box experiment

Each policy gets one 22 billion unit call with the standard prefix writer.

| `--basis-reuse` | Fit at an eligible right child |
|---|---|
| `measure` | Try the most recent basis as in the original search. |
| `siblings` | Try the saved parent basis when it is still available. |
| `paired` | Use the parent fit for search and repeat that box from the most recent basis for measurement. |

The free searches can diverge after a few splits. The **within-call
comparison** in `paired.tsv` holds the integer box and matrix fixed.
It pins the union of basis representatives so both fits see the same
compressed LP. Each gets the same pivot allowance. The diagnostic fit
checks its own exclusion before the next change of box. Its result has
no role in closing a branch, choosing the next split or certifying a bound.
The opportunity to compare depends on an eligible sibling, available
bases and remaining resources.

- `paired_attempts` counts diagnostic fits. `paired_completed` counts
  completed comparisons with both exclusion outcomes available. The
  joint closure, parent-only, previous-only and neither counts partition
  these completed comparisons.
- `paired_restored` requires both bases to have installed. `paired_equal`
  further requires convergence and exact equality of the checked packing
  objectives. Only this last subset contributes to the parent and previous
  numerical fit work and pivot totals. Positive previous-minus-parent
  differences favor the parent basis. Ratios divide totals over the same
  subset. Missing denominators give a dash.
- `paired_shadow_work` includes preparation and diagnostic checking.
  Failed attempts are charged too. The branch total already includes
  this work. The eight depth bins in `depth.tsv` count live solves only.
  The harness reconciles live pivots plus `paired_shadow_pivots` with
  the branch total, and accepted replay visits with splits plus leaves.

The diagnostic changes the search budget and can change the representative
set. Assess free-search throughput on `measure` and `siblings` separately.
`both` is also accepted to profile R10's additional row-growth policy.

## Prefix experiment

The default `--search-policy siblings` is fixed across all three arms.
Each receives a 200 billion unit call followed by one 22 billion unit
resume from its own output. No unused work rolls forward. Reaching a
verified optimum ends the arm early.

| `--prefix` | Capacity | Encoding |
|---|---:|---|
| `standard` | 8 MiB | Packed preorder records |
| `large` | 32 MiB | Same records with more room |
| `compact` | 8 MiB | Packed records with references to repeated payment multipliers |

`progress.tsv` retains all stage measurements. `checkpoint_repeats`
counts shortened terms. `checkpoint_savings` gives their byte savings
against literal encoding. `repeated_leaves` counts accepted leaves
containing a reference. Distinguish branch-prefix writing work, broader
state handling and accepted leaf replay work. These are components of
the producer bill. `checkpoint_saturated` records a space limit while
`checkpoint_truncated` can also reflect a resource stop.

`recovery.tsv` compares the first writer with a second process.
`initial_splits` and `initial_leaves` count accepted records on its
opening traversal. Later in-process repairs can replay the same records
many times. The accepted fraction divides the opening visits by the
prior recorded size. Net node and leaf counts compare the two saved
prefixes. Net growth need not count distinct new boxes because search
can change paths. `checkpoint_open` counts unresolved frontier boxes in
a nonempty binary preorder prefix. `checkpoint_current` must be true,
the checkpoint must have been published and the state file must exist
for a writer gauge to count as saved. Unavailable comparisons give a dash.

## Audit

`results.tsv` summarizes each arm. Production, internal verification
and independent replay work are separate sums. The elapsed time sums
producer reports and peak bytes is the maximum. `first_survivor_work`
adds preceding production work and current receipt intake to the first
reported discovery cost of a full-bank survivor. A dash means no such
event was reported. A survivor is an integer assignment in the relaxation.
Only independent replay can establish an improved certificate. The R7
opening and its initial replay are shared and excluded from arm costs.

The harness pins the seed source, proof and private state. Each stage
under `<arm>/s1/` or `<arm>/s2/` retains the commands, raw reports,
receipt in `run/` and a separate `replay/` containing only the tree
and proof. Each verification runs independently with a 600-second
watchdog. All native calls run with `PATH=/nonexistent`. The harness
checks receipt and parent digests, observations, reference, tree score,
UA, interval, work ceilings, policy and discovery status. Limited search
can retain a verified bound. The proof checker receives no private state.

~~~bash
publication/benchmark-persistence.test.sh --r7 "$R7"
~~~

The fixture uses the archived starting identity with a stand-in executable.
It exercises both menus, the fresh resume, stale writer handling, work and
depth reconciliation, and rejection of altered receipts, parent digests,
bad policies and inconsistent pair counts. No fixture establishes a new
bound.
