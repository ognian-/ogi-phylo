# Online work, checkpoint cadence and path continuation

## Experimental design

The [policy registration](../../../ogi-phylo-results/atg-resume.GAZBbePV/policy/plan.json)
was pinned by the [panel generator](../../../ogi-phylo-results/atg-resume.GAZBbePV/panel/registration.json)
before acquiring seed 7719316. Each of 64 synthetic founders paid for a
fixed hold through job four and one wide proposal. All four schedules restore
the same committed post-proposal state for that founder, including a skip if
applicable. The comparison unit is a founder. No forecast sees the suffix.

| Schedule | First paths attempt on each generation | Search allowance |
| --- | --- | --- |
| Ordinary | After five other jobs | 500M nominal, clipped by remaining producer work |
| Fixed 1M | Immediate | 1M |
| Fixed 5M | Immediate | 5M |
| Resume | Immediate | 5M with a checkpoint at 1M |

Both one-job and two-job slices allow up to eight jobs. There is a native
commit and possible proof refresh at each slice boundary. A call may finish
with fewer jobs, including a stop before an unaffordable regional search.
The preregistered primary outcome is ordinary score minus resume score
with one-job slices. Positive values mean a better checked tree under
resume. The percentile interval uses 5,000 whole-founder bootstrap samples
with seed 2784. All other contrasts are secondary.

A resumable job uses the 5M search order, including a repair sublimit of 4M.
The first tranche can differ from a standalone 1M job with a smaller repair
sublimit. Before crossing the step, the producer independently publishes
any strict candidate found so far. A checked gain of at least two ends the
job early. With a one-point gain and publication capacity left, or with no
such candidate, the same search can continue. The job can reuse the saved
literal. A paid search can also finish before reaching the step. The audit
checks each saved literal's observations, reference and total cost and
records the hash, path and actual UA. A resumed job's work already includes
the step. Its marginal search cost is the difference of the two counters.

## Resource and proof accounting

Each fresh continuation has its own **64M native work** cap. Hold and wide
costs are common to every arm, recorded outside this cap and included in
the all-in column. Historical d1–d10 start from the ten exact pinned
witnesses in the [prior register](shift_records_intervals.tsv) with **512M**
per continuation. The historical table reports continuation work only.
Historical cases are a scale and retention check with different input
distributions. They contribute no replicates to the fresh estimate.

For allowance B the native partitions reserve floor(B/6) for intake,
floor(B/12) for the chart, floor(B/24) for membership, floor(B/48) for
publication and floor(B/96) for trace. Proof and internal verification use
lifetime limits of 3M and 7M respectively. This leaves 33,333,336 work
for producers at 64M. Unused reserves may exit unspent. The
[audit](resume_policy_audit.py) checks raw profiles, imported and
committed snapshot sizes, cumulative session counters, every producer,
proof and replay debit, step limits and the online meter at every commit.
The independent external replay is measured separately in CPU seconds.

The optimizer always has a literal incumbent. Each floor has its own
all-topology proof file on the same reference and named observations.
At every checkpoint the retained floor is the maximum of prior and
independently verified online receipts, retaining the old owner on ties.
A better literal never reassigns that proof to a different source. Fresh
prior receipts come from the hold and wide stages. Historical incumbents
and previous global floors already existed. Their original acquisition
cost is sunk for this continuation study.

[Terminal repricing](resume_policy_terminal.py) is a separate diagnostic.
It uses a new 3M production limit and up to 500M for independent verification.
It shares receipts only across byte-identical terminal source and witness
pairs within a founder. These receipts cannot affect the registered score,
online lower bound, work, or decisions.

## Fresh results

**Resume beat ordinary on all 64 founders.** The paired saving was 866
points or 13.53 per founder, with a 95% bootstrap interval of
[11.84, 15.22]. Fixed 5M had the best aggregate score. The comparison
between resume and fixed 5M is much closer, with 13 wins, 32 ties and
19 losses, a mean saving of −0.20 and an interval of [−1.22, 0.89].
This interval is compatible with modest gains or losses. Relative to
fixed 1M, resume saved 177 points with 37 wins, 20 ties and seven losses,
while spending 567.4M more work.

The [scores and costs](../../../ogi-phylo-results/atg-resume.GAZBbePV/policy/fresh/summary.tsv)
are sums across founders starting at 19,963. The two checkpoint lengths
had exactly the same scores for every founder, including all ties.
The common acquisition cost was 1,301.955M in each arm. The resource
comparison holds the allowance fixed while measuring the cost actually used.

