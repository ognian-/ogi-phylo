# R15 · Sharing strong-branch work across d10 repairs

The [R14 compact run](R14-branch.md) spent 50.9% of its branch work on trial solves. Each rejected assignment admitted every inequality it violated, and the next traversal could spend another third of the remaining work on trials. This experiment separates two interventions. One pools the trial allowance. The other recovers prior splits and rechecks every reusable leaf against the enlarged matrix.

**The cumulative limit held across repairs, and all 636 historical leaf offers revalidated.** Neither intervention raised the d10 bound. The native banks still verify at 616, the retained historical proof at 628 and the verified tree at 629. The largest opportunity in the historical search is to reduce the size of the relaxation after its first repair.

## Five policies on one verified bank

`certify --resume DIR --out NEW --compare-repairs --split-work N` checks the frozen checkpoint, discards old branch history and fits the root once. It then uses five private compact searches with the same initial matrix, work ceiling, memory limit and advice. Each strong search can keep a selected trial's exact child exclusion. Only the replay arms carry a traversal prefix between repairs.

| Arm | Trial allowance | Prefix between repairs |
|---|---|---|
| `ordinary` | No trials | Empty |
| `renewed` | R14 stopping rule per traversal | Empty |
| `cumulative` | Hard third of the original branch cap | Empty |
| `renewed_replay` | R14 stopping rule per traversal | Revalidate |
| `cumulative_replay` | Hard third of the original branch cap | Revalidate |

Use `--fixed-bank --strong` for one run and add `--cumulative-trials`, `--revalidate` or both. The cumulative limit applies to trial work including scans, basis copying, temporary bounds, numerical solves and exact trial payment tests. The solver reserves enough work to remove temporary bound rows before starting a trial. A partial candidate never supplies a payment. The allowance is a fraction of the **allocated** budget. A run that finishes early can still spend more than one third of its **consumed** work in trials.

The private prefix records the previous compact row mask. Replay translates the old physical ordinals, checks every split against its current box and redoes integer exclusion with the remapped terms. The [ledger](R15-branch.tsv) reports prefix writing, physical row mapping and accepted leaf work. Preparing a row mask contributes to both `checkpoint_write_work` and `mapping_work`. The branch meter charges it once, so use `work` for totals. The solver checks each candidate from serialized bytes before selecting the least expensive verified improvement. The [driver](benchmark-r15-branch.sh) then verifies the promoted receipt with only source and proof, and checks that the original checkpoint bytes were preserved.

## Which rows reject survivors?

For each assignment rejected by the full bank, the [event ledger](R15-branch-rejections.tsv) reports the active row count, the one-based index of the first violation among omitted rows in physical order, and the number of violations. The tested fraction is

\[
\frac{\text{active rows}+\text{omitted rows through the first violation}}{\text{all rows}}.
\]

It measures how quickly that scan order could reject the assignment. If \(v\) of \(m\) omitted rows reject the point, a uniform permutation puts the expected first hit at \((m+1)/(v+1)\). This gives an order-only comparison on the same recorded assignments. Every actual repair scans all omitted rows, activates every violation and closes the subset under dependencies. The ledger records the first sixteen rejections per arm and the native totals cover every rejection. Its cumulative work counters stop after detecting the rejection, before hashing that assignment or starting the next repair.

**The violation matrix has a special structure here.** Let \(S_j\) be the rows violated by a rejected assignment \(x_j\) of one monotone compact search on a fixed bank. Every later assignment must satisfy all rows in \(S_j\). Thus the nonempty sets \(S_j\) are pairwise disjoint. Exactly one inequality per rejected assignment is necessary and sufficient to exclude those recorded points using the original inequalities. This counts inequalities alone. A serialized proof must also carry their dependencies, and admitting fewer rows online could produce different points.

For \(V_{ij}=\max(0,b_i-a_i^\top x_j)\), this implies \(V^\top V\) is diagonal within such a search. Its singular values measure individual violation magnitudes. To study complementary constraints, cross-score points from sibling searches against a common bank, score additional inequalities withheld from admission, or measure near-tight slack alongside violations. Restrict any forecasting features to points and rows already available at prediction time.

