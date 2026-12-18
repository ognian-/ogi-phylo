# Basis reuse in the d10 integer search

[benchmark-pivots.sh](benchmark-pivots.sh) compares three ways of starting
the linear program at each new branch box. All resume the R7
`deeper/s2/run` checkpoint. The opening proof verifies **613–629** and
the saved search prefix has 954 nodes. The historical global lower bound
is **628**. A rise to 614 would advance this continuation. It would take
629 to improve the historical bound.

| `--basis-reuse` | Search policy |
|---|---|
| `measure` | Profile the existing traversal, including ordinary restoration from the last fit. |
| `siblings` | Save parent bases for the second child in a bounded set of depth slots. |
| `both` | Also try a basis projected from the previous compact relaxation when omitted violations force row growth. |

Each trial runs `certify --resume` with `--branch-bank compact`,
`--branch-percent 100` and `--revalidate`. Each new process starts from
the same frozen bytes. It has no numerical basis saved by another trial.
The native code checks the restoration before accepting it. The integer
exclusions and the complete proof still require exact checks.

## Run

~~~bash
R7=$HOME/github/ogi-phylo-results/larch3-banks.eLMNkfgH
BIN=/path/to/larch3
OUT=/path/to/unused-directory
publication/benchmark-pivots.sh --binary "$BIN" --r7 "$R7" --out "$OUT" \
    --cpus 10,12 --pivot-work 200000000000 --work 22000000000 \
    --verify-work 120000000000 --seconds 6000 --memory-mib 4096
sha256sum --quiet -c "$OUT"/{pins,outputs}.sha256 \
    "$OUT"/*/{pins,profile,outputs}.sha256 "$OUT"/*/long-plain/s1/files.sha256
~~~

Select available CPUs or omit `--cpus` for a single unpinned worker.
The script assigns trials round-robin in the order recorded in `order.tsv`.
Default menus are `--regimes pivots,work` and
`--policies measure,siblings,both`. Subsets and reordered menus are allowed.
Use a fresh output directory for each run. Keep the executable and scripts
fixed until completion.

| Regime | Branch scale | Work cap | Pivot limit per large attempt | Node limit per large attempt |
|---|---:|---:|---:|---:|
| `pivots` | 5 | 200 billion | 327,680 | 5,115 |
| `work` | 64 | 22 billion | 4,194,304 | 65,472 |

The first regime gives equal pivot ceilings with spare work. The second
gives equal production ceilings and raises both traversal limits so work
can bind first. A branch attempt shares its node and pivot limits across
compact repairs. Another attempt can start after separation. Limits use a
smaller tier at low remaining work. Native code reserves part of the total
allowance for operations outside the branch search. Inspect actual counts,
survivors, work and timeouts before claiming equal spend or attributing
a stop to a particular limit.

## Evidence and comparisons

The script reuses the [R9 exclusion harness](benchmark-exclusions.md).
Each pinned launcher in `commands/` appends the chosen `--basis-reuse`
option to the producer command. It forwards both verification commands
unchanged. It records the expanded arguments before executing the absolute
native path with `PATH=/nonexistent`. The top-level hash manifest covers
the native executable, scripts, launchers and trial order.

Each `<regime>-<policy>/` contains a separately replayed seed. Its
`long-plain/s1/` directory retains the producer report, private state,
output receipt in `run/` and an independent check with only the literal
and proof in `replay/`. Source, observations, reference, parent and receipt
digests, verified intervals, the fixed tree score, work ceilings and
the requested policy are checked. The comparison requires a restored
compact search and at least one fresh LP solve. The seed cost and its
initial replay are excluded. `work` includes input and discovery costs.
`verify_work` measures internal verification. `replay_work` measures
the independent check after the producer.

- `results.tsv` has one row per trial. `vs_613` and `vs_628` compare
  the checked lower bound with the common opening and the historical
  benchmark. `sibling_work` and `growth_work` are already included in
  the branch cost. Snapshot eviction or exhaustion may leave a saved
  basis unused. Inspect both restores and fallbacks.
- `comparison.tsv` lists each available pair within one regime. Each
  delta is the tested policy minus the base. Lower work is favorable.
  More nodes or a longer saved prefix indicate a change of search
  progress, with no automatic increase in proof strength. `same_state`
  compares checkpoint bytes and is a dash when a state is absent.
  Compare `both` against `siblings` to examine the incremental effect of
  row growth. New LP starts may change future split choices, so the
  normalized pivot and branch costs describe the visited boxes.
- `depth.tsv` reports depth ranges 0, 1, 2, 3, 4–7, 8–15, 16–31 and
  32 or deeper. Each row gives the lower endpoint. `solves` counts
  fresh LP attempts. `restored` and `cold` partition them according
  to whether a numerical basis was restored. `changes` counts solves
  that used at least one pivot. `replayed` counts accepted saved splits
  and leaves. `truncated` records the first transition to a truncated
  checkpoint in a traversal. Use the final saturation and truncation
  flags to interpret how much progress reached the saved prefix.

The harness reconciles the depth sums with fresh nodes, pivots and
accepted replay counts. It validates each range and rejects inconsistent
restore counts. For a retrospective choice among policies, charge every
tested trial. This experiment evaluates continuation from one d10 parent.

## Harness test

~~~bash
publication/benchmark-pivots.test.sh --r7 "$R7"
~~~

The fixture checks the six commands, independent replay inputs, summary
and paired accounting, and rejection of altered receipts, wrong policies,
invalid depth ranges and inconsistent totals. It uses a stand-in executable
and establishes no new bounds.

## Check how much of the traversal is shared

Run `publication/benchmark-prefix.sh "$OUT" >prefix.tsv` on a completed
campaign. The diagnostic checks the pinned seed, state hashes, checkpoint
framing, record counts and leaf totals before comparing preorder records.
`shared_records` includes equal split decisions and leaf markers up to the
first divergence. `shared_leaf_boxes` counts exact path boxes appearing
in both final prefixes, including boxes found after different decisions.
Payments are skipped after checking their framing. A matching box does
not certify a matching payment. These figures measure how closely a
comparison controls the search path. The native verifier remains the
check for the final certificate.

The profile modes use the same test for eligibility to rank a split when
the outer fit supplied a seed. Costs, available pivots and numerical
optima can still change which splits are chosen. A lower number of
pivots per solve on different boxes measures the whole search policy.
It cannot isolate the cost of restoring the same box. Compare actual
pivots, new solves, retained records, branch work and elapsed time
separately. Each depth is the inclusive start of a bin. `changes` counts
solves with at least one pivot. `truncated` records the first refusal
of a prefix entry on each traversal that runs out of storage.
