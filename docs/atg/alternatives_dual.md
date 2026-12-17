# D10 pricing against the next surviving assignment

**The cheapest repair moved from one site unit to two with no additional fractional LP gain.** Two newly generated projections jointly force at least two moves from each of the two previous score-625 witnesses. Four exact replacements attain that cost. The previous LP's minimax row by itself leaves a one-move repair from the second witness. Both choices yield 624.22882443 in the refitted LP. The [verified d10 interval remains 625–629](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/dual/direct4-625/verify.log).

[Archive](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/dual/) · [Frozen proposals](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/dual/freeze.json) · [Replacement checks](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/dual/distance.json) · [LPs](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/dual/lp.json)

## Proposal rules

Use the complete 599,916-row pair0 benchmark, 667 site coordinates, 774 occurrence coordinates, fixed base 375. The current views are the restored fractional optimum and the previous meta and push0 integer witnesses. All 1,441 coordinates must agree in a valid assignment. A projection sees only its chosen sites.

The [generator](alternatives_dual.py) samples 8,028 existing supports from rows tight on at least one current integer witness, near a fractional contact, or already paid. From each of four rankings it takes 64 parents. In each pass drop 2, 4, 6, 3 or 5 positions, then regrow one position at a time from 180 informative representatives. Parents have at least eight sites. Each extension uses the metric and connector screens, current deficits, a bonus for disconnected contact covers and seeded perturbations. Retain novel supports at or above contact, and probe up to 900 flagged supports per arm with an allowance of five million packed units each. Prices are advisory until the independent verifier checks the paid proof.

* **Direct** starts with maximum current deficit, plus smaller clipped terms for integer and LP contact.
* **Finite minimax** adds the weighted deficit over previous assignments, emphasizing those least covered by earlier selections via exponential reweighting. This is a greedy approximation. The LP game below separately searches the continuous old optimum.
* **Spectral** forms a row-by-observation matrix of deficits clipped to one unit on either side of contact. The columns sample seven integer histories and seven branch LP histories, each history carrying equal total weight. Regress away the intercept and clipped current deficits. Diagonalize the weighted residual Gram matrix and divide the leading 16 mode coordinates by the square root of the corresponding eigenvalue plus 2% of the largest. Favor rows that increase the log determinant of the selected feature Gram matrix with identity regularization. This rewards evidence in a previously unrepresented direction.
* **Shuffled** permutes those residual coordinates among rows before selecting. Finite minimax, spectral and shuffled all include the same term measuring average pairwise site co-occurrence in projections paid by the two earlier U6 split proofs. The shuffled comparator isolates feature alignment more closely than comparison with direct alone.

The [design](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/dual/design.txt) preceded generation. The [retained menus](alternatives_dual_menu.py) were frozen before reading the new replacement arrays. Aggregate changed-site counts and site indices from a parallel pilot had been visible. Neither the new assignments nor those aggregates entered the inputs. The far0 point was obtained by a separate search. Later portal and latch respond to growing banks, including rows shared across the parallel searches. Treat this as one prospective proposal run with dependent outcomes. Primary comparisons on new rows concern the two original anchors, the other 14 members of the 16-vector branch panel and far0. Complete neighborhoods and the later assignments are diagnostics.

## What generalized

An entry under survivors counts vectors that pass all new rows of the corresponding generator. Each passed the original pair0 bank first. The 14 belong to the one-transfer neighborhood. The two later assignments are portal and latch.

| Generator | Metric tests | Packed probes | Offers | Anchors left / 2 | Other panel members left / 14 | Far0 left / 1 | Later left / 2 | CPU s |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Direct | 204,403 | 900 | 60,837 | 0 | 0 | 0 | 2 | 3.40 |
| Finite minimax | 203,210 | 205 | 43,670 | 2 | 14 | 1 | 2 | 6.59 |
| Spectral | 198,173 | 900 | 39,189 | 1 | 9 | 1 | 2 | 5.68 |
| Shuffled | 196,346 | 12 | 45,304 | 2 | 14 | 1 | 0 | 5.78 |

