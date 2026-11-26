# Ordinary sampled optimization, radius growth and neutral pulses

Ordinary minimum-record, unweighted whole-tree automatic optimization with `K=1` uses productive strict SPR passes by default: sample a current tree, optimize it, and add its verified endpoint to the retained merger. Explicit `K>1` retention, weighted, ALL, anchored-fragment, checkpoint and fanout policies keep their own output contracts.

The automatic route's supported scope is complete donors with a concrete A/C/G/T reference and singleton allowed observations. Its guard validates retained CURRENT before local sampling and assignment. Merger snapshots may already have converted broader mutation records to single alleles, so this guard cannot establish preservation or automatic refusal of original ambiguous donors; those inputs are outside this route's qualified scope.

The controls below configure the ordinary automatic route and productive `spr_checkpoint` calls. Checkpoints default to prefix selection. Select `--spr-engine grammar` or use `--spr-scoring index --spr-numeric-source on --spr-optimizer productive` for the radius engine. The automatic route sets up its required indexed numeric kernel directly. Both remain strict with `--spr-neutral-pulses 0`, the default. Automatic calls retain their authored outer radius stages even when `--spr-max-radius` is zero.

| Flag | Meaning | Default |
| --- | --- | --- |
| `--spr-engine radius\|grammar` | Select the topology commit engine for productive SPR. `grammar` builds checked local production replacements on the current TREE. | `radius` |
| `--spr-optimizer-commits N` | Maximum total strict plus neutral SPR edits in each automatic productive tree. A checkpoint's authored `retain(COMMITS,...)` remains authoritative. | `1000` |
| `--spr-optimizer-time-ms N` | Soft scan-time budget for each automatic productive tree; zero disables it. A checkpoint's authored `scan(...,MS)` remains authoritative. | `0` |
| `--spr-max-radius N` | Automatic: a positive value further caps the authored radius ladder; zero adds no ceiling. Checkpoint: positive enables bounded inner growth and zero fixes the initial radius. A positive ceiling must be at least the initial radius. | `0` |
| `--spr-wide-regions on\|off` | Enable optional region bounds for wider-radius productive search, using additional scoring metadata. | `off` |
| `--spr-normalize-zero on\|off` | Remove eligible zero-change internal edges initially, after ordinary strict passes, and when a pulse completes. | `off` |
| `--spr-neutral-pulses N` | Maximum number of seeded pulses; zero disables them. | `0` |
| `--spr-neutral-steps N` | Maximum accepted equal-TOTAL edits in each pulse. | `1` |
| `--spr-neutral-pairs N` | One cumulative pair allowance across all pulses, also charged to the global pair allowance. | `1000000` |
| `--spr-neutral-seed N` | Seed for bounded source sampling and equal-TOTAL selection; every uint64 value, including zero, is valid. | `2718` |
| `--spr-neutral-cohort-reuse on\|off` | Reuse remaining representatives from an eligible complete cohort after its first choice; changes the seeded trajectory. | `off` |
| `--spr-progress-every N` | Best-effort stderr after every Nth accepted SPR edit; zero disables it. | `0` |

Within one productive tree, radius grows by bounded doubling up to its ceiling. Once the first pulse starts, that owner's radius stays fixed. A pulse permits equal-TOTAL edits and prefers a strict gain when found; a strict gain returns to a full strict scan when its cumulative allowances remain. Source sampling and per-source representatives are seeded, bounded choices: they are not a uniform sample of all neutral SPR pairs or trees, and finishing a pulse is not exhaustive neighborhood coverage.

`--spr-neutral-cohort-reuse on` applies only to complete cohorts that hit no limit. It keeps the first winner/draw, then tries other found representatives at most once in ascending cohort index order. Those extra attempts make no new source searches or random draws, but every move must pass fresh exact TOTAL/UA revalidation against the current tree. A strict gain immediately returns to full strict scanning. All limits remain active; this policy is not uniform over neutral pairs. The example below leaves reuse off.

