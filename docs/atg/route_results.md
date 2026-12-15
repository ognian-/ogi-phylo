# Choosing a producer before the next four searches

[Implementation and budgets](NATIVE-ROUTE.md) · [Frozen models](../../../ogi-phylo-results/atg-route.tAtovJ2i/final/portfolio/models.json) · [Training trajectories](../../../ogi-phylo-results/atg-route.tAtovJ2i/final/portfolio/train.tsv) · [Held trajectories](../../../ogi-phylo-results/atg-route.tAtovJ2i/final/portfolio/held.tsv)

**Keep routing experimental.** On 36 held inputs the learned six-way policies saved 60 changes over base repair. Always widening saved 99. Exchange used the least producer work and saved 73. The proof floor varied on just two inputs.

## Experimental design

The [driver](route_trials.py) creates 30 founders from each of the five- and seven-choice [stress families](expand_generated.py) for training and 18 from each for evaluation. Both sets have 22 named tips. New seeds start at 450000 and 510000. Resampling adds one sixth of the original columns for training and one quarter for evaluation. Sites are shuffled and the donor order reverses on odd founder indices. These families share a construction. The experiment measures transfer within those families.

Each native run has the same 12 million producer units for its entire life, up to four one-job searches, 120 seconds overall, 16 seconds per search slice and five million work units per proof attempt. Each fixed arm pays for the same initial feature pass. Narrow expansion has three additional neighbors and wide expansion has a limit of 65,536. Retention uses the local mark order with three slots, at most one before each search and a panel of 32. The uphill arm uses a debit of one, a 32-contact support-seeded panel and duplicate removal. Common-partner closure is a [separate experiment](route_close.md). Named requests and conditional prices draw on the same producer budget. Proof, intake, recovery, writer and search work keep their separate limits. Timing includes shared-host contention and excludes the independent replay.

The [fitter](route_grade.py) uses the 60 training founders only. For each of six fixed schedules, its response is the base minus schedule outcome after four searches, less a charge for the difference in producer work. `free` predicts checked TOTAL savings with no charge. `priced` predicts the same savings at 0.2 points per million work units. `joint` substitutes the verified interval width for TOTAL at the same price. The joint target was added after examining variation in training floors and before any held run. The price is an experimental choice. All three use a common feature matrix from the first decision, a ridge penalty of 0.25 times the founder count on standardized slopes and a free intercept. The median full-run work less the first decision estimates the remaining cost of a schedule. The native model uses one common integer scale across arms. Held results require the native decision to match an independent integer calculation and its complete trajectory to agree with the corresponding fixed run.

On training data wide expansion had the lowest summed TOTAL at 19,011. Narrow expansion reached 19,012. Both summed to a gap of 4,774. Exchange used the least producer work at 406.68 million, compared with 462.92 million for base and 501.58 million for wide expansion. The lowest TOTAL available by choosing among the six schedules with hindsight summed to 18,948. This last number is an opportunity estimate within the menu.

## Results on 36 held founders

**Wide expansion gave the best summed tree score and proof gap. Exchange used the least producer work.** Both outperformed the fitted six-way choices on score. These are sums across independent problems. A change in the sum of floors is not a new lower bound on any single dataset.

| Schedule | Checked TOTAL | Global floor | Gap | Producer work, millions | Wall seconds | Wins / ties / losses vs base | Excess over best fixed choice per founder |
|---|---:|---:|---:|---:|---:|---:|---:|
| Base | 12,308 | 9,064 | 3,244 | 296.16 | 55.1 | 0 / 36 / 0 | 126 |
| Expand | 12,280 | 9,064 | 3,216 | 299.52 | 52.6 | 4 / 30 / 2 | 98 |
| Wide | **12,209** | 9,061 | **3,148** | 306.56 | 56.7 | 9 / 23 / 4 | 27 |
| Retain | 12,305 | 9,062 | 3,243 | 402.57 | 57.7 | 2 / 30 / 4 | 123 |
| Uphill | 12,326 | 9,062 | 3,264 | 356.35 | 50.8 | 0 / 33 / 3 | 144 |
| Exchange | 12,235 | 9,064 | 3,171 | **276.68** | 54.1 | 5 / 30 / 1 | 53 |
| Automatic without a model | 12,303 | 9,064 | 3,239 | 331.77 | 54.9 | 1 / 32 / 3 | 121 |
| Fitted TOTAL | 12,248 | 9,064 | 3,184 | 279.47 | 49.6 | 4 / 30 / 2 | 66 |
| Priced TOTAL | 12,248 | 9,064 | 3,184 | 279.47 | 51.2 | 4 / 30 / 2 | 66 |
| Priced gap | 12,248 | 9,064 | 3,184 | 279.47 | 50.7 | 4 / 30 / 2 | 66 |

The untrained controller tried retention first on 35 of 36 founders. Every fitted policy chose exchange on all 18 five-choice founders. The two priced policies made identical decisions on every founder. In the seven-choice family both chose narrow expansion ten times and uphill eight times. Removing the work charge changed just one of these to uphill, on `held7-004`, with three more units of work and an unchanged final score.

