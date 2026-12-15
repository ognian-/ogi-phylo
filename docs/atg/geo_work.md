# Do the geometric choices pay for their next search?

**The combined forecast cost 18 points against direct after four jobs.** Counting search work also favored direct. Counting all native work favored combined, but a single founder with identical scores at every search depth accounted for more than that difference. These budgets provide little reason to prefer the combined forecast.

## Fixed depth and paid progress

The [decision lock](../../../ogi-phylo-results/atg-geometry.ymScrxGV/fresh/predict/freeze.json) preceded this scoring pass. The [checkpoint audit](../../../ogi-phylo-results/atg-geometry.ymScrxGV/efficiency/audit.json) reconciled 720 trajectories, 2,880 search jobs and 2,902 verified proof attempts. At all 3,600 observed checkpoints, including arrivals, the best verified upper matched the checked score. The policies selected different actions on 11 of 60 founders.

| Policy | Intervene | Arrival | Job 1 | Job 2 | Job 3 | Job 4 | Native work, M |
|---|---:|---:|---:|---:|---:|---:|---:|
| Hold | 0 | 25,250 | 22,532 | 20,810 | 20,102 | 20,090 | 688.25 |
| Direct | 39 | 25,173 | 22,506 | 20,770 | 20,066 | 20,042 | 642.84 |
| Combined | 37 | 25,179 | 22,494 | 20,791 | 20,084 | 20,060 | 634.60 |

At [four jobs](../../../ogi-phylo-results/atg-geometry.ymScrxGV/efficiency/horizons.tsv) combined won once, tied 55 times and lost four times against direct. All three policies finished with the same summed lower bound of 7,327. The combined run saved 8.24M work units overall. Its verification saving of 8.81M exceeded its additional 0.56M of non-proof work and 0.007M of proof production.

The [paid comparison](../../../ogi-phylo-results/atg-geometry.ymScrxGV/efficiency/area.tsv) averages the combined saving over the extended ranges in the work plan. Coverage is the mean number of founders with verified intervals on both sides. Jobs gained and forgone are cumulative counts across founders, averaged over ceilings.

| Meter | Saving [95% interval] | At equal stage | Jobs gained / forgone | Coverage / 60 | Gap saved on covered pairs |
|---|---:|---:|---:|---:|---:|
| Total | +39.7 [−52.1, +170.6] | −11.4 | 4.02 / 0.93 | 48.00 | +8.1 |
| Non-proof | −48.4 [−161.0, +44.0] | −7.3 | 1.75 / 3.39 | 57.18 | −38.1 |
| Search | −21.4 [−45.0, −2.6] | −8.3 | 0.37 / 1.11 | 60.00 | −21.4 |

Under the [search limits](../../../ogi-phylo-results/atg-geometry.ymScrxGV/efficiency/caps.tsv) unequal job counts contributed −13.1 of the −21.4 difference. At the median projected fourth-job ceiling, 304,849 search units, both policies completed 239 of 240 possible jobs and combined lost 18. The shorter historical range gave −8.5 [−41.8, +26.4]. All work comparisons are exploratory. The intervals are unadjusted for multiple views of the same founders.

## Why verification changed the ranking

On seed 7719303, [test-040](../../../ogi-phylo-results/atg-geometry.ymScrxGV/efficiency/founders.tsv) contributed +50.4 to the +39.7 full-work average. Omitting it leaves −10.7. Both arms had exactly the same [scores by depth](../../../ogi-phylo-results/atg-geometry.ymScrxGV/efficiency/checkpoints.tsv), 355, 317, 293, 284 and 284, with a constant lower of 110.

* Direct chose [0-graft](../../../ogi-phylo-results/atg-geometry.ymScrxGV/fresh/actions/held/runs/test-040/0-graft/run/proof-000000/proof.txt). Its first receipt raised the structural lower from 64 to 75. Verification cost 7,370,487.
* Combined chose [0-packed](../../../ogi-phylo-results/atg-geometry.ymScrxGV/fresh/actions/held/runs/test-040/0-packed/run/proof-000000/proof.txt). Its first receipt claimed just 64 from that component. Verification cost 1,077,937.

