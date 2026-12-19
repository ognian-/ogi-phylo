# R20 proposal · Reproduce all ten d-series records with one command

19 December 2026 · [Targets and founders](benchmark-r20-release.tsv) · [R19 rescored](R20-baseline.tsv) · [Comparison budgets](R20-budgets.tsv)

**The release goal is 10/10 from the original founders, twice.** The
same installed Larch3 command must find a tree at least as good as the
best recorded tree and certify at least the best verified global lower
bound in each run. Deliver the production source subset for review
against official Larch3. Keep experiments in this research checkout.

**Seven R19 pairs meet the new thresholds.** All twenty R19 trees
matched their records. Focus on the three proof searches. Start
d4 and d10 in parallel and use the small-group search from d4 on d1.
Leave the tree optimizer stable while these comparisons run.

| Case | Maximum literal tree | Minimum lower bound | R19 lower, both | Points needed |
|---|---:|---:|---:|---:|
| **d1** | 11,870 | **11,015** | 10,998 | **17** |
| d2 | 493 | 493 | 493 | 0 |
| d3 | 9,364 | 8,010 | 8,010 | 0 |
| **d4** | 14,227 | **11,059** | 11,057 | **2** |
| d5 | 392 | 392 | 392 | 0 |
| d6 | 853 | 853 | 853 | 0 |
| d7 | 4,247 | 4,247 | 4,247 | 0 |
| d8 | 2,217 | 2,217 | 2,217 | 0 |
| d9 | 1,770 | 1,770 | 1,770 | 0 |
| **d10** | 629 | **628** | 621 | **7** |

I checked the [original intervals](../docs/atg/horizons_intervals.tsv)
and 106 d-series entries in the R12–R19 replay ledgers against the
[R19 register](R19.tsv). Its `best_verified` and `tree` columns match
the strongest endpoints. The [previous gate](R19-gates.tsv) correctly
credited d4 against 11,055. Its assisted 11,059 proof now sets the
record to reproduce. In the target table, `native_lower` tracks
progress against earlier native results, including the 11,000 d1
continuation and the automatic 621 on d10. Use `lower` and `tree`
for release decisions.

A fresh [offline audit](../../ogi-phylo-results/larch3-r20-plan/README.md)
replayed the ten reference proofs and all twenty archived R19 solutions
from extracted bundles. It checked the founder, observations, reference,
literal, proof and paired settings. The references include d1 and d10
historical proofs, the assisted d4 proof and seven native proofs.
These checks establish the baseline. R20 discovery is still to run.

**Startmat moves to the following release.** Preserve the
[59,405 exchange](R19-postpair.md) and its inputs for that work.
Any further Startmat trials stay separate from this schedule, release
score and export. General input support and existing public behavior
still need regression coverage.

## What users should run

Use the existing [native interface](../README.production.md#a-longer-automatic-search).
The goal is that only the source and fresh output paths change.

~~~sh
rc=0
larch3 solve --profile frontier --source "$founder" --out "$result" || rc=$?
case "$rc" in 0|3) ;; *) exit "$rc" ;; esac
larch3 verify --solution "$result" --seconds 1200 --memory-mib 8192 --verify-work 120000000000
~~~

One `solve` must perform all search, restarts, exchanges, fitting and
proof selection internally. The second command checks the saved answer
in a fresh process. Exit 3 from `solve` is a valid bounded result.
The six known optima must close. d1, d3, d4 and d10 may retain the
intervals above. Score the saved `witness_total`, including the UA edge,
and the verified `lower_bound` together. Never substitute another
proof's upper endpoint for the literal or combine separate launches.

* Give the solver just the original input. Forbid supplied prices,
  plans, recipes, winning trees, donors, priors and resumes in the
  release test. Any checkpoints or second partitions must be built
  and charged inside that invocation.
* Select policy from observed structure, progress, checked prices and
  remaining resources. Keep benchmark names, known input hashes,
  target values, fixed site lists and archived answers in the research
  harness. Use renamed input files for the second launch.
* Compare policies under the ten unchanged R19 resource rows first.
  The current frontier defaults differ from those rows. Test the
  advertised command itself on all ten before claiming turnkey recovery.
  If resource overrides are necessary, settle on one documented
  resource profile for every input and rerun that exact command twice.
  Show the fixed-budget comparison alongside it and account for any
  difference in cost. A per-case tuning script cannot qualify the CLI.

## Search work

Charge common work once per path, including every discarded sibling,
failed attempt, restart and the final proof. The following comparison
allowances are rounded down after subtracting the more expensive
[R19 prefix](R19-campaign.tsv) from the producer limit. Time, memory and
verification limits apply independently. Warm trials locate a gain.
Only a fresh solve can establish its total cost.

