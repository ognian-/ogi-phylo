# Fixed-exterior replacements on frozen Startmat trees

The [opt-in host](../../tools/larch3_shared/repair.py) tries clades suggested by one-change intervals, retains compatible old clades and reconstructs the most constrained displaced witnesses. One original at a time can then select a minimum-cost binary refinement of that skeleton. This last step produced every strict replacement on the late 59,442 pilot and both strict replacements at 59,420. A low-cost calculation for one original proposes a *shared* layout. Every original still pays its true price on that layout. See [derivation](repairs.md) and [implementation plan](IMPLEMENTATION-PLAN.md).

## Discriminating controls

The frozen 59,442 tree (actual UA 2) is `masked-pair-first/startmat/late-wide/verified/winner.pb` in the sibling results archive. The producer checked 33,039 names and 29,903 positions against the founder. All totals include the actual unary ancestor edge once. Independent native reassignment and validation of emitted candidates used `topology-certify.lD1gEaw1/release/larch3`. Host replays also re-read the resulting reference, named states and literal costs. These experiments generated checked trees. Acceptance into an evolving grammar, time to publication and a global minimum remain separate questions.

| Input to the [host pilot](optimizer-panel.py) | SHA-256 |
|---|---|
| 59,442 / 2 | `ad231cd04a0520fdef3894145682e471eb3fb4e775e123515362ebfb69a8f869` |
| 59,420 / 1 | `e98e152735517cb7d57af1cd96c631388374938e31e93f0aa9b7ef54f3ba583b` |

The low pass uses `scope=3` in [adaptive pairs](../../tools/larch3_shared/adaptive_pairs.py), with two releases, width at most 36, debit through eight and at most 24 eligible pair requests per opening. It also visits the existing tiny one-release menu. The wide pass runs separately on debit 9–20 with two releases. The retrospective chain filter requires a nested pair with at most four originals whose flat price exceeds the floor. All arms retain completed tiny exact solves ahead of replacement. The table counts concrete layouts after local deduplication, excluding tiny solves in the two quote columns. Times are wall seconds for a single run including verification if any. Concurrent load varied considerably.

| Debit and producer | Tiny complete / layouts | Pair requests / layouts | Replacement layouts / strict | Host work | Wall s | Best one-off TOTAL / UA |
|---|---:|---:|---:|---:|---:|---:|
| ≤8 ordinary | 618 / 153,305 | 5,845 / 8,714 | — | 57,398,547 | 93.6 | 59,441 / 1 |
| ≤8 plus repair | 618 / 153,305 | 5,845 / 8,714 | 3,256 / 17 | 62,713,279 | 128.6 | 59,441 / 1 |
| 9–20 ordinary | 7 / 4,935 | 2,459 / 3,172 | — | 43,219,661 | 65.9 | 59,442 / 2 retained |
| 9–20 plus repair | 7 / 4,935 | 2,459 / 3,172 | 1,438 / 11 | 45,975,092 | 97.1 | 59,441 / 2 |
| 9–20 chains ordinary | 0 | 633 / 1,074 | — | 39,132,820 | 81.6 | 59,442 / 2 retained |
| 9–20 chains plus repair | 0 | 633 / 1,074 | 372 / 4 | 39,915,639 | 70.9 | 59,441 / 2 |

The original schedule already earns 59,441 / 2 on its first rung via carrier 9,841. Both low arms choose the identical small exact edit at the root on 823. Replacement adds 5,314,732 charged operations in the low arm and 2,755,431 in the wide arm. It skips 3,363 and 1,266 repeated layout quotes respectively. Peak host RSS ranged from 106 to 137 MiB across these jobs, with verification run in a separate process. No interval or replacement work cap intervened. Counters do not include native child CPU time.

**The benefit appears when multiple proposals survive.** [The composition study](optimizer-combine.py) stably orders by most negative local delta, then lowest sum of positive original losses, preserving input order for ties. By default whole carrier subtrees must be disjoint. With `--nested` only the sets of modified production slots (carrier and releases) must be disjoint. A nested move may act inside an intact atom of a larger move. Both rules are heuristics. Interactions through ancestor states remain possible. The script rechecks each local price, installs the boundaries, reassigns the full tree natively, checks the literal and recomputes the full profile recurrence.

