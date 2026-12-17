# Replacement search for d10 after pairing and triple separation

**The independently verified interval for d10 improved from 627–629 to 628–629.** A version 6 certificate excluded every integer assignment with score at most 627. The incumbent tree is still 629. The proof and source are in `branch/issued`.

The decisive experiment was the last set of 884 triples. The fitted objective stayed at **626.4567719176**, yet those rows excluded all 24 assignments in the last local search. This separates improvement of the continuous relaxation from removal of integer obstructions. All 93 distinct assignments seen in the five audited panels failed the augmented bank.

## What was measured

A point contains 667 integer site excesses and 774 occurrence coordinates. The base is 375, so at cost 627 the site budget is 252. Each search used the conservative [site projection and occurrence lift](alternatives_branch.md) to reduce dimension. A retained solution passed an exact nonnegative integer check on every unprojected row as well. A repeated site pays once per operand, including repeated uses of one site within a pair or triple. Every added pair was checked against its two archived primitive supports. Pricing is a numerical diagnostic. Only a separate native replay can establish the validity and objective of a published certificate.

For points with equal site budget the transfer distance is half their site L1 distance. One transfer moves one paid unit from a site to another. The neighborhood tests enumerate deletions of zero, one or two units followed by the same number of additions. The [cover search](preserve_cover.cpp) prioritizes a violated row and explores each possible repair, while permitting multiple units at the same coordinate. It covers the whole ball when the search does not hit its cap. All six sets of neighborhood checks ran without reaching the cap of 64 per origin and distance. Projecting away occurrences enlarges the search space, so an empty result in that space rules out every occurrence reassignment at the tested distances.

| Bank | Rows | Fitted floor | Experiment and exact outcomes |
|---|---:|---:|---|
| base | 993,406 | 626.214625 | Restore Deeper plus two quartet and eight transfer rows. Six of 17 remain. Their two-transfer neighborhoods give 41 distinct assignments. |
| tight | 1,002,437 | 626.239025 | Add 9,031 pairs from the first targeted scan. All 41 fail. |
| union | 1,008,861 | 626.239025 | Add 6,424 more pairs. Zero replacements at distance at most two around any of the 41. |
| triad | 1,013,160 | 626.257764 | Add 4,299 triples. A fresh branch search found a solution at minimum distance eight from the 41. Its local neighborhood yields 11 assignments. |
| pass2 | 1,026,978 | 626.363523 | Add 13,818 pairs. The 11 and their distance-two neighborhoods fail. Fresh branching finds a point six transfers from the nearest of those 11. |
| pass3 | 1,038,978 | 626.447338 | Price 12,000 pairs on the new optimum. The new point and 13 neighbors survive. |
| wedge | 1,039,185 | 626.447345 | Add 207 distinct triples. |
| pass4 | 1,042,097 | 626.447345 | Add 2,912 pairs. Eight of the 14 remain. |
| pass5 | 1,053,600 | 626.456772 | Add 11,503 pairs. The same eight remain. Around all 14, including defeated origins, find 24 distinct survivors. |
| pass6 | 1,054,484 | 626.456772 | Add 884 triples. Every one of the 24 fails at least 869 new rows. |

The five complete panels are `transfers`, `known`, `broad`, `late`, and `final`, with 17, 41, 11, 14 and 24 members. Six of the first also occur in the second, and eight of the fourth occur in the last. The exact matches are by site excesses. The structural coordinates are checked separately. For comparison, the separately priced 30 pairs in `growth/grand.exact` excluded just zero-based IDs 18 and 22 of the 24 final survivors. This is a retrospective, differently sized control. The last triple menu was targeted on the new solution, and neighboring points share much of its support. These results do not establish forecasting performance or global exclusion.

## Why branching closed the gap

The ordinary price-only control, `triples/pass6`, certified the exact rational charge 195767741089/312500000 and rounded to 627. No triple in the last batch had a positive price there. Twenty-four exact assignments satisfied the preceding bank at 627. This demonstrates that no valid rounding or splitting of those preceding inequalities alone could establish 628.

The new version 6 proof issues each paid pair or triple against independently checked unit projection rows. It retains all repeated site coefficients. Starting from the total excess budget 252, the verifier partitions all possible integer assignments into disjoint boxes by exhaustive binary splits. At each leaf, let nonnegative masses \(m_i\) combine the original inequalities \(a_i^T x \ge b_i\), and let \(p\) charge the sites with one and the occurrence variables with zero. For box bounds \(l,u\), the certified price is

\[
375+\sum_i m_i b_i+\sum_j\min(r_j l_j,r_j u_j),
\qquad r=p-\sum_i m_i a_i.
\]

Nonnegative site costs bound each site by 252. Each occurrence coordinate is bounded by the site excess available to its bridge. Every leaf price exceeds 627, with a smallest value of **15675001540547/25000000000**. No primal feasibility or optimality judgment from the floating-point solver enters the certificate.

