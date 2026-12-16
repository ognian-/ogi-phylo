# Does an equal-price alternative earn its place?

**Searching from a tied tree saved 318 more points than storing it and continuing ordinary search.** The extra strict search accounts for most of this difference. When the same strict search started on the incumbent, the estimated advantage of taking the tie first fell to 32 points, with uncertainty spanning zero. A single six-arm window produced the best aggregate score among the registered choices.

## A shared and checked starting grammar

[Registration](../../../ogi-phylo-results/atg-resume.GAZBbePV/panel/registration.json) · [Study design](../../../ogi-phylo-results/atg-resume.GAZBbePV/active/plan.json) · [Hold snapshots](../../../ogi-phylo-results/atg-resume.GAZBbePV/panel/snapshots.tsv) · [Restored roster](../../../ogi-phylo-results/atg-resume.GAZBbePV/policy/roster.tsv) · [Forecast and launch](../../../ogi-phylo-results/atg-resume.GAZBbePV/active/launch.json)

We registered the experiments before generating seed 7719316. The 64 synthetic founders have distinct identities from the previous 1,920. Use the fixed hold action for each founder and the preceding release to acquire four ordinary jobs, followed by one wide two-step NNI proposal. Aggregate checked totals were 26,195 before search, 21,390 after two jobs, 20,712 after four and 19,963 after wide. Keep all founders, including the ternary incumbent on test-062 where wide skipped. Each intervention restores the exact same source, commitment, grammar and ordered tree for its founder. The [prediction lock](../../../ogi-phylo-results/atg-resume.GAZBbePV/spectral/freeze.json) preceded the 448 registered runs.

The [active controller](resume_temporal.md) admits a new five-arm donor at the incumbent price, then starts one bounded search on that literal. It scans improving nearest-neighbor interchanges and considers one further improving reply on each nominated child. A successful strict offer returns to the same grammar. The active arms share the same first donor as passive intake. They differ in nomination at the second step. Band uses adjacent tests, active follows changed Fitch messages one layer farther and wide tries every strict first move. For comparison, shift prices combinations of disjoint windows and larger searches one six-arm window.

After admission every branch paid eight unguided jobs in four pairs with seed 788039 and ordinary paths after five. A generation change restarts the producer sequence. The 2 billion construction allowance is shared across both proposals. Proof production has 3 million units cumulatively and verification has 120 million per attempt. All 448 registered runs and 64 later controls passed external replay. The [audit](resume_panel_audit.py) matches the saved neutral and strict bytes to the pre-priced proposals, checks that the active job read the admitted donor, reconciles producer order, work, every committed witness and each proof's own checkpoint. The [exploratory control](../../../ogi-phylo-results/atg-resume.GAZBbePV/active/direct/plan.json) also checks its standalone quotes against independent physical scans.

## How long does the initial advantage survive?

[Live trajectories](../../../ogi-phylo-results/atg-resume.GAZBbePV/active/history.tsv) · [Incumbent control](../../../ogi-phylo-results/atg-resume.GAZBbePV/active/direct/history.tsv) · [Totals](../../../ogi-phylo-results/atg-resume.GAZBbePV/active/totals.tsv) · [Paired comparisons](../../../ogi-phylo-results/atg-resume.GAZBbePV/active/comparisons.tsv)

Columns through job eight report cumulative savings from 19,963. The last column counts lower, equal and higher final scores against passive neutral on the same founders.

| Intervention | Admission | Job 2 | Job 4 | Job 6 | Job 8 | Final score | W/T/L |
|---|---:|---:|---:|---:|---:|---:|---:|
| Ordinary | 0 | 146 | 253 | 358 | 510 | 19,453 | 0/64/0 |
| Passive neutral | 0 | 146 | 253 | 358 | 510 | 19,453 | 0/64/0 |
| Active | 448 | 540 | 580 | 696 | 828 | 19,135 | 53/4/7 |
| Active band | 448 | 540 | 580 | 696 | 828 | 19,135 | 53/4/7 |
| Active wide | 448 | 538 | 579 | 695 | 819 | 19,144 | 52/4/8 |
| Shift | 473 | 586 | 651 | 759 | 852 | 19,111 | 55/3/6 |
| Larger | 541 | 647 | 724 | 821 | 926 | 19,037 | 56/3/5 |
| Incumbent strict, exploratory | 388 | 472 | 525 | 696 | 796 | 19,167 | 56/6/2 |

