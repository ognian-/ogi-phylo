# E4 · Paired confirmation across 600 new founders

The [confirmation slate](../../../ogi-phylo-results/atg-flow.32u9r9gL/confirm/actions/held/PLAN.json) compares three locked choices per founder. The primary comparison of `svd1541` against `direct` saved **17 terminal points across 600 founders**. The first method won 13 cases and lost 10. A single 31-point win on `test-571` exceeded the net saving. Removing that case would change the paired total to a 14-point loss. The reported primary result includes it. These data offer little support for a consistent ranking advantage.

## Which native runs identify the comparison?

[Generation](flow_confirm_actions.py) used seed 7719305 with the [same physical action menu](geo_actions.md). All 600 reference and named leaf fingerprints are distinct and disjoint from the previous 384 founders. The [prefix manifest](../../../ogi-phylo-results/atg-flow.32u9r9gL/confirm/physical/test.jsonl) is separate from the exogenous donor outcomes. The [forecast table](../../../ogi-phylo-results/atg-flow.32u9r9gL/confirm/predict/choices.tsv) was frozen before native launches with SHA-256 `b193750a815ad5fd3eb95838bb1f29c8e62f328a97431ed9749dd6494d05757d`.

If two policies select identical submissions under the same continuation and schedule, their matched difference is zero by construction. For each of 453 unanimous cases the [runner](flow_confirm_actions_run.py) therefore performed no solve. It launched the two distinct actions for 133 founders and all three choices for 14 founders. Each repeated choice reuses its one run. This gives 308 branches and identifies all paired differences without measuring absolute scores on the unanimous cases.

All observed branches follow the same [four-job protocol](flow_actions.md). The common external donor arrives after the action, the search receives four unguided one-job slices and proofs receive 250,000 production units per attempt. Each solve has an independent native proof replay. [Grading](flow_confirm_actions_grade.py) checks choice coverage, exact prefix equality within each comparison, prospective input pins, commit order, the physical chart prices, named contacts, job seeds and TREE witnesses through all four jobs. The [verification record](../../../ogi-phylo-results/atg-flow.32u9r9gL/confirm/actions/held/SUMMARY.json) covers all 390 action admissions, 615 contact installations, 1,232 jobs and 1,245 replayed proofs. Of 308 external donor submissions, three left the grammar unchanged.

## Stage differences

All entries are the sum of the direct method's score minus the indicated method's score. Positive values indicate savings. Each row represents all 600 founders, including 453 unanimous choices.

| Method | Disagreements with direct | Action | Arrival | Job 1 | Job 2 | Job 3 | Job 4 | Final wins / ties / losses |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| svd1541 | 112 | 0 | −9 | 41 | 18 | 19 | 17 | 13 / 577 / 10 |
| raw1541 | 82 | 0 | −8 | 25 | 21 | −30 | −28 | 6 / 585 / 9 |

On `test-571`, `direct` selected `1-graft` and `svd1541` selected `0-graft`. The two options tied after submission and after the next donor. Their first job scores differed by 40 and their checked terminal scores were 312 and 281. The [job records](../../../ogi-phylo-results/atg-flow.32u9r9gL/confirm/validation/alignment.log) show all 308 observed branches used pure refinement at each job. Every measured branch improved at each of jobs one through three, then 13 improved at job four. These frequencies describe the selected disagreements. They cannot estimate unconditional productivity on all 600 cases.

The checked terminal price equaled the verified upper bound on all measured branches. Neither comparison changed the lower bound. Relative to direct, `svd1541` saved 111,693,501 total work units including 117,655,464 saved in verification, and `raw1541` saved 39,965,161 total units including 47,185,538 in verification. The work differences include the cost of the proof trajectory. They exclude preparing the forecasts and running the independent external replay.

The [paired table](../../../ogi-phylo-results/atg-flow.32u9r9gL/confirm/actions/pairs.tsv) has one row per founder and model. The `measured` field indicates a disputed case, and `different` indicates a choice that differs from direct. Absolute entries are blank on unanimous cases. The [native table](../../../ogi-phylo-results/atg-flow.32u9r9gL/confirm/actions/held.tsv) and [search costs](../../../ogi-phylo-results/atg-flow.32u9r9gL/confirm/actions/search.tsv) contain one entry per distinct measured branch. Counting their rows as independent paired observations would overrepresent cases with three different choices.

## Reproduction

Use an available CPU list and Python with NumPy. The read-only check expects the archived paths and pinned deployment.

```bash
export OPENBLAS_NUM_THREADS=1
A=../ogi-phylo-results/atg-realize.tKbsBRi2
B=../ogi-phylo-results/atg-survive.CYM2Q0qV
C=../ogi-phylo-results/atg-geometry.ymScrxGV/fresh
D=../ogi-phylo-results/atg-flow.32u9r9gL/fresh
Q=../ogi-phylo-results/atg-flow.32u9r9gL/confirm
CPU=2,3,4,5,6,7,8,9,10,11,12,13
RUN=docs/atg/flow_confirm_actions_run.py
python3 -B "$RUN" "$Q" --install "$B/final/install" --cpus "$CPU" --check
```

To repeat the experiment, set `NEW` to an empty directory. Use the same frozen choices only when the generated prefix bytes match.

```bash
python3 -B docs/atg/flow_confirm_actions.py "$NEW" --prior "$A" "$B" "$C" "$D" --cpus "$CPU"
cmp "$Q/physical/test.jsonl" "$NEW/physical/test.jsonl" && cp -r "$Q/predict" "$NEW/predict"
python3 -B "$RUN" "$NEW" --install "$B/final/install" --cpus "$CPU" --launch
python3 -B "$RUN" "$NEW" --install "$B/final/install" --cpus "$CPU" --grade
```
