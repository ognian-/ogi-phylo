# d10 signed edits and cycle pricing on replacement assignments

The 21 inequalities selected using only E2 exclude all 55 checked E2 assignments and 420 of 500 E3 assignments. Seventeen of the E2 exclusions and 152 transfers to E3 require allowing positive slack in a cycle operand in this menu. A fresh E9 assignment that survived the combined earlier bank fell to one new pair after 11,000 directed support proposals. **The verified interval remains 628–629.** These panels comprise integer cost vectors admitted by a relaxation. Excluding them does not by itself prove a better global bound.

All inputs below refer to the d10 source used in the stitches receipt. E is the sum of increases from the verified 629 reference at the 667 site coordinates. The sum of decreases is E+1. The proof bank also has occurrence coordinates, which remain intact in the branch archives. Comparisons here deduplicate on site vectors and use integer substitution. See the [branch enumeration code](futures_branch.py) for enumeration and domain limits. E4 here has a restricted 37-site increase domain.

## Keeping the reusable part of each price

A cache unites 721,010 supports from the preceding edits with older primitive projections. Retain the largest historical positive debit per identical unit support, subject to native checking before admission. Store the 1,433,811 supports and 39,959,128 incidences in both directions. For support U with debit b, cache the slack at reference v. For assignment x update only postings at changed sites, adding the full signed coordinate change to each affected slack. The cache took 13.2 process seconds. Every operand sampled by the primary price scan is checked against an independent sparse dot product.

A pair U,V gives a constraint with the sum of the two incidence vectors, even on overlapping sites. Its debit is the sum of primitive debits plus the incidence graph cycle rank r. Thus at slacks p and q an exclusion requires p+q < r. Rank one needs two tight operands. The first screen allowed 0+0 and 0+1, the deeper screen also allowed 1+1. A rank-three pair alone took 5 of the last 13 E2 targets. Its slack combinations there were 1+1 on three assignments and 0+2 on two more, reached by scoring the same row on every target. The positive-rank kernel cross-checks each local separator with a reference rank computation. The selector groups exact slack-response vectors across the panel before greedily covering remaining assignments.

Three controls used nominal 550 candidates per slack. Balanced sampling stratifies by reduction since the reference, splits unchanged prices by archive age, and adds a quota for each decreasing site. Signed sampling takes half by largest reduction and half uniformly from the remainder. Uniform samples without replacement. Each run stops for grading at its last completed round within 9,976,450 pair tests. Uniform forward was interrupted after 22 rounds under host throttling. Its realized budget defines this retrospective comparison.

| Candidate sampling | Forward hits of 55 | Reverse hits of 55 | Forward tests | Reverse tests |
|---|---:|---:|---:|---:|
| Uniform | 3 | 24 | 9,976,450 | 9,976,450 |
| Balanced | 23 | 18 | 9,920,805 | 9,656,420 |
| Signed | 20 | 28 | 9,976,450 | 9,976,450 |

Ordering has an effect as large as sampling. Reversing the roster raised uniform coverage by 21, changing the signed advantage over uniform from 17 assignments to four. Signed improved both orders at this seed. The auxiliary crossed-order controls were run after freezing the issued menu and supplied no claims to it. Candidate preparation, actual CPU cost and random seeds need matching across more instances before choosing a default.

| E2 menu | Pair tests in new scan | Claims cumulative where joined | E2 | E3 |
|---|---:|---:|---:|---:|
| Balanced forward | 18,901,084 | 10 | 38 | 268 |
| Signed reverse | 15,418,150 | 8 | 30 | 200 |
| Union | — | 17 | 42 | 304 |
| Add rank-three pair | 57,419,792 | 18 | 47 | 358 |
| Add signed completions | 5,693,080 | 21 | 55 | 420 |

For the last eight E2 targets, a separate quartet scan over 339,423 supports tight on one or more targets returned 43,089 corners and one useful response covering two. It cost 46.9 CPU seconds. Directed completions instead remove up to two increased sites and insert up to two decreased ones. At width 32 the procedure can vacate a position outside the decreasing sites. Repricing 101,045 distinct proposals via the existing connector and attachment kernels retained 12,374 with positive debit and slack at most one somewhere. One primitive removed three survivors, then two pairs removed the remaining five. This pass cost 89.7 CPU seconds including pair search. E3 results above measure transfer from E2 on the same instance, with no E3 labels used in those selectors. The assignments share sites and ancestry so they are not independent replicates.

## Later rounds

A separate 80-round balanced pass on the 142 E3 vectors surviving the initial 18 claims added 15 claims. The 36-row union with the E2 completions covers 460 of 500 E3. The combined branch bank with other families at this point left 30 targets. Signed completions on those 30 took 13. The quartet scan took 15 independently and 16 together with the completions, despite examining 395,008 corners over 493,101 tight projections at a cost of 224.7 CPU seconds. A further two adaptive pairs raised joint coverage to 21. Separately a 100-round signed screen on E4 after the first E3 edit pass made 7,176,510 comparisons and took 33 more of 239. On the independent E9 witness, 576,201 historical pair tests failed. Editing yielded 1,150 near-tight operands and 2,065,528 comparisons, returning 2,016 separators compressed to a single pair. No tree or integer optimum is inferred from this witness.

