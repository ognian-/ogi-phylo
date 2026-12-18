# R14 · Which split decisions pay for themselves on d10?

The [R13 comparison](R13-branch.md) bundled two interventions. Strong branching could choose a different split, and it could use a trial solve to close one or both children without solving them again. We separated these effects on two banks that already admit a proof of **616**, then tested earlier checkpoints and the support of the historical **628** proof. The verified tree remains **629**.

## What we compared

`certify --resume DIR --out NEW --compare-splits` validates the checkpoint once, pins the entire matrix, drops the old branch prefix and performs one root fit. All five policies receive the same immutable rows, numerical advice and target. An arm owns a fresh LP, compact row map, traversal and private scratch budget. No arm can lend work or memory to another. The compact policy checks every omitted inequality on an integer survivor and restores every violated row before trying again. Only the working subset can grow.

| Policy | When to test alternatives | What to do with a winning child exclusion |
|---|---|---|
| Ordinary | Never | Solve each child normally |
| Root, resolve | Root of each compact traversal | Solve again |
| Root, reuse | Root of each compact traversal | Keep its exact multipliers |
| Deep, resolve | Root and eligible descendants | Solve again |
| Deep, reuse | Root and eligible descendants | Keep its exact multipliers |

A trial challenges the ordinary column with up to two other fractional columns. The solver tries both children and ranks a decision by checked closures, then numerical score. It can stop early after closing both children. An objective value never closes a box. An accepted tree has a fresh integral exclusion for every leaf, including those closed in trials. Re-solving a child can change the basis for later decisions, so the two reuse settings may also lead to different trees.

Each arm gets two billion generation units, with separate allowances for checking and time. The large node and pivot limits keep the work cap binding on difficult cases. Tree solves count LP calls outside trials. Tree nodes also count child closures retained without another solve. For interrupted searches those counts describe visits, including the final interrupted solve. Resolved leaves can cover very different regions. Their count alone gives no ordering of unfinished proofs.

Every new candidate is serialized and independently checked against the source graph. The panel chooses the verified gain with the least generation plus checking work, breaking ties in table order. It retains the parent if none verifies. The panel charges interim winner copies separately. The command checks the promoted result again, and the driver replays source and proof in a new directory without the checkpoint. The [ledger](R14-branch.tsv) repeats common panel costs in each row. Count those costs only once per case.

## Same endpoint, different reasons for the savings

These are paired measurements on the two frozen R12 banks. Each starts at 615. Values are branch work in millions, followed by checked leaves. All ten proofs reached 616. Both banks closed with their initial subsets, so neither required a rejected integer survivor.

| Full rows | Initial rows | Ordinary | Root, resolve | Root, reuse | Deep, resolve | Deep, reuse |
|---:|---:|---:|---:|---:|---:|---:|
| 59,952 | 496 | 353.04 / 19 | 376.21 / 19 | 376.21 / 19 | 465.25 / 14 | **286.58 / 13** |
| 61,574 | 438 | 417.10 / 19 | 172.21 / 10 | 148.89 / 8 | 244.93 / 9 | **139.29 / 8** |

On **61,574 rows**, six root trials replaced column 389 at cut 2 with column 65 at cut 0. Changing just the root and solving the children again captured **88.2%** of the eventual branch savings. Reusing the one closed child raised this fraction to **96.5%**. Deep reuse cut branch work by **66.6%** relative to ordinary search.

On **59,952 rows**, all five policies selected column 488 at cut 1. The root trials cost 23.17 million units without a closure or an override. The two deep overrides made a smaller tree, yet re-solving every child cost **31.8% more** than ordinary search. Keeping thirteen checked closures instead gave **18.8% less** branch work than ordinary search. Stopping all exploration after an uninformative root would miss this case.

