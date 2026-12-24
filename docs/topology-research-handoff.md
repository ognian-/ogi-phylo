# Larch3 topology research handoff

## Current checkpoint · 24 December 2026

**[A29/B29/T29/U29](../publication/A29-B29.md)** follows [campaign 28](../publication/A28-B28.md) at `d2562bf2` on `dev`. See [the next classical experiments](../publication/A29-B29.md#recommended-a30-b30-t30-and-u30). The [archive](../../ogi-phylo-results/larch3-A29-B29.mhdFDpuN/) lists the campaign files in `integration/files.txt` and checksums in `integration/scope.sha256`. Keep the separate Startmat experiments, `PLAN.md` and `RS-DIRECTION.md` outside this work. The native release branch is unchanged.

All [d1–d10 score receipts](../publication/A29-B29/scores.tsv) agree with R21. The [population ledger](../publication/A29-B29/frontier.tsv) counts named rooted binary trees. In particular **d10 remains 628–629**. Its 628 upper permits an empty family. The construction certifies trees at 629 regardless of the eventual global optimum. Exact unrestricted counts remain open.

| Line | Last result | Recommended next experiment |
|---|---|---|
| U · [shared walk](../publication/U29.md) | Sharing reached the local minimum in all 24 held-out windows at 12 calls. At a common debit cap independent scheduling still competed well on proof and count. | Test proof followed by physical exploration prospectively on larger windows with protected grammar service and a guard against repeating empty actions. Keep full datasets held out. |
| A · certification and optimal families | The upper bounds are about 4.1268 × 10¹¹⁶ at 493 on [d2](../publication/A29-d2.md), 1.4133 × 10⁴⁴ at 853 on [d6](../publication/A29-d6.md) and 1.4108 × 10⁵⁰⁵ at 628 on [d10](../publication/A29-proof.md). | Try 1451 and 1211 and the surviving +111 child of 100. On d2 try box 3, fee one and slack one. On d6 try site 634 and verify the 40 exceptional left roots. |
| B · distinct trees and enrichment | The [verified grammar](../publication/B29-enrichment.md) contains about 1.5269 × 10¹²⁹ d10 trees at 629. The [neighborhood proof](../publication/B29-distance.md) covers every B28 start at two moves and about 4.3907 × 10¹²⁰ at three. | Audit B29 starts, extend the disjoint substitutions and verify all accepting contexts. Refresh [reply prices](../publication/B29-replies.md) after grammar growth. |
| T · steering over time | The [founder gate](../publication/T29.md) preserved all 80 native checkpoints. The [refill forecast](../publication/T29-live.md) and release count picked a best outcome in every group. | Freeze the release-count choice between two offers. Charge it at the direct budget on independently evolved histories. Retain the grammar and payments separately. |

### Resume the proof and walk

Start with `proof/extension/limits.tsv` and `proof/extension/domains.tsv` in the A29 archive. These include the three primary targets and the three later targets. The 1,467 positive parents cover 1,811 inherited signed domains. Retain each parent's cap once after adding children. Join [the new priorities](../publication/A29-B29/d10-extension-priorities.tsv) by immutable rank, box, piece and path. The current order is in the position column.

On d10 the [projection experiment](../publication/U29-d10.md) excluded the last saved A28 vector via site 543 and four replacements via further cuts. The next untested point is the last row of `unified/cycle/points.tsv`. Its display variables are indexed in model order. The 48 additional rows at rank 502 come from 30 A28 bridge rows, 11 [hub inequalities](../publication/A29-B29/u29-hub.tsv) and seven [further rows](../publication/A29-B29/u29-cycle.tsv). Keep this branch study separate from the arithmetic caps. A trial failing to build a tree proves no exclusion.

The [U29 pilot](../tests/topology_family/u29_protocol.txt) used eight-block windows and charged every rollback. The [guard](../publication/U29-guard.md) is retrospective. Keep [the fresh T29 exchange](../publication/A29-B29/t29-exchange.tsv) linked to seed groups, grammar versions, donor identities and outstanding payments. Use the Strassen [assessment](../../ogi-phylo-results/larch3-strassen-xliii-li.90BkZWjS/ASSESSMENT.md), [replays](../../ogi-phylo-results/larch3-strassen-xliii-li.90BkZWjS/REPLAY.md) and [questions](../../ogi-phylo-results/larch3-strassen-xliii-li.90BkZWjS/BRIDGE.md) at `ecbb039` as prior evidence. Require prospective improvements over inexpensive controls at matched work before learned steering. See [the longer-term plan](#when-to-move-to-learned-steering).

### Verify this checkpoint

Run from the research checkout with a Python environment containing NumPy and an available C++ compiler. The interpreter path below is local.

~~~bash
archive=../ogi-phylo-results/larch3-A29-B29.mhdFDpuN
sha256sum --quiet -c "$archive/integration/scope.sha256"
PYTHON="${PYTHON:-/tmp/st34/venv/bin/python}" bash publication/benchmark-a29-b29.sh --check ../ogi-phylo-results
~~~

The [replay instructions](../publication/A29-B29.md#replay) distinguish archive checks, deeper proof replay and a fresh acquisition. The archive includes the 95-case CTest log. The previous checkpoint retains the list of [A28 files](../../ogi-phylo-results/larch3-A28-B28.6yV6R34x/integration/files.txt) and their [hashes](../../ogi-phylo-results/larch3-A28-B28.6yV6R34x/integration/scope.sha256).

## Historical notes from A12 through A18

The earlier plans below have been executed. Use the checkpoint above for current work.

**At A18.** [A18/B18 and T18](../publication/A18-B18.md) followed [A17](../publication/A17-B17.md) and led to [A19/B19 and T19](../publication/A19-B19.md). The [joint grammar M](../publication/A18-pool.md) is verified at 629, including separate checks for one and two adjacent NNIs. The [global exclusion ledger](../publication/A18-transfer.md) still permits 628. See [restricted search](../publication/A18-conditioned.md), [incremental products](../publication/B18-rectangles.md), [natural founders](../publication/T18-founders.md) and [moving plateaus](../publication/T18-memory.md) for the other experiments. Preserve the A17 `d2-fixed` prerequisite when replaying [d2](../publication/A18-d2.md).

21 December 2026 · [Optimal families](optimal-topologies/README.md) · [Distinct counts](topology-count/README.md) · [A12 results](../publication/A12-B12.md)

**Update after recovery.** The 73 A12/B12 paths are committed at `a455c2a7`, with this recovery note at `8831c494`. [A13/B13](../publication/A13-B13.md) implements the campaign below. Use its [A14/B14 starting points](../publication/A13-B13.md#next-experiments--a14-and-b14) for the next continuation. The remainder of this note records the state at recovery.

### Resume point at A12

The next campaign is **A13/B13**, with the d6 conditional grammar as
the first scientific priority. The December 20 research discussion
placed learned steering after the two classical campaigns and their
feedback into optimization and certification. The number of campaigns
was intentionally left open.

At recovery, research branch `dev` ended at A11/B11 (`134810e1`).
The completed A12/B12 changes were left in the working tree for review.
The [source inventory](../../ogi-phylo-results/larch3-A12-B12.Uy3AkJvm/research-sources.sha256)
identifies all 73 paths belonging to this work. Preserve that snapshot
as its own commit when continuing. The concurrent Startmat experiments,
`PLAN.md` and `RS-DIRECTION.md` are separate work.

Keep the [R21 frontier](../publication/R21.md) as the comparison
baseline. It recovered both record targets on two launches of every
d1–d10 founder. The [public branch](../../ogi-phylo-results/larch3-native-release.kiAEx2qO/verification.md)
at `ee950ed` contains the qualified native release. A/B belongs in
the research checkout. Startmat was outside the d1–d10 release gate.

## What the two lines establish

**A asks which trees are globally optimal.** Topologies are rooted,
unordered and binary, with distinct named leaves. Internal assignments
do not define different trees. Include the fixed reference edge in the
score and require a common topology across sites. A lower bound ruling
out a score below the optimum still leaves the problem of covering
every tie. [A1](../publication/A1-B1.md) and [A2](../publication/A2-B2.md)
established explicit examples. [A3](../publication/A3-B3.md),
[A4](../publication/A4-B4.md) and [A5](../publication/A5-B5.md) developed
exact symbolic families and direct grammar construction.

**B asks how many distinct trees a supplied representation displays.**
Preserve the arities in a supplied DAG, including multifurcations.
Use explicit positional identities when names are unavailable. Intersect
compatible physical parents as child slots are joined. Counting routes
can credit the same topology many times. On the optimized benchmark,
about 1.246 × 10²¹¹ routes represent about 5.089 × 10¹⁷⁶ distinct trees.
[The native counter](../publication/A1-B1.md) reproduced the reference
counts and both support numerators for 10,824 proper clades on three DAGs.

The shared grammar uses leaves, joins, disjoint choices and symbolic
refinements. It supports membership, exact conditional counting and
uniform sampling. Preserve correlations between choices. On d7 the
positive clades alone allow 29,160 refinements and the verified family
has 21,870. An exact display count implies a global optimum count only
with a corresponding coverage and optimality proof.

| Dataset | Verified score interval | Status of the global optimum family |
|---|---:|---|
| d5 | 392 | [Complete, 120 digits](../publication/A4-B4/d5-grammar.json), approximately 3.44417 × 10¹¹⁹ |
| d7 | 4,247 | Complete, 21,870 |
| d8 | 2,217 | Complete, 162 |
| d9 | 1,770 | Complete, 3 |
| d2 | 493 | Score proved, family open |
| d6 | 853 | Score proved, family open |
| d10 | 628–629 | Conditional exclusions at 628, no 628 witness |
| d1, d3, d4 | 11,036–11,870 · 8,019–9,364 · 11,061–14,227 | Scores and families open |

[A6](../publication/A6-B6.md) through [A10](../publication/A10-B10.md)
developed disjoint families under required and forbidden clades,
conditional pricing, and adaptive splits. [A11](../publication/A11-B11.md)
and [A12](../publication/A12-B12.md) continued the surviving families,
allocated work across questions and measured conditional subtree
responses. A box contains all trees satisfying its constraints. Its
cardinality is exact, although some of those trees may exceed the
score ceiling. Track eliminated trees, newly proved clades and the
largest unresolved chart separately.

## A13/B13 starting points

The [writer](../src/topology_family_disjoint.cpp) emits
`larch3.continuation.v2`. The [reader](../src/topology_family_terminals.cpp)
accepts `v1` for continued plans. Extend the [premise check](../src/topology_family_premise.hpp)
to verify the three extra files after the previous ten, retaining
earlier input support, A7 ancestry and independent checks of coverage,
proofs, counts and historical mappings. A digest identifies a verified
predecessor. Verification of its mathematical claims is a separate step.

The following paths are relative to the [A12 run](../../ogi-phylo-results/larch3-A12-B12.Uy3AkJvm/run/).
The [next experiments](../publication/A12-B12.md#next-experiments)
give the detailed questions.

1. **d6 · `plan-d6` · 216 boxes.** Two stem assumptions gave 2,027,025
   local winners each with zero overlap. Preserve each joint Fitch
   response, its minimum cost and its tied topology family. Move the
   [parent witnesses and strict dominance tests](../tests/topology_family/parent_profiles.py)
   into native code. Reproduce the 45 surviving profiles and their
   disjoint union of 16,382,520 trees before coupling an adjacent junction
   through one common exterior topology. Compare with the relaxed bound
   of 770 and the independently calculated 11.2011% upper bound on the
   fraction of candidates that can be globally optimal. The latter uses
   optimality and has not been applied to the native box ledger.
2. **d2 · `joint/plan-d2` · 59 boxes.** A12 reduced the candidate count
   about 50,081-fold and proved three additional clade decisions. Boxes
   41, 38 and 42 hold 99.9999974% of survivors. Test targeted pairs
   against balanced selection and full small menus at matched credits.
   Check the last counterexamples in 38, 6 and 7. Track 64 separately
   for chart size.
3. **d10 · `fixed/target-d10` · 123 boxes.** Use the smallest measured
   family. Fixed retained about 30.72% of its A11 input. Target 51,
   63 and 56 for count and test `413/9` on 28. Single splits failed to
   reduce the largest chart in the predecessor of 63. Try joint
   exclusions or a different decomposition. Compare short balanced
   prefixes with targeted probes and charge menu construction. Preserve
   the distinction between an exclusion conditional on 628 and the
   observed 629 trees.

### Recovery checks

The archived build recorded [74 passing tests](../../ogi-phylo-results/larch3-A12-B12.Uy3AkJvm/ctest.log)
and 88 continuation checks. The [campaign](../publication/A12-B12/campaign.tsv)
comprised 15 plans, 2,744 trials and 11,351 proof records. During
recovery the source inventory matched the working tree and all 270
deterministic output digests matched both archived generations. For a
fresh build retain the [recorded libogi changes](../../ogi-phylo-results/larch3-A12-B12.Uy3AkJvm/build-info.txt).
The native tools use C++ with libogi and ckit. Some independent research
audits use Python.

Run these checks from the research root at the recovered snapshot.
The last three hashes in each pass are proposed A13 input pins in
d2, d6, d10 order. They are not yet valid arguments to the v1 reader.

~~~bash
set -euo pipefail
root=$PWD
archive=$root/../ogi-phylo-results/larch3-A12-B12.Uy3AkJvm
sha256sum --quiet -c "$archive/research-sources.sha256"
for generation in run reproduction; do
  (
    cd "$archive/$generation"
    sha256sum --quiet -c inputs.sha256
    sha256sum --quiet -c "$root/publication/benchmark-a12-b12.sha256"
    for path in joint/plan-d2 plan-d6 fixed/target-d10; do
      (cd "$path" && cat RESULT.json disjoint.json boxes.tsv trials.tsv visits.tsv \
        best.tsv variants.tsv common.tsv schedule.tsv local.tsv passes.tsv \
        conditional.tsv inside.tsv | sha256sum)
    done
  )
done
~~~

| Input | SHA-256 over 13 files |
|---|---|
| d2 | `49160be520bed6015a37ba1c067de0d01f0e8d52710d7cdb2ea28938de027304` |
| d6 | `71bb921394ae5d52df145570f4d3e4b7e91b0f10e5949356193683adaaff7cc6` |
| d10 | `24ef272a6004ab32b602ff94abeb45c21bc4c655904fb9811b1018e205843bee` |

## When to move to learned steering

Continue classical A/B experiments while they reveal material structural
improvements. Evaluate transfers to optimization and certification as
they appear. Revisit broader B work on determinization, ambiguity,
adversarial scaling and incremental support under grammar edits. Freeze
the strongest classical controls and held-out intervention panels once
the dominant remaining losses come from choosing between available
actions. The d1–d10 records remain an external scoreboard.

Start collecting decisions now. At a shared checkpoint, record the
available actions, signals visible before the decision, remaining
budget and costs of obtaining those signals. Run alternative legal
continuations from that checkpoint. Measure immediate and delayed
effects at several budgets, including failed attempts, verification,
time and memory. Keep exact support in a supplied DAG, support among
its best displays, candidate mass and global optimum multiplicity in
separate fields. Preserve unknown values.

One warning comes from the [d10 history](../publication/A12-B12/d10/trials.tsv).
All 23 score-629 results ended in box 31, but only 16 started there.
Filtering on that box at the start would lose seven successes. The 82
starts have only 71 distinct digests. Group by founder lineage and
dataset, keep related d7/d8 together and test policies on fresh paired
runs. [A3](../publication/A3-B3.md#feedback-into-optimization) already
showed that changing rankings can leave every outcome tied.

The proposed final line operates on a shared grammar. Optimization,
certification, optimal DAG construction, symbolic families and unique
counting each supply observations and compete for the next work grant.
Compare direct, structural, spectral and temporal representations,
including packing pressure crossed with topology support and boundary
diversity. First test small supervised models on matched interventions
against simple rankings, linear models and shuffled features. Then test
budget allocation and the value of buying expensive measurements.
Measure verified outcomes per total cost. Only the exact algorithms
can validate scores, bounds, counts, exclusions or completeness.

The proposed implementation uses deterministic C++ CPU kernels and an
optional Vulkan backend in libogi, following the Larch2 inference work.
Keep objectives, features and policies in Larch3. Neural training has
not begun in this campaign sequence.