Use finite counts; step and pair limits must be positive. Strict and neutral SPR edits share `retain(COMMITS,...)`, source visits, pairs, passes, numerical work, publication work and time limits. Phase switches and radius growth do not refill them. `committed_moves` counts both kinds; `strict_improvements` and `neutral_commits` separate them. `neutral_escapes` counts escape events after neutral exploration, not score points. `neutral_cohort_reuse_attempts` counts reuse attempts after cap checks; `neutral_cohort_reuse_commits` counts successful commits, including strict gains. Both are zero when reuse is off. The UA sequence remains fixed, but its outgoing edge cost contributes to TOTAL and can change during an equal-TOTAL edit. Read the actual `ua_score` and final verified scores.

A finite pulse, pair, pass, commit or time stop leaves further exploration incomplete. A radius ceiling bounds the searched domain; reaching it does not establish global convergence. Read `optimizer_stop`, `optimizer_completed`, `converged` and the explicit `*_limit_reached` fields together. A completed current strict full no-gain pass supports a local plateau only. A bounded run can still publish a verified final endpoint; check `published` and `verified`. A soft `MS` budget is cooperative, not an end-to-end deadline for loading, final verification or file I/O.

## Productive grammar engine

Select `--spr-engine grammar` for productive checkpoint search or compatible automatic sample, optimize and merge. For a checkpoint, this flag enables productive indexed sparse numeric-source scoring. The grammar engine compiles each selected rooted SPR proposal into removed child productions and their replacements on the current concrete TREE. It keeps the reference boundary, intact subtrees and unchanged productions. The topology transaction uses the existing exact scorer, promoted index, stable working slots, and independently verified output publication. The automatic route ingests the verified endpoint into its retained merger.

Use the same `--spr-neutral-*` controls with either engine. Grammar mode admits real equal-TOTAL production edits during seeded pulses and uses the same strict return and shared budgets. The response identifies the edit engine and counts grammar trials, committed grammar rewrites, and the neutral subset. The mode applies to the productive minimum-record whole-tree route and its edge-placement domain. Prefix search and legacy authored `drift(...)` require their own engines. Keep time fences disabled for deterministic trajectory comparison; enable identical fences and limits for elapsed-time comparisons.

Use `--grammar-union-trace DIR` to retain the ordinary loop's grammar edits,
additive union provenance and verified chart traceback. See the
[capture and replay guide](docs/GRAMMAR-UNION.md).

## Automatic sample, optimize and merge

The ordinary automatic route reuses its freshly sampled, verified concrete tree as the productive source. It does not take another sample or advance the sampling RNG to initialize optimization. Neutral seeds are keyed by the configured seed and logical sample ID. The coordinator processes sampled trees in order and shares the configured worker group with each inner optimizer; it does not create a worker pool per outer tree.

Limits accumulate across strict scans, radius changes and neutral pulses within one productive tree. A fresh sample or configured refresh starts a new finite owner; outer sample counts, iteration counts and refresh bounds remain separate. The sampled objective used for outer patience remains distinct from the optimizer's initial/final TOTAL and actual UA cost. A verified endpoint is ingested after its baseline in the existing order, including an equal-TOTAL endpoint with real neutral edits. Public merger additions made before a later failure remain visible; private progress alone is not a merger addition.

Authored automatic commands start at radius 2; typed calls may use another positive finite initial radius. Each fresh tree gets one productive call with lookahead through the remaining authored radius doublings, under the same cumulative limits. The `STAGES` bound, twice the original sampled tree's depth and a positive `--spr-max-radius` bound further doublings; the declared initial radius is still searched. This applies with either refresh setting. With refresh enabled, a topology change can admit the next bounded fresh generation from CURRENT at its next outer initial radius and logical sample IDs. That generation may revisit radii searched on an earlier tree. This is productive scheduling, not a promise of the old trajectory. A no-change result or budget stop alone does not prove the radius bound was exhausted: inspect the native row's convergence and effective radius. The checkpoint command has no automatic outer ladder.

Existing authored `drift(...)` commands retain their uniform/weighted WALK selection, checkpoint and fanout behavior. They do not silently become the new per-source policy or nest an outer WALK around productive pulses. To use the new inner pulses in the ordinary automatic route, keep the ordinary command and explicitly set `--spr-neutral-*`. Its seeded per-source sampling has the nonuniform limitations described above.