Both panels chose deep reuse after verification. The ordinary and deep reuse arms reproduced the R13 matrix hashes, branch work and proof bytes on each bank. The single startup cost was 16.27 and 17.51 billion units respectively. Complete invocations consumed 18.62 and 19.13 billion generation units including all five internal checks, plus 177 and 178 million outer verification units. The final source-and-proof replays cost 98 and 99 million more. A faster split search alone changes the cost of a cold invocation much less than its branch-only percentage suggests. Reconstructing the bank once was essential to comparing the policies economically.

## Controls

* **Held10 at 601** started from 360 of 2,163 rows. Each compact arm rejected the same three assignments in order, activated 47 additional inequalities and found the same surviving vector. Ordinary, root and deep search cost 7.95, 12.63 and 78.48 million branch units. No trial changed a choice or closed a child. On the full matrix all policies reached a survivor directly. Ordinary search took 4.08 million units. A vector passing all rows need not correspond to a tree.
* **R11 prefix at 613** discarded 12,802,814 bytes of incoming history. All five searches exhausted the work lease without closing the root or finding a full survivor. Ordinary search closed 297 boxes and both root-only variants closed 295. Deep resolving closed 238, deep reuse 235, including 63 retained closures. Both deep searches changed fifteen splits below the root. None of these partial traversals earns bound credit.

## Historical support at 627

The [historical control](benchmark-r14-branch-history.cpp) opens and independently verifies the retained 628 receipt, reconstructs the 2,835 inequalities over 1,441 columns, drops every split and leaf payment, and fits the retained rows from scratch. After 7,694 pivots the checked packing was 626.45676014. Its new v5 receipt independently verified at 627. The historical extraction and refit cost 8,245,057,262 units before any panel work.

