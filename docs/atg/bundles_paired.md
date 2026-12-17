# Complementary donors and the price of shared labels

[Design](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/plan.json) · [Frozen proposals](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/lock.json) · [Assignments](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/labels.tsv) · [Physical replay](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/uptake.tsv)

On the 64 fresh unoptimized founders, coordinating the labels of two otherwise identical donor trees improved admission by 262 units. Minimizing the extra cost of storing the labels gave exactly the same admission scores, yet lost 19 units after two search jobs. Almost all that divergence came from which of several equally good trees the grammar published.

## Before continuing the initial grammars

[bundles_paired.py](bundles_paired.py) uses seed 7719321. It applies the [previous opening generator](foundry_policy.md) to each singleton, before any producer jobs. It prices all 45 original pairs over the exact physical union, with free internal states and one complete derivation common to all columns. Greedy takes the cheapest two strict literals. Compensation minimizes the whole optimum plus six representative triple prices on the whole-optimal support. Each triple may reach its best on a different whole-optimal tie. Greedy serves as an offline reference here.

The complementary pair starts with the cheapest binary donor in the generator. Each of the eight terminal triplets in the second tree swaps its outer leaf with the second member of its cherry. Both anchor cherries and the binary scaffold remain fixed. Natural labeling minimizes each donor independently. Shared labeling requires all nine internal scaffold genomes to agree. A paired edge costs twice its Hamming distance, and the private subtrees respond to the common assigned state independently. Each site is optimized with the reference fixed at the universal ancestor. Ties prefer the parent, then ACGT. The two anchor cherries also agree automatically.

These labels determine physical node identity and which alternatives can recombine. Each merged chart freely rescores all internal states. Label debt is the extra sum of assigned literal scores over the two free donor costs. It is separate from the chart score and from resource work. In [offers.tsv](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/offers.tsv) the historical names `neutral` and `child` indicate delivery order and `price` is the cheaper free donor price. In [candidates.tsv](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/candidates.tsv) each final pair's conditional contexts are indexed by [contexts.tsv](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/contexts.tsv). The [stages](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/stages.tsv) report coherent and whole-alignment prices on the actual physical productions. Missing contexts receive founder plus one only in regret diagnostics.

| Arm | Admission sum | Two jobs | Native work M | Retained lower over common 60 |
|---|---:|---:|---:|---:|
| Original singleton | 26,634 | 19,359 | 3,138.61 | 12,394 |
| Original greedy | 20,310 | — | — | — |
| Compensation | 20,321 | 19,131 | 2,794.67 | 12,402 |
| Natural pair | 20,286 | 19,112 | 2,795.08 | 12,400 |
| Shared pair | 20,024 | 18,961 | 2,618.13 | 12,404 |
| Sparse agreement, exploratory | 20,024 | 18,980 | 2,772.69 | 12,404 |

Both complementary arms have the same cheaper free input total of 20,304. Natural labeling exposes 238 physical derivations in total. Fully shared labels expose 16,448, including 64 initial stars. The shared arm improves 57 admissions and ties seven against natural. It beats greedy 59 times with five ties and beats compensation 58 times with five ties and one loss.

The [paid opening panel](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/panel/prefix.tsv) uses two unguided jobs from the same restart, immediate paths at 5M per path job with seed 788039, 3M proof work and up to 120M verification per attempt. All 576 opening-stage comparisons across the three paid paired controls matched exact prices, production counts, nodes and edges. The proof column compares the best of initial and fresh owners on the 60 founders covered across all methods. Sparse had no evidence on test-033, 037, 038 and 061. No score here establishes a new bound on a public dataset.

Native work excludes common singleton generation, offline proposal preparation and external replay. The full [Python planning sweep](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/cost.tsv) took 24.16 summed process seconds for 896 donor files and 3,008 paired charts, including 5.07 seconds for both complementary interventions. CPU varied with contention and throttling. Equal job counts leave unequal total work.

## Exact sparse agreement

[bundles_paired_cuts.py](bundles_paired_cuts.py) asks how little label debt suffices for one or more requested winning topologies. Start with one target orientation code relative to the first donor. Each subtree returns two families of inclusion-minimal sets of scaffold vertices to match, one family per incoming donor role.

- A specified terminal requires the corresponding donor. The two anchor cherries allow both.
- At an unmatched vertex both children must take the incoming role. Combine their families by pairwise set union.
- Matching that vertex permits independent child roles. Combine the two child families with either role allowed and add that vertex to every resulting set.
- Union the alternatives and discard duplicates and strict supersets. At the root either role is allowed. Union across target codes when any one suffices.

This pruning is exact. More equality constraints can only increase the minimum assigned cost. Removing a superset is therefore safe whenever the smaller set already admits a requested topology. For each surviving mask, a product-state Sankoff pass computes the least debt. The two alleles per column in these fixtures give four ordered pair states. Each matched vertex allows only equal pairs, and the transition is Hamming cost along both coordinates. The same mask applies to all columns. This final requirement preserves genome identity. Additional incidental equalities on traceback can only enlarge support. Ties choose fewer forced vertices then lower mask order.

