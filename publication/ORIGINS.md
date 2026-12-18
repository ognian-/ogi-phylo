# Reconstructing the remaining records

18 December 2026 · [R11](ACTIVATION.md) · [Historical replays](../docs/atg/origins/history.tsv) · [New receipts](../docs/atg/origins/receipts.tsv) · [Study archive](../../ogi-phylo-results/larch3-origins.nETEeRzn/)

**d4 has two new all-topology lower bounds.** The unmodified production verifier accepts **11,047** from one v5 proof. A [research checker](../docs/atg/origins/join.cpp) verifies **11,048** from two v5 proofs by combining their exact charges against one site budget. The verified tree remains 14,227. The best research gap is now **3,179**.

**These are retrospective reconstructions.** Selection used offline LP fits, saved checkpoints and historical inputs. No new autonomous campaign was run. The earlier [native register](ACTIVATION.tsv) stays unchanged. All ten d-series tree targets had already been recovered from individual founders. Six cases have closed global gaps. Startmat has a separate [tree reconstruction problem](#startmat).

| Case | Verified tree | Autonomous LB | Previous best LB | Best single proof issued here | Best research LB | Native shortfall to research |
|---|---:|---:|---:|---:|---:|---:|
| d1 | 11,870 | 10,997 | 11,015 | 10,998 | 11,015 | 18 |
| d3 | 9,364 | 7,918 | 7,938 | 7,919 | 7,938 | 20 |
| d4 | 14,227 | 11,025 | 11,044 | **11,047** | **11,048** | **23** |
| d10 | 629 | 613 | 628 | — | 628 | 15 |

The new d1 and d3 proofs measure transfer into the native partitions. The original higher records remain valid. On d4 the previous lower-bound owner carried a 14,229 tree. The 14,227 tree has a different owner. All d-series controls below use UA 0 and matching observations, reference and scoring. Source files can differ. The stock verifier rejected all four attempts to transplant historical proofs onto the retained source files.

## The d4 result

Two different questions drove the experiment. How far can a complete refit go on the current rows, and what actually transfers across partitions? Starting with the retained [R7 d4 checkpoint](BANKS.md), each intervention below refits the indicated bank. These measurements do not form an additive decomposition.

| Available inequalities | Raw charge, approximately | Result | Evidence |
|---|---:|---:|---|
| Saved native proof | 11,024.63 | 11,025 | R11 replay |
| All 33,658 rows in that checkpoint, no historical rows | 11,026.19 | **11,027** | [Single proof](../../ogi-phylo-results/larch3-origins.nETEeRzn/packing/alone/) |
| Native bank plus all 2,584 historical shape projections | 11,030.67 | **11,031** | [Single proof](../../ogi-phylo-results/larch3-origins.nETEeRzn/packing/d4-q/) |
| Native bank plus every historical row having only site coefficients | 11,031.33 | 11,032 | Finite LP diagnostic |
| Historical bank plus every native row having only site coefficients | 11,043.34 | 11,044 | Finite LP diagnostic |
| Native bank plus historical incidence on shared blocks, with compatible ingredients | 11,046.17 | **11,047** | [Single proof](../../ogi-phylo-results/larch3-origins.nETEeRzn/packing/common/) |
| All 55,832 rows, site costs shared, occurrences private | 11,047.71 | **11,048** | [Two-part proof](../docs/atg/origins/joint.txt) |

**Where the advantage comes from.** Each structural partition has 964 blocks. The sets of original sites agree on 959, including 92 of 97 non-singletons. The retained partition already starts 13 points higher on its structural bound. The historical bank supplies incidence inequalities the stronger start did not find.

* Keeping the native partition intact and dropping historical bridges and incidences touching any changed block removes 5 bridges, 7,016 incidence rows and 417 dependent cuts. The remaining system still reaches 11,047. The single proof reissues the selected historical dependencies on the native frame. They include 60 incidence rows, 95 bridge entries, 24 shape rows, five two-site weight entries and eight cuts, counting ingredients. The verifier reconstructs every debit and rank from the target source.
* Reversing the restriction drops 5 native bridges, 3,299 incidence rows and 614 cuts. The fitted objective falls back to 11,043.335236. Keeping just the native incidence rows touching changed blocks alongside all historical rows reaches 11,044.564293. Keeping just the corresponding historical incidence rows alongside all native rows achieves the same rounded 11,032 as deleting historical incidences entirely. All these restrictions also drop dependent cuts.
* Combining the retained and earlier native openings alone leaves the fitted d4 ceiling at 11,027. The effect depends on what each search discovered. Different starting partitions alone did little.

[Block restrictions](../docs/atg/origins/blocks.tsv) · [Forward fits](../docs/atg/origins/refits.tsv) · [Reverse fits](../../ogi-phylo-results/larch3-origins.nETEeRzn/d4.reverse) · [Single-proof reconstruction](../../ogi-phylo-results/larch3-origins.nETEeRzn/common.py)

### Why the joined bound holds

For each candidate tree and internal labeling, let \(x_j\ge0\) be its excess over the singleton floor at original site \(j\). The same \(x\) has an [occurrence assignment](../docs/atg/incidence.md) in each partition. These assignments may differ. Write the two valid systems as

\[
 A_1x+B_1z_1\ge b_1,\qquad A_2x+B_2z_2\ge b_2,\qquad z_1,z_2\ge0.
\]

For each verified nonnegative packing \(y_i\), native replay checks \(B_i^\top y_i\le0\). Its exact remaining site capacities are \(r_i=\mathbf 1-A_i^\top y_i\). When \(r_1+r_2\ge\mathbf 1\) componentwise, adding the two inequalities gives \(\sum_j x_j\ge b_1^\top y_1+b_2^\top y_2\). The checker reads the rational packing charges verified by Larch3, subtracts the duplicate singleton baseline, then rounds once. Both final residue bonuses are zero. Neither proof's prior lower bound contributes.

\[
 \left\lceil 7{,}538.622754917 + 6{,}936.0870743078 - 3{,}427 \right\rceil
 = \left\lceil\frac{13{,}809{,}637{,}286{,}531}{1{,}250{,}000{,}000}\right\rceil
 = 11{,}048.
\]

The [left](../../ogi-phylo-results/larch3-origins.nETEeRzn/packing/left/) and [right](../../ogi-phylo-results/larch3-origins.nETEeRzn/packing/right/) v5 receipts individually report 10,933 and 10,920 because their existing priors exceed the partial charges. Their ordinary hybrid rows include validated rounded cuts. Each source and proof verifies independently. The [separate arithmetic audit](../../ogi-phylo-results/larch3-origins.nETEeRzn/independent/report.json) reconstructed the hybrid inequalities from the receipts and checked 9,223 and 7,674 touched private occurrence coordinates. **1,205 of 3,221 sites are paid by both sides**, 881 site capacities are tight and none is exceeded. A disjoint site partition would forbid those shared payments.

This is a useful shared-index construction. It couples relaxations through one vector of costs incurred by a single topology, while allowing each representation to retain its own private explanation. The relaxation can still admit vectors no tree realizes. A candidate branch search must check its site vector against every constituent bank.

## What the historical banks could prove

I removed one family at a time, removed every dependent rounded cut, and **refitted** the remaining integer-scaled rows. Each of the [42 controls](../docs/atg/origins/ablations.tsv) has both a feasible rational packing and a feasible rational cover checked by integer substitution. Their ceilings agree in every arm. This pins the rounded optimum of the ordinary fractional LP on that particular bank. Other structural choices, new inequalities, residual arithmetic and branching can beat it. The losses overlap and must never be added.

| Retained system after removal | d1 | d3 | d4 |
|---|---:|---:|---:|
| Complete historical bank | 11,015 | 7,938 | 11,044 |
| Remove all rounded cuts | 11,011 | 7,935 | 11,042 |
| Remove incidence rows spanning at least eight blocks | 11,015 | **7,860** | **11,031** |
| Remove incidence rows spanning at least five blocks | 11,015 | 7,823 | 11,004 |
| Remove all incidence rows | 10,977 | 7,787 | 10,925 |
| Remove all shape rows | 11,000 | 7,930 | 11,039 |
| Remove shape rows with three or more sites | **11,007** | 7,935 | 11,042 |
| Remove shapes having a nonunit site coefficient | **11,009** | 7,937 | 11,044 |
| Remove shapes with four or more sites | 11,014 | 7,937 | 11,043 |

The **final modular bonus** is a distinct mechanism from rounded cuts inside the bank. Copies of all three original v5 proofs verified at the same bounds after removing just the bonus. The [historical d3 intermediate](../docs/atg/resume_records.md) did need that correction to move from a raw 7,935.5 to 7,937. Preserve the mechanism and record its incremental payment separately.

**Discovery overlap was small.** In the [full saved native checkpoints](../../ogi-phylo-results/larch3-origins.nETEeRzn/overlap/arity.tsv), the counts of three-site shape rows were 666, 669 and 1,691. Even ignoring tip panels and coefficients, they covered **zero** of the 143, 29 and 13 three-site shapes paid directly by the historical d1, d3 and d4 receipts. This compares one stored snapshot per case and one inequality family. It cannot establish what was ever proposed, which masks were dropped or whether other rows imply the same facts.

### d1

The [historical sequence](../docs/atg/resume_points.md) started this last ascent from a 17,204-row bank with a **checked integer assignment at 11,007**. Further consequences of those rows alone could not exclude that assignment. One search added 422 projections to reach 11,012, then 35 more and 24 rounded cuts for 11,013. A separate four-site search reached 11,014. Merging 65 additional projections from that search, then retaining 11 more cuts after two passes, yielded 11,015.

* [Exact provenance](../../ogi-phylo-results/larch3-origins.nETEeRzn/d1/diagnostic.json) shows that 52 of the 65 imports ended up directly paid. Of 392 paid projections introduced after the integer checkpoint, 17 were tight and 51 slack on that assignment. Filtering only for immediate violation would have lost all 68.
* [A matched restart control](../docs/atg/reach_counter.md) on the same final bank reached 11,006 from inherited prices at 4,096 pivots. A positive basis reached 11,015. Retaining the full basis including zero-valued entries converged at 1,190 pivots. A [different native cut search](../docs/atg/reach_points.md) also reached 11,015 from the penultimate bank with prepared masses. Only five of its 32 new cuts exactly matched the historical 11. Preparing the restart was extra work.
* The retained and historical partitions share **zero of 341** non-singleton site sets. The R7 early opening shares all 341. Repricing all 724 historical shapes against the retained bank gives a [verified 10,998](../../ogi-phylo-results/larch3-origins.nETEeRzn/packing/d1-q/). The two native banks together still fit near 10,997, while adding the same shapes to both reaches 11,001.68 in the LP. Complementarity depends on which observations the partition exposes. It would be premature to replace the retained starter with the early starter.

**Automation target.** Keep two independently grown projection portfolios on a common opening. Use both current fractional covers and several checked integer assignments. Reserve space for tight and mildly slack projections, doubled coefficients and short four-site extensions. Merge and deduplicate by reconstructed inequality, carry zero-valued basis entries where valid and try two short rounded-cut passes. Compare with mass-only restarts and full admission on the same input. On this bank, extending incidence width beyond four was a low priority.

### d3

The [large jump](../docs/atg/flow_bank.md) from 7,858 to 7,931 came from extending groups of structural blocks that earned payment, including ingredients of paid cuts. Discovery added one block, combined overlapping groups and tried pairs of high-conflict additions. It recomputed binary dependencies on each enlarged group. Old dependencies can disappear. The later [four-bank union](../docs/atg/resume_records.md) had 26,027 rows. Even every two-site projection left its raw optimum at \(9521089/1200\). Nine accumulated refits with 25,905 offers supplied 31 additional paid shapes, including 28 triples and two doubled coefficients, to reach 7,938.

* [Recipe reconstruction](../../ogi-phylo-results/larch3-origins.nETEeRzn/d3/summary.json) traces the 71 entries missing from the first expansion to 16 shapes in the old imported menu, 24 incidence rows and the 31 late additions. The `third` and `all` banks together with the additions cover every final recipe. Other banks could have influenced discovery.
* Only 16 of the 31 late additions violate the initial exact cover. Nine were tight and six slack. **22 first appeared after refit five**, and only two of the five paid at five remained paid at nine. Two initially unpaid pairs became useful once triples arrived.
* The old receipt directly pays 80 incidence rows spanning at least eight blocks. The retained one pays zero, despite 1,044 such rows in its checkpoint. The old bank has 4,986. The historical structural bound is 7,770 against today's 7,834, with zero common non-singleton sets. Adding all 2,717 historical shapes to the retained bank reaches a [verified 7,919](../../ogi-phylo-results/larch3-origins.nETEeRzn/packing/d3-q/). A larger width limit by itself misses the problem.

**Automation target.** Give paid incidence groups and their cut ingredients a persistent extension queue. Start with widths four, six and ten, then allow sixteen when profitable. Compare coverage of wide groups, their admission, payments after refitting, and surviving dependencies separately. Follow with contrast-level projection separation on a persistent LP. The earlier structural opening is a control for what the current partition prevents.

### d4 discovery before the new join

The [flow search](../docs/atg/flow_bank.md) reached 11,039, [continued separation and pricing](../docs/atg/adapt_pack.md) reached 11,042, and [a residual correction](../docs/atg/next_records.md) reached 11,043. A 22,160-row union still had a two-site ceiling of \(1203601/109\) before rounding. The [13-refit search](../docs/atg/resume_records.md) accumulated 17,489 offers, then issued one new pair and 13 triples for 11,044. The same 14 recipes with no fresh rounds achieved 11,044 on two richer historical banks and only 11,043 on the first expansion.

The [new projection audit](../../ogi-phylo-results/larch3-origins.nETEeRzn/d4/debits.tsv) found a cheap test. On all 1,023 tips plus the fixed reference, eight debits follow from the number of distinct profiles and six need one extra unit for disconnected components. A Hamming spanning tree of the same cost supplies a matching upper witness on each panel. The historical named-tip optimum also agrees. Nine of the 13 triples include multistate sites. The triple offers first appeared in rounds two through six, even though the objective stayed flat through round three.

**Automation target.** Use full-terminal profile counts and verified connector lower bounds to screen supports cheaply. A spanning tree by itself is an upper witness. Check accepted inequalities exactly before issuance. Keep distinct winners for individual state contrasts within a site. The [historical generator](../docs/atg/resume_bridge.cpp) separated by contrast. The [native generator](../src/topology_certify_bridge.cpp) already understands binary contrasts and doubled normals, but groups winners by original site and lane. The [controller](../src/topology_certify_wide.cpp) also limits admission and alternates the search with other work. Test breadth, schedule and refit completion independently before adding new arithmetic.

## d10

The record was set by **constructing long interacting operands, then targeting integer survivors**. The historical stages raised the global bound through 604, 610, 621, 622, 624, 625 and 627 before the [split proof](../docs/atg/turns_branch.md) at 628. The later receipts retain the same 604 prior. These are milestones in growing a bank, never additions of the successive integer bounds.

[Active](../docs/atg/active_parity.md) and [Foundry](../docs/atg/foundry_parity.md) used broad parity search and regrowth through losing prefixes. [Bundles](../docs/atg/bundles_connect.md), [Preserve](../docs/atg/preserve_growth.md) and [Alternatives](../docs/atg/alternatives_growth.md) grew complementary supports, passing 821,000 rows. [Cursors](../docs/atg/cursors_growth.md) edited individual projections and members of paid pairs, tried substitutions and insertions, and paired near-tight operands even if they had no individual violation. Edited partners accounted for 46 of 55 paid pairs at the first 627 result. Limiting cycle rank to one under the same allocation lost an integer point.

### How much each layer bought

I reconstructed the 2,835 inequalities in the 628 receipt, recovered the 1,620 distinct operands referenced by its pairs and triples, and refitted the indicated subsets. These are retrospective controls on the issued support. They omit the branch boxes. An optimizer discovering these operands would have to pay for their construction.

| Row selection | Rows | Fitted charge | Rounded LP |
|---|---:|---:|---:|
| Retained native checkpoint, all families | 43,966 | 611.921251 | 612 |
| Historical receipt without pair or triple interactions | 918 | 621.465526 | 622 |
| Same plus individual operands | 2,538 | 624.608688 | 625 |
| Same plus pairs | 4,209 | 626.408167 | 627 |
| Operands with triples instead of pairs | 2,784 | 626.014728 | 627 |
| Original historical receipt, all ordinary inequalities | 2,835 | 626.456772 | 627 |
| All historical rows and their individual operands | 4,455 | 626.456772 | 627 |
| Preceding system plus native checkpoint | 48,421 | 626.456772 | 627 |

[Exact brackets](../docs/atg/origins/d10.tsv) · [Operand audit](../../ogi-phylo-results/larch3-origins.nETEeRzn/operands/results.tsv)

Branching already buys a point over the native fractional ceiling. The main difference is upstream. The 628 receipt uses 1,671 pairs and 246 triples. Median operand width over 4,080 uses is 30 against 12 in the retained 613 receipt. Even folding equivalent state partitions, only two of the historical operands were available across the R5 full checkpoint and its proof weights. The R11 large-prefix restart had one. Neither could instantiate a complete historical pair or triple. These counts establish limited overlap, without implying those literal operands are the only route to 628.

At the end of the historical search, 24 checked integer assignments at 627 still satisfied 1,053,600 inequalities. [Targeted triples](../docs/atg/turns_triple.md) added 884 rows. They left the reported root LP score unchanged, received zero payment there and excluded all 24. Of the 884 additions, 29 were used across 144 leaves of the resulting 467-leaf proof. The 933-node tree required 4,735 solves and 722,734 pivots. Trial child solves already closed 375 leaves. Later [path-claim experiments](../docs/atg/horizons_branch.md) still found 101 explicit assignments at 628 passing 1,218,607 rows. Reaching 629 requires additional constraints on that system. These assignments need not correspond to trees.

**Automation target.** Index the operands of paid pairs and triples as first-class mutation parents. Retain long supports through unprofitable single edits and rank a partner by the resulting interaction. Preserve multiple feasible challenger assignments, including neighbors of recently defeated points. Form wedges of two tight cycle constraints with a common center and price triples on these assignments. Keep a separate admission quota for integer exclusions regardless of root payment. Use measured child bounds to select splits and keep valid trial closures. Current [growth](../src/topology_certify_growth.cpp), [complement search](../src/topology_certify_complement_search.cpp) and [R11 persistence](ACTIVATION.md) provide starting points. Measure the strongest root charge before spending the large branch budget.

## Startmat

The separate [lineage and input hashes](../../ogi-phylo-results/larch3-origins.nETEeRzn/startmat/README.md) resolve the 126-point tree difference. Fresh verification of the R5 solution gives **52,783–59,532**, UA 2. The historical lower certificate paired with the donor witness gives **52,783–59,406**, UA 1. Observations and reference match. The lower bound is already reproduced.

* R5 gave SPR 180 seconds, had no drift pulses and finished the lead at 59,541. Indexed repair gained nine. An earlier serial native run from the exact same 59,946 founder used a 900-second SPR window and 13 drift pulses. It reached 59,427, then 59,424, 59,423 and **59,422**. The two budgets and executables differ.
* One 59,408 donor came from a 59,416 repaired tree, a Hamming graft DAG and a complementary 59,434 tree. The other came from a 59,412 parent and three distinct repairs at 59,411, 59,410 and 59,410. The [production reproduction](QUALIFICATION.md) already combined the two 59,408 trees to 59,407 and used indexed repair to reach 59,406. That timing excludes donor acquisition.
* First repeat the longer founder run with explicit time and CPU accounting. Retain tied and stalled literals by distinct clade and repair coverage. Recombine independently repaired descendants and compare against another equally funded single trajectory. Introduce the more expensive graft path only as a separate arm. A lone `--refine` run can skip the exchange path without a donor or plateau.

## Recommended order for automation

1. **Finish pricing a fixed checkpoint.** Start on d4. Export every active and dormant inequality to the native refit, log restricted-master termination, reopen zero-valued basis entries and compare against the original mask. Require a standalone 11,027 v5 proof without any historical rows or offline prices. The exact offline control establishes that these rows suffice.
2. **Transfer structural dependencies, starting with common blocks.** Map each block by its original site set, reconstruct tip ranks and validate every inequality under the receiving partition. Rebuild cut dependencies by recipe and check all debits. Preserve an alternative partition when a profitable ingredient cannot transfer. Use 11,047 as a diagnostic target with the historical donor. The cold comparison must pay for its own donors.
3. **Generate the missing portfolios.** Run the d3 paid-group expansion and the d1 contrasting projection searches as separately budgeted generators. Keep a dormant pool, repeated covers and refit histories. On d4 rotate the small set of disputed blocks while retaining the shared structure. Compare common-block transfer, two independent partitions and one longer run with the same total work. The native-only two-opening control shows why copying more banks indiscriminately is insufficient.
4. **Price across partitions and time.** Share the site columns and allow private auxiliary columns in the master LP. Pass back site prices to local separators. Verify each selected contribution at exact precision. Generalize the two-receipt checker to a versioned manifest before production use. For spectral experiments, log how a proposal changes feasibility across partitions, covers and repair neighborhoods. Predict *future* payment or exclusion after conditioning on current violation, direct ranking and group size. Hold out entire lineages. Test whether predictions add previously unseen supports. Report accuracy and resource costs separately.
5. **Run d10 and Startmat as distinct tracks.** For d10 compare long-operand construction, integer separation and strong branching in that order. For Startmat measure the cost to regenerate both donors from one founder. A replay, saved fit, imported menu or prepared donor never counts as a cold win.

Keep the strict cold thresholds at least 11,015, 7,938, **11,048** and 628 for d1, d3, d4 and d10 going forward. A single-receipt production comparison can also report 11,047 as a separate d4 milestone. Use identical input pins, count preprocessing, discovery, refitting, proof writing and verification, and keep the original R11 register for comparisons to previous experiments.

## Reproduction

The [proof bundle](../../ogi-phylo-results/larch3-origins.nETEeRzn/larch3-origins-proofs.tar.gz) contains seven ordinary proof and source pairs, a Linux research checker, exact checksums and the independent arithmetic summary. Its SHA-256 is `d27211b38bf8d0696d4c0829103fb626f6270a368872908c7c93387993c0d143`. The checker uses the unmodified Larch3 production runtime, libogi and ckit. It is built separately and is excluded from publication. Python and the LP solver are unnecessary for verification.

Run from the research checkout with the same compiler and library locations as R11. Use a fresh build directory. The [historical controls](benchmark-origins.sh) need the original research archives too. With only the bundle, omit the last two commands.

~~~bash
A=$HOME/github/ogi-phylo-results
F=$A/larch3-origins.nETEeRzn
L=$A/larch3-activation.r4byyuCr/verified/install/bin/larch3
S=docs/atg/origins
T=$(mktemp -d)
(cd "$F" && sha256sum --check package.sha256)
tar -xzf "$F/larch3-origins-proofs.tar.gz" -C "$T"
(cd "$T/packing" && sha256sum --check SHA256SUMS)
cmake -S "$S" -B "$T/build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER="$HOME/install/gcc-trunk/bin/g++-trunk" \
  -DLARCH3_LIBOGI_SOURCE="$HOME/github/public/libogi" \
  -DLARCH3_CKIT_SOURCE="$HOME/github/public/ckit"
cmake --build "$T/build" --target origins-join -j6
J="$T/build/origins-join"
"$S/replay.sh" "$L" "$J" "$T/packing" > "$T/issued.tsv" 2> "$T/join.txt"
cmp "$T/issued.tsv" "$S/receipts.tsv"
cmp "$T/join.txt" "$S/joint.txt"
"$S/check.sh" "$J" "$T/packing"
publication/benchmark-origins.sh "$L" "$A" "$T/history"
cmp "$T/history/results.tsv" "$S/history.tsv"
~~~

The [new verifier tests](../docs/atg/origins/check.sh) check both orders and reject repeated payments, different datasets and a modified objective. The [historical register](../docs/atg/horizons_intervals.tsv) pins the old source and proof hashes. The [earlier controls](../docs/atg/origins/history.tsv) include the tree owner's own lower bound, which can be much weaker than the separately verified best bound. Verifier work counts in that table are specific to the R11 build.

The [offline archive](../../ogi-phylo-results/larch3-origins.nETEeRzn/README.md) contains the reconstructed banks, fit witnesses, provenance audits and scripts. LP solves used SciPy and HiGHS for research. The saved rational witnesses were rechecked without relying on solver status. In the [forward fit table](../docs/atg/origins/refits.tsv), a few d1 covering points lie within a small fraction of a unit above an integer. When the two ceilings differ the rounded optimum remains unresolved. The verified receipts establish only their stated lower bounds. No timed comparison between the historical and current generators is claimed.
