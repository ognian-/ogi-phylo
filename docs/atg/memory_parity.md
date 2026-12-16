# Tight inequalities, long parity dependencies and local exchange

**d6 closes at 853.** The [source](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/parity/d6-close/source.pb) and [ordinary v5 proof](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/parity/d6-close/proof.txt) independently [verify](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/parity/d6-close/verify.log) with actual UA cost zero and matching endpoints. The final packing charges 10,653,001,387 / 12,500,000 = 852.24011096. The previous all-topology lower bound was 839. The verified tree has not changed.

## What native parity does

Take cleared integer rows \(a_i x\ge b_i\), including signed occurrence coordinates, and any nonnegative integral assignment. Summing a set of these inequalities and dividing by two gives a valid cut

\[
\left\lceil\tfrac12\sum_i a_i\right\rceil x\ge \left\lceil\tfrac12\sum_i b_i\right\rceil .
\]

The left ceiling is coordinatewise. At a fractional cover with odd aggregate debit and even aggregate coefficients on the positive support, the violation is half of one minus the summed ingredient slack. This explains why clipped violation histories can miss decisive rows.

The [native implementation](../../src/topology_certify_round.cpp) sorts primitives of slack below 0.999999 by slack and then by descending payment per cleared row. Slack below 0.000001 receives the same tightness rank. It eliminates integer residues modulo two on coordinates priced above 0.00000001. Bitsets retain provenance even beyond the older 48-term heuristic. Each odd dependency surviving the slack test is rounded over the complete integer bank and repriced with all coordinates. A new image must clear a numerical gap of 0.000001. Discovery is advisory. Only the exact packing with ordinary proof replay grants a lower bound.

Use `--parity PASSES LIMIT` with `joint --widen-counter` and `--bank-out`. It follows `--modular` and precedes projection separation. Allowed ranges are 1–16 passes and 1–200 cuts per pass. The basis uses at most \(\min(r,s)\) bit vectors of roughly \(n+s+1\) bits, where \(n\) is the original primitive count, \(r\) the eligible count and \(s\) the priced support size. Work and memory are charged. The [CLI test](../../tests/topology_certify/parity_cli.py) includes an 81-site cycle, a paid 66-ingredient cut, tampering, repeated refits, stale hints and interrupted publication.

## Recovery on d8

Start with the 5,306 retained inequalities. Remove both the historical cut and its recipe. No arm here uses a weight hint.

| Policy | New cuts | Final charge | Endpoint | Native work |
|---|---:|---:|---:|---:|
| Initial fit | 0 | 2215.99999649 | 2216 | 3,087,467,760 |
| Restore the historical 138 inputs | 1 | 2216.04696686 | 2217 | 5,553,111,157 |
| Autonomous parity, 127 inputs | 1 | 2216.04499043 | 2217 | 5,551,577,121 |
| Autonomous parity and basis reuse | 1 | 2216.04498999 | 2217 | 4,791,117,391 |
| Existing modular pass, limit 200 | 158 | 2216.33691225 | 2217 | 4,841,735,843 |

The historical control restores the original bank byte for byte. Autonomous elimination finds a different valid dependency. Older short modular cuts also suffice together. Work includes source verification, native discovery, internal replay and output, excluding preparation of the starting bank and independent final replay.

From the earlier 5,018-row checkpoint, 28 native full-terminal growth passes selected 5,378 new rows and reached 2215.62950170. Six parity passes of 16 on that bank reached 2215.99440612. Three joint passes with up to 200 modular and 16 parity admissions each reached **2216.12291943**, proving 2217 again. The latter path uses 245 short modular and 48 parity cuts. Neither external LP pricing nor the earlier selected 288 projections were supplied. The two native commands cost 27,218,713,392 and 24,121,360,635 work. The marginal contribution of parity in the joint run remains unisolated.

## d6 development and the decisive exchange

On the historical bank the first six standalone passes of either family kept the raw charge at 838. With terminal growth, short weighted projections and both cut families the six-pass charge reached 838.84836480. Longer use of the same generator changed the outcome.

| Cumulative stage | Growth passes, width, starts, seed | Last checked charge | Endpoint | Work for this invocation |
|---|---|---:|---:|---:|
| Longer | 12, 16, 180, 0 | 847.02420566 | 848 | 5,876,308,801 |
| Narrow | 12, 6, 300, 120 | 849.21424425 | 850 | 12,719,531,246 |
| Second width | 10, 12, 300, 449 | 850.69134323 | 851 | 16,314,058,570 |
| Short prefixes | 20, 9, 300, 139 | 851.14315810 | 852 | 26,819,023,063 |
| Long prefixes | 12, 26, 300, 425 | 851.44330900 | 852 | 21,524,134,551 |