The fitted policies saved 60 changes over base. Two cases alone contributed 65. Exchange matched wide expansion at 117 on `held5-002` and at 105 on `held5-012`. The fitted policies never chose wide expansion. On `held7-015` they chose uphill and missed a gain of 21 available to either expansion. On `held7-002` they missed 15 available through exchange. Initial features mostly distinguished generator families. Within each family they missed important differences among feasible repairs.

**The final floor changed on just two founders.** Wide expansion ended at 386 on `held7-013`, one below the other schedules. On `held7-014`, wide, retention and uphill ended at 454 while the other schedules reached 456. These are separate runs with different proof opportunities. The proof verifier never lowered a previously verified floor inside a run. No branch closed its global interval. Maximizing witness savings alone and minimizing the verified interval can favor different outcomes, but this training set gave little signal for learning that distinction.

## Where the remaining opportunity lies

A hindsight selector using all six fixed schedules reaches summed TOTAL 12,182 and minimum summed gap 3,118 when optimizing each metric independently. Restricting the hindsight choice to wide expansion and exchange gives 12,184 and 3,120. Only `held7-006` loses a further two changes. These comparisons charge neither a decision procedure nor the other branches consulted in hindsight.

**Exploratory follow-up.** After seeing the held comparison, we [restricted the frozen gap model](route_pair.py) to those two producers. This sets the other cost estimates above the lifetime budget and leaves all utilities unchanged. The [36 additional native replays](../../../ogi-phylo-results/atg-route.tAtovJ2i/pair/pair.tsv) chose exchange 19 times and wide expansion 17 times. Each trajectory matched its original fixed control on proof count, checked literal, budget charge and committed grammar. Together they replayed 221 proof records. The combined TOTAL was 12,224 with a summed floor of 9,061 and gap of 3,163. That recovered 24 of the 39 points between the original fitted model and wide expansion. Producer work was 277.71 million, 9.4% below always widening. The menu was chosen on these same outcomes. This figure needs a new evaluation set.

The next useful question is how to recognize forks where widening helps more than exchange. A cheap probe could estimate the number of independent gains at the strongest common partner using the [conditional redundancy matrix](route_close.md). Compare it with the projected workload of exchange and the number of root replies near the current cutoff. Charge for the pilot, permit abstention and evaluate on new founders. Require a measured advantage over both fixed controls before changing defaults.

## Verification

All 96 observation digests were distinct. Each of the 720 main trajectories reached four searches. A separate process replayed each branch, covering 2,233 proof records in training and 2,189 in evaluation, including repeated proofs. The [ledger audit](../../../ogi-phylo-results/atg-route.tAtovJ2i/final/portfolio/audit.json) reconciled 44,937 events, 6,902 grammar snapshots, 2,780 strict calls and 294 retention panels. It checked the remaining allowance at each producer and validated 200 skips on unchanged forks. No run exceeded its lifetime producer budget.

The main portfolio used binary `d95bb350` with common-partner closure available but disabled. The subsequent conditional-order build `52e49650` corresponds to native commit `c28fdd2`. [Rerunning](../../../ogi-phylo-results/atg-route.tAtovJ2i/validation/repeat.log) all ten schedules on the first two held founders matched every recorded comparison field except wall time, including the final grammar and witness digests, work and both proof endpoints. The final [public build](../../../ogi-phylo-results/atg-route.tAtovJ2i/validation/final-ctest-public.log) passed 63 tests and the [development build](../../../ogi-phylo-results/atg-route.tAtovJ2i/validation/final-ctest-build.log) passed 67 selected tests.

## Reproduction

Use a fresh destination and an installed Larch3 with its joint replay helper. NumPy is needed for fitting and grading. To reproduce the archived runs use `Q/final/install` where `Q` is the sibling results folder `atg-route.tAtovJ2i`. The [plan](../../../ogi-phylo-results/atg-route.tAtovJ2i/final/portfolio/PLAN.json) pins inputs, executable, replay helper, settings and driver. Training and evaluation write every command and receipt beside its run.

~~~sh
Q=../ogi-phylo-results/atg-route.tAtovJ2i
D=$(mktemp -d)/portfolio
export OPENBLAS_NUM_THREADS=1
python3 -B docs/atg/route_trials.py "$D" prepare --install "$Q/final/install"
python3 -B docs/atg/route_trials.py "$D" train
python3 -B docs/atg/route_grade.py "$D" freeze
python3 -B docs/atg/route_trials.py "$D" held
python3 -B docs/atg/route_grade.py "$D" grade
python3 -B docs/atg/route_check.py "$D"
python3 -B docs/atg/route_check.py "$D" --repeat "$D/repeat" --install "$Q/conditional-build/install"
python3 -B docs/atg/route_pair.py "$D" "$D/pair" --install "$Q/conditional-build/install"
~~~