Direct supplied two overlapping rows that exclude both original points. Spectral supplied another that excludes meta. The shuffled arm supplied the only row that excludes portal and latch. The 188,896 distinct offers have only 116 rows hitting any of the 132 checked points. This suggests keeping diverse generation routes and compressing by actual responses. It provides little support for privileging the residual spectrum in this instance.

[Grading](alternatives_dual_grade.py) compares independent generation with selection on a common pool. Keep all 1,214 strict offers against any of the three current views and a random 4,096 of the remaining 187,682. The direct, finite minimax and spectral rankings picked the same four rows first, in varying order. The shuffled ranking contained those four by position five. The top four excluded 128 of the 132 assignments, matching all 188,896 rows. Four escaped.

A **retrospective minimum pair** does just as well on this panel. The first and fourth direct nominations have debits 40 and 79. The first came from direct regrowth, the fourth from the shuffled generator. They exclude 110 and 19 assignments with just one common exclusion. The [full check](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/dual/audit.json) substituted all 132 points against every candidate. The best individual offer excluded 110, proving that two is the minimum required for this finite target. Two subsets of the top four attain the full coverage. The audit makes no uniqueness claim across the entire pool.

### Cheapest replacement at score 625

Define the distance as half the L1 distance between the 667 site vectors. Their sums both equal 250. Changes in occurrence variables cost nothing. The [exact small-transfer search](alternatives_dual_neighbors.py) initially holds occurrences fixed. It found 9 and 10 one-unit replacements, then 55 and 53 two-unit replacements, with no truncation. All were checked by exact arithmetic against the full matrix.

To lower-bound distance even with occurrence changes, [relax the bank](alternatives_dual_distance.py) by dropping all 810 rows with any positive occurrence coefficient and erasing all remaining nonpositive occurrence terms. Every feasible vector still satisfies the resulting 599,106 site constraints. For each positive donor site, intersect all destinations whose coefficient covers the lost slack in every threatened row. This exhausts the one-unit moves of the relaxation. It returns exactly the same 9 and 10 site changes. Applying each candidate menu to these site vectors gives the lower side. Actual checked feasible assignments give the upper side. These bounds agree.

| Added to pair0 | LP after full separation | Cheapest site moves from meta / push0 | Survivors of 132 |
| --- | ---: | ---: | ---: |
| None | 624.08771544 | 0 / 0 | 132 |
| Old optimum minimax, one paid row | 624.22882443 | 2 / 1 | 22 |
| Retrospective pair | 624.22882443 | 2 / 2 | 4 |
| Direct top four, same set for spectral and finite minimax | 624.22882443 | 2 / 2 | 4 |
| Shuffled top four | 624.22882443 | 2 / 1 | 18 |
| Any top 64 | 624.22882443 | 2 / 2 | 4 |
| All 5,310 shortlisted offers | 624.23139025 | 2 / 2 | 4 |

The [continuous minimax](alternatives_dual_lp.py) caps site cost at the old LP optimum plus 0.0000001 and minimizes a common relaxation of the new rows. Omitted old rows are separated in batches of 256. The margin 0.917867 divided by budget price 127.205 forecasts a lower price of 624.094931. Hard refitting the single paid proposal establishes the larger numerical estimate in the table. All LP residual checks allow 0.000002. The new rows can block the cheapest replacements even when assigned zero LP mass.

The [four replacements](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/dual/live.points) all add a unit at site 494 and remove one at 371, using zero-based indices. They also survived the later 790,160-row wide bank. They are assignments in finite relaxations. They do not reconstruct trees.

### Repeating the search after new evidence