[All 64 antichains](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/cuts/antichains.tsv) passed exhaustive comparison with all 512 agreement masks and all 256 template orientations per founder. Their upward closures exactly equal the feasible masks. The 144 winning codes across founders needed 234 debt evaluations, between one and nine per founder, versus 32,768 exhaustive. The [measured passes](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/cuts/timings.tsv) cost 0.060 versus 2.368 summed process seconds after 0.377 seconds for common target discovery. The exhaustive comparator also computes orientation feasibility. The target scan and antichain size can both be exponential in general.

Full agreement costs 482 units of label debt. Pricing just the first winning code per founder costs 183 and taking the union over all winners costs 173. Zero-debt assignments suffice for 21 founders. The selected masks guarantee 2,114 template orientations in total. Physical traceback actually supplies 3,102 through incidental matches. Selecting the broadest support at the same minimum debt would allow 5,918. These counts exclude the original singleton.

A [subset Möbius diagnostic](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/cuts/interactions.tsv) reconstructs the debt function from low-order subsets and ranks the same 234 masks. Taking the smallest mask by size and index alone costs 248. Summing singleton debts overprices 94 masks but selects actions costing only 174. Including pair corrections underprices 25 masks and selects actions costing 177. Third-order corrections price every candidate mask exactly here, despite nonzero higher coefficients elsewhere in the cube. Exact sparse pricing is cheaper in candidate count than measuring even the nine singleton debts per founder.

## Equal admissions, different continuations

The [supplemental native runs](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/cuts/native.tsv) used the same commands as the full shared arm, changing only the two supplied files and output location. Every admission price and physical count matched. The comparison is exploratory and did not influence the locked controller. Against full sharing, sparse won three two-job outcomes, tied 49 and lost 12. Its excess of 19 has a [paired bootstrap interval](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/cuts/paired.json) of [3, 38] by resampling 64 founders 5,000 times, without a multiple-testing adjustment. The aggregate work penalty was 154.56M. Retained proofs agreed on all 60 common owners.

The [witness comparison](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/cuts/witness.tsv) finds 16 founders where the tied admission selected a different topology. They account for 18 of the 19 points. Test-030 is a distinct mechanism. Both arms published byte-identical winning trees and then offered the same costs 271 and 259. The full chart settled the second offer at 258 while the sparse chart settled at 259. The immediate witness alone misses that future production access. A useful next experiment is to preserve the same chosen witness while varying the support among masks of equal debt.

## Native construction cross-check

[bundles_paired_native.py](bundles_paired_native.py) starts from independently optimized files. The `shared` mode takes both. The `complement` mode receives the first file only and builds the other by the ordered cherry swap. The same two-job opening command, reference, observations, proof caps and installed replayer apply throughout. Independent checks reconstruct both labeled trees, their physical grammar, exact admission chart and terminal producer trace against the Python-generated shared controls. The native implementation also explicitly matches both shared anchor cherries, for eleven internal agreements in total.

The [128 verified calls](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/verified/native.tsv) reproduced both literal and free scores on all 256 emitted donors. Both modes matched all 64 projected grammars, admission totals, producer and chart work across commits, two-job scores, proof bounds, terminal source bytes and winner bytes. The summed admission and job-two scores remain 20,024 and 18,961. Explicit coordination charged 18,642,403 work units for shared and 18,609,275 for complement. Including the ordinary opening costs gives 2,636,211,580 and 2,636,178,328 respectively. Peak coordination scratch was 977,680 bytes and the largest single coordination charge was 403,874 units. Finding the first donor remains external to this native operation.

The full validation uses the [pinned experimental build](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/verified/dispatch.json) copied from `release/pair` with SHA-256 prefix `69813b2d`. A separate [release smoke test](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/release-pilot/native.tsv) exercises both modes on test-000 with the final installation. An earlier pilot stopped in the Python checker because the file digest function was missing from its imports. The 128-call study used a fresh output directory after correcting the checker.

The [full repeat on the installed binary](../../../ogi-phylo-results/atg-bundles.I7Sm4FPE/paired/release-all/native.tsv) reproduced every admission, job-two score, physical check, proof outcome and winning tree. The verifier consumed 2,514 fewer units across 128 calls. The [comparison](bundles_paired_repeat.py) checks each proof after normalizing the decimal time and deadline fields. The difference equals two units per changed byte for every uncapped replay. Capped and unattempted verifications retain their original charges. Final combined costs are 2,636,210,296 for shared and 2,636,177,098 for complement.

## Recheck

From `docs/atg` with the original absolute archive paths and Python environment

```bash
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
R=$(realpath ../../../ogi-phylo-results/atg-bundles.I7Sm4FPE)
python -B -m unittest bundles_paired_test
for module in bundles_paired bundles_paired_cuts bundles_paired_live bundles_paired_grade bundles_paired_debt bundles_paired_witness
do
    python -B "$module.py" "$R" --check
done
python -B bundles_paired_native.py "$R" "$R/paired/install" "$R/paired/verified" --cpus 14,11 --check
python -B bundles_paired_native.py "$R" "$R/release/install" "$R/paired/release-pilot" --pilot --cpus 11 --check
python -B bundles_paired_native.py "$R" "$R/release/install" "$R/paired/release-all" --cpus 5,7,9,11 --check
python -B bundles_paired_repeat.py "$R/paired"
```

Check mode regenerates analytical results or verifies recorded commands, donor identities, committed scores and replay receipts. The six tests include independent enumeration of switched parental roles on random small trees, rotation of the anchor and orientation encodings, sparse debt versus exhaustive optima, subset inversion, generated file round trips and command construction.
