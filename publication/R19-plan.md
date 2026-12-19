# R19 proposal · Recovering the four missing targets

19 December 2026 · [R18 results](R18.md) · [Paired gate](R18-gates.tsv) · [Original receipts](R19-origins.tsv)

**Start with d4 and d1.** Both need a way to generate complementary
inequalities and combine them within a single solve. Test d4 first
because the winning partition is already available. Run the Startmat
donor comparison independently. On d10, test construction of better
projections before committing to a large split search.

| Case | Both R18 launches | Release target | First useful R19 result |
|---|---:|---:|---|
| d4 | 11,051–14,227 | 11,055–14,227 | A newly generated second bank beats the single-bank 11,051 |
| d1 | 10,997–11,870 | 11,015–11,870 | Recover 11,000 automatically, then exceed the old 11,007 bank ceiling |
| Startmat | 52,783–59,425 | 52,783–59,406 | Match the earlier 59,422 from the founder and beat it with distinct descendants |
| d10 | 619–629 | 628–629 | Reach 621 through pricing, then 625 and 627 before the final exclusion |

The intermediate results are proposed decision points. The release
thresholds stay fixed. For d1, d4 and d10 the literal tree already
meets the target. For Startmat only the tree search needs to improve.
Use case names, stages and target scores for experiments and scoring
only. In the [automatic controller](../src/larch3_solve_cli.cpp),
trigger a second search from observed stalls, available work and
the type of proof. Retain the best checked result if a branch fails.

## What was checked

The installed R18 verifier accepted the original d1, d10 and Startmat
receipts and both versions of the d4 record. The [replay ledger](R19-origins.tsv)
pins the original directories, sources, proof files, observations,
reference and work. All four retained proofs match their source
archives byte for byte. The first d4 proof differs from the later
one retained by [R18](R18-replay.tsv). The verified intervals agree.
These are fresh replays and offline comparisons of saved files.
No new discovery run has been credited.

A bank is a collection of inequalities available for a proof. A paid
row has positive weight in a particular packing. Membership, payment
and necessity are different questions. The comparisons below inspect
saved states. They cannot see every rejected proposal or establish
that any specific historical ingredient is necessary. Use the old
recipes and witnesses for diagnosis only.

## 1. d4 · Combine two searches on the same blocks