| Schedule | Final score | Saving vs ordinary | Suffix work, one job (M) | Suffix work, two jobs (M) | All-in work, one job (M) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Ordinary | 19,472 | 0 | 1,049.666 | 1,001.971 | 2,351.621 |
| Fixed 1M | 18,783 | 689 | 1,113.618 | 1,065.539 | 2,415.573 |
| Fixed 5M | 18,593 | 879 | 2,211.121 | 2,163.117 | 3,513.076 |
| Resume | 18,606 | 866 | 1,681.053 | 1,632.867 | 2,983.008 |

Under one-job checkpoints, resume saved 530.069M relative to fixed 5M,
24.0% of actual continuation work and 15.1% including acquisition. It
cost less on 59 founders and finished strictly better on 11 of those.
The one-job native solve CPU sums were 52.9, 51.8, 72.7 and 66.0 seconds
in table order. Independent replay added 66.7, 63.2, 68.5 and 69.0 CPU
seconds respectively. Host frequency varied substantially during the study,
so small timing differences deserve caution. On the historical d4 two-job
resume arm, one recorded search stage took 76.36 seconds around a
nominal 60-second search budget and ended at the slice limit. Our
checks concern native work, with no hard wall-time guarantee.

The [cadence comparison](../../../ogi-phylo-results/atg-resume.GAZBbePV/policy/fresh/cadence.tsv)
matched job kinds, depths, generations, input and offered totals,
producer and publication work and step decisions in all 256 paired runs.
Two-job checkpoints cut intake work by roughly 48M per arm. The ordinary
schedule reached paths on only 13 founders. All schedules reached eight
jobs except fixed 1M on test-046, which stopped before the eighth job for
the regional reserve at both cadences. Maximum online work was 45,737,437.
Every one of 512 continuations replayed and stayed within each reserve,
including each path and step allowance. The largest fixed 1M job used
exactly 1M. The largest fixed 5M and resume jobs used 4,290,728 and
4,258,374 work respectively.

## What the checkpoint buys

The [step trace](../../../ogi-phylo-results/atg-resume.GAZBbePV/policy/fresh/mechanism.tsv)
has the same aggregate counts for both cadences. Count one cadence only.
All 403 path jobs reached the step. Of 315 independently checked saved
offers, 239 stopped early and 76 continued from a one-point improvement.
The other 88 continued with no strict candidate.

| Step outcome | Jobs | Further strict gains | Additional local points | Extra search work (M) |
| --- | ---: | ---: | ---: | ---: |
| Harvest | 239 | 0 | 0 | 0 |
| Continue from one point | 76 | 39 | 117 | 240.366 |
| Continue from zero | 88 | 36 | 96 | 275.600 |

On all 37 resumed one-point jobs without further gain, the solver reused
the saved literal. The 213 additional local points measure checked offers
on reached jobs. They do not measure counterfactual terminal savings.
Repeated jobs within a founder are dependent.

The [first attempt](../../../ogi-phylo-results/atg-resume.GAZBbePV/policy/fresh/first.tsv)
is a genuinely matched pre-intervention state. Fixed 5M gained 577
points there, resume 429 and fixed 1M 398. On the 41 founders where
fixed 5M started ahead of resume, the first-offer advantage summed to
148 points. By job eight, fixed 5M still led on 15, tied on 16 and lost
on ten, with a remaining aggregate advantage of 25. On test-026,
the two offers saved 12 and nine from 340. Resume ultimately reached
311 versus 325 for fixed 5M, spending 33.4M versus 25.0M in that case.
This reversal motivates forecasting *remaining value after admission*
from the first checked candidate, the unmatched parts of the grammar
and the available producer balance. A direct comparator should have
the same access to all three features.

## Which bound changes belong to the grammar?

For each arm, native receipts provided a live floor on 59 of 64 founders.
The five unresolved cases kept their authorized prior receipts. None
of the 512 online runs raised its prior verified floor. Subsequent
diagnostic pricing gave a more nuanced result.

* [237 distinct terminal pairs](../../../ogi-phylo-results/atg-resume.GAZBbePV/policy/fresh/terminal.tsv)
  all verified, covering 512 rows. Their additional production and replay
  cost was 626.398M and 4,088.949M respectively.
* On resume, the terminal receipt improved 15 retained floors by 159
  points in total. Five of those founders needed 150.6M to 295.9M
  verification work, exceeding both the 7M live continuation limit and
  the 120M wide proposal limit.
