# R16 · Which violated inequalities should enter the next d10 relaxation?

The [R15 experiment](R15-branch.md) found a strong branch search that rejected one integer assignment by 958 omitted inequalities. Adding them all and their prerequisites grew the compact bank from 284 rows to 1,245. The next rejection cost more than 21 billion work units. Scanning the inequalities was cheap. Here we retain the full scan and vary how many rows enter the next LP.

**Selective repair kept the historical LP small and exposed recurrent violations, with no bound gain over the matched control.** The policy reaching a second rejection earliest fell behind by the eighth. These fixed native banks reached 616. The separate [projection and operand experiments](R16-projections.md) reached 618 through further discovery. The assisted repack retained 627, the historical proof establishes 628, and the best verified tree costs 629.

## What changed

`certify --resume DIR --out NEW --compare-admission --split-work N` opens a frozen bank once and runs four searches. Each starts from the same matrix and root advice with private LP state and no incoming prefix. Each receives up to \(N\) branch units, including a cumulative allowance of \(\lfloor N/3\rfloor\) units for trial branching. Every repair replays the available prefix, checks each split in its box and revalidates every reused leaf against the enlarged matrix. Every complete proof must independently verify from serialized bytes. The single-policy equivalent uses `--fixed-bank --strong --cumulative-trials --revalidate --admission MODE`.

| Mode | Admission rule |
|---|---|
| `all` | Add all violated rows. This reproduces the R15 cumulative search with replay. |
| `first` | Add the first violated row in physical order. |
| `light` | Add the violation with the fewest additional rows including all prerequisites. Break ties by the number of coefficient entries in that closure, then physical order. |
| `diverse` | Start with the light choice. Add up to three more hits, greedily maximizing new columns covered per unit of closure size. Stop when no new column is covered. |

Closure size for the diversity ratio is the sum of new rows and coefficient entries. Each candidate is costed against the same active bank before the batch. Shared dependencies count once within a candidate. The actual compact projection closes the union under dependencies, including a cut's unpaid ingredients and any virtual operands. This ratio estimates sparse storage, with no assumption that it predicts pivot count.

Each rejection adds at least one exactly violated inequality permanently. A later assignment must satisfy it, so the recorded rejections within an arm are distinct. A point becomes a survivor only after satisfying **every** omitted inequality as well as the active matrix. A survivor can still fail to represent any tree. An interrupted scan, ranking pass or traversal cannot certify a point or lift the bound.

The [ledger](R16-repair.tsv) reports direct admissions, all positive hits including repeats, ranking work, prefix costs and independent replay work. Active rows include dependencies. At a work limit the last direct admissions may still await projection. Preparing a prefix mask contributes to both mapping and writing counters and is billed once. The [event ledger](R16-repair-rejections.tsv) includes cumulative work through selection, before hashing the rejected vector. Native records cover the first sixteen rejections per arm. Aggregate counts include all completed repairs.

## Held10 at 601

The four native searches started with 360 of 2,163 inequalities. All reached a full-bank survivor and retained 601. Work is in millions of branch units. The smaller budget repeats the retrospective R15 diagnostic with a 22-million trial allowance.

| Mode | Rejections | Positive hits | Rows admitted | Final rows | Work at 2,000M | Work at 66M |
|---|---:|---:|---:|---:|---:|---:|
| All | 3 | 48 | 48 | 408 | **30.258** | **26.051** |
| First | 8 | 97 | 8 | 368 | 39.049 | 29.588 |
| Light | 8 | 97 | 8 | 368 | 39.067 | 29.606 |
| Diverse | 3 | 51 | 12 | 372 | 32.124 | 26.138 |

All four arms encountered the same set of 48 distinct violated inequalities. First and light found identical rejected sequences and the same final point. The additional cost of light was 17,401 ranking units and 80 units collecting candidates. Diverse reached the same final point as all with a quarter of its direct admissions. It took 6.2% more work at the larger budget and 0.33% more at the smaller one. Cutting the budget preserved the rejection and survivor hashes for every policy.

## Native controls without repairs

The R11 prefix bank at 613 discarded 12,802,814 bytes of incoming history. Each policy used 390 of 3,835 rows, 818 solves, 28,051 pivots and 1,999,938,499 branch units. All stopped after 235 closures without a rejection, a survivor or an improved proof.