The final 57 claims comprise 52 pairs and five primitive claims. Among the assignments actually excluded by the claims, the table assigns credit first to any violated primitive among the 109 operands, then to a pair with both operands tight, then to all remaining pair exclusions. The last column before total isolates assignments missed by restricting this menu to primitive checks and 0+0 pair pricing.

| Frozen panel | Primitive | Both tight | Positive slack required | Total |
|---|---:|---:|---:|---:|
| E2 | 7 | 32 | 16 | 55/55 |
| E3 | 75 | 268 | 140 | 483/500 |
| E3 remaining at combined stage | 1 | 17 | 3 | 21/30 |
| E4 restricted, combined stage | 13 | 102 | 28 | 143/309 |
| Fresh E9 | 0 | 1 | 0 | 1/1 |

Search is an offline proposal experiment on a single case. Pair counts exclude price recomputation and the hidden and branch studies. CPU logs vary with throttling and do not establish end-to-end advantages. A useful next test would reserve equal work per unresolved family and compare targeted changes against paired random edits of the same sizes and terminal widths. The repeated gap at positive slack warrants indexing contact rank above one even on branches that have no tight quartet hits.

## Replay

The issuer inserts primitive support premises into the prior v6 receipt and shifts hybrid ordinals and references in the leaf combinations before native replay and independent exact reconstruction. New claims have zero payment. Their acceptance tests the proposed rows while all old positive payments and the 467-leaf split remain fixed. Each replay directory includes source.pb, proof.txt, rows.json, index.json, replay.json and audit.json. The index lists all referenced primitive supports and debits. replay2 covers the initial 36 claims, replay3 adds the first 19 residual claims and replay4 adds the remaining two. The native executable SHA256 starts with f43ee2c87dbc9621. replay4 was accepted at 8,566,482,262 native work and 31,486,809 peak metered bytes. The arithmetic audit reconstructed 3,146 rows and 933 tree nodes. Proof SHA256 is fec7173828c38bd44c0b648fa935f7ca774360b0d0d13f42e7a1a37910f59490.

Run from repository root with the archived environments available. Use a new directory for Z. The previous archives supply the native proposal kernels and the proof source. Logs in the original run are under F/dual. The numerical identifiers d2 through d4 in this section denote replacement layers of d10.

~~~bash
set -eu
export OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONPATH=docs/atg
export PATH=/tmp/larch-atg/env/bin:$PATH
P=../ogi-phylo-results
W=$P/atg-cursors.dIplKHsI
D=$P/atg-turns.jvVVmx1v
S=$P/atg-stitches.OhN7cZKH
F=$P/atg-futures.nXwQj86H
B=$F/branch
Z=$(mktemp -d)
lib=$S/dual/pairs.so
run_dual() {
    module=$1
    shift
    python -B "docs/atg/futures_dual_$module.py" "$@"
}
scan_dual() { run_dual prices "$Z" "$W" "$lib" "$@"; }
edit_dual() { run_dual edit "$Z" "$W" "$lib" "$@"; }
run_dual test -v
run_dual cache "$S" "$W" "$Z"
scan_dual warm "$B/d2.points" --size 550
scan_dual signed "$B/d2.points" --size 550 --mode signed --reverse
scan_dual uniform "$B/d2.points" --size 550 --mode uniform --rounds 22
run_dual union "$Z" first "$B/d2.points" --members warm signed
scan_dual stage "$Z/first.points" --size 1450 --mode balanced --seed 287 --both
run_dual union "$Z" second "$B/d2.points" --members first stage
run_dual squares "$Z" "$W" "$D" square "$Z/second.points"
edit_dual flex "$Z/second.points" --both
run_dual union "$Z" outside "$B/d3.points" "$B"/d3.*.points --members first stage
scan_dual seed3 "$Z/outside.points" "$Z"/outside.*.points --size 180 --mode balanced --seed 41 --rounds 80
run_dual union "$Z" initial "$B/d2.points" "$B/d3.points" "$B"/d3.*.points --members first stage flex seed3
edit_dual d3 "$B/five.points" --batch 1250 --limit 4000 --seed 32653 --size 550 --both
run_dual squares "$Z" "$W" "$D" square3 "$B/five.points"
run_dual union "$Z" before4 "$B/d4.points" "$B"/d4.*.points --members d3
scan_dual d4 "$Z/before4.points" "$Z"/before4.*.points --size 220 --mode signed --seed 3391 --rounds 100
scan_dual fresh "$B/hot.point" --size 430 --both
edit_dual high "$B/hot.point" --batch 2800 --limit 11000 --seed 9473 --size 800 --both
run_dual union "$Z" left "$B/five.points" --members d3 d4 high
edit_dual more "$Z/left.points" --batch 2250 --limit 7900 --seed 173 --size 690 --both
scan_dual forward "$B/d2.points" --mode signed --size 550 --rounds 25
scan_dual reverse "$B/d2.points" --mode balanced --size 550 --rounds 18 --reverse
scan_dual uniformrev "$B/d2.points" --mode uniform --size 550 --rounds 25 --reverse
run_dual grade "$Z" "$B"
run_dual issue "$S" "$Z" replay4 initial d3 d4 high square3 more
~~~
