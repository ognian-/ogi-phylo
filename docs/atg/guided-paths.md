# Ordering native repairs by original site

The [producer](../../src/larch3_plateau_pairs.cpp) accepts a borrowed vector of nonnegative priorities indexed by original reference position. A higher number schedules a proposal earlier. The [path index](native-paths.md), admissibility tests, layout pricing and independent witness checks are unchanged.

* Group all nominations of a path first. Rank each group by the maximum priority of its nominating originals, breaking ties in the old path order. Repeated nominations cannot amplify a priority.
* Within a repair, retain the multiplicity of identical boundary rows and propagate their maximum priority to duplicate seed clades. Try single seeds before pairs, using the old mask order on ties.
* For a repaired skeleton, select the same one to three positive weighted losses as before. Visit only those selected backtraces in priority order, retaining the original order on ties.

The search meter charges the extra work, including preparation before the first path and ordering within a repair. An active all-zero vector can therefore reach a cap earlier than the disabled control. `guided_paths` counts inspected openings with positive priority. `guided_seeds` counts distinct promoted seed masks compiled per opening. `first_path_site` identifies the highest-priority nominator on the first opening visited, or zero when no opening was visited.

## Retrospective manual control

For this diagnostic, we deliberately promoted one original already implicated in an earlier successful repair. The [archived runs](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/manual-paths/summary.tsv) measure sensitivity to ordering. They cannot establish predictive value for an automatic proof guide.

| 59,418 input, 30 million search units | First site | Paths inspected | Layouts priced | Strict | Verified offer |
|---|---:|---:|---:|---:|---|
| Off | 22,917 | 1,257 | 4,965 | 0 | None |
| Promote 27,638 | 27,638 | 1,217 | 5,016 | 0 | None |
| Promote 29,402 | 29,402 | 242 | 5,188 | 4 | 59,417 / UA 1 |

All three searches exhausted the cap. Verifying the last offer took an additional 1,378,583,394 publication units. The number of paths visited alone would badly underestimate the work on the promoted openings.

At 500 million units all three orders priced 30,199 layouts, found seven strict quotes and verified 59,416 / UA 1. Promoting 29,402 yielded a different named topology. [Exchanging that tree](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/manual-paths/exchange.log) with the stronger 59,409 tree tied 59,409 / UA 1. Starting on 59,409, all three full scans priced 27,830 layouts without finding a strict improvement.

The [reproduction notes](../../../ogi-phylo-results/atg-joint.Ln5gNkRl/manual-paths/README.md) include inputs and commands. The [test driver](../../tests/larch3_plateau/producers.cpp) takes two optional trailing integers after `paths portfolio 3`, the one-based site to promote (zero disables promotion) and the search limit. Live scheduling uses in-memory guidance.