The final search made 4,735 solves and 722,734 pivots with 1,059 full scans. Early strong-branch dual solutions closed 375 leaves, and another 92 were closed at visited nodes. The resulting 933-node tree has depth 20 and uses 2,835 ordinary proof rows, including 1,671 pairs and 246 triples. Of the 884 final offers, **29 distinct rows supported 144 leaves**. The first 4,299 triples supplied 200 rows across all 467 leaves. These counts describe the particular certificate. They do not prove that the contributing rows are individually necessary.

Native replay reported 6,876,122,513 work and a peak of 30,651,593 bytes. The arithmetic checker separately reconstructed all 467 leaf bounds. A clean reissue from the saved tree reproduced the receipt, native replay metadata and arithmetic audit byte for byte. The proof SHA-256 is `fc14d65830abcbb2324a06fee8f8142d13f43badbfe1d51edec99747db164ad5`.

## Where 629 is blocked

A single extra unit at one site can restore a defeated cost assignment, even after the 627 exclusion. We tested all 667 choices for every archived origin, fixing its occurrence coordinates. Only previously violated rows need attention during enumeration since all site coefficients are nonnegative. Every accepted repair was subsequently checked on all 1,054,484 rows, including occurrences. There were **1,226 distinct site assignments at 628**, archived in 20 `next*.points` files. These are feasible points of the finite relaxation. They need not be realizable trees, so d10 remains open. Issuing more rounded inequalities or exhaustively splitting the current system cannot certify 629.

The last 24 points admit **exactly the same 45 one-site repairs**. The resulting Cartesian product has 1,080 origin-site combinations and 1,038 distinct assignments. The sites and exact locations in the repair archive are in `family.json`. To price a candidate inequality \(a^T x \ge b\) against every pair of an origin \(x_i\) and a repair site \(j\), evaluate

\[
g_{ij}=b-a^T x_i-a_j.
\]

A positive entry excludes that combination. The unthresholded matrix has rank at most two for each inequality. Thus the direct control can score all 1,080 combinations with just 24 dot products and 45 coefficient lookups. Exact counts should deduplicate repeated assignments. A spectral experiment could instead forecast which new supports break the shared repair set and which avoid leaving the same surviving columns after several purchases.

## Search and controls

The first ordinary branch ran for 100 nodes and 160,609 pivots. The next one explored 248 nodes and 339,484 pivots. Full LP separation was limited to two rounds on fractional nodes, with unrestricted row checking of every integer proposal. Strong-branch probes used seven and four candidate columns respectively. A leaf must supply a nonnegative integral price combination with sufficient excess after allowing the branch box. A complete split tree, checked by exact arithmetic and replayed natively, is necessary for issuing a branch proof.

Two additional diagnostics did not resolve pass2 and pass3. The cached pass2 variant kept a working set of near-binding rows, scanned the full matrix periodically and on integral candidates, and counted 26 full scans plus 725 local passes at interruption after 453 nodes. Its tree grew deeper. The ordinary pass2 run found the witness in 478 full scans. This is useful evidence against measuring search efficiency via scan count alone. The envelope MILP on pass3 retained 80 variable columns around the root prices and earlier panels. Successive solutions violated 39,628, 32,620, 13,334 and 2,032 constraints before its 80-second cap. Neither timeout nor a restricted infeasibility result is a proof.

## Reproduction

Run from the repository root with the archived numerical environment. The main script reconstructs the banks in a new directory from the fixed menus and repeats the searches. It allows extra wall time on the second and final branches for slow hosts. Place the new directory immediately under the phase archive so the emitter can locate the earlier structural banks. To audit the frozen outputs without refitting, run just the audit and test commands on the existing branch directory.

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
W=../ogi-phylo-results/atg-cursors.dIplKHsI
R=../ogi-phylo-results/atg-turns.jvVVmx1v
D=$R/branch
bash docs/atg/turns_branch.sh "$W" "$R" "$(mktemp -d "$R/branch-rebuild.XXXXXXXX")"
python -B docs/atg/turns_branch_audit.py "$D" pass6 "$W/branch/transfers.points" "$D"/{known,broad,late,final}.points
python -B docs/atg/turns_branch_test.py "$D"
python -B docs/atg/turns_branch_verify.py "$D"
python -B docs/atg/turns_branch_family.py "$D"
```

The cache and MILP variants can be repeated after reconstruction. The final two commands rerun the closing search and reissue the receipt on a new path. Timings include periods of CPU throttling, and search limits should be treated as diagnostic.

```bash
python -B docs/atg/turns_branch_search.py "$D" "$D/pass2" "$D/coarse.point" mesh2repeat --seconds 360 --near
python -B docs/atg/turns_branch_box.py "$D/pass3" "$D/boxrepeat" "$D/broad.points" "$D/known.points"
python -B docs/atg/cursors_branch_search.py "$D" "$D/pass6" "$D/full2.point" repeat --target 627 --seconds 245 --probes 4 --rounds 2 --keep 1400 --near
python -B docs/atg/turns_branch_proof.py "$D" "$W/growth/deeperbase" "$D/pass6" "$D/repeat.tree" repeated "$R/release/triple/bin/larch3" --goal 627
```
