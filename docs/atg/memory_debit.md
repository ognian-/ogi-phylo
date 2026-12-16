# Predicting the debit of a known small-panel inequality

*16 December 2026 · [Recovery and forecasting](memory_results.md) · [Experiment](memory_debit.py) · [Native continuations](memory_debit_run.py) · [Stored menus and labels](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/debit/)*

**Predicting a violated inequality was easy here. Predicting a useful one was harder.** On d6 and d10 every learned rule spent 64 queries and obtained 64 violations of the incoming LP point. Repricing all 512 candidate rows together left the immediate LP objective unchanged on both problems. The same menus produced different final charges after 24 native growth passes.

## Before the oracle call

Use the [older expanded banks](memory_growth.md) and their LP points. Train on d2 and d8 and transfer to d6 and d10. Each problem supplies 512 distinct candidate normals on three to six sites, with unit weights or one weight of two. Draw six named tips without replacement, including two observations different from the reference at a randomly chosen anchor site. Propose varying sites with small fractional prices and seeded perturbations. The anchor need not appear in the final normal. Exclude normals already present as literal site rows and repeated normals within each menu. Candidate construction and screening see the observations.

For a fixed normal \(a\) and panel, only the scalar integer debit \(b\) is unknown. Use two cheap bounds.

* At each positive integer weight level, project onto all sites with at least that weight. A connected tree must enter each distinct observed joint word, including the reference. Subtract the corresponding panel singleton floors and clip the excess at zero. Sum over levels for a lower envelope \(L\).
* A common star can use a most frequent allele for each internal state. Subtract the same panel floors from its weighted score for an upper envelope \(U\). Include the fixed reference edge in the count.

Drop known-debit candidates and candidates for which \(U\) cannot beat the price. Use features of the envelopes, site variability, pair incidence cycles and Hamming distances on the seven observed words. Fit [the shared estimator](memory_shared.py) to indicators of the increment \(b-L\), balancing training datasets. Clip negative scores and impossible increments, then normalize, falling back to zero increment for an empty prediction. This empirical law is confined to the observed training range of increments. It has no calibration guarantee. The priority at an assignment \(x\) is

\[
\sum_k p_k [L+k-a^T x]_+ .
\]

Only one distribution is needed per candidate regardless of the number of assignments. It gives monotone violation probabilities as payment rises. We used one incoming LP point for each test. The script [writes the choices](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/debit/choices.json) before exposing either held label set. This is a fixed exploratory experiment on known datasets. The resulting models do not supply proof premises.

## Exact pricing and delayed responses

Evaluate a common rooted binary topology over the six named tips with a fixed reference edge. Minimize the weighted sum of excess changes over all 945 shapes, with character costs computed by Sankoff DP. Cache the entire vector of costs per observed character, retaining the shared shape index. The test checks both envelopes. In the native study the importer also rebuilds every positive debit from the actual source and decides whether to publish a receipt.

| Selection | d6 violations | d10 violations | d6 after growth | d10 after growth |
|---|---:|---:|---:|---:|
| No panel import | — | — | 845.893 | 603.998 |
| Seeded random | 16 | 12 | — | — |
| Lower envelope | 28 | 34 | — | — |
| Upper envelope | 17 | 17 | — | — |
| Direct | 64 | 64 | 846.828 | 604.276 |
| Normalized | 64 | 64 | — | — |
| Spectral | 64 | 64 | 846.431 | 604.234 |
| Residual | 64 | 64 | **847.629** | **604.648** |
| Shuffled residual | 64 | 64 | 846.709 | 603.890 |
| Full menu | 138 of 512 | 110 of 512 | 846.364 | 604.168 |

[Immediate grades](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/debit/results.json) · [Continuation log](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/continued.log) · [Native banks and proofs](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/continued/)

Residual found six violated normals absent from direct on d6 and five on d10. Its continuations verified **848** and **605**. Both fall below the final historical register. Growth parameters were fixed at width 32, seed zero, 300 starts on d6 and 180 on d10, with numerical basis transfer. Total work for residual was 15.55B and 7.74B, versus 16.61B and 7.69B for direct, excluding external menu and forecast preparation. The full-menu comparator gets eight times the calls. Only positive debits enter the native file, 142 on d6 and 209 on d10 for the full menu. A different prefix changes subsequent prices and discovered supports. The lower charge after including more rows is compatible with monotonicity on a **fixed** suffix.

This experiment is a reason to compare delayed policies against shuffled controls on several independent menus. In particular, near-perfect demand forecasts can coexist with zero immediate benefit. [Adverse pricing](memory_spectral.md#what-a-batch-excludes) and continuation outcomes resolve different questions.

## Reproduction

Use the numerical environment and paths in the [main report](memory_results.md#reproduction). In the continuation command, use a fresh copy of the study without the existing `continued` directory. Only the original `growth/main` inputs, commands and `debit` directory are required.

~~~sh
python -B docs/atg/memory_debit.py "$M" --check
D=$(mktemp -d)
mkdir "$D/growth"
cp -r "$M/growth/main" "$D/growth/main"
cp -r "$M/debit" "$D/debit"
python -B docs/atg/memory_debit_run.py "$D" "$BIN" direct residual spectral shuffle all
~~~