| Frozen 59,442 shortlist | Selection rule | Carriers | Verified TOTAL / UA |
|---|---|---:|---:|
| Low ordinary, counting all tiny and pair strict layouts | Distinct slots | 3 | 59,439 / 1 |
| Low ordinary and replacement | Distinct slots | 7 | 59,435 / 1 |
| Wide replacement alone | Disjoint subtrees | 5 | 59,437 / 2 |
| Wide then low, all strict layouts | Distinct slots | 10 | **59,432 / 1** |

The two low portfolios use the same second capture (`low-archive`), retaining all eight strict ordinary and 17 strict replacement layouts. The earlier capture kept the first 16 replacements and only the single best ordinary offer. Combining that truncated archive with the wide pass reached 59,434 / 1. This is a material sensitivity to retention and ordering. The full wide pass improves five carriers, 2,816, 1,058, 15,265, 4,500 and 553. The filter keeps 242 of 619 eligible openings and loses carriers 2,816 and 553 while still paying much of preparation. Carrier 15,265 survives at debit 20. Its two price vectors are −1 on 5,173 alone or −1 on both 5,173 and 9,491 with +1 on 7,328. Two other wide gains overlap lower-debit effects at 1,058 and 9,841. Count actual combined gains before prioritizing the wider pass.

## A stronger starting tree

On `startmat-hamming-one.js9vnYuf/historical-best-graft-source-union/witness.pb` (59,420 / 1), we allowed up to three independent one-row backtraces per promising skeleton. The low pass priced 8,196 ordinary layouts, completed 510 tiny openings and found no ordinary strict layout. Of 2,890 replacement layouts across 1,812 openings, two were strict. The 9–20 pass added 568 eligible openings and 1,120 replacement prices with no gain. The low and wide passes charged 60,507,489 and 44,207,827 host operations, taking 167.9 and 71.5 seconds.

| Carrier | Release nodes | Debit | Seed / resolved original | Actual local deltas |
|---|---|---:|---|---|
| 10,485 | 15,246 and 21,148 | 5 | 1,585 / 19,401 | −1 on 1,585 |
| 7,127 | 11,383 and 16,773 | 7 | 12,004 / 28,257 | −1 on 12,004 |

The first checked tree costs 59,419 / 1. The disjoint composite costs **59,418 / 1** (host witness SHA-256 `bb7654bee040459a36701a4507b55c4b204669495980024506f1e03d68b16e7b`). The independent native control also attains 59,418 with a single loss row. The additional two backtraces are unnecessary here.

## Indexing paths beyond two releases

[The distant-path experiment](optimizer-paths.py) tests a way to avoid a combinatorial expansion of the release menu. For one original let $C_v$ be its minimum inside cost, $M_v$ its inside minimizing mask and $E_h$ the outside mask at host $h$ including UA. Assign each internal vertex a nonnegative charge

$$d_v = C_v - \sum_{u\text{ child of }v} C_u.$$

For any connected set $S$ of opened vertices including its topmost host, the current connector cost after subtracting intact subtree and exterior minima is

$$[M_h\cap E_h=\varnothing] + \sum_{v\in S} d_v.$$

The inside costs telescope. A cost of at least two is necessary before the original can gain a unit by becoming a one-change character. Index each positive inside charge by original, join two charged endpoints through their common ancestor, and also join one endpoint to an ancestor with a positive outside mismatch. Test two-state feasibility on the resulting atoms, then run the same paid repair and reprice all originals. A path is a proposal. This index intentionally misses additional branches, arbitrary superpaths and repeated charges at a single endpoint. It provides no closure guarantee.

Starting at 59,418 / 1, the index considered paths with 3–6 releases, at most 48 atoms and debit at most 40. It identified 2,779 openings (882, 725, 626 and 546 at successive lengths). Two-state feasibility retained 2,731 and preparation admitted 2,429. The run cost 70,458,009 host operations and 265.1 seconds. It skipped 24,377 duplicate layouts, scored 30,199 fully and found seven strict layouts with no cap reached.

The seven hits concentrate in two regions. The four-release opening at carrier 17,152 has debit 19. Resolving 1,821 protects a gain of one on 27,638. At carrier 39,841, also four releases, debit five, the first winning repair gains one each on 715 and 29,402 while losing one on 27,638. Another gains two on 29,402 with the same loss. The remaining four hits are supersets at 37,219 and 33,741 with an extra loss of two on 21,618. This pattern suggests suppressing repeated superpaths after finding a cheaper strict realization, provided the scheduler retains some exploration because the longer paths change the price vector.

