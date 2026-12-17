# Can an alternative derivation improve the next move and the later search?

**At nomination, yes. After eight jobs, the result is uncertain.** Searching four positions on each source within two changes of the incumbent improved the sum of 64 immediate scores by 11 over scanning only the incumbent. It found 214 distinct improving neighbors outside the incumbent's improving neighborhood, versus 43 with the same number of randomly chosen positions. At the registered 256M publication deadline it saved 19 over the incumbent control, with a paired 95% interval from −6 to 51. The evidence supports a larger move menu. It leaves the choice of which moves to pursue open.

## Frozen comparison

The archive is `../ogi-phylo-results/atg-alternatives.IorJGfXi`. The [registered design](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/rights/plan.json) covers the broad openings. The [separate scheduling study](alternatives_panel.md) uses the same founders with different admissions, verification allowances and search horizons. These are 64 new synthetic founders, seed 7719323. All figures below are sums over founders. A lower tree score is better. The finite NNI oracle describes a local neighborhood. It supplies **no all-topology lower bound**.

1. Acquire each unoptimized singleton and apply the [fixed-winner procedure](preserve_rights.md) to the supplied complementary pair. Pay for the broader grammar in each case with zero search jobs. All 64 openings achieved the target. Their score fell from 26,574 to 20,058, and they offered 5–257 physical paths each. Only the broad side enters this test.
2. Start the native producer on the same committed grammar and checked witness in each arm. The 64 multifurcating founder paths are outside this binary experiment. All 2,140 binary paths were enumerated without truncation in the exhaustive scan. The source cap was 4,096 per founder, with 500M work, 512 MiB and 30 seconds available for a quote. The producer uses exact whole-tree scores and shares identical subtree computations. Each candidate is free to reassign internal states.
3. Scan all 52 incumbent nearest-neighbor interchanges. For each distinct additional source within the indicated score slack, test either all 52 positions or four of them. The original ranked mode transfers the four best incumbent move positions by serialized traversal index. The random control uses the same four seeded positions per founder across the eligible sources. Equal move counts allow a direct ranking comparison. The separately tested aligned traversal belongs to a later build.
4. Save the strict winner or abstain on a tie. Seal all nominations before purchases. Submit that single donor to the chart, then run unguided search with seed 788039, immediate paths and 5M path work. Use two jobs, restore for two more, then restore for a final four jobs. Search restarts can reorder tied witnesses. This schedule was held fixed across policies.
5. Pay each arm its own quote and actual continuation costs. The 512 logical assignments reduced to 204 physical branches by exact donor bytes within founder, including abstentions. All 612 suffix calls and the 128 singleton and broad acquisitions had independent replay receipts. The audit reconstructs each publication from the ledger and checks the final work against the original native counters. The independent Python oracle matched the 384 native proposals including parent prices, chosen positions, trees and cache counts.

## Immediate access

| Policy | Eligible sources including incumbents | NNI evaluations | Novel strict neighbors | Founders with novelty | Score | Quote work |
|---|---:|---:|---:|---:|---:|---:|
| Incumbent only | 64 | 3,328 | 0 | 0 | 19,792 | 9.344M |
| Random four, slack 2 | 197 | 3,860 | 43 | 21 | 19,791 | 9.944M |
| Ranked four, slack 2 | 197 | 3,860 | 214 | 48 | 19,781 | 9.950M |
| Ranked four, slack 4 | 392 | 4,640 | 347 | 54 | 19,779 | 10.040M |
| All positions, slack 4 | 392 | 20,384 | 495 | 56 | 19,773 | 11.431M |
| All binary sources | 2,140 | 111,280 | 589 | 57 | 19,773 | 17.908M |

Each novel count deduplicates named improving neighbors within founder. A source may be worse than the incumbent and still enable a better next move. Six ranked slack-two winners came from a parent one change worse, three from a parent two changes worse. Relative to incumbent-only, these nine improvements saved 11 with interval 4 to 18. Relative to the random control they saved 10 with interval 4 to 17. Every offered minimum survived admission at its quoted price. The chart added no further immediate decrease.

