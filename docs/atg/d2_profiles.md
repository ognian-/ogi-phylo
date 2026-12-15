# Reusing numerical profiles across grammar generations

[Native driver](d2_profiles.cpp) · [Session replay](d2_profiles.py) · [Independent check](d2_profiles_check.py) · [Raw measurements](../../../ogi-phylo-results/atg-d2.oLQh8lMS/profiles/)

**Keep the cross-request cache optional.** A fresh bank for each request already captures repeated subtrees within the signed menu. Retaining those rows across requests helps most when the grammar changes around the same literal. First-use and rebinding costs matter when a search produces a different literal every time.

## What changed

Replay the first exact Source and attaining witness at each recorded generation. Every adjacent Source differs in file contents. The input pins fix the original observations, score and actual UA. These are historical snapshots from older search runs. We issue a new request on each snapshot in ledger order, even where a live controller might skip a request. No new proposal feeds the next snapshot. One process owns the numerical bank for the session and rebuilds all other request state after each call.

| Historical sequence | Requests | Source and witness changed | Only Source changed | First and last TOTAL |
|---|---:|---:|---:|---:|
| [d1](../../../ogi-phylo-results/same-tree-drift-qualification.lvUGGl18/suite-v2/d1/larch/run/LEDGER.jsonl) | 11 | 2 | 8 | 12,533 → 11,870 |
| [d4](../../../ogi-phylo-results/same-tree-drift-qualification.lvUGGl18/suite-v2/d4/larch/run/LEDGER.jsonl) | 11 | 1 | 9 | 14,513 → 14,229 |
| [Startmat](../../../ogi-phylo-results/startmat-deep-streaming.H0QRZ4ZW/stream/work/LEDGER.jsonl) | 7 | 6 | 0 | 59,557 → 59,440 |

The first request starts empty in each case. Changes compare consecutive SHA-256 digests. The two d-series sequences come from the same-tree drift panel. The Startmat sequence comes from deep streaming. These are three trajectories with repeated observations and correlated proposals.

## How much work moved

Each table entry covers the entire session, with the three numbers in **direct / fresh bank / persistent bank** order. Direct reconstructs every numerical profile. Fresh creates a bank for one request. Persistent also reuses completed rows across snapshots. All arms use the same signed order, four-contact ceiling, 16 layout prices per request and cutoff one below the exact historical witness. Every selected winner is independently reassigned and verified by the native whole-tree path.

| Case | Pricing work, millions | Whole-request work, millions | CPU seconds | Wall seconds |
|---|---:|---:|---:|---:|
| d1 | 62.49 / 11.26 / 4.82 | 239.70 / 188.47 / 182.03 | 7.98 / 6.29 / 6.55 | 8.20 / 6.30 / 6.96 |
| d4 | 61.95 / 11.50 / 6.23 | 357.02 / 306.57 / 301.30 | 7.33 / 5.49 / 5.19 | 7.43 / 5.49 / 5.20 |
| Startmat | 95.12 / 43.01 / 45.42 | 11,540.74 / 11,488.62 / 11,491.03 | 145.78 / 119.15 / 197.08 | 145.79 / 119.15 / 197.12 |

Use [work counters](../../../ogi-phylo-results/atg-d2.oLQh8lMS/profiles/summary.tsv) for deterministic comparisons. Each unit measures a charged operation and operations differ in CPU cost. Process CPU and elapsed seconds cover the entire call including file intake, nomination, pricing, assignment, checking and output. They exclude driver startup and the separate replay checks. Timed runs of one case use the same pinned CPU. d1 and d4 rotate the three arms over three sessions each and use medians of session sums. Startmat has one run per arm. The host was shared. The first d1 run had substantial CPU contention and the CPU frequency sampled during persistent Startmat pricing fell to 399 MHz. Timing differences here cannot establish a speed advantage.

### Distinguish changed literals from changed grammars

The two d1 witness changes saved 20,377 and cost 58,125 additional units respectively with persistence compared with a fresh bank. The one d4 witness change cost an additional 97,687 units. Later d4 requests on the same witness each saved 617,765. An earlier row can match even when a new neighboring choice changes the rest of the derivation. A changed Source can also change the menu when the witness stays fixed.

On Startmat the bank found **896,343 hits from earlier requests**. Excluding the cost of matching tips, reuse saved 2,638,135 work units against fresh pricing. But populating and matching the exact basis cost 5,047,778 units, leaving 2,409,643 extra units overall. Five of six witness transitions cost more even after the initial population. At the 59,495 → 59,448 transition, earlier-row hits fell from 185,676 to 45,775.