* An exploratory [matched control](../../../ogi-phylo-results/atg-resume.GAZBbePV/policy/fresh/control.tsv)
  issued identical 3M/500M requests on all 64 wide checkpoints **before**
  search. Those controls alone recovered all 148 points in the five
  expensive cases, costing an extra 166.820M production and 1,205.559M
  verification across the 64.

[Matched control-to-terminal comparisons](../../../ogi-phylo-results/atg-resume.GAZBbePV/policy/fresh/matched.tsv)
give the same counts at both cadences. The final column retains the best
of the old floor and matched pre-search control before crediting any new
proof. A negative signed change is possible when a later receipt is weaker.

| Schedule | Stronger | Equal | Weaker | Signed change | Additional points retained |
| --- | ---: | ---: | ---: | ---: | ---: |
| Ordinary | 8 | 51 | 5 | +3 | 8 |
| Fixed 1M | 8 | 47 | 9 | −3 | 9 |
| Fixed 5M | 8 | 46 | 10 | −2 | 9 |
| Resume | 10 | 45 | 9 | +1 | 11 |

These data favor testing selective replay of expensive unresolved
receipts alongside search. The size of an apparent bound improvement
can depend more on verification funding than on the grammar. A future
decision should estimate the probability of successful verification
and expected increase over the retained owner at each proposed cost.
A changed terminal owner includes both the evolved grammar and its
literal, so the matched contrast does not isolate a causal effect of
either component by itself.

## d1–d10 controls

[All 80 historical runs](../../../ogi-phylo-results/atg-resume.GAZBbePV/policy/historical/history.tsv)
verified their incumbents and reconciled work, with a maximum debit of
245,599,012. All eight arms per problem returned the same score and fresh
floor. No tree or lower record changed in this study. A blank live receipt
is shown as a dash. The retained column refers to the register frozen for
this experiment, independent of later discoveries elsewhere.

| Input | Checked score | Fresh 3M/7M floor | Retained global floor |
| --- | ---: | ---: | ---: |
| d1 | 11,870 | — | 11,007 |
| d2 | 493 | 379 | 490 |
| d3 | 9,364 | 3,995 | 7,935 |
| d4 | 14,229 | — | 11,043 |
| d5 | 392 | 383 | 392 |
| d6 | 853 | 588 | 839 |
| d7 | 4,247 | 3,077 | 4,208 |
| d8 | 2,217 | 1,827 | 2,213 |
| d9 | 1,770 | — | 1,770 |
| d10 | 629 | 432 | 604 |

No strict paths offer emerged in 79 attempts. In the resume schedule
seven jobs per cadence resumed from a flat step and three ended before
release. At both cadences they gained zero points on 18.55M additional
search work. The one-job schedule stopped at the profile reserve for
d1 and d4 and before regional work for the other eight. Every two-job
schedule stopped before regional work. On d4 this allowed a sixth job
where one-job slices had permitted five. One d4 two-job resume slice
ran for 76.36 seconds against a nominal 60-second allowance and ended
at the job limit. The work bounds do not guarantee elapsed time.
This is a reason to test
smaller independently budgeted regional jobs and cheaper incremental
checkpoint accounting. The synthetic gains alone provide no evidence
of optimization gains on these record witnesses.

## Reproduction

The [fresh launch](../../../ogi-phylo-results/atg-resume.GAZBbePV/policy/fresh/launch.json)
and [historical launch](../../../ogi-phylo-results/atg-resume.GAZBbePV/policy/historical/launch.json)
pin the executable, independent replay helper, owners and dispatcher.
The native binary SHA-256 begins with `a9ff145d`. From the repository
root with the ATG Python environment active, choose two available CPUs.
The following commands check the archived calls and regenerate the
tables in comparison mode. The terminal and matched checks run native
verification again.

```sh
Q="$HOME/github/ogi-phylo-results/atg-resume.GAZBbePV"
cd docs/atg
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
python -B -m unittest resume_policy_test
python -B resume_policy_roster.py "$Q" --check
python -B resume_policy_run.py "$Q" "$Q/online/install" --cpus 0,1 --check
python -B resume_policy_grade.py "$Q" --cpus 0,1 --check
python -B resume_policy_terminal.py "$Q" --cpus 0,1 --check
python -B resume_policy_matched.py "$Q" --cpus 0,1 --check
```
