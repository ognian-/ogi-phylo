# A16 · Native founder expansion on d10

[Native implementation](../src/topology_family_expansion.cpp) · [A15 comparison](A15-founders.md) · [Benchmark](../tests/topology_family/a16_expand.sh) · [Exact panels](A16-B16/d10-expansion-panels.tsv) · [Iterations](A16-B16/d10-expansion-iterations.tsv) · [Work](A16-B16/d10-expansion-work.tsv) · [SHA-256](A16-B16/d10-expansion.sha256)

**Repricing the splits of accepted rewrites added more than three orders of magnitude to the original splice count.** Repeating the operation on the new live states gave another factor of 4.77 × 10¹⁰ on the 105 A15 starts. A separate set of sixteen fresh terminal donors gave a larger grammar. Both counts are constructive at score 629. The argument establishes exact counts in restricted languages. It leaves unrestricted optimality and coverage open.

## Native commands

Use one native binary tree path per line in a nonempty LF-delimited manifest. Relative paths resolve from the working directory. The source supplies named observations and the fixed reference. Include its path in the list if it should also supply productions. Duplicate founders do not multiply counts. A minimal run and its replay are

```sh
printf '%s\n' a.pb b.pb > founders.list
larch3 symbolic-topologies --source a.pb --founders founders.list --out expanded
larch3 verify-symbolic --source a.pb --founders founders.list --result expanded
```

The optional `--second N` takes the first N distinct contact tuples ordered by numeric (parent, smaller grandchild, larger grandchild, sibling) masks in a separate raw second expansion. Its price, grammar and tree appear under the second fields and `wave-2.*`. It never feeds the splice panel. The separate `--iterations K` sets a total of 1–64 splice-and-reprice rounds, default 1. Repeat the same options on verification. A fresh panel may need more memory, time and work. A resource stop fails the request without publishing a partial optimum.

`RESULT.json` reports the last repriced score, exact decimal named count and selected physical witness. `witness.pb` is the response-preserving splice witness, `reprice.pb` is the first repriced witness, and `closure.pb` is the terminal witness when additional iterations run. The filename `closure` alone implies no fixed point. Only an unchanged language at the next iteration warrants `fixed_point: true`.

## Why projecting a response grammar can help

1. **Pool splits on identical named clades.** Each founder contributes every binary split and the two new splits of each oriented rooted NNI. Include individually costly edits. The packed chart stores the whole Fitch vector on variable sites and counts changes on the edge to the reference. For each clade and vector keep the lowest internal price and all ties. Compare each remaining row against one cheapest row. At each site where it supports an extra base, it can save at most one on the stem. Drop it only when the price gap strictly exceeds that sum.
2. **Reopen coherent contacts.** Trace every minimizing root row down tied backpointers. A child split can enter a contact only through the actual child state of the parent split. Deduplicate the named contact, add both alternative NNIs to the raw pool and solve again. This first complete reopening costs 7,815,475 chart joins on 105 starts.
3. **Splice within a frozen accepted grammar.** For each state-specific contact, replace `((X,Y),S)` by `((X,S),Y)` or its counterpart. Require the exact parent vector and cost. This preserves price in every accepting exterior. An exact-key child-pair cache avoids repeated joins. Intern new children by named mask, vector and price, deduplicate unordered state pairs, then recount. The 105-start run reproduces A15's 2,548,594 orientations, 445,588 accepted rewrites, 34,722 states, 295,410 productions and the exact named count. The materialized tree uses 80 new state productions. Its cache saved 1,751,025 child joins. A15's join figure included reconstruction of its input DAG.
4. **Project and solve.** Collect the named splits of every live production. Forget the old restrictions on which child responses may meet there, then minimize anew. Each old derivation still exists before minimization. A strict improvement can reduce the number of minimizers. At unchanged score all old minimizers survive. New child pairs and newly produced parent responses can now propagate through several ancestors. On the 105 starts only 90,566 named splits required pricing, with 586,261 child products.
5. **Repeat on the resulting live grammar.** Fresh pricing supplies new coherent contacts. For later rounds, collect named splits directly from successful rewrites. Once both proposed named splits exist, another successful state-specific test would add nothing to the projected pool. Skip that test. The number admitted can depend on traversal order, while the final projected pool is invariant to that shortcut. At equal score and equal count the containment in step 4 gives equality of the accepted sets. Full Fitch responses are deterministic functions of the named tree, so this also fixes the live productions and subsequent nominations.