Responses distinguish the request from actual work: `productive_attempted` records entry to this route; `productive_commits`, `productive_strict_improvements` and `productive_neutral_commits` summarize its actual edits. Saved status retains cumulative usage across chunks. `last_productive_rowN_*` describes the last entered generation only, including its actual sample ID, neutral seed, initial/final TOTAL and UA, native stop and verified publication. `productive_completed` means the bounded loop phase finished; the row's `completed`, `converged` and `stop` fields determine whether its inner search reached a strict plateau. Weighted and other specialized work do not acquire productive credit.

For example, this finite strict loop imports an original MAT, optimizes one sampled tree, merges its endpoint, and publishes the accumulated DAG:

```text
load_usher(source,"original.mat.pb.gz","reference.fa");
merger_begin(builder,source);
merger_optimize(builder,2718,0,1,sampling(minimum,134217728,134217728),rounds(1,1,1,100000,1));
merger_publish(result,builder);
save(result,"merged.native.pb");
```

```sh
larch3 --script loop.l3 --script-mode submission --workers 4 \
  --spr-optimizer-passes 8 --spr-optimizer-commits 128 \
  --spr-source-visits 100000 --spr-pairs 100000 \
  --max-search-nodes 200000 --max-search-leaves 100000
```

This is an illustrative bounded configuration, not a tuning recommendation. It needs no checkpoint-selection flag. To permit neutral pulses, explicitly add the desired finite `--spr-neutral-*` settings; the default remains strict. Specialized collection, novelty-weighted, anchored and fanout/checkpoint commands retain their requested alternatives, boundaries and ingestion cadence rather than being replaced by a single ordinary endpoint.

## Standalone owned checkpoint

The following is an illustrative finite configuration, not a tuning recommendation. Put the original MAT and its exact reference in the working directory and create `drift.l3`:

```text
load_usher(source,"original.mat.pb.gz","reference.fa");
spr_checkpoint(result,source,scan(2,100000000,256,1),retain(4096,0,0));
drop(source);
save(result,"result.native.pb");
```

Run the same `larch3` build with:

```sh
larch3 --script drift.l3 --script-mode submission --workers 4 \
  --spr-scoring index --spr-numeric-source on --spr-optimizer productive \
  --fitch-genome-access stream-events --fitch-emission journal \
  --spr-optimizer-passes 32 --spr-source-batch 512 \
  --spr-source-visits 1000000 --spr-pairs 100000000 \
  --spr-max-radius 4 --spr-wide-regions on \
  --spr-neutral-pulses 2 --spr-neutral-steps 4 \
  --spr-neutral-pairs 1000000 --spr-neutral-seed 2718 \
  --spr-numeric-work 10000000000 --score-bytes 1073741824 \
  --max-search-nodes 200000 --max-search-leaves 100000 \
  --max-active-sites 30000 --max-node-site-work 20000000000 \
  --spr-progress-every 100
```

`load_usher` reads the original MAT directly, with automatic gzip detection and an explicit raw or single-record FASTA reference; no native conversion/save/reload stage is needed. This example starts at radius 2, permits growth to 4, and caps accepted SPR edits at 4096. `MS=0` disables soft time here; declared counter/work limits remain finite. Use a fresh output path because `save` does not overwrite an existing file. Keep input bytes, build, worker count, seed, policy flags and limits fixed when comparing runs; adding a wall-time budget can change the stopped prefix.

Progress lines describe private accepted commits, including commits before a possible later failure. Ordinals start again for each productive tree; they are not whole-loop totals or owned checkpoints. The standalone checkpoint operation keeps one working/index lifecycle and creates one independently owned, verified final graph. `save` serializes that graph once. Optional checkpoint capture uses `--spr-publication-prefix`, `--spr-publication-bytes` and `--spr-publication-count` together. It runs only after final named checkpoint publication; it does not capture every private move or automatic merger addition. Enabling it as well as `save` adds another serialization. Include loading, progress, final materialization/verification and chosen output I/O in end-to-end timings. `capture_ns` is reported separately and is outside native `optimizer_total_ns`.
