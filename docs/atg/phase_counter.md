# Pricing shared projections against integer points

The [integer ceilings](next_conflict_residue.md) identify specific site-excess vectors satisfying every inequality in three saved proof recipes at their current lower endpoints. An additional constraint must rule out such a vector before the expanded proof system can improve its endpoint. The converse fails. There can be many alternative vectors, and some may satisfy a large family of new constraints simultaneously.

## Native mode

```sh
larch3 joint --widen-counter SOURCE RECEIPT OUTPUT WIDTH GROUPS ROUNDS WORK BYTES MILLIS \
    [WITNESS] [--panels TIPS COUNT] --points FILE
```

All prior receipt, work, verification, output and optional witness rules follow [conflict widening](next_conflicts.md). The point file is advisory. Provide ASCII whitespace-separated unsigned decimal values, with spaces, tabs, LF and CR accepted. The first three fields are `POINTS1 COUNT SITES`. Supply COUNT complete rows, each giving the excess over the distinct-state floor in the original site order, including invariant sites. The first number corresponds to receipt site one. Each coordinate may be 0 through 4,294,967,295. COUNT is 1 through 64. SITES must match the verified source. The file limit is 64 MiB. Duplicate rows act as repeated votes.

A point does not have to explain any tree or satisfy any old row. Deliberately shuffled vectors are useful controls. The solver checks file dimensions, never uses a point to reduce a score or grant a proof, and stores no points inside a certificate. Only independently verified improvement of the previous integer lower bound yields a new v5 receipt. Keep the original file on any stop or tie.

## Computation

1. Replay the original proof and restore the ordinary inequalities. Carry forward the verified recipe, including required zero-mass ingredients. Keep the existing incidence and rounded-cut discovery pass. The point-guided portion steers the shared projections. A site vector alone does not price all occurrence variables.
2. Run two waves per round. Each starts from a point with the fewest positive hits. Use its coordinates with weight 0.8, plus 0.2 times a mean over all points with weights proportional to 1/(1+hits), limiting each coordinate in the mean to two. Let a unit coordinate enter the pair sampler even when its sample price would reach one. This can uncover a violated triangle at (0,0,1).
3. Generate incompatible pairs, rounded triangles and weighted common-shape projections at those prices. The two waves together use the same default shape panel caps as conflict widening. Each wave allows 256 direct pairs and 256 triangles. New rank witnesses on identical integer shape rows share a catalog entry. Triangle legs can reuse prior primitives.
4. For a row with support weights $a$ and debit $h$, set one bit per input point where $h-a^T x>0$. Compute the inequality in unsigned 64-bit arithmetic on the original integer vectors. The largest dot product has at most 64 factors, each bounded by 65,535 times the maximum coordinate. Hints about search order and clipping never enter this comparison.
5. Choose up to 96 rows per wave. First maximize the count of previously unhit points, then weight the hit set by 1/(1+hits). Multiply that weight by
   $$
   \frac{\lVert a\rVert_\infty + E[(h-a^Tx)_+] + (h-a^Ty)_+}
        {\lVert a\rVert_\infty + (a^Ty-h)_+},
   $$
   with uniform expectation over input points and current LP site prices $y$. Floating estimates only order nominations. The second wave can reuse leftover first-wave candidates. A projected row without hits enters only as a necessary triangle ingredient.
6. Rebuild coefficients and shape debits independently on the original input. Joint repacking and modular DP evaluate the entire expanded bank. A subset of the new projections may survive in the strongest proof. The final replay uses only ordinary certificate bytes and the original source and witness.

The [kernel](../../src/topology_certify_counter.cpp) records both search and verification diagnostics. `point_offers` counts newly considered rows after alias removal, `point_hits` those with a nonempty mask, and `point_kept` the newly inserted rows with positive hits, including qualifying triangle ingredients. `point_covered` counts the union of admitted hit sets. `point_single` is the maximum individual coverage among them. `point_bundles` counts waves increasing union coverage past the best individual coverage so far. The catalog is reconstructed at each round. The hit totals persist through the call. None of these diagnostics counts proof credit. `conflict_pairs` and `conflict_triangles` count generated candidates before point filtering in this mode.

A [two-triangle test](../../tests/topology_certify/counter.cpp) gives each point excess only on one triangle. No individual row hits both points. The pair of disjoint cuts covers both and reaches a verified packing of ten. It also checks duplicate suppression and rollback on meter stops. The [CLI tests](../../tests/topology_certify/counter_cli.py) include a four-triangle case attaining 20 from 16, malformed point records, verification after deleting the hint file, and rejection of altered receipts.

## What survives a first round?

For d1, d3 and d4, the [trace study](phase_counter_trace.py) starts at the preceding record on each dataset. A scratch relink adds read-only logging to the native separator. It runs one round of width 16 and up to 24,000 incidence groups. It records every distinct projection and rounded triangle before filtering, then each new row admitted to the repacking bank. Admission may include zero-mass triangle legs. The final receipt can omit any of these rows. The trace is an exploratory diagnostic and grants no proof credit.