This is a retrospective test of branching on the selected proof support. Its inputs include the historically successful long operands, and it omits more than a million unused inequalities from the original discovery process. The [historical campaign](ORIGINS.md#d10) progressed through 604, 610, 621, 622, 624, 625, 627 and 628. The imported support supplies no autonomous discovery credit. The retained split proof at 628 has SHA-256 `fc14d65830abcbb2324a06fee8f8142d13f43badbfe1d51edec99747db164ad5`.

The compact panel started with 284 inequalities. All five searches split column 245 at zero. Each exhausted its two billion units before closing the root or finding a full survivor. Ordinary, root-only and deep reuse closed 184, 180 and 89 boxes respectively. Deep reuse changed thirteen splits and retained 24 exact closures. With all 2,835 inequalities present from the start, every policy chose the same first split again. Ordinary and both root-only variants closed two boxes each, as did deep resolving. Deep reuse closed four, retaining two. These differences show the cost of the full LP and the importance of separating useful rows early.

The [assisted extension](R14-branch-extended.tsv) gives a single search 64 billion branch units. On all 2,835 rows, ordinary search spent 212,879 pivots over 155 solves, closing 75 boxes. Deep reuse spent 209,857 pivots over 857 solves. Of those, 652 were trials. It closed 146 boxes, retained 94 exact child exclusions and changed seventeen splits. Neither full-bank search finished or found a survivor. The historical [467-leaf construction](../docs/atg/turns_branch.md) used 722,734 pivots. These runs compare search behavior at a fixed budget. Their partial trees do not establish which policy reaches 628 first.

The compact 64-billion search with deep reuse rejected **two distinct integer assignments**. Restoring 991 violated inequalities and their dependencies grew the active bank from 284 to 1,278 rows. The three traversals used 412,489 pivots across 4,047 solves, including 3,254 trials. They closed 643 boxes in total, 526 with retained child witnesses. A repaired traversal can revisit a box, so 643 cannot be compared directly with the historical 467 leaves. The search exhausted its lease without completing the proof. All three extended runs retained 627.

One cost stood out. Trial work was 33.4% of branch work on the full bank and **50.9%** on the compact bank. The trial stopping rule checks a third of each traversal's remaining budget before starting a candidate. Each repair starts a fresh traversal. The full invocation still respected the 64-billion cap.

## Next experiment

The two completed banks suggest a policy to test on independently generated banks. Probe the root once, retain all checked closures from the selected split and reserve a small trial allowance for expensive subtrees. In particular, test a delayed probe after an expensive child solve even when no root trial succeeded. Track subsequent pivots, trial work and completed subtrees from those probes. Compare this policy with ordinary, root reuse and deep reuse using complete work to a verified gain. Treat cap exhaustion as a censored observation. Two successful banks sharing a 615 parent cannot establish how often a root challenge will pay.

On the historical bank, compare the present trial allowance with one shared across all repairs. Test that change separately from carrying forward a freshly revalidated prefix as rows enter the compact subset. Measure work between consecutive rejected assignments, duplicate closures and eventual verification. This targets the two costs exposed by the 64-billion compact run.

To separate the direct value of a retained closure from the effect of solving fewer LPs on later bases, record the selected split tree. Recompute the same boxes in a second pass with and without saved child multipliers. This paired diagnostic would quantify how much of the saving comes from skipping that particular solve. Live traversal should remain the test of total policy performance.

## Reproduction

Use the checked production executable and matching build with tests and `compile_commands.json`. The [driver](benchmark-r14-branch.sh) runs the executable with no programs on PATH. The optional CPU number is for affinity only. The historical comparison has a larger parent and candidate checking allowance. Its per-arm generation limit is unchanged.

~~~bash
A=$HOME/github/ogi-phylo-results
S=$A/larch3-r13.0nYf7N7K
B=/tmp/larch3-prod-dev
L=$B/larch3
D=$(mktemp -d)
P=publication/benchmark-r14-branch.sh
publication/benchmark-r14-branch.test.sh "$L" "$D/cli"
for name in held prefix compact-new compact-repeat; do
    "$P" "$L" "$S/d10/$name/seed" "$D/$name"
done
R14_BRANCH_BANK=full "$P" "$L" "$S/d10/held-full/seed" "$D/held-full"
publication/benchmark-r14-branch-history.sh "$B" "$S/extracted/receipts/d10/historical" "$D/control" 5
R14_BRANCH_WORK=240000000000 "$P" "$L" "$D/control/historical-seed" "$D/historical"
R14_BRANCH_WORK=240000000000 R14_BRANCH_BANK=full "$P" "$L" "$D/control/historical-seed" "$D/historical-full"
publication/benchmark-r14-branch-collect.sh "$D" held held-full prefix compact-repeat compact-new historical historical-full
publication/benchmark-r14-branch-extended.sh "$L" "$D/control/historical-seed" "$D/extended" 5
publication/benchmark-r14-branch-extended-summary.sh "$D/control/historical-seed" "$D/extended"
publication/benchmark-r14-branch-extended.sh "$L" "$D/control/historical-seed" "$D/extended-ordinary" 13 ordinary
publication/benchmark-r14-branch-extended-summary.sh "$D/control/historical-seed" "$D/extended-ordinary"
publication/benchmark-r14-branch-extended.sh "$L" "$D/control/historical-seed" "$D/extended-compact" 5 compact
publication/benchmark-r14-branch-extended-summary.sh "$D/control/historical-seed" "$D/extended-compact"
awk 'NR==1 || FNR>1' "$D"/{extended-ordinary,extended,extended-compact}/extended.tsv >"$D/extended.tsv"
~~~

The [CLI regression](benchmark-r14-branch.test.sh) compares all five native panel arms with separate invocations on both full and compact matrices. It checks proof bytes, solve counts, pivots, generation work, deterministic tie breaking, forced truncation and rejected option combinations. A four-MiB rerun checks that retaining the first winner preserves later proof bytes. The [summary audit](benchmark-r14-branch-summary.sh) checks parent and replay identities, fixed initial matrices, work and memory limits, trial accounting, sample completeness, winner selection and retained bytes. The [collector](benchmark-r14-branch-collect.sh) requires d10 observation and reference hashes, validates the selected proof leaf count and excludes all unlisted pilots.
