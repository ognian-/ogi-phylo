# Larch3 search and certification results, first implementation

[The next native phase](NATIVE-AB.md) improved the Startmat tree to 59,406 and the global d4 lower endpoint to 11,004. The following measurements describe the earlier build.

[Implementation plan](IMPLEMENTATION-PLAN.md) · [Native usage](../../README.public.md) · [Run archive](../../../ogi-phylo-results/atg-native.BSPHH5Oj/) · [Self-contained evidence](../../../ogi-phylo-results/atg-native.BSPHH5Oj/Startmat-52783-59409.zip)

**Startmat now has a verified interval of 52,783 to 59,409.** The gap is 6,626. For the same named observations the archived native interval was 48,615 to 59,420. The previous offline projection reached 52,738. The upper endpoint includes one change on the edge to the fixed reference unary ancestor (UA). Every original site is charged once. Internal assignments are free. The lower bound covers all topologies. The optimum remains open.

The public executable generated [this automatic receipt](../../../ogi-phylo-results/atg-native.BSPHH5Oj/auto-live/certify.stdout) with a supplied literal witness and no proof plan. The witness came from an offline sequence of repairs and donor exchanges. The time to construct it is separate from the certification time below.

| Operation | Wall seconds | Charged work | Peak tracked bytes |
|---|---:|---:|---:|
| Public automatic proof | 57.44 | 18,020,940,368 | 146,701,191 |
| Public verifier, fresh process | 12.10 | 2,020,208,234 | 67,192,530 |
| Private verifier, fresh process | 13.14 | 2,020,208,234 | 67,192,530 |

This run used the historical 120 billion work units, 4 GiB and 120 seconds per invocation. Both builds share native proof code. A separate [independent calculation](qualify_exchange.py) reconstructed the same shell and conflict payments, including the radius-by-radius packing digest. Other runs on the shared machine took considerably longer. An earlier source-only trial timed out during chart work. The [qualification report](qualify_shells.md) distinguishes recovered partial evidence from completed proofs.

## Replay the interval first

The [archive](../../../ogi-phylo-results/atg-native.BSPHH5Oj/Startmat-52783-59409.zip) contains the Source, witness, native proof, commands, measurements, checksums and instructions. From its extracted directory with a version 4 capable executable on PATH, run

```sh
sha256sum -c SHA256SUMS
larch3 --script-mode submission --script verify.l3
```

Look for `status=verified`, `lower_bound=52783 upper_bound=59409`, `actual_ua=1` and `globally_optimal=0`. The two object names S and W are part of the receipt. The inputs have these SHA-256 digests.

| File | SHA-256 |
|---|---|
| source.pb | `292f11e70b4255982cf5aa9b415d8526a73ec4cbab0357e79ee7a11686fd73f6` |
| witness.pb | `f50c8b6d8b842ea045830922ebc6c9bef0b1ccfeaa50c3566198ba47264a1885` |
| certify.stdout | `7cdb4765da5c96979597d57d04c7f7cd7154d02d64f85749e8b2191933a8e487` |

## What changed the search