The compact-new bank at 615 used 438 of 61,574 rows. All four policies completed the same eight-leaf proof at 616 in 45 solves, 1,552 pivots and 139,447,615 branch units. Each verified from bytes. The entire four-arm run consumed 18.46 billion generation units including restoration, plus 178.29 million for outer verification and 98.95 million for standalone replay. The SHA-256 digest of the final proof was `24d3910afe2587b33be0c55310e88027087ebcad5e303ec9b67aa082669883f5`.

The [collector](benchmark-r16-repair-collect.sh) found exact agreement with [R15](R15-branch.tsv) on all five all-admission controls. The 255 compared fields include frozen bank identity, work, pivots, rejection digests, candidate proof bytes by hash and revalidated leaf counts. The two budgets on Held10 reuse one bank.

## Historical support at 627

The [historical seed](R14-branch.md#historical-support-at-627) comes from an independently checked repack of the 2,835 inequalities in the retained 628 proof after removing every split and leaf payment. Each arm starts from a 284-row relaxation with 64 billion branch units. This tests assisted search on historically selected support. No historical inequalities or prices enter the native banks.

All four arms exhausted their work caps. None reached a full-bank survivor or a completed proof. All preserved the verified 627 parent. The timings below are cumulative branch work in billions, including trial solves, exact checks, admission and replay.

| Mode | Work through second rejection | Work through eighth | Rejections | Positive hits | Rows admitted | Final rows | Pivots |
|---|---:|---:|---:|---:|---:|---:|---:|
| All | 26.047 | — | 2 | 1,064 | 1,064 | 1,351 | 404,987 |
| First | 19.752 | **37.716** | 8 | 7,498 | 8 | 292 | 872,878 |
| Light | **14.102** | 63.283 | 8 | 7,306 | 8 | 292 | 873,916 |
| Diverse | 19.733 | — | 2 | 1,922 | 8 | 292 | 866,456 |

Light reached the second rejection with 45.9% less work than all. By the eighth, first had overtaken light. The steepest change was the fifth light rejection, which cost another 34.27 billion units after the fourth. In the first policy the sixth through eighth rejections were only 70.9 million units apart. These came without a new leaf closure. Rejection counts therefore mix cheap nearby assignments and expensive new searches.

Each selective policy ended with 10.30% of the bank active, compared with 47.65% for all. The first rejection under all also activated three prerequisite rows. The selective policies ran more than twice as many pivots under the same cap. All three kept the LP small enough for substantially more solves. The resulting number of rejected points alone gives no comparison of the cost to prove 628.

Revalidation accepted every offered payment. All, first, light and diverse respectively rechecked 636, 10,202, 15,737 and 1,160 leaf visits. Light spent 114.32 million units rechecking those visits and 32.28 million writing prefixes, together 0.23% of the branch budget. Its eight complete omitted-row scans and admission rankings cost less than a million units. Repeated leaf visits include repeated checks of the same box. Neither those visits nor the larger number of fresh closures constitutes an assembled proof.

Generating the entire panel cost 263.18 billion units. The outer verifier and a separate source-and-proof replay each consumed 6.82 billion and confirmed the preserved parent byte for byte.

## Recurrent violation supports

For inequalities \(i\) and rejected integer points \(j\), let \(V_{ij}=\max(0,b_i-a_i^\top x_j)\). Two columns have positive inner product exactly when their points violate a common row. Adding all hits forces disjoint supports. A selective policy can leave an inequality dormant and see it violated again. On Held10 the number of unordered column pairs with positive inner product was 0 of 3 for all, 9 of 28 for first and light, and 1 of 3 for diverse. These counts establish a source of off-diagonal signal. Forecasts still need prospective controls.

An exact set-cover calculation asks how many inequalities suffice to reject the recorded points. For each row, encode its positive columns as a bit mask. Pick an uncovered point and minimize over all masks containing it. Each step costs one and removes that mask from the remaining points. Memoize the minimum by the remaining mask. For bounded work this diagnostic uses up to the first sixteen rejections per arm. On Held10 the minimum was three rows for the three all-admission points, three for the eight first or light points, and two for the three diverse points. This retrospective calculation excludes dependencies. Changing the live admissions may produce a different set of points.

On the assisted bank every pair of historical points from the same selective search shared a violated row. That gives 28 of 28 positive pairs for each single-row policy and one of one for diverse. Each selective arm's recorded points could be excluded by one inequality in hindsight. The two all-admission points required two.

These observations use a separate [research executable](benchmark-r16-repair-probe.sh). It records the active indicator and signed integer deficit before each admission, including zero and negative slacks. The [observer](benchmark-r16-repair-probe.hpp) recomputes every integer dot product and rejects any active violation. Its [audit](benchmark-r16-repair-probe-audit.sh) checks monotone membership, counts, first hits, retained violations, proof bytes and deterministic fields against the uninstrumented run. The observer never supplies information to the native producer. Work and memory figures use the uninstrumented executable.

The [geometry table](R16-repair-geometry.tsv) also tests a simple forecast. Freeze each row's positive deficit at the first rejection, normalized by the row divisor. For each later rejection remove already active rows, then compare the largest remaining initial deficit against the first remaining initial hit in physical order. Break ties in physical order. The table gives expected hit counts under uniform tie breaking and under uniform choice among all eligible initial hits. Skip events with no eligible row. This scores the actual sequence of assignments. It does not estimate the cost of intervening on those assignments.

The two single-row policies on the historical bank each rejected eight assignments. First had 274 rows violated by all eight, and light had 125. **Fifty-five inequalities were violated on every one of the sixteen visits**, including all three rows tied for the largest initial deficit of 15. The strongest initial ranking hit on all seven subsequent events for each policy. Physical order hit twice for first and zero times for light. The uniform expectations were 4.48 and 4.17 hits. These are highly dependent events with the same initial bank and repeated hits on the same rows.

Held10 shows the limitation. Each single-row run had seven later opportunities. The strongest eligible initial deficit hit zero times, against one hit by physical order. Averaging the strongest ties gives 0.5 expected hits, against 1.09 for uniform choice. The three historical ties are promising candidates for an online intervention on that bank. The result gives no basis for a universal strongest-first rule.

## Next experiment

Keep the current all-admission control. Compare a strongest normalized hit, a small batch selected against several previous rejected points, and the same batch with a diversity or residual challenger. Measure each candidate's cost including dependencies. Withhold all future assignments when choosing rows. After each decision measure the new LP, pivots, fraction of old hit rows hit again, work to the next rejection and complete verified proof cost. The single-row runs show why a lower cost through two rejections can mislead. The first native control should be a bank where a repair is required before a verified gain.

## Reproduction

Use the matching native build with tests and a compilation database. The [regression](benchmark-r16-repair.test.sh) compares each panel arm with a separate invocation, exercises truncation and checks digest failure. The [compact tests](../tests/topology_certify/production_branch_bank.cpp) cover exact survivor checks, revalidated prefix replay, dependency costs and interruption. The [driver](benchmark-r16-repair.sh) invokes the executable with no programs on PATH, checks checkpoint identity and independently verifies the selected source and proof.

~~~bash
A=$HOME/github/ogi-phylo-results
S=$A/larch3-r13.0nYf7N7K/d10
R=$A/larch3-r14.Gf6cTdtK/d10
B=/tmp/larch3-prod-dev
L=$B/larch3
D=$(mktemp -d)
M=$D/main
O=$D/probe
mkdir "$M" "$O"
P=publication/benchmark-r16-repair.sh
publication/benchmark-r16-repair.test.sh "$L" "$D/cli"
for name in held prefix compact-new; do
    "$P" "$L" "$S/$name/seed" "$M/$name"
done
R16_REPAIR_LIMIT=66000000 "$P" "$L" "$S/held/seed" "$M/held66"
R16_REPAIR_WORK=720000000000 R16_REPAIR_LIMIT=64000000000 \
    "$P" "$L" "$R/historical-seed" "$M/historical"
R16_REPAIR_R15=1 publication/benchmark-r16-repair-collect.sh \
    "$M" held held66 prefix compact-new historical
publication/benchmark-r16-repair-probe.sh "$B" "$D/instrumented"
I=$D/instrumented/larch3
LARCH3_REPAIR_EXPOSURE="$M/held/slacks.tsv" \
    "$P" "$I" "$S/held/seed" "$O/held"
LARCH3_REPAIR_EXPOSURE="$M/historical/slacks.tsv" \
    R16_REPAIR_WORK=720000000000 R16_REPAIR_LIMIT=64000000000 \
    "$P" "$I" "$R/historical-seed" "$O/historical"
for name in held historical; do
    publication/benchmark-r16-repair-probe-audit.sh "$M/$name" "$O/$name"
done
awk 'BEGIN{OFS="\t"} NR==1{print "case",$0} FNR>1{print FILENAME==ARGV[1]?"held":"historical",$0}' \
    "$M/held/geometry.tsv" "$M/historical/geometry.tsv" >"$M/geometry.tsv"
~~~