In an exploratory [second growth run](alternatives_dual_shift.py), force 371 into parents and omit 494. Regrow against those four replacements, signal and the wide LP. This tested 578,676 extensions over five perturbation passes per arm. The [cross-check](alternatives_dual_score.py) prices the resulting contacts against 195 different site assignments on wide. Direct supplied one row excluding 22. Finite minimax supplied one excluding 14. Spectral supplied 102 excluding 35. Shuffled supplied none. The 104 rows represented only **three binary response profiles** and excluded 36 together. In particular 101 spectral variations shared a response, also covered by direct. Combined with focus and chase, exclusions grew from 101 to 123. The 72 survivors agree with the separate joint check. This exploratory run used successive draws of one random stream, which confounds route and perturbation.

Rechecking 8,000 earlier contacts with larger packed probes found no improvement. On psignal, the [paired follow-up](alternatives_dual_follow.py) derived mandatory donors and excluded destinations from signs of the changes from the five previous assignments. The same random values indexed by slot and site applied to each arm. Across eight schedules and 1,051,856 extensions none excluded psignal. These results argue for testing a new structural family or occurrence coupling when the same narrow responses recur. A promising steering objective is to predict the cheapest remaining site transfer, then collapse identical response vectors before allocating more work.

## Verification and expense

The [native two-row refit](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/dual/direct2.log) charged 6,242,288,242,297 / 10,000,000,000 and verified 625 with upper 629. Work was 1,674,217,915 and peak bytes were 16,963,011. The [native four-row refit](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/dual/direct4.log) packed 144 primitives at 3,121,144,121,153 / 5,000,000,000 and verified 625 with upper 629. Work was 1,675,697,223 and peak bytes were 16,965,418. Each receipt charges only its paid rows. The [menu audit](alternatives_dual_audit.py) separately recomputes all four projection prices, ranking identity, full witness feasibility and minimum distances. The score record is unchanged.

Archive reconstruction took 7.93 CPU seconds. Selecting parents took 2.63 additional seconds and pooled retention 3.04. Generation costs above measure Python process CPU including in-process C++ routines. Packed child work, measured by probe counts and caps, is separate. The LP comparisons cost 44.38 CPU seconds total. The distance check cost 20.98. The forced and paired follow-ups cost 32.99 and 114.16 CPU seconds. Shared-host timings vary. Equal parent and slot budgets need different metric and network work.

## Reproduction

Run in the repository with neighboring archives available. The [locked generator source](../../../ogi-phylo-results/atg-alternatives.IorJGfXi/dual/orig/) precedes formatting. For existing outputs run the eight tests, the audit on the archive's dual directory and the verifier command below. For a new run use a fresh directory.

~~~sh
export PATH=/tmp/larch-atg/env/bin:"$PATH" OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
X=$(realpath ../ogi-phylo-results)
A=$X/atg-alternatives.IorJGfXi
T=$X/atg-preserve.NpNf9xFy
L=$T/release/install/bin/larch3
D=$(mktemp -d)
P=docs/atg
cp "$A/dual/design.txt" "$D/"
g++ -std=c++20 -O3 -march=native -shared -fPIC "$P/preserve_growth_metric.cpp" -o "$D/prices.so"
g++ -std=c++20 -O3 -march=native -shared -fPIC "$P/preserve_cover.cpp" -o "$D/fast.so"
python -B "$P/alternatives_dual_test.py"
python -B "$P/alternatives_dual_data.py" "$D"
python -B "$P/alternatives_dual.py" "$D"
for stage in menu neighbors grade lp distance audit network shift score; do
    python -B "$P/alternatives_dual_$stage.py" "$D"
done
python -B "$P/alternatives_dual_follow.py" "$D" psignal
python -B "$P/alternatives_growth_merge.py" "$D" "$X" "$L" pair0 direct4 "$T/growth/meta.point" "$T/growth/push0.point" "$D/live.points" --menus "$D/selected.json" --publish
python -B "$P/alternatives_growth_merge.py" "$D" "$X" "$L" pair0 direct2 "$T/growth/meta.point" "$T/growth/push0.point" "$D/live.points" --menus "$D/selected2.json" --publish
(cd "$D/direct4-625" && "$L" --script-mode submission --script verify.l3)
(cd "$D/direct2-625" && "$L" --script-mode submission --script verify.l3)
~~~