For the offline branch, pool this last bank with the main, multi, extend and polish growth branches. Preserve the common prefix and renumber every dependency. A numerical solve over 18,007 primitives and 2,679 cuts reached 851.68993353. Keep the original bank and the positive support including all premises of paid cuts. This leaves 2,806 primitives and 181 cuts.

A paid all-terminal projection supplies a promising partial partition. Remove each site in turn, or keep the entire support, and try adding every informative site pattern at its cheapest named copy. For a core partition, counting the states present in each cell gives all extension demands. Check exact distinct tuples separately. Keep every violated extension, refit, then repeat from the new paid supports.

The first exchange added 15,490 rows and reached 851.975. The second added 1,171 and reached 852.24011504 numerically. Transferring only the 118 paid additions and fitting these 3,105 total rows in native code with no external weight hints closed the interval. This last invocation cost 913,558,365 native work. It excludes all preceding numerical selection and preparation. This numerical branch remains separate from the [native exchange replication](memory_results.md#native-exchanges), which starts from the earlier short-prefix bank and reaches 853 directly.

### Which operation crosses the threshold?

Keep all 2,924 selected primitives, including the 118 new neighbors. Drop all 11 extra cuts proposed by the numerical selection. The original 170 cuts stay. The [matched refit](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/parity/d6-base-cuts/stdout) reaches 851.98070672. A single native parity pass with a limit of one picks primitive ordinals 834, 858, 1570 and 2563. Its [refit](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/parity/d6-cuts-parity1/stdout) reaches **852.22741713**, proving 853. The dependency itself cost 190,755 charged work and the full command cost 1,188,070,314. Admitting 24 cuts in that pass gives 852.24002506. The one-cut control demonstrates sufficient parity information for this particular selected bank. Earlier pricing, including previous cut selection, still influenced how we found the primitives.

## Transfer to d10

Starting from the 24-pass growth branch, three modular passes and six parity passes moved the verified endpoint to 605. Pooling this bank with the four growth branches produced 7,692 primitives and 1,050 cuts. Selecting positive support reduced them to 1,893 and 171. The numerical objective was 605.38792. After 15 paid-neighbor refits it reached 608.80223. These refits added 39,837 candidate rows, only 118 of which received final positive mass. The following numerical solve hit the exploratory 40-second solver limit. The reproducible run ends with the 15 completed rounds.

A [native continuation](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/parity/d10-advance/stdout) from that selected bank adds ten modular batches, six parity batches, four weighted projection passes and ten genotype growth passes. All eleven numerical fits converged. The [verified packing](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/parity/d10-advance/proof.txt) gives 609.08148348 or **610**, six above the earlier register of 604. The known tree scores 629. The remaining gap is 19. This combined result includes adaptive offline selection. Standalone cuts on the earlier bank had left the packing at 602.

## Reproduction

The [native trial driver](memory_parity.py) gives every command and verifies every additional rounded coefficient and debit in Python integers. The [merger](memory_parity_merge.py) preserves original site and occurrence definitions. The [exchange implementation](memory_parity_exchange.py) reproduces the numerical choices and checks the four intermediate bank files against the frozen archives. Its HiGHS path is sensitive to floating-point and tie-breaking differences.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 PYTHONHASHSEED=0
M=$(realpath ../ogi-phylo-results/atg-memory.Vqv2L2c4)
L="$M/final/install/bin/larch3"
python -B tests/topology_certify/parity_cli.py "$L"
python -B -m unittest discover -s docs/atg -p memory_parity_test.py
python -B docs/atg/memory_parity.py "$M" "$L" "$M/parity" --check --replay
python -B docs/atg/memory_parity_exchange.py "$M" d6 "$M/parity" --check
python -B docs/atg/memory_parity_exchange.py "$M" d10 "$M/parity" --check
python -B docs/atg/memory_parity.py "$M" "$L" "$M/parity" --later --check --replay
~~~

For fresh runs omit `--check` and supply an empty output directory. The later trials read frozen inputs to isolate the native stage. Initial arms used the basic build. The long-prefix extension and the larger merged d6 control used the Devex build. The compact and closing trials used the final installed binary. The [first 20 arms](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/parity/replay.log) and [eight follow-ups](../../../ogi-phylo-results/atg-memory.Vqv2L2c4/parity/later.log) include the independent verification of all published receipts from the final installation.