## Held10 at 601

All searches rejected three assignments and reached a full-bank survivor. Such a survivor need not be a feasible tree. The first budget matches R14. The 66-million diagnostic was chosen after seeing the first result to let the first repair proceed and make the cumulative limit bind later. Values below are branch work in millions.

| Budget | Ordinary | Renewed | Cumulative | Renewed + replay | Cumulative + replay |
|---:|---:|---:|---:|---:|---:|
| 2,000 | **7.95** | 78.48 | 78.48 | 30.26 | 30.26 |
| 66 | **7.95** | 56.97 | 29.34 | 30.26 | 26.05 |

At the larger budget the cumulative cap never bound. Replay saved 61.4% of strong branch work by reusing 51 splits across the three repairs. No leaf was available for reuse. The third rejected assignment violated five rows with replay and four without it. The final survivor digests also differed. Retaining a path can change which points are discovered even when it preserves no payments.

At the smaller budget, the cumulative cap was 22 million units. It cut trial spending from 49.02 to 21.39 million without replay, and from 25.49 to 21.28 million with replay. Within each replay setting the rejected sequence and final survivor hashes were unchanged. Ordinary search remained the least expensive policy.

The active subset grew from 360 of 2,163 rows to 407 or 408. The first omitted violation was at position 13 on the first repair, 320 on the second and 317 or 198 on the third. The mean tested fraction was 27.94% without prefix reuse and 26.11% with it. The corresponding random-order expectations were 30.82% and 29.92%. These percentages exclude the final assignment that passed the entire bank.

## Other native banks

The R11 prefix control at 613 discarded 12,802,814 bytes of incoming history. No arm reached a repair under the two-billion-unit cap. Ordinary search closed 297 boxes and all four strong arms closed 235. The cumulative limit kept trial work at 666,289,713 against the renewed rule's 667,022,696. No proof gained a point. Partial box counts alone do not measure progress toward closing the entire root.

Both R12 compact banks share a parent at 615. **All ten proofs verified at 616** with their initial subsets. Branch work below is in millions and the leaf counts are from the completed proofs.

| Bank | Initial rows / full rows | Ordinary | Renewed or cumulative | Either with replay | Leaves, ordinary / strong |
|---|---:|---:|---:|---:|---:|
| compact-repeat | 496 / 59,952 | 353.04 | **286.58** | 286.79 | 19 / 13 |
| compact-new | 438 / 61,574 | 417.10 | **139.29** | 139.45 | 19 / 8 |

Neither bank needed a repair. Replay preparation cost 208,914 and 156,927 units respectively. All four strong policies produced the same bytes within each bank. Both panels chose `renewed` by a tie with `cumulative`. Trials used 70.1% and 83.3% of the consumed branch work, well within one third of the original two-billion allocation. A running percentage of work spent would limit these successful early probes.

Restoring and fitting the banks took 16.27 and 17.51 billion units. The complete five-arm panels consumed 18.26 and 18.97 billion generation units including internal candidate checks. Outer verification took another 177.3 and 178.3 million, and the standalone replays 98.0 and 99.0 million. On Held10, the R11 prefix and both R12 banks, the matched ordinary and renewed arms reproduced the [R14 ordinary and deep-reuse controls](R14-branch.tsv) in work, counts and digests.

## Historical support at 627