| Frozen input | Checked output | Intervention and control |
|---|---:|---|
| 59,420 | 59,418 | Two native disjoint replacements. The ordinary depth-three arm completed 5,498 pair quotes and 510 tiny exact solves without improvement. One loss row sufficed. |
| 59,418 | 59,416 | Two four-edge changes. The [host path index](optimizer-host.md#indexing-paths-beyond-two-releases) used two costs on the same original to propose longer openings. |
| 59,416 plus donors | 59,412 | Reopen missing parent–child partition adjacencies at equal named covers. Both the stored and partition-only controls stayed at 59,416. |
| 59,412 | 59,411 or 59,410 | The current paid arm found a tiny exact gain. Current and wide repair portfolios each found a two-unit gain on different trees. Wide paid pairs were flat. |
| 59,412 plus the three improved trees | **59,409** | [Recombine their named clades](alternate.py) and independently reassign the winning literal. Only 12,384 joint products were evaluated. |

The last step illustrates why it is worth keeping multiple verified offers. Adding the three apparent savings predicts five changes. The common tree realizes three. For every joint proposal, evaluate the resulting topology again. The [second round](../../../ogi-phylo-results/atg-native.BSPHH5Oj/alternate/summary.json) completed flat. Four follow-up depth-three runs allowing up to three loss rows on the repair arms also completed flat. The [longer path control](../../../ogi-phylo-results/atg-native.BSPHH5Oj/rounds/long.log) nominated 2,589 paths and priced 27,830 replacements without finding a gain. These are finite search results.

**A measured three-way interaction.** In the [three-donor experiment](paired-clades.md), adding the old 59,434 tree to a 59,416 tree and the historical graft DAG improved their joint optimum from 59,414 to 59,412. Pricing each previously unseen adjacency at one established that at least four new adjacencies are needed in that closure. All 16 subsets of the four observed adjacencies were then tested. Holding one out, the remaining three were flat individually and in every pair. Together they saved one change. The trial selected these adjacencies retrospectively. It demonstrates missing information in pair gains and provides a useful test of future acquisition methods.

### Native controls and accounting

The [native replacement producer](../../src/larch3_plateau_pairs.cpp) constructs one-change clades, restores compatible displaced demands and resolves losses through a state hitting set. It prices all affected originals. A portfolio greedily selects up to eight disjoint strict repairs, recomputes the joint cost through the dirty ancestors, and keeps the best single if the composite fails to beat it. Publication rebuilds and checks a whole tree. On 59,420, one loss row used 51,440,957 search units, including 7,287,596 in repair and 145,034 in the joint quote. Whole-tree publication added 1,378,432,569. This makes amortizing verification an important priority.

The [optimizer switches](../../README.public.md#experimental-optimization-options) are opt-in. The live owner runs separately metered paid and repair jobs. The paid job owns the tiny exact solves. A live repair job skips that part of its paired job. Each standalone frozen comparison includes the same tiny solves. Reported `eligible` counts scopes after structural and debit gates. `pair_eligible` counts scopes reaching the paid pair prefix. `repair_strict` counts strict layouts per aperture. `portfolio_members` counts selected edits in a winning joint price. Read `verified` before using its score. A capped search cannot qualify a flat menu.

The ledger includes admission, settlement, extension work, writes, regional seeds and recombined totals. The live repair job reserves time for owner settlement and its literal write. The default SPR and producer order are preserved. Compare `--paid-first` against the standard order with `--paired-seeds` on both runs. The new proposal experiments are command-line options. The scripts use frozen operators and can test candidates outside the current Source.

## Which computations paid for themselves?

* [Sparse exact scoring](native-sparse.md) matched the dense scores, all 488,262 proper-node dictionaries and all 18 emitted witnesses, including both 20C instances. Median dense-to-sparse ratios were 16.84 for work and 2.45 for owner peak bytes. The single-run wall ratio was 5.06 under variable load. d7 and d9 used more memory, and d9 was slower. The 15 exterior panels also passed a numerical audit over 123,355 cells. Keep dense fallback and opt-in dispatch.
* [Conditional pair prices](paired.md) attached to a physical action recovered 187 of 189 extra units across 2,420 overlapping triples. The previous singleton control recovered 155. A split on the common missed decision, including bypass, recovered the last two. The paired method matched all eleven exact twelve-site prices. A simple unconditional gap order beat rank-two SVD at every measured quota. These are Source-restricted diagnostics. They grant no global lower credit.
* [Historical calibration](optimizer-host.md#historical-controls) covered 74 menus and 23 reference scopes. One capped reference remains open. A low-only repair portfolio on the frozen 59,442 already reached 59,437. A different wide portfolio matched it. The nested host construction combining strict proposals from both menus reached 59,432. A first-winner comparison obscures this difference.

## Global evidence

The [automatic path](../../src/larch3_topology_certify.cpp) runs on large Sources with more than 4,096 named leaves once an earlier complementary proof has sealed, with no supplied plan. It retains the existing fallback. The successive sealed lower endpoints in the public run were 48,576, 48,615, 52,243, 52,745, 52,759, 52,774 and 52,783. A local cheap-stage work limit preserved the earlier proof. The final stop was `none`.

The [winning projection](projection.md) retained 31,825 distinct projected genotypes including UA. Its 11,228 shell charges give 43,052. The 7,077 complementary originals give 8,546 singleton changes plus 1,009 disjoint conflicting pairs and 88 disjoint triangles worth two each. Thus the complement pays 9,731. Only disjoint supports within one partition can be combined this way. The selection uses exposure counts and sparse partition refinement to move sites both ways. Each completed candidate is rebuilt, checked and compared by maximum. The distance scan remains quadratic in distinct projected genotypes.

Version 4 records original sites, groups, radius and claimed totals. Replay reconstructs both sides from the pinned input without consulting the search plan or trusting cached labels. The private development grammar also accepts a standalone `topology_certify_plan 2` with `shells R` (1 through 512), optional `complement` rows and `shell_group A B C`. The coordinates are one-based, increasing within each group. Use C equal to zero for a pair. The public grammar uses automatic selection and can verify either kind of receipt. All 12 historical version 1–3 controls replayed.

Two independent directions also advanced.

* [Mixed inequalities and modular rounding](hybrid.md) improved the offline unrestricted lower endpoints on d1 to **10,996**, d3 to **7,858** and d4 to **10,663**. A matched exact primal and dual control showed that modular cuts added one integer point beyond the continuous d3 packing. These extensions replay from verified native premises with a separate exact checker. They have no version 4 receipt yet.
* The [optional graphic rank filter](cut-basis-native.md) closed all 315 historical d10 conditional scopes at cutoff 603 in 729,726 charged units versus 332,975,429. It did not raise the existing 604 endpoint. Large graphs fall back to the prior checker.

## Regenerate the final search and proof

Run from the checkout with a Release development build and a public build. The frozen driver is built with tests. The offline alternation uses the development executable for full assignment. Set `PRIVATE` and `PUBLIC` to the actual build directories. Start with the [saved donor experiment](paired-clades.md#reproduction) to preserve its physical ordering. Choose a CPU available to the process.

```sh
R=../ogi-phylo-results/atg-native.BSPHH5Oj
out=$(mktemp -d)
cpu=$(python3 -c 'import os; print(min(os.sched_getaffinity(0)))')
cmake --build "$PRIVATE" --target larch3 test_plateau_producers
cmake --build "$PUBLIC" --target larch3
python3 -B docs/atg/alternate.py "$PRIVATE" \
  "$R/donors/clade-all/verify/witness.pb" "$out/search" --rounds 2 --cpu "$cpu"
python3 -B docs/atg/replay_interval.py "$PUBLIC/larch3" \
  "$out/search/round-1/verify/witness.pb" "$out/proof" \
  --automatic --millis 120000 --expect-upper 59409 --replay-with "$PRIVATE/larch3"
```

[The alternating driver](alternate.py) compares current and wide paid pairs and replacement portfolios from one checked starting tree. It only opens the joint chart when at least two strict outputs are available. It keeps checked singles if the product cap interrupts the joint solve. This is a bounded research driver, with no global optimization deadline or production Source mutation. The replay produced the witness digest above in 55.53 seconds for the last two rounds, excluding the cost of constructing the 59,412 input.

For the supplied projection, use [the interval driver](replay_interval.py) with the private executable and omit `--automatic`. It offers only the saved coordinates and groups, then physically removes the plan from its input path during replay. The native checker must reconstruct the evidence. Both variants require the sibling archive for staging. The extracted evidence package needs neither the archive nor a compiler once a compatible executable is available.

## Test coverage and next decisions

The development build passed 34 CTests covering the changed chart, checkpoint, plateau, topology bound and certification components. The public Release build passed all 30 registered tests with Python tests enabled. The Python grammar suite passed 18 tests. Additional checks include the [small proof oracles and receipt mutations](qualify_shells.md), [weighted clade reductions](../../tests/grammar_spectral/test_paired_clades.py), [d10 comparison](cut-basis-native.md) and [rational proof checks](hybrid.md). The full unrelated project suite and all historical campaigns were outside these runs.

```sh
ctest --test-dir "$PRIVATE" --output-on-failure \
  -R 'TopologyCertify|Plateau|IncrementalChart|IncrementalCheckpoint|TopologyBound'
ctest --test-dir "$PUBLIC" --output-on-failure
python3 -B -m unittest discover -s tests/grammar_spectral
python3 -B docs/atg/paired_clades.py --self-test
python3 -B docs/atg/optimizer-calibration.py
```

1. **Port the effective combination first.** Retain a bounded set of checked offers, including weaker donors with new named partitions. In a frozen generation, compute a separate chart allowing named-clade exchange, apply the forced-vote reductions, price new adjacencies, then materialize a single checked tree for normal admission. Preserve tied physical rights and actual tuple provenance for future queries. Never use a relaxed edge as evidence of membership in the original DAG.
2. **Measure discovery on held owners.** Hide gains before nominating bundles. Use direct price gaps, allowed-contact count and exact enumeration as controls for residual higher-order models. Include the zero-pair-gain triple and examples where one edit unlocks multiple improvements. Match total cost including donor acquisition, settlement and writes. The full paired 480-second campaign, production tuple history, general signed overlap screen and fresh-owner spectral comparison remain open.
3. **Dispatch by measured cost.** Predict frontier and support sizes before choosing sparse or dense charts. Measure exposed work and allocate publication reserves across multiple outstanding offers. Keep the existing dense and paid controls until memory, verified gain and wall time justify promotion.
4. **Scale the proof.** Prioritize native replay of the mixed integer rows and use exact neighbor bucketing only after differential tests against the all-pairs scan. A future contact or residue heuristic should earn its budget through a stronger verified prefix or a previously capped proof. Preserve partial certificates when a later stage runs out of time.