We compare prices from 16 integer points with prices from a common permutation of their active site coordinates. The permutation need not satisfy the saved rows. Evaluation always uses the same true 16 points and a disjoint set of 16 held points from the same orbit. For each stage and arm take the matrix of violations divided by the largest coefficient in each row. Solve the [finite maximin problem](adapt_separate_trial.py) on the true training points, then measure that same mixture's worst margin on held points. A third panel consists of 16 [restored vectors](phase_records_restored.py) satisfying all ordinary and archived hybrid rows. Neither held nor restored columns affect the mixture. The offline mixture evaluates nomination quality separately from the native ranking used to admit rows. The last three columns report its worst normalized margins using admitted rows.

| Case | Search prices | Offered | Admitted | Training | Held | Restored |
|---|---|---:|---:|---:|---:|---:|
| d1 | Points | 3,384 | 482 | 2 | 1 | 0 |
| d1 | Permuted | 3,544 | 377 | 2 | 2 | 1 |
| d3 | Points | 1,973 | 382 | 2006/1889 | −1505/3778 | −1436/1889 |
| d3 | Permuted | 2,152 | 389 | 1 | 1 | 0 |
| d4 | Points | 2,080 | 351 | 15/13 | 0 | −67/39 |
| d4 | Permuted | 2,573 | 352 | 1 | 1 | −1 |

Every union covered all 16 training, all 16 held and all 16 restored vectors. This indicator saturated even with permuted prices. The [full table](../../../ogi-phylo-results/atg-directed.LnrCh2No/counter/trial/summary-restored.tsv) shows a further warning on d1. The best mixture over **all** proposed rows improved the training margin to 3333/1027 and reduced the held margin to −251/79. Selecting many complementary rows can overfit a small sample. A hit from some row on each point does not imply a common mixture with uniformly positive margin.

The independent checker re-evaluated every proposed primitive with a Sankoff table and verified its mask using exact integer arithmetic. The [survivor diagnostic](phase_counter_survivors.py) also checks the three pair premises of every triangle. We took the union of the proposed rows from both price arms and added them to the stored hybrid inequalities and the full ordinary weight, bridge and clause banks. This diagnostic omits newly proposed incidence rows and mixed cuts. It asks only about what further reasoning from these particular rows could establish.

| Case | Saved endpoint | Hybrid rows | Ordinary rows | Distinct proposals | Combined | Rows violated by the first restored point, trained / permuted |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 11,006 | 463 | 11,628 | 6,821 | 18,912 | 2,519 / 2,646 |
| d3 | 7,934 | 557 | 4,794 | 3,969 | 9,320 | 1,659 / 1,742 |
| d4 | 11,043 | 407 | 3,464 | 4,599 | 8,470 | 1,646 / 1,990 |

All six first-round runs retained their starting bound. A feasibility search for replacement integer points at those endpoints timed out on every expanded system. The solver target was 24 seconds. On d4 a repeat used a separate process with a 39-second wall limit after the solver exceeded its requested limit. A [second trial](../../../ogi-phylo-results/atg-directed.LnrCh2No/counter/long.gDgdLmWY) ran three independent single-threaded solves on the identical expanded systems with a 120-second target. None produced a witness. HiGHS reported timeouts on d3 and d4, while d1 reached the 135-second process limit. The `survives` field indicates whether a checked witness was obtained. All three expanded ceilings remain unresolved. Rechecking an empty result only verifies the archived row counts and the exclusions of the preceding witnesses.

The key next comparison is conditional on the entire current inequality bank. Re-solve for alternative low-cost points after each successful separation, retaining diverse solutions from distinct tight faces. Compare candidate rows by their effect on the best attainable packing and modular remainder after joint reoptimization. Require transfer across independently generated faces before relying on these margins to prioritize the next round.

## Reproduction

Run from the repository root with the archived point panels and Python research dependencies available.

```sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
Q=../ogi-phylo-results/atg-directed.LnrCh2No
P=/tmp/larch-ab/public
ctest --test-dir "$P" -R 'TopologyCertify_counter|TopologyCertify_CounterCLI' --output-on-failure
python -B docs/atg/phase_counter_trace.py "$Q" "$P" "$Q/counter/trial" --check
python -B docs/atg/phase_counter_survivors.py "$Q" --feasible 24 --check
python -B docs/atg/phase_counter_survivors.py "$Q" --feasible 120 --trial "$Q/counter/long.gDgdLmWY" --check
```

For a fresh run, omit `--check`, give the first script a new output directory and pass that directory to the second with `--trial`. To run both solver budgets, create a separate trial directory for the second and symlink the six trace folders into it. Each solver run creates its result files exclusively. Fresh tracing requires the corresponding Linux GCC and Ninja public build with `compile_commands.json`. The scratch relink leaves its build directory and all production source files unchanged.