**How 11,055 was obtained.** The [older 11,044 proof](ORIGINS.md#d4-discovery-before-the-new-join)
used a 14,229 tree. Extending groups of blocks reached 11,039.
Further pricing and a residual correction reached 11,043. A search
over 13 refits supplied one new pair and 13 triples for 11,044.
That 22,174-row bank supplied inequalities on 959 matching blocks.
[R5 and R18](../../ogi-phylo-results/larch3-r19-plan/d4/ancestry.tsv)
produced different 14,227 witnesses from the same 14,513 founder.
The R5 witness passed through [R7](BANKS.md) to [R12](R12.md).
The native portfolio raised 11,025 to 11,036 on that tree. Two
branches then shared that prefix.

1. Import compatible rows from the older bank, reconstruct dependencies
   and run one more round. The result was 11,054 on 53,132 rows.
2. Grow the native branch for two rounds and then three more. This
   reached only 11,039 on 41,924 rows.
3. Transfer the second branch into the first on all 964 matching
   blocks. Repricing 95,056 rows gave 11,054.37376191, which rounds
   up to 11,055. Four of the eight novel [directly paid imports](R12-d4.tsv)
   had been unpaid in the donor, even through cuts.

The run spent 445.09 billion producer units from the R7 checkpoint,
excluding earlier input acquisition. [R13](R13-transfer.md) reproduced
11,055 on 56,687 rows with deduplication and fast pricing. Its
52.912 billion units cover the merge alone. With the same inputs,
[sharing only site columns](R13-forecast.md#what-changes-when-the-same-banks-share-occurrences)
gave 11,054. Share occurrence columns where their definitions match.

**What R18 is missing.** The 11,055 proofs and both R18 refits at
11,051 use the same ordered 964 blocks. The structural constraints
and paid inequalities differ. The final R18 bank contains just two
of the nine [R12 donor entries](R12-d4.tsv). R18 itself pays 31
incidence recipes spanning at least eight blocks. Yet it lacks all
21 such groups paid directly by R13, even ignoring tip choices.
It also lacks all ten paid triple site sets from each record.
Of the 43 incidence and ten shape recipes that R13 paid from the
older bank but that were absent from the late native donor, R18
has just eight incidences and no shapes.
See the [group comparison](../../ogi-phylo-results/larch3-r19-plan/d4/groups.tsv)
and [late imports](../../ogi-phylo-results/larch3-r19-plan/d4/imports.tsv).

**First comparison.** On the saved R18 stage 6 bank, measure the gain
from adding compatible rows of the R12 late branch and the older
11,044 bank separately and together. Include the unchanged bank as a control.
Use [bank membership](../../ogi-phylo-results/larch3-r19-plan/d4/membership.tsv)
to distinguish the two contributions. Rebuild dependencies, measure the full
fractional fit and issue a checked certificate. This assisted test
locates the missing contribution. Compare paid-only transfer with
all compatible rows and their cut dependencies.

For the automatic version, fork at stage 3, the first 11,047 stall.
Keep the ordinary portfolio on one side. On the other, extend groups
of blocks that contribute to payments or cuts, vary the state contrasts
used for projections and retain near-tight alternatives across refits.
Allow several flat rounds. In the older search the first three
rounds gave no gain, yet useful triples appeared in rounds two to six.
Merge with dependency-aware deduplication and a full price check.
Compare with the R18 continuation at equal total cost. If the merged
bank offers no gain, inspect the missing structural constraints before
rotating blocks. The [previous rotation](R13-rotation.tsv) stayed at
11,039 while a longer single search reached 11,044.

## 2. d1 · Rebuild the projection search and the fit

**How 11,015 was obtained.** A checked integer assignment at 11,007
satisfied all 17,204 inequalities of the [starting bank](../docs/atg/resume_points.md).
Consequences of those rows alone could not remove it. The two
[projection searches](../docs/atg/resume_bridge.md) changed the bank.

* Adding 252 pairs and 170 triples reached 11,012. Another 35
  projections and 24 rounded cuts reached 11,013.
* The independent search including four-site projections reached
  11,014. Importing 65 additional projections from it into the
  11,013 bank and keeping 11 more cuts after two passes gave
  17,761 rows. An offline rational refit reached 11,014.0544 and
  the verifier accepted 11,015. The final modular bonus was optional.

The [matched basis experiment](../docs/atg/reach_counter.md) later
reproduced 11,015 natively using a prepared full basis in 1,190 pivots.
Inherited prices alone reached 11,006 at 4,096 pivots. A poor fit can
hide successful discovery. In [separate refits](ORIGINS.md#what-the-historical-banks-could-prove)
removing shapes of three or more sites lowered the ceiling to 11,007,
removing shapes with nonunit coefficients to 11,009 and removing cuts to 11,011.
These losses overlap.

**What R18 is missing.** The historical proof directly pays 295
pairs, 143 triples and 19 four-site shapes. Across all nine saved
banks on each R18 path, just four of these 457 weighted site sets
occur, all pairs. Only two match the exact tip ranks as well.
Neither R18 run pays any saved shape directly or through a selected cut.
The challenger shares zero of 341 multi-site blocks with the
historical opening. R18's classic starter recovers all 341.
The [two missing pairs](R18-structure.md) help explain the native
11,000 route. Only one appears in the historical 11,015 proof.
See the [stage comparison](../../ogi-phylo-results/larch3-r19-plan/d1/comparison.tsv).

**First comparison.** Test the current generator and a two-branch
generator on each of the classic and challenger openings at matched
cost. [R18's ordinary portfolio](R18-structure.md) added 512 shapes
without a direct payment on either restart. Count candidates at
generation, admission, activation and payment to locate the loss.
One branch should propose pairs and weighted triples from multiple
price vectors and integer assignments. Keep some tight and slightly
slack candidates. An immediate violation filter would have lost
[68 of 392 later payments](ORIGINS.md#d1) on the 11,007 assignment.
The other branch should extend promising groups to four sites.
Refit their union and run two rounded-cut passes. On identical
rows compare the retained full basis, including zero-mass entries, against
a fresh fit. Check convergence, capacity, first payment, fraction
before rounding and verification cost. Test a [capacity exchange](R17-complement.md)
on the challenger as the smaller 11,000 control. If discovery improves
without payment, inspect the fit before buying further batches.

## 3. Startmat · Find out where complementary trees come from

**How 59,406 was obtained.** Two [single-founder runs](../../ogi-phylo-results/larch3-r19-plan/startmat/ancestry.md)
reached 59,422 from the same 59,946 input. The later one entered
the winning lineage. Its four-worker leader completed 37 passes
and 13 drift pulses to 59,431. A scout reached 59,427 and repairs
gave 59,424 → 59,423 → 59,422. R18 leaders completed 24 and 25
passes and six and seven pulses. Their final trees both cost 59,425.

The [prepared route](../../ogi-phylo-results/larch3-origins.nETEeRzn/startmat/README.md)
had several additional inputs.

1. Combine the 59,422 witness with the **source DAG** of a Hamming
   graft search that scored 59,426. The union gave 59,420. Combining
   compatible repairs gave 59,418 and then 59,416.
2. An older search produced a separate 59,434 tree. Its ancestry
   includes a [four-tree family](../../ogi-phylo-results/bounded-enrichment-round.05lfk1cj/startmat-union-4/run.l3)
   containing two Larch3 outputs and two matOptimize outputs from
   the same underlying data. This establishes access to external
   alternatives. It does not show that either was indispensable.
3. The 59,416 tree, union DAG and 59,434 tree led to one 59,408
   donor. A separate union and clade search produced a 59,412 parent.
   Combining that parent with three repairs scoring 59,411, 59,410
   and 59,410 gave the other 59,408 donor.
4. [Both mixed orders](../docs/atg/NATIVE-AB.md#why-keep-two-equal-score-trees)
   reached 59,407 by exchanging clades and 59,406 by indexed path
   repair. Each self-pair stayed at 59,408 during exchange. The
   [production reproduction](QUALIFICATION.md) took 86.95 seconds
   with both donors in hand. The [partial acquisition ledger](R13-donors.md)
   already sums to 7,674.67 job-seconds before some upstream work.
   Neither figure gives elapsed time for a cold solve.

**What R18 is missing.** I compared the two historical donors, the
two R18 outputs and the retained 59,406 witness using the same
[named-leaf census](benchmark-r17-startmat-incidence.inc). After
contracting zero-change internal edges, the donors disagreed on
how to divide 180 shared leaf sets. The R18 pair disagreed on 66.
The winning tree contains 168 child partitions specific to the
first donor and 164 specific to the second that occur in neither
R18 tree. These [counts](R19-startmat.tsv) describe the trees.
They do not assign the 19-point difference to those partitions.

**First comparison.** On saved inputs, run both mixed orders and
self-pairs for each pair of trees. Compare direct continuation,
exchange alone and exchange followed by the same indexed repair.
Keep the [fourth repair call](R18-founder.md) on every eligible
branch. If the R18 outputs exchange poorly, compare the available [two-tree](../../ogi-phylo-results/bounded-enrichment-round.05lfk1cj/startmat-union-2/run.l3)
and four-tree families, regenerating descendants in both arms.
To withhold the older branch, exclude all three descendants of
the 59,442 parent. Remove the 59,432 and 59,435 trees from the
second clade menu as well as the 59,434 tree.

For the automatic version, compare an equally funded direct run
against two independently repaired descendants from the one
founder. Match completed pulses and repair calls in one test and
elapsed limits in another. Keep tied trees when their leaf partitions
differ. Test constructing the Hamming graft separately if the cheaper
route cannot supply useful donors. Charge the producer for building
both sides. Recheck the literal score, UA edge, observations,
reference and 52,783 lower certificate together.

## 4. d10 · Separate the pricing problem from the last integer point

**How 628 was obtained.** The original 644 founder had already
yielded a [629 tree](../../ogi-phylo-results/same-tree-drift-qualification.lvUGGl18/suite-v2/d10/larch/INDEPENDENT.json).
The proof sequence retained a 604 prior. [Growing complementary
banks](../docs/atg/active_parity.md) reached 621 from 610.
[Longer projections](../docs/atg/alternatives_growth.md) and
[editing the partners of paid pairs](../docs/atg/cursors_growth.md)
took the bound through 625 to 627. At the first direct 627 result,
46 of 55 paid pairs involved edited partners.

At 627, 24 checked integer assignments still satisfied 1,053,600
inequalities. [Targeted triples](../docs/atg/turns_triple.md) added
884 rows. They removed all 24 without improving the root fractional
value of about 626.457. The [v6 split proof](../docs/atg/turns_branch.md)
then excluded the entire remaining search space at cost ≤627 with
466 splits and 467 verified leaves. Of the 884 additions, 29
appeared in 144 leaves. Eliminating a sample alone is insufficient.

**What R18 is missing.** R18 already used a 668-leaf proof at
615 and later reached 619 by pricing. The [stage counters](../../ogi-phylo-results/larch3-r19-plan/d10/stages.tsv)
show 16 integer challengers in stage 1 and none in the late
projection calls. Across all saved banks, including
fallbacks, the two runs contain 44,647 and 47,214 distinct site
sets respectively. Each shares just two of the 1,620 sets used
in historical proof interactions. Neither contains a complete
historical pair or triple. Comparing directly paid interactions
at the root, the median width per use was 24 in the 619 proof
and 31 in the historical 627 proof. None of the latter's 96
distinct supports occurred in the saved banks. The [bank](../../ogi-phylo-results/larch3-r19-plan/d10/banks.tsv)
and [proof](../../ogi-phylo-results/larch3-r19-plan/d10/proofs.tsv)
comparisons use literal site sets. Alternative supports can pay
equally well. Reproducing exact history is a diagnostic only.

**First comparison.** Start all arms at pass 64 under the same
memory and work limits. Compare ordinary growth, R18 bundles and
a generator that edits both members of near-tight
pairs. Allow substitutions, insertions, temporarily unprofitable
prefixes and widths 27–30 alongside 32. Use the same 384 slots
and paid dependencies in both bundle arms. Rank by the resulting
interaction after paying for both operands. Compare the 601 and
604 starting structures separately if all banks stall. At pass
96 compare one larger restore with the R18 retry under equal total
work, keeping the search policy fixed.

The [controller](../src/larch3_solve_cli.cpp) uses 16-round pilots for
compressed growth. Those [skip the final split](../src/topology_certify_wide.cpp),
and the [targeted triple search](../src/topology_certify_complement_search.cpp)
needs live, complete assignments. Test a bounded refresh of checked
challengers between batches against the existing schedule. Include
neighbors of recently excluded points. Reserve space for triples
that remove them even at zero root payment. Measure the strongest
root fit and fresh survivors before and after each batch. While any
checked assignment at 627 still satisfies every row, further splits
on that bank alone cannot prove 628. Once the root reaches 627 and
the panel clears, compare ordinary and [strong splitting with trial reuse](R14-branch.md)
on the identical bank. Require exact replay of all leaves. The goal
is 628 alongside the 629 tree. Proving 629 is a separate problem.

## Work limits and qualification

Use [R18 budgets](R18-budgets.tsv) for the primary comparison.
Subtract the more expensive prefix from the [first](R18-cold-stages.tsv)
and [repeat](R18-repeat-stages.tsv) launches and round the remainder
down to billions. The allowances below cover all branches, transfer,
refit and issuance. Wall time, memory and verification still bind
independently.

| Starting comparison | First shared checkpoint | Remaining producer units | Full time limit |
|---|---|---:|---:|
| d4 | Stage 3, 11,047 | 218 billion | 3,000 s |
| d1 | Stage 1, 10,997 | 193 billion | 1,980 s |
| d10 | Stage 9, pass 64 | 163 billion | 3,000 s |
| Startmat | Original 59,946 founder | 256 billion for proof work | 3,600 s |

The d1 alternate opening must pay for its own prefix within the
248 billion total. On d4, starting at stage 6 leaves under 50
billion on either run, less than the earlier fast merge alone.
This is why the proposed cold fork comes earlier. Startmat also
needs separate CPU and elapsed totals for acquiring donors.

1. Reproduce the historical controls and measure where R18 loses
   ground. Record any diagnostic that needs external inputs or
   a larger allowance separately.
2. Compare each new generator with the unchanged policy from the
   same input. Count shared work once per path. Keep failures and
   independently replay the first improvement and the final result.
   Report the cost to each. If only a prepared input helps, target
   acquisition before adding more depth.
3. Freeze the resulting executable and repeat the [paired test](R18-gate.md)
   on all eleven original founders. Supply no prior bank, proof,
   external tree, recipe list or saved price vector. Keep the six
   known optima and raise the d3 floor to **8,010** with tree 9,364.
   Require both endpoints on both launches for every case. Use
   reserved hardware for timing comparisons.

The [local evidence archive](../../ogi-phylo-results/larch3-r19-plan/)
contains the replay commands, comparison readers, input identities
and measured tables. The proposed search experiments have not run.
