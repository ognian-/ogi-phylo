# Constructing a second move through a first-move tie

**A locally tied move can be a useful new donor.** Across three panels, 61 distinct ordered tree words had at least two best first moves leading to different terminal prices. For 28 words the first move in producer order left a strictly worse second price. Admitting the better continuation as a physical donor beat the preceding twelve-action menu minimum on 12 of 192 founders. This is exploratory evidence from the same synthetic generator. None of the three cohorts was held out for this particular rule.

## Matched interventions

For every realized binary word after job four, enumerate the [eligible exchanges](next_paid_quartet.py). Let A be the ordered set of exchanges with maximum immediate gain. For each member of A apply its first best eligible successor, or stop if none improves it. If all resulting scores agree, skip the branch. Otherwise test two continuations from the exact same four-job grammar snapshot.

* **Ordered** uses the first member of A. Its predicted price must equal the original measured terminal price.
* **Lookahead** uses the earliest member attaining the smallest terminal price. Both arms have the same immediate gain. They may choose exactly the same tree.

The [driver](phase_tie_repair.py) verifies the rooted named clades, alignment and total of the starting witness. It checks the number, minimum, maximum and sum of continuation prices against the [native quotes](../../../ogi-phylo-results/atg-directed.LnrCh2No/temporal/native/words.tsv). It assigns internal states to each selected tree, separately scores it by Sankoff, and imports the literal as one extra donor into a restart of the original shared grammar. Each arm gets zero further search rounds, 12 million proof work and 120 million replay work. The native run and independent replayer checked the witness, receipt and snapshot. All 592 admissions attained exactly the quoted donor price. The additional recombinations available at admission contributed no further gain in this study.

| Seed and ledger | Paired branches | Distinct words | Improved branches | Improved words | Founders beating menu | Previous menu sum | Including lookahead |
|---|---:|---:|---:|---:|---:|---:|---:|
| [7719310](../../../ogi-phylo-results/atg-directed.LnrCh2No/ties-7719310/admissions.tsv) | 69 | 24 | 41 | 13 | 3 | 20,337 | 20,331 |
| [7719311](../../../ogi-phylo-results/atg-directed.LnrCh2No/ties-7719311/admissions.tsv) | 123 | 21 | 50 | 6 | 6 | 20,540 | 20,529 |
| [7719312](../../../ogi-phylo-results/atg-directed.LnrCh2No/ties/admissions.tsv) | 104 | 16 | 42 | 9 | 3 | 20,296 | 20,291 |
| Total | 296 | 61 | 133 | 28 | 12 | 61,173 | 61,151 |

All 296 ordered controls reproduced the branch's original job-eight score. Several actions can realize the same word. In particular, all twelve actions on the latest test-056 reached the same word. This counts as one improved founder. The new best scores on the fresh panel came from [test-037](../../../ogi-phylo-results/atg-directed.LnrCh2No/ties/test-037/0-graft/lookahead/check.stdout), [test-054](../../../ogi-phylo-results/atg-directed.LnrCh2No/ties/test-054/0-split/lookahead/check.stdout) and [test-056](../../../ogi-phylo-results/atg-directed.LnrCh2No/ties/test-056/cross/lookahead/check.stdout).

Restricting to previously purchased branches gives a more practical opportunity estimate. We used the two-call quartet Bellman policy with slots on the two previous rosters and the two-call joint Bellman policy on the latest. Their 221 purchases included 27 divergent pairs. Ten had a better available second price and nine founders improved. The respective sums of purchased tree scores fell from 20,339 to 20,337, from 20,540 to 20,530 and from 20,296 to 20,291. The first panel's prior purchases missed the menu optimum by two points in aggregate. Its purchased-only column therefore starts above the full-menu baseline.

These are augmentations of already measured purchases. A future online rule could inspect whether the quoted minimum is strictly below the ordered terminal price **before** constructing the extra donor. The study charged equivalent admissions within the two arms. It did not charge this work to the earlier policy or feed a changed first purchase back into that policy.

## Does changing the grammar change the proof?

For each of the 28 words with a strictly better terminal price, take the first improving action in lexical order. The [crossed experiment](phase_tie_proof.py) pairs each saved source grammar with both literal witnesses at three certification budgets. We replayed all [336 all-topology certificates](../../../ogi-phylo-results/atg-directed.LnrCh2No/crossed/summary.tsv). The 12-million diagonal reproduces the original admitted scores and lower bounds. Six of 84 word-budget combinations had any change in lower endpoint.

| Work in millions | Seed / founder / word | Ordered source and witness | Ordered source, lookahead witness | Lookahead source, ordered witness | Lookahead source and witness |
|---:|---|---:|---:|---:|---:|
| 3 | 7719310 / 024 / 4 | 210 | 211 | 211 | 211 |
| 3 | 7719311 / 001 / 0 | 175 | 176 | 176 | 176 |
| 3 | 7719312 / 043 / 295 | 205 | 206 | 206 | 206 |
| 12 | 7719310 / 018 / 293 | 210 | 211 | 211 | 211 |
| 12 | 7719312 / 056 / 0 | 249 | 250 | 250 | 250 |
| 48 | 7719312 / 049 / 3 | 275 | 273 | 273 | 273 |

In all six cases either route to the improved incumbent reproduced the change. The lower endpoint never differed between the two crossed arms. This is consistent with sensitivity to the incumbent. It gives little reason to attribute the change specifically to additional grammar productions. At three million work the chart was incomplete on 16 of 112 calls. In one crossed call (test-031, word 16), the new source with old witness gave 410 while the improved literal gave 404. Recording the best available checked incumbent and chart completion separately matters under tight limits.

The most informative reversal occurred at 48 million work on test-049. The ordered pair verified [275, 376] while the lookahead pair verified [273, 374]. Its structural floor fell by two. At 12 million on test-056 the multiblock floor increased by one while the upper fell by one, from [249, 352] to [250, 351]. In a joint optimizer, retain both proof receipts with their own sources. A stronger upper witness can change which lower-proof search deserves the next budget. Measuring only the last interval would lose some of that information.

## Reproduction

The first command reconstructs proposals from the original four-job snapshots and checks the admission ledgers. The last reruns the native verifier on every crossed proof. To repeat physical admissions from scratch use fresh output directories with the same input archive, omitting `--check`. The two earlier panels also need the adjacent `atg-native-adapt.VO62Qkr5` archive.

~~~sh
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
Q=../ogi-phylo-results/atg-directed.LnrCh2No
for seed in 7719310 7719311 7719312
do
  python -B docs/atg/phase_tie_repair.py "$Q" --seed "$seed" --cpus 0,2 --check
done
python -B docs/atg/phase_tie_proof.py "$Q" --check
~~~