| Trial | Shared prefix | Producer units left, billions | Full solve limit |
|---|---|---:|---:|
| d4 compact restart | Stage 7, 11,055 | 16 | 3,000 s |
| d4 earlier generation | Stage 6, 11,051 | 49 | 3,000 s |
| d1 replacement opening | Original founder | 248 | 1,980 s |
| d10 extension | Stage 15, pass 160 | 42 | 3,000 s |
| d10 earlier generation | Stage 9, pass 64 | 190 | 3,000 s |

### d4 · Price smaller incidence groups and missing triples together

The [assisted experiment](R19-d4.md) reached 11,055 with shapes alone
and 11,059 with the paid rows and their dependencies. Stage 6 in R19
has the identical checkpoint used in that R18 comparison. The
[new comparison](R20-d4-additions.tsv) isolates directly paid
inequalities in the 11,059 proof absent from that checkpoint.

* Of 13 missing incidence rows, **11 span three to six blocks**.
  All 13 are still missing at stages 7, 8 and the winning checkpoint.
  Two can be obtained from paid rows in the winner by deleting blocks
  and, in one case, one extra label.
* Of 13 missing shapes, five were recovered and paid. The other
  **eight are triples** whose site sets never appeared in those banks.
  Four violated the stage 6 prices. The other four were slack, each
  with a site priced at least one, outside the single-price
  [star filter](../src/topology_certify_bridge.cpp#L184).
  Other inequalities might substitute for any of these recipes.

1. Reproduce the [R19 ending](R19.md#what-the-original-founders-achieved)
   as the control. Stage 8 spent 11.243 billion units and tied stage 7.
   Stage 9 restarted with 3,266 rows after a restore limit and reached
   11,057. Test a deliberate restart from the checked proof after stage
   7, rebuilding all cut dependencies. Keep the 11,055 incumbent.
2. On that same restart compare compact incidence search alone, extra
   triples alone and both together. In [group expansion](../src/topology_certify_widen.cpp#L691),
   price deletions before regrowing. Also form new small groups around
   paid rows and cut inputs. Give triples a separate quota across
   repeated sites and alternate tip choices. Keep some slack candidates
   through the next fit. Derive all proposals from the live problem.
3. Refit, recheck capacities and recompute the residual correction.
   Look for a verified **11,058**, then **11,059**. A direct packing
   including its residual must exceed 11,058 to round to the record.
   If a useful family arrives too late, compare adding it alongside
   the star search from stage 6 under the 49-billion allowance. Preserve
   the R19 fallback if the alternative stalls.

### d1 · Let the compatible opening complete its own proof

The [R19 comparison](R19-d1.md#assisted-transfers-from-the-historical-proof)
found that the classic opening preserves all 341 historical multi-site
blocks. The challenger preserves none. With a fresh fit, shapes alone
gave 11,003 on classic and the full transfer gave 11,015. Both transfers
on the challenger stayed at 10,997. Forcing the better initial score to
own the final bank would discard the promising path.

The [new row counts](R20-d1-additions.tsv) separate actual additions
from donor rows that already existed. Of 661 additions, 547 were shapes,
67 incidence rows and 47 cuts. The fresh fit paid 427, 35 and 36 directly.
All 35 paid incidence additions span two to four blocks. By comparison,
the [native dual searches](R19-d1.md#what-happens-at-a-complete-fit)
produced thousands of new shapes and paid none.

1. On the saved classic opening, isolate the effects of adding shapes,
   compact incidences and eligible rounded cuts. Compare shapes alone,
   shapes plus each family and the complete dependency set. Drop cuts
   with missing prerequisites. Compare retained and fresh bases on
   identical rows. Count convergence, new payments and exact charge.
   This diagnostic may use the historical inputs.
2. From the founder, compare R19, classic first, and a short comparison
   of both openings before committing the remaining work. R19 already
   spent 206.152 of 248 billion units by its first 10,998. Give classic
   its own budget early. Allow it to issue independently. Transfer only
   independently validated, compatible rows if switching partitions.
3. Combine compact incidence generation with two projection searches
   on the same classic blocks. One builds pairs and weighted triples
   from fresh prices and checked assignments. The other extends promising
   groups to four sites. Preserve tight and mildly slack candidates.
   Merge distinct rows, run two short cut passes and retry a stalled
   fit from scratch while work remains. The [historical search](ORIGINS.md#d1)
   paid 52 of 65 imports. A violation-only filter would have missed
   68 of 392 later payments.
4. Require the automated path to recover **11,000**, pass **11,007**
   and reach **11,015**. If payments stay flat after a complete fit,
   switch the generating constraints or opening. More cuts on a bank
   still admitting a checked 11,007 assignment cannot exclude it.

### d10 · Raise the fractional bound, then exclude the last integer cost

The R19 root reached 619.98738153. The [closing search](R19.md#what-the-original-founders-achieved)
proved 621 with seven splits and eight leaves. Each [leaf](../../ogi-phylo-results/larch3-r19.FpyeaYQr/review/d10-cold/leaves.tsv)
used at least one of 20 interactions absent from the root selection
in that proof. The [historical refits](ORIGINS.md#how-much-each-layer-bought)
on known operands reached 625 with individual projections and 627
with their pairs. The last point came from a complete split proof.

1. Use the remaining 42 billion units at pass 160. Compare ordinary
   continuation, longer edits of both partners and the same edits with
   a reserve for operands used by leaves. Preserve the closing probe
   and its grant. Raising the [16-call limit](../src/larch3_solve_cli.cpp#L239)
   alone changes how the controller budgets the last call. Measure
   the root and issued bound separately. Aim for **622**.
2. If the short extension stalls, compare earlier growth from pass 64.
   Test wider regrowth of paid singles and both partners, substitutions
   and insertions after short deletions, near-tight proposals and
   the full cycle rank. Rank the joint gain after both operands are
   paid. [Edited partners](../docs/atg/cursors_growth.md) participated
   in 46 of 55 paid pairs at the first historical 627. Seek **625**
   and **627** through pricing. Use only newly generated operands.
3. At 627 refresh complete integer assignments, check all inequalities,
   and reserve triples for surviving points and nearby replacements,
   including triples with zero root payment. An exhausted probe leaves
   feasibility unresolved. Any checked survivor requires stronger rows.
   With no known survivor, compare ordinary and strong branching with
   trial reuse on identical banks. Verify every leaf independently.
   The [historical triples](../docs/atg/turns_triple.md) eliminated
   24 sampled points. It took [467 verified leaves](../docs/atg/turns_branch.md)
   to prove **628** with the 629 tree. Proving 629 is a separate goal.

## Release boundary and acceptance

**Define the export before final qualification.** The current
[manifest](manifest.tsv) contains 483 files. A read-only
[sync preview](../../ogi-phylo-results/larch3-r20-plan/sync.log)
against the locally pinned main `6182c00` reported 205 additions,
57 modifications and four retirements. That describes the R19 export.
It is a starting point for the source review.

1. **Separate public and research code.** Preserve existing public
   interfaces, normal input handling, optimization, proof generation,
   solution replay and the tested automatic policies. Keep the
   internal refit, transfer, guard and split routines that the selected
   policies use. Move experimental switches, manual comparison
   drivers, rejected strategies and Startmat-specific experiments
   into research-only sources and tests. Review the [CLI dispatcher](../tools/larch3_production.cpp),
   help, fixtures and installed README together. A research switch
   can be private even when its implementation is needed internally.
2. **Inspect physical files.** The [inventory scanner](closure.awk)
   follows [production roots and tests](../cmake/Larch3Production.cmake).
   The [exporter](export.sh) copies whole files. Split mixed files
   before regenerating the manifest. Check that the standalone
   snapshot omits unused experimental code, benchmark identities,
   research tables, archives, trial scripts and research dependencies. Keep both
   license notices. Test the public build with experimental inputs
   and tools unavailable.
3. **Freeze one candidate.** Adapt the [paired harness](R19-gate.md)
   to exactly ten pinned founders. Keep the R19 harness reproducible.
   Test missing, duplicate, mismatched and failed attempts, a d4
   shortfall of one, a good proof with a worse literal, and a pair
   where opposite launches meet different endpoints. Reject all of
   those. Check that a bounded solve with both endpoints and a
   successful replay passes.
4. **Build and verify the actual export.** Follow the
   [standalone qualification](README.md#qualify-the-standalone-build)
   including native tests, installation, dependency and import checks.
   Recheck CLI help, invalid inputs, timeouts, tampering, relocation
   and the ten reference certificates (versions 2, 5 and 6).
   Run the final public command from the installed binary on reserved
   hardware. Require two distinct trial IDs per case, identical
   settings and the same binary across the suite. Preserve both
   attempts for every case, including failures.
   Check source, named observations, reference, literal, UA, certificate,
   endpoint ownership and independent replay in a clean process.
5. **Require 20/20 verified solutions and 10/10 passing pairs.**
   Freeze targets before testing. Keep new assisted discoveries in
   the research register. If anything misses, report both numbers
   and the first divergent stage and keep the candidate here.
   After a change to the shipped code or command, repeat the full
   qualification. Include the exact command, compiler and binary
   identity, work and time ledgers, source manifest and verified
   solution bundle with the review.
6. **Prepare the official diff.** Recheck the upstream pin and
   reconcile intervening public changes, including any plan-path
   work that lands. Use a fresh [review worktree](README.md#synchronize-a-review-branch).
   Compare managed files with the qualified export, inspect every
   addition and retirement, preserve unrelated upstream files and
   qualify that standalone tree too. Keep the review and publication
   steps separate.

For reproduction, the [local audit instructions](../../ogi-phylo-results/larch3-r20-plan/README.md)
cover the two input tables, the baseline and the d1 and d4 comparisons.
The tables describe a proposed R20 test. The R19 result remains
[8/11 against its original targets](R19-summary.tsv).