Slack four reproduced every unrestricted winning file. Full enumeration bought 94 additional strict neighbors without changing any winning price. The unrestricted scan reported 392,992 cache hits and 143,828 misses, versus 55,656 and 20,020 for ranked slack two. Peak native producer storage ranged from 0.87 MB for incumbent-only to 9.67 MB for exhaustive. Source caps will matter on larger physical grammars.

## Search and identical publication deadlines

| Policy | Jobs 2 | Jobs 4 | Jobs 8 | Full work | 64M | 128M | **256M** | 512M |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| No donor | 18,937 | 18,677 | 18,606 | 9.709B | 18,911 | 18,845 | 18,820 | 18,613 |
| Incumbent only | 18,894 | 18,663 | 18,619 | 9.581B | 18,891 | 18,853 | 18,793 | 18,629 |
| Random four, slack 2 | 18,896 | 18,666 | 18,619 | 9.586B | 18,891 | 18,853 | 18,795 | 18,629 |
| Ranked four, slack 2 | 18,878 | 18,658 | 18,602 | 9.599B | 18,876 | 18,833 | **18,774** | 18,610 |
| Ranked four, slack 4 | 18,879 | 18,664 | 18,608 | 9.630B | 18,882 | 18,839 | 18,780 | 18,616 |
| All positions, slack 4 | 18,890 | 18,680 | 18,622 | 9.631B | 18,898 | 18,853 | 18,794 | 18,630 |
| All binary sources | 18,890 | 18,680 | 18,622 | 9.638B | 18,898 | 18,853 | 18,794 | 18,630 |
| Offline spectral, slack 4 | 18,883 | 18,673 | 18,612 | 9.649B\* | 18,890\* | 18,843\* | 18,784\* | 18,620\* |

\* The offline spectral arm quoted 19,773 on 4,640 queries. It used 3.54 CPU seconds and 25,001 Python cache misses. Its displayed native work excludes that producer, making these deadlines optimistic. The Python and C++ work units differ. The [accompanying signal study](alternatives_signal.md) isolates changes in winning topology, labels and order. The immediate tie alone gives no advantage to the spectral operator over the aligned direct controls.

The primary ranked policy beat incumbent-only on four founders at 256M, tied on 57 and lost on three. Its savings relative to the equal-query random control were 21 (−3 to 53), and relative to no donor 46 (−2 to 93). At eight jobs it beat incumbent-only on three, tied on 58 and lost on three, saving 17 (−8 to 50). Its gain over no donor narrowed to four (−43 to 52). Intervals use 5,000 paired whole-founder resamples, seed 7719323. These correlated comparisons have no multiplicity correction.

Local leads frequently reversed. The exact oracle had 14 initial wins and no losses versus incumbent-only. By job eight it had three wins, four ties and seven losses among those 14, losing three points in aggregate. For example, on test-020 the all-position winner entered at 281 versus 283 but finished at 269 versus 258. On test-026 it entered at 364 versus 366, lost ground at jobs two and four and then won 344 versus 349. Test-059 finished ten points ahead of incumbent-only and one behind no donor.

### Meter and proof ownership

The deadlines are measured prefixes of complete runs. These are retrospective cuts at actual publications. They give no online guarantee about stopping the next action. A commit can publish its checked tree before the associated proof finishes. Only a verified receipt can raise a lower bound. Costs include the original acquisition, broad admission, quote, profiles, imported and committed files, chart, trace, membership, publication, producer, proof and internal verification. Unsuccessful verification attempts consume work. External replay and common menu preparation are separate. The paired menu and broad selection scripts recorded 22.29 and 8.56 CPU seconds respectively. The full ranked slack-two path used 144.37 solver CPU seconds including quotes, plus 262.71 for independent replay.

An exploratory [planning sensitivity](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/rights/planning.tsv) charged 12.5M units per measured CPU second. Add both menu construction times before the broad opening and the Python spectral time before its own proposal. Ranked slack two then scored 18,782 at 256M, compared with 18,804 for incumbent-only, 18,803 for random and 18,792 for the spectral arm. At 64M this accounting delayed several broad admissions, moving ranked slack two to 20,034. Host frequency varied across runs.

