# Ordinary SPR radius growth and neutral pulses

These controls opt into bounded exploration around a strict SPR plateau. The CLI still defaults to `--spr-optimizer prefix`. Productive search remains strict with `--spr-neutral-pulses 0` and `--spr-max-radius 0`, both defaults. Use ordinary concrete A/C/G/T inputs; the productive optimizer does not silently narrow broader observations.

Enable `--spr-scoring index --spr-numeric-source on --spr-optimizer productive`, then choose the additional controls explicitly:

| Flag | Meaning | Default |
| --- | --- | --- |
| `--spr-max-radius N` | Bounded radius growth at strict full-pass plateaus, before the first pulse; zero fixes the initial radius. A positive ceiling must be at least the initial radius. | `0` |
| `--spr-wide-regions on\|off` | Enable optional region bounds for wider-radius productive search, using additional scoring metadata. | `off` |
| `--spr-normalize-zero on\|off` | Remove eligible zero-change internal edges initially, after ordinary strict passes, and when a pulse completes. | `off` |
| `--spr-neutral-pulses N` | Maximum number of seeded pulses; zero disables them. | `0` |
| `--spr-neutral-steps N` | Maximum accepted equal-TOTAL edits in each pulse. | `1` |
| `--spr-neutral-pairs N` | One cumulative pair allowance across all pulses, also charged to the global pair allowance. | `1000000` |
| `--spr-neutral-seed N` | Seed for bounded source sampling and equal-TOTAL selection; every uint64 value, including zero, is valid. | `2718` |
| `--spr-neutral-cohort-reuse on\|off` | Reuse remaining representatives from an eligible complete cohort after its first choice; changes the seeded trajectory. | `off` |
| `--spr-progress-every N` | Best-effort stderr after every Nth accepted SPR edit; zero disables it. | `0` |

Radius grows by bounded doubling up to the ceiling. Once the first pulse starts, the radius stays fixed for the rest of the call. A pulse permits equal-TOTAL edits and prefers a strict gain when found; a strict gain returns to a full strict scan when global allowances remain. Source sampling and per-source representatives are seeded, bounded choices: they are not a uniform sample of all neutral SPR pairs or trees, and finishing a pulse is not exhaustive neighborhood coverage.

`--spr-neutral-cohort-reuse on` applies only to complete cohorts that hit no limit. It keeps the first winner/draw, then tries other found representatives at most once in ascending cohort index order. Those extra attempts make no new source searches or random draws, but every move must pass fresh exact TOTAL/UA revalidation against the current tree. A strict gain immediately returns to full strict scanning. All limits remain active; this policy is not uniform over neutral pairs. The example below leaves reuse off.

Use finite counts; step and pair limits must be positive. Strict and neutral SPR edits share `retain(COMMITS,...)`, source visits, pairs, passes, numerical work, publication work and time limits. Phase switches and radius growth do not refill them. `committed_moves` counts both kinds; `strict_improvements` and `neutral_commits` separate them. `neutral_escapes` counts escape events after neutral exploration, not score points. `neutral_cohort_reuse_attempts` counts reuse attempts after cap checks; `neutral_cohort_reuse_commits` counts successful commits, including strict gains. Both are zero when reuse is off. The UA sequence remains fixed, but its outgoing edge cost contributes to TOTAL and can change during an equal-TOTAL edit. Read the actual `ua_score` and final verified scores.

A finite pulse, pair, pass, commit or time stop leaves further exploration incomplete. A radius ceiling bounds the searched domain; reaching it does not establish global convergence. Read `optimizer_stop`, `optimizer_completed`, `converged` and the explicit `*_limit_reached` fields together. A completed current strict full no-gain pass supports a local plateau only. A bounded run can still publish a verified final endpoint; check `published` and `verified`. A soft `MS` budget is cooperative, not an end-to-end deadline for loading, final verification or file I/O.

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

Progress lines describe private accepted commits, including commits before a possible later failure. They are not owned checkpoints. The operation keeps one working/index lifecycle and creates one independently owned, verified final graph. `save` serializes that graph once. Optional capture uses `--spr-publication-prefix`, `--spr-publication-bytes` and `--spr-publication-count` together. It also runs only after final owned publication; enabling it as well as `save` adds another serialization. Include loading, progress, final materialization/verification and chosen output I/O in end-to-end timings. `capture_ns` is reported separately and is outside native `optimizer_total_ns`.