Both selection rules chose carriers 17,152 and 39,841. The first gain and second loss on 27,638 cancel in the projection. Native assignment reduced the raw emitted labeling from 59,460 to **59,416 / 1**. Host checks confirmed all 33,039 names, the reference and the score. Both runs produced the same witness SHA-256 `14c7e2dbd85cc4f3e357a8b3cc5a4c49e2b8ac90e01b14f496c61721b8bd3e98` in `host/record-far/verify/witness.pb` below the run archive. The default composition and verification stage took 103.8 seconds. These are exploratory upper bounds on a previously examined dataset. The path index and extra resolution budget still need matched ordinary and fresh-owner controls before changing the schedule.

## Historical controls

[Calibration](optimizer-calibration.py) regraded all 74 menus on the archived mask and outside tables. With single seeds, direct and restored candidates from original 135 reproduce the d4 early carrier 1,010 gain. Original 852 gives a different tied win. Both are available from the previously paid set. The stored d4 labeling originally cost 14,802, so the matched target here is 14,512 against reassignment at 14,513. This historical five-release opening lies outside the two-release pilot. Startmat carrier 9,398 requires paying for original 5,812. Its −4 local change reaches 59,926 versus 59,928 in the old menu. None of the 38 late menus improves. These are local grades. See [the earlier named and UA replay](verify_repairs.py) for binding the two stored shapes.

All 22 completed reference scopes match the saved best price, including direct carrier 8,700, restored carrier 4,121 and resolved carrier 15,265. One additional reference is capped and remains open. This comparison checks the constructor on historical controls. Rates of success on unseen owners are unknown.

## Reproduction

Run at repository root with a free CPU number. A new output directory is required. The host policy is opt-in. The original controller and schedule remain unchanged. The search meter is separate from the independent native verification lease. Scripts write research records without altering the inputs.

```bash
results=../ogi-phylo-results
binary="$results/topology-certify.lD1gEaw1/release/larch3"
frozen="$results/masked-pair-first/startmat/late-wide/verified/winner.pb"
strong="$results/startmat-hamming-one.js9vnYuf/historical-best-graft-source-union/witness.pb"
cpu=12
out=$(mktemp -d)
taskset -c "$cpu" python3 -B tests/grammar_spectral/test_repair.py
taskset -c "$cpu" python3 -B docs/atg/optimizer-calibration.py
for arm in baseline low-ordinary low-repairs low-archive wide-ordinary wide-repairs chains-ordinary chains-repairs
do
  taskset -c "$cpu" python3 -B docs/atg/optimizer-panel.py "$binary" "$frozen" "$out/$arm" "$arm" --cpu "$cpu"
done
compose_replacements() {
  name=$1
  shift
  taskset -c "$cpu" python3 -B docs/atg/optimizer-combine.py "$binary" "$out/$name" --cpu "$cpu" --seconds 600 "$@"
}
for shortlist in paid all
do
  compose_replacements low-combined-"$shortlist" "$out/low-archive/PRODUCER.json" --nested --portfolio "$shortlist"
done
compose_replacements wide-combined "$out/wide-repairs/PRODUCER.json"
compose_replacements combined-all "$out"/{wide-repairs,low-archive}/PRODUCER.json --nested --portfolio all
taskset -c "$cpu" python3 -B docs/atg/optimizer-panel.py "$binary" "$strong" "$out/record-low" low-repairs --cpu "$cpu" --loss-rows 3
taskset -c "$cpu" python3 -B docs/atg/optimizer-panel.py "$binary" "$strong" "$out/record-extra" wide-repairs --cpu "$cpu" --loss-rows 3
compose_replacements record-combined "$out/record-low/PRODUCER.json"
taskset -c "$cpu" python3 -B docs/atg/optimizer-paths.py "$out/record-combined/verify/witness.pb" "$out/record-paths" --seconds 900
compose_replacements record-far "$out/record-paths/PRODUCER.json"
compose_replacements record-far-nested "$out/record-paths/PRODUCER.json" --nested
```

The run snapshots are under `../ogi-phylo-results/atg-native.BSPHH5Oj/host/`. Raw receipts retain the absolute paths used during temporary execution. Each subdirectory preserves those files relative to the run root and their SHA-256 digests in the receipts. Use new paths when rerunning. The early receipts predate adding a separate archive-truncation flag and per-level replacement status. They retain the strict and open counts used above.