The common singleton used the panel's 59M per verification and 60M total reserve. The broad opening and suffixes allowed 3M proof work per invocation and 120M **per independent verification**, including repeat attempts. The grader checks every attempt and charges all attempts. Each policy retained the best verified floor on its own history even if another branch supplied the best tree. At 256M all founders had a checked upper bound. Ranked slack two reached eight jobs on 54, two jobs on two, and zero search jobs on eight. Every arm retained 58 floors totaling 12,162 over the covered founders. At job eight all retained 59 totaling 12,281. Relative to incumbent-only, ranked slack two improved one paired floor at job two by one and tied all covered floors at job eight. Equal sums can mask individual changes. A missing proof remains missing in the coverage counts.

## Exploratory test of merging both NNI winners

After observing the registered results, we tested the 14 founders with a strict all-position slack-four lead. The other 50 shared the same physical branch. We charged both native scans on all 64 to identify the two winners. Two interventions used one merged grammar, swapping admission order. A third kept two separate grammars, spending two jobs on the better immediate winner, two on the incumbent-derived donor and four more on the current leader. All continuation decisions used the two-job scores alone. Each extra last pair was actually run, and all 14 matched the corresponding six-job prices. These are exploratory comparisons on the same cohort.

| Policy | Jobs 4 | Jobs 8 | 256M | Full work |
|---|---:|---:|---:|---:|
| All positions, slack 4 alone | 18,680 | 18,622 | 18,794 | 9.631B |
| Admit incumbent-derived first | 18,680 | 18,622 | 18,794 | 9.612B |
| Admit all-position winner first | 18,680 | 18,622 | 18,794 | 9.612B |
| Separate two-job trials | 18,695 | 18,613 | 18,785 | 10.178B |

All 56 donor admissions succeeded. Both orders produced byte-identical grammars and witnesses at admission. Ordered winners agreed with the single all-position branch at every measured checkpoint. A 34.19M drop in internal verification work outweighed the extra quote and intake. Search producer work was unchanged. The separate trials selected the incumbent-derived branch eight times. Relative to the single all-position policy they saved nine after eight jobs, with interval −11 to 36.

Exact named topology counts explain the difference. On those 14 founders the initial broad grammars contained 726 distinct trees in sum. Each single admission brought this to 743. Merging reached 760, precisely the union of the two single languages. At job eight, the two single trajectories contained 815 and 818 respectively. The merged grammar contained 836, retained all 818 from the all-position trajectory and missed 58 on the separate incumbent trajectory. Only one topology was exclusive to the merged language. The count intersects admissible physical parent sets across siblings to respect their dependence.

This suggests testing two explicit search cursors when merging the competing donors leaves the winning witness unchanged. Let each cursor start from its own donor and charge each cursor for its proposals. Combine the two sets of rights in the chart after each cursor advances. Compare against a two-branch race and a single merged cursor at a common publication deadline. The relevant forecast target is the number and quality of **future exclusive proposals** that survive admission, together with the verification cost of each switch.

## Reproduction and receipts

The preserved archive contains absolute input paths, executable hashes and independent replay outputs. Use the same checkout and sibling archive layout. The following commands reconstruct the menus and recheck saved invocations, publications, costs and tables. The solver already ran its independent replayer for each paid call. These checks use the saved replay receipts.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
V=$(realpath ../ogi-phylo-results/atg-alternatives.IorJGfXi)
python -B -m unittest discover -s docs/atg -p 'alternatives_rights_test.py'
python -B docs/atg/alternatives_rights.py "$V" --check
python -B docs/atg/alternatives_rights_price.py "$V" --check
python -B docs/atg/alternatives_rights_price.py "$V" --map --check
for step in pay grade planning dual race dual_grade support; do
    python -B "docs/atg/alternatives_rights_$step.py" "$V" --check
done
~~~

For a new archive, initialize the panel and paired inputs first, write the design to `rights/plan.json`, then run opening and native pricing without `--check`. The spectral menu and its lock must exist before the mapping step. Dispatch payment and grading only after the mapping seal. The optional dual experiment requires its own `rights/dual/plan.json` and is specific to these 14 active cases. See `rights/grade/{sources,totals,budgets,comparisons,deltas}.tsv` for aggregate and paired outcomes, `outcomes.tsv` and `frontiers.tsv` for individual trajectories, and `rights/dual/{support,work,totals,comparisons}.tsv` for the extra studies.