Whole-request work changed much less than pricing. Direct pricing accounted for just 0.82% of Startmat's charged work. On d1 and d4 persistence reduced pricing work by 57% and 46% relative to a fresh bank, yet saved only 3.4% and 1.7% across the whole request. Timing did not consistently favor persistence.

A practical next experiment would measure reuse of immutable, validated observation data and unchanged literal profiles alongside numerical bank reuse. Charge any rebinding and comparison work. Rebuild source-specific proposal rights, eligibility and exterior context on every changed grammar. A numerical hit never establishes a physical derivation, a donor right or a topology bound.

The [one-layout control](../../../ogi-phylo-results/atg-d2.oLQh8lMS/profiles/audit/one/summary.tsv) priced just the first trial at generations 0, 1 and 2 of d1 and d4. Persistence saved 110,833 units over direct evaluation on d1 and cost an extra 110,365 on d4. The small combined difference conceals opposite effects on these two datasets.

## Correctness and limits

A persistent profile is keyed by the fixed reference and ordered child messages. Full sparse tip genotypes can share a numerical key across named samples. Every occurrence votes separately, and every layout must still cover the actual named leaves. A few coordinates index a bucket. Full equality decides reuse. The owner checks the complete multiset, including multiplicity, at each new binding.

The bank comparison includes a separate check-mode session recomputing each price directly. We compare every trial's identities and TOTAL/UA, the winning index, the full advisory trace after removing instrumentation and pricing policy, and the SHA-256 of the entire serialized winning tree. The 29 winners all cost more than the starting tree, by 56 or 148 changes on d1, 109 or 119 on d4, and 14 on Startmat. This test measures repeated pricing of those proposals. It provides no evidence of improved search endpoints or stronger global bounds.

The [second checker](d2_profiles_check.py) independently decoded the retained winners, verified named observations, read actual TOTAL and UA from their edges and recomputed the optimum for each distinct winning file with the sparse Python scorer. All [29 records](../../../ogi-phylo-results/atg-d2.oLQh8lMS/profiles/audit/scores.tsv) passed, representing 12 distinct files.

With a [5 MiB budget](../../../ogi-phylo-results/atg-d2.oLQh8lMS/profiles/audit/pressure.tsv), d1 generation zero fit. At generation one, 224 hits on earlier rows preceded storage exhaustion. The bank reset and the caller used direct evaluation on 14 of 16 trials. Generation two started empty and rebuilt the bank. All three winning files and semantic traces matched direct evaluation.

With just 1 KiB available both d1 requests fell back to direct evaluation on all 32 layouts. A separate one-unit stop before intake published nothing. Retrying the same generation reused 1,505 earlier rows. Switching from d1 to d4 and back reset the bank on both changes with zero earlier-row hits.

Both bank policies allow 64 MiB in ordinary sessions. The persistent provider is reserved separately from scratch within a two-GiB request allowance. Its peak charges were 13.16 MiB on d1, 5.23 MiB on d4 and 16.72 MiB on Startmat. Request scratch peaks are recorded separately. Neither measures process RSS. Each ordinary request has a ten-billion-unit work allowance. This deliberately isolates complete menu costs from early stopping.

## Reproduce

From the checkout, use a public Release build with a compile database and the sibling results archive. Supply two available logical CPUs in place of 10 and 12. The script links a standalone driver without rebuilding the project.

```bash
OUT=$(mktemp -d)
python3 -B docs/atg/d2_profiles.py --build build --out "$OUT" --cpus 10,12 --startmat-rounds 1
python3 -B docs/atg/d2_profiles_check.py "$OUT" --cpu 10
```

For a single priced layout use `--cases d1 --rounds 1 --trials 1` with a fresh output directory. The native driver accepts a pricing method, persistent byte capacity (zero disables persistence), layout limit and any number of six-argument requests. Each request supplies Source, incumbent, generation, inclusive cutoff, work limit and a fresh output prefix. The archive retains [build and binary pins](../../../ogi-phylo-results/atg-d2.oLQh8lMS/profiles/build.json), [input hashes](../../../ogi-phylo-results/atg-d2.oLQh8lMS/profiles/inputs.tsv), [per-call data](../../../ogi-phylo-results/atg-d2.oLQh8lMS/profiles/runs.tsv), all price traces and one copy of each direct output. An updated build may charge different work.