* **Primary comparison.** Every neutral proposal was accepted, adding 1,120 grammar edges in total. The original witness survived all 64 ties. Passive intake and ordinary search had identical job sequences, stage scores and terminal witness bytes. Actively consuming the alternative improved every admission, with seven reversals by job eight. Only 13 producer sequences remained the same. The paired final saving of 318 had a 95% percentile bootstrap interval of 246 to 391 over 5,000 whole-founder resamples with seed 7719316.
* **What did the tied donor contribute?** The later matched strict search from the original incumbent gave 61 improving donors. Two binary starts stalled and the ternary start skipped. On all 64, active led this control by 60 at entry, tied in aggregate at job six and led by 32 at job eight (29/14/21, interval −36 to 99). On the 63 binary starts it led by 51 then 25 (28/14/21, interval −42 to 90). Seven initial wins reversed and four initial losses became wins. The paired comparison includes the cost and grammar changes of the extra admission. It leaves the benefit of changing the starting tree unresolved.
* **Search reach.** Both selective variants used 319 full scans against 350 for wide. Following 260 additional local tests changed no selected bytes relative to band. All three agreed on the 64 admission scores. Two [wide ties](resume_temporal.md#two-equal-price-donors-under-subsequent-search) changed the witness and cost eight and one points later. Both selective wins used more subsequent work.
* **Which window?** Larger beat active by 98 (38/10/16, interval 30 to 163) and shift by 74 (37/13/14, interval 10 to 135). Active still won 16 times against larger, including eight reversals from worse admissions. Shift saved 24 against active (31/11/22, interval −35 to 84). These secondary intervals are descriptive without multiple-comparison adjustment. The [directed forecast study](resume_spectral.md) measures whether those exceptions can be recognized before paying the continuation.

## Work and proof ownership

Shared acquisition cost 425.621 million units for hold plus 876.334 million for wide across the 64 founders. It used 51.54 solver and 99.75 external replay CPU seconds. The following suffix totals exclude this shared cost. Native work in millions includes the proposal, profile intake, grammar, publication, producer, proof and internal verification. CPU columns in seconds come from the separate solver and independent replay processes. The later incumbent control overlapped other large builds, so elapsed or CPU comparisons with that batch are particularly noisy. Forecast construction and offline analysis are separate.

| Intervention | Proposal | Producer | Proof | Verify | Total | Solver CPU | Replay CPU | Saved at 16M | Saved at 64M |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Ordinary | 0 | 469.0 | 192.0 | 1,379.6 | 2,140.1 | 53.1 | 75.0 | 149 | 427 |
| Passive neutral | 6.85 | 469.0 | 192.0 | 1,372.2 | 2,162.4 | 61.2 | 76.2 | 146 | 427 |
| Active | 12.50 | 849.8 | 192.0 | 1,281.7 | 2,479.3 | 73.8 | 75.4 | 502 | 741 |
| Active band | 12.49 | 849.8 | 192.0 | 1,281.7 | 2,479.3 | 73.5 | 75.3 | 502 | 741 |
| Active wide | 12.51 | 805.8 | 192.0 | 1,281.7 | 2,435.3 | 72.6 | 75.6 | 502 | 740 |
| Shift | 6.94 | 454.1 | 192.0 | 1,352.9 | 2,128.1 | 59.6 | 75.6 | 537 | 791 |
| Larger | 8.24 | 599.9 | 192.0 | 1,370.2 | 2,291.1 | 66.3 | 76.3 | 594 | 838 |
| Incumbent strict | 5.47 | 720.2 | 192.0 | 1,371.2 | 2,408.3 | 109.1 | 142.4 | 456 | 704 |

The 16M and 64M columns are retrospective. For each founder take the last fully published stage affordable at that suffix allowance, retaining the already paid wide tree if necessary. The separate [online schedule study](resume_policy.md) enforces budgets within the run. The much larger change in downstream production than in proposal cost is a reason to forecast future work alongside score.

Each arm produced 116 checked proofs covering 59 founders. Keeping the stronger preceding evidence on each alignment, the 64 starting lower endpoints summed to 13,324. Ordinary added zero, passive added one, active and each variant added eight, shift added five, larger added eight and the incumbent control added four. [Owner records](../../../ogi-phylo-results/atg-resume.GAZBbePV/active/owners.tsv) keep the source, commit and original proof separate from the best tree. Pooling **all seven paid registered choices** in hindsight gave a tree sum of 18,941 and lower endpoints summing to 13,336. The two owners came from different runs in 59 cases. Including the exploratory branch gave 18,930 and 13,337. These totals describe independent synthetic inputs. They give no record claim for d1–d10.

The clearest next comparison is to register direct incumbent search alongside active from the start. Give both the same total work allowance. Test which tied donor to consume using the predicted *incremental* gain over both the incumbent and larger, with retention of the previous tree and proof at each interruption.

## Reproduction

Run from the repository root against the archived inputs and binaries. The first six commands check pinned acquisition, invocations, trajectories and comparisons. The owner check also hashes every proof and its own snapshot. External replay ran at acquisition. These checks reread its receipts.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-resume.GAZBbePV
python -B docs/atg/resume_panel.py "$Q" --cpus 14,15 --check
python -B docs/atg/resume_panel_wide.py "$Q" --cpus 14,15 --check
python -B docs/atg/resume_panel_runs.py "$Q" --cpus 14,15 --check
python -B docs/atg/resume_panel_audit.py "$Q" --check
python -B docs/atg/resume_panel_direct.py "$Q" --cpus 12,13 --check
python -B docs/atg/resume_panel_grade.py "$Q" --check
python -B docs/atg/resume_panel_owners.py "$Q" --check
python -B -m unittest discover -s docs/atg -p 'resume_panel_test.py'
~~~