Every internal rule strictly increases the named tip set. Every named binary topology determines its unordered split and the exact child responses. Products count independent children once, and sums over distinct state rules count disjoint alternatives. The native implementation rechecks disjoint coverage, response and price on every live rule during the arbitrary-precision recount. The scalar traceback re-evaluates the chosen tree, reloads the protobuf and checks both named observations and literal mutation count. Verification recomputes from the manifest and compares all emitted artifacts bytewise.

## Results and limits

All entries have score 629. Counts are rounded here. The seven-anchor run included a 256-contact second-wave comparison. That branch rose from 4.836759 × 10⁹⁴ to 5.694894 × 10⁹⁴ after adding 345 raw splits, much less than repricing the accepted splices. These panels have different computation budgets.

| Phase | Seven A15 anchors | 105 A15 starts | Sixteen fresh terminals |
|---|---:|---:|---:|
| Pooled founder NNIs | 5.349086 × 10⁷⁰ | 7.535146 × 10⁷⁰ | 1.377084 × 10⁸⁰ |
| First complete reopening | 4.836759 × 10⁹⁴ | 5.124400 × 10⁹⁴ | 2.337318 × 10¹⁰⁰ |
| Exact-response splice | 4.565431 × 10¹⁰⁰ | 4.978072 × 10¹⁰⁰ | 2.088941 × 10¹⁰⁶ |
| Reprice live named splits | 5.756295 × 10¹⁰³ | 6.300632 × 10¹⁰³ | 4.148425 × 10¹⁰⁹ |
| Second splice and reprice | — | 3.005262 × 10¹¹⁴ | 4.594495 × 10¹²⁰ |

| Second iteration | 105 A15 starts | Sixteen fresh terminals |
|---|---:|---:|
| Oriented contacts | 28,607,166 | 90,993,586 |
| Response tests after skipping known split pairs | 13,745,474 | 51,382,846 |
| Added named splits | 1,188,449 | 2,300,079 |
| Repriced named splits | 1,279,015 | 2,511,889 |
| Repricing joins | 13,674,146 | 27,905,523 |
| Live states | 246,093 | 320,888 |
| Live rules | 10,880,887 | 23,992,739 |

The [independent counts](A16-B16/d10-expansion-audit.tsv) imply that **more than 99.99993% of the fresh terminal language lies outside the 105-start language**. Their intersection contains at most as many trees as the smaller grammar. This bound needs no assumption of independence or disjointness. It does not isolate a causal advantage of smaller panels. The panels differ in lineage, nomination opportunities and work.

On 105 starts the two-round producer used 4,283,977,692 metered units and peaked at 772,612,541 owned bytes. Verification used 4,464,730,931 units at the same peak. The fresh terminal panel used 11,443,258,815 producer and 11,827,236,874 verifier units, both peaking at 1,456,377,305 owned bytes. These include the input and witness work. Shared-machine times in the ledger are descriptive. Neither iterative panel reached a fixed point.

## Reproduction and audit

Run `bash tests/topology_family/a16_expand.sh TOOL NEW_DIR [RESULTS_ROOT]` from the checkout for the historical panels. The [native controls](../tests/topology_family/a16_expand.cmake) include four identical observations, duplicate founders, artifact corruption and budget failures. The benchmark checks the A15 comparison and requires safe stops on work, memory and integer limb limits. Python is used for experiment collection and independent checking only.

The [streaming audit](../tests/topology_family/a16_expand_audit.py) recomputes every response, count and rooted price. It checks unique rules, unique states, reachability and membership of the independently Sankoff-verified literal tree. Its memory scales with states and the largest single production list. Both second-iteration outputs passed, including all 34,873,626 live productions. This checks the emitted language, leaving nomination replay to the native verifier.

```sh
results=../ogi-phylo-results
run=$results/larch3-A16-B16.MlbTX4vQ
python3 -B tests/topology_family/a16_expand_audit.py "$results" \
    "$run/expansion/run/iterated" "$run/acceptance/fresh-iterated"
```

The [archive](../../ogi-phylo-results/larch3-A16-B16.MlbTX4vQ/) contains the manifests, input hashes, grammar TSVs, physical witnesses and work receipts. Check the linked SHA-256 file from the archive root.