Both receipts had 1,273 structural clauses, no allocation or binding, and established 110 through the cheaper proof. The higher structural claim triggers a [surplus solve](../../src/topology_certify_verify_banks.cpp#L206) on replay. The receipts bind different source and witness bytes. This example motivates testing an emitter that omits an unused structural claim when all dependencies permit it. The comparison does not isolate a causal cost per claim.

## CPU accounting

The [selected solves](../../../ogi-phylo-results/atg-geometry.ymScrxGV/efficiency/totals.tsv) cost 39.63 CPU seconds for direct and 39.41 for combined. External checks took 47.35 and 46.24 more. The largest recorded solve RSS was 47,064 KiB in both sets. All 720 solves and checks together used 493.97 and 552.12 CPU seconds respectively.

On the 60 fresh menus, [feature extraction](../../../ogi-phylo-results/atg-geometry.ymScrxGV/efficiency/extract.tsv) took 0.032 CPU seconds for direct attributes. Producing the hull, star and sheaf panels took 0.917, 2.018 and 0.401 more. These are batch costs for all candidates, including features for comparison models. They exclude common panel preparation, model fitting and scoring. They cannot establish an end-to-end speedup for either policy.

## What each comparison buys

The [forecast](geo_predict.py) selects one intervention or hold per founder. [The runner](geo_actions.py) submits all twelve alternatives on the same prefix with a common subsequent external donor and four unguided search jobs. Each proposal includes its actual donor packaging. The [checkpoint analysis](geo_work.py) compares the original locked choices. It gives no policy a chance to change its decision after seeing a continuation.

A positive saving means the challenger has a smaller checked TREE score, including the reference edge. In comparisons against direct, that challenger is the combined forecast. The primary horizon remains four completed jobs. Paid checkpoints measure sensitivity to unequal work. This independent work audit uses seed 722403 for 4,000 paired percentile resamples of the 60 founders, keeping the whole sequence and all sibling proposals together.

## Historical work limits

The [work plan](../../../ogi-phylo-results/atg-geometry.ymScrxGV/efficiency/plan.json) uses the [first](../../../ogi-phylo-results/atg-realize.tKbsBRi2/actions) and [second](../../../ogi-phylo-results/atg-survive.CYM2Q0qV/actions) historical slates. Each of 200 founders has twelve runs of two jobs. These are development data. The [earlier four-job study](survive_results.md) used different routing and proof settings. The two-job runs match this continuation policy, seed, slice size and proof allowance apart from the horizon. Builds can also differ.

Let $C_j$ denote the cumulative work through job $j$. For each of 2,400 historical runs estimate longer **budget locations** with $C_2+(j-2)(C_2-C_1)$ for $j=3,4$. The extended range runs from the historical lower quartile for job one to the upper quartile of the projected job-four costs. A second range uses the central half of the 4,800 recorded costs from jobs one and two pooled. Quartiles use nearest ranks. All fresh costs and scores are observed.

| Meter | What is charged | Extended range | Historical range |
|---|---|---:|---:|
| Total | All non-proof work plus production and in-controller replay, including failed attempts | 3,705,600–12,523,521 | 4,097,259–7,546,989 |
| Non-proof | Profiles, committed snapshot reads, chart, membership, producer, publication and trace from startup | 1,913,634–3,369,820 | 2,055,478–2,591,535 |
| Search | Increments in chart, membership and producer counters since arrival | 69,395–331,904 | 74,896–151,532 |

Each meter answers a different budget question. In particular, search treats all donor preparation and proof work as paid elsewhere. Native work units do not convert directly to CPU time. The independent evidence checker and offline nomination are outside all three meters.

## Accounting and replay

At each common ceiling take the last complete arrival or search checkpoint including any associated proof attempt. A job that leaves the best witness unchanged can keep the earlier proof. The search meter starts at arrival, with zero jobs. For other meters the initial common prefix TREE supplies a conservative score reference before the arrival checkpoint is affordable. That convention assumes the prefix tree is already known. It supplies **no verified interval** at that ceiling. The coverage columns count missing intervals separately. Upper, lower and gap differences use only the common covered part and are unnormalized sums.

The area is the mean score saving under a uniform common ceiling between the stated endpoints. The script integrates the two step functions over the union of their completion costs. It checks each result independently by multiplying every score reduction by the width of budgets at which that reduction has been earned. The job deficit counts how many more jobs the reference policy completed on occasions when it got further. The prefix and arrival both have zero jobs but represent different stages. These are retrospective comparisons of completed prefixes. They cannot guarantee that execution with a smaller live limit would reach the same checkpoints.

The [script replay](../../../ogi-phylo-results/atg-geometry.ymScrxGV/efficiency/check.log) checks receipt owners and endpoints against the saved independent replays, reconciles cumulative costs with the graded action and search tables and checks the nomination digest. From the repository root with the archived runs available, use Python with NumPy.

~~~sh
export OPENBLAS_NUM_THREADS=1
Q=../ogi-phylo-results/atg-geometry.ymScrxGV
python3 -B docs/atg/geo_work.py "$Q" check
~~~

For a new study, use `plan` first. It reads only the two older archives. Use `grade` after the nomination lock and the [action grader](geo_actions_grade.py), then `check` to recompute the deterministic outputs.