The [historical control](R14-branch.md#historical-support-at-627) uses the 2,835 inequalities selected for the old 628 proof. Removing all 467 leaf payments and every split, then repacking those rows, gives a separately verified v5 receipt at 627. All five arms start from its 284 active rows with 64 billion units each. This is assisted branching. The [operand audit](R15-operands.md) investigates autonomous recovery separately.

All five arms exhausted their work caps. No arm reached a full survivor or finished the proof. Work through each rejection and trial totals below are in billions. Fresh closures count visits across traversals, which may revisit the same box. Replayed payments are listed separately.

| Arm | First rejection | Second rejection | Trial work | Fresh closures | Replayed payments | Final rows |
|---|---:|---:|---:|---:|---:|---:|
| Ordinary | 6.971 | — | 0 | 986 | 0 | 1,054 |
| Renewed | 4.931 | 26.142 | 32.596 | 643 | 0 | 1,278 |
| Cumulative | 4.931 | 26.142 | 21.333 | 604 | 0 | 1,278 |
| Renewed + replay | 4.932 | 26.047 | 30.430 | 621 | 636 | 1,351 |
| Cumulative + replay | 4.932 | 26.047 | 21.333 | 563 | 636 | 1,351 |

The renewed arm reproduced the [R14 extended compact search](R14-branch-extended.tsv). Pooling cut trial work by 34.6% without replay and 29.9% with it. Both pools still had work left at the second rejection. Changing the allowance preserved the rejection sequence within each replay setting.

Replay accepted 659 splits and all 636 payments across two repairs. It first rechecked 233 leaves and then 403, including the first 233 again. The 636 accepted leaf visits cost 5.43 million units. Writing prefixes cost 3.93 million with renewal and 3.89 million with pooling. This cheap replay changed which second point was found. The work to a second rejection fell by only 0.36%. There is no completed proof to rank these policies by their cost to certify 628.

The first strong-search rejection had **958 violated rows among 2,551 omitted**. The first hit came second. Adding all violations and their dependencies grew the active bank from 284 to 1,245. The next search then cost over 21 billion units. Without replay the next point violated just 33 of the remaining 1,590 rows and the first hit was at 591. With replay it violated 106 and the first hit was at 63. A random order would put those hits at 46.8 and 14.9 on average. Physical order thus required testing 64.76% or 46.14% of the full bank including the active rows. The final subsets used 45.08% and 47.65% respectively.

The complete invocation consumed 327.18 billion generation units including 7.16 billion to restore and fit. The outer verifier and the independent source-and-proof replay each spent 6.82 billion units. Both accepted the preserved 627 parent byte for byte.

## What to test next

The two entire omitted-row scans cost only 188,743 units in each strong historical search. **Spend that small scan budget to choose a cheaper next LP.** Compare the first hit, a low-cost hit after including all dependencies, a small diverse subset and the current all-violations policy. Keep every admitted row. Check every omitted row before calling an assignment a full survivor, and revalidate every retained payment under the new row map. Count the scan and admission costs, work to each subsequent rejection, and total work through verification. An earlier first hit can save a scan while making the next repair more expensive.

## Reproduction

Use the matching native executable on the same inputs. The [CLI regression](benchmark-r15-branch.test.sh) compares all five arms with separate invocations, checks truncation and exercises a discovery campaign with an early challenge sharing the trial budget. The [branch tests](../tests/topology_certify/production_branch.cpp) sweep trial caps, and the [compact tests](../tests/topology_certify/production_branch_bank.cpp) check exact replay, rejection traces and the shared limit after row growth. The historical seed is the separately reverified v5 control extracted from the [R14 historical split receipt](R14-branch.md#historical-support-at-627).

~~~bash
A=$HOME/github/ogi-phylo-results
S=$A/larch3-r13.0nYf7N7K/d10
R=$A/larch3-r14.Gf6cTdtK/d10
L=/tmp/larch3-prod-dev/larch3
D=$(mktemp -d)
P=publication/benchmark-r15-branch.sh
publication/benchmark-r15-branch.test.sh "$L" "$D/cli"
for name in held prefix compact-repeat compact-new; do
    "$P" "$L" "$S/$name/seed" "$D/$name"
done
R15_BRANCH_LIMIT=66000000 "$P" "$L" "$S/held/seed" "$D/held66"
R15_BRANCH_WORK=720000000000 R15_BRANCH_LIMIT=64000000000 \
    "$P" "$L" "$R/historical-seed" "$D/historical"
publication/benchmark-r15-branch-collect.sh "$D" held held66 prefix compact-repeat compact-new historical
~~~

The [summary audit](benchmark-r15-branch-summary.sh) checks event ordering, trial caps, revalidation counts, candidate and winner accounting, checkpoint identity and standalone verification. The [collector](benchmark-r15-branch-collect.sh) checks d10 observation and reference hashes, the winner's serialized leaf count and the saved manifests. Panel costs appear on each arm's row and are charged once per invocation.
