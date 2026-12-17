# Separating an entire optimal face

On the historical d7 prefix, the full signed game found **three complementary rows** in its first solve. The resulting 974 paid rows prove 4,247. Every choice of at most two additions from the same 20,089 dormant rows still permits a 4,246 assignment. This is a minimum-cardinality result for this saved inequality system. It also recovers the [old certified endpoint](active_intervals.tsv). None of the five checkpoint proofs here raises an all-topology record.

## What to separate

Write the integer-scaled rows of BANK1 as \(Ax\ge b\). Site excesses carry unit cost. Occurrence variables cost zero, can have signed coefficients and remain nonnegative. Given the active set \(I\), write \(z\) for its minimum site cost above the base. Let \(J\) be a dormant menu and \(s_j=\max(1,\lVert A_j\rVert_\infty)\). Solve

\[
\min_{x,t\ge0} t\quad
A_I x\ge b_I,\quad c^Tx\le z,\quad A_J x+s_J t\ge b_J .
\]

The adversary picks one shared assignment across the old optimal face. In the dual let \(u,v\ge0\) pay active and dormant rows, and let \(k\ge0\) price the cost cap. Then

\[
A_I^Tu+A_J^Tv\le k c,\quad s_J^Tv\le1,\qquad
\max\ b_I^Tu+b_J^Tv-kz.
\]

A positive dual value proves every old optimum is excluded using only the support of \(v\). A feasible assignment at zero margin proves the entire menu can coexist with an old optimum. With positive margin, normalized importance is \(s_j v_j\). The [oracle](foundry_face.py) admits positive support and re-solves the hard LP. This procedure admits rows that are already satisfied at the snapshot. Dual support can depend on tie breaking and need not minimize cardinality. A large margin need not maximize the increase in the re-solved objective. For example, the same numerator yields a smaller guaranteed cost increase when \(k\) is larger.

All cold LPs use the same representatives for identical full-bank columns of the same role. Dropping nonpositive columns preserves the minimum because zeroing such a column can only relax rows and decrease or preserve cost. Soft rows use the full integer coefficients. The numerical game relaxes the cost cap by \(10^{-7}\), uses a positive-margin threshold of \(10^{-7}\), and retains unscaled dual coefficients above \(10^{-10}\). These tolerances are for search. The d7 first step also has an exact check.

## d7, including minimality

The [earlier prefix experiment](active_retention.md) retained 1,115 inequalities from the bank preceding discovery of its winning projection. Restoring the historical integer violation and 256 further priced violations still returned 4,246.

The [new first-step proof](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/face/d7/native/first/checked.json) uses the same prefix and just the following additional inequalities. Ordinals are zero based.

| Row | Meaning | Deficit at one optimum | Exact game weight |
|---:|---|---:|---:|
| 21 | 13 sites, debit 23 | 0 | 1/2 |
| 20,691 | 6 sites, debit 11 | 0 | 1/4 |
| 21,203 | parity cut, 36 sites, debit 46 | 1 | 1/4 |

The [rational audit](foundry_face_exact.py) proves the prefix LP minimum is 4,246. A quarter-integral assignment achieves maximum normalized deficit 1/4 on the whole dormant bank. [Exact dual payments](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/face/d7/exact.json) prove the matching lower bound of 1/4 using the three rows. The [native receipt](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/face/d7/native/first/proof.txt) independently recharges a hard refit of 4,246.0034659741. A separate [verified tree](memory_optima.tsv) supplies 4,247.

The [cardinality check](foundry_face_circuit.py) uses the following integer substitutions.

1. The archived survivor satisfies every bank row except 20,691, making it compulsory.
2. Deleting any one of the three additions admits a 4,246 integer vector. Consider the two deletion witnesses that retain 20,691. Any viable second row must be violated by both. Their violation sets have sizes 717 and 688 with intersection 687.
3. A fourth [fresh integer vector](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/face/d7/circuit/last.npz) satisfies the entire prefix, 20,691 and all 687 possible seconds at 4,246. This excludes every pair. A continuous fit followed by a floor/ceiling-box integer solve generated that vector. Exact integer substitution checks the result.

These assignments are LP coordinates without a tree interpretation. The counting unit is an added inequality available for payment. The existing cut counts as one. Its verified derivation also needs primitive rows 269, 595 and 751, all with coefficient one and divisor two. Keeping these as unpaid recipe dependencies is a separate storage cost. A convention activating the dependencies as independently payable constraints would change the cardinality question. The minimality statement does not extend to different catalogs or families of proofs.

## Five saved banks

The d1 compact index supplies chronological training. D7 uses the pre-closure prefix. D10 remaps the early connector index onto the final connector bank, checking both row and recipe bytes for every shifted cut. D3 and d4 begin with the positive LP support of their earlier primitive catalog, excluding shape rows and cuts. Every dormant row is eligible. The saved catalogs incorporate previous adaptive choices, so this measures recovery of known inequalities. D3 and d4 use the first four frames for held comparisons because of full LP cost. The other three use 16 each. D4's separate 16-step trace reaches the full numerical objective.

| Bank | Initial rows | Added | Hidden at selection | Start | After scored frames | Full LP | Game plus refits, CPU s | One full fit, CPU s |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| d1 | 1,398 | 18 | 2 | 11014.083341 | 11014.103091 | 11014.105133 | 35.99 | 1.33 |
| d3 | 438 | 4 | 0 | 7928.375000 | 7928.608781 | 7937.058062 | 129.52 | 33.26 |
| d4 | 324 | 17 | 5 | 11037.534722 | 11042.562500 | 11043.335236 | 29.63 | 13.48 |
| d7 | 1,115 | 18 | 2 | 4246.000000 | 4246.005814 | 4246.016678 | 117.98 | 5.08 |
| d10 | 189 | 16 | 0 | 611.245739 | 613.358634 | 619.417550 | 332.37 | 11.91 |

The [pricing table](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/face/pricing.tsv) also charges loading, initial fits and downstream payments. Hidden means normalized snapshot deficit at most \(10^{-7}\). The cold game is expensive here. On d7 the first game and hard refit cost 6.83 and 0.57 CPU seconds, already more than one 5.08-second complete LP. Exact reconstruction and the separate cardinality search added 66.09 and 6.67 CPU seconds. These timings describe one host with single-threaded LPs and other experiments sharing the machine.

## Verified receipts

| Bank | Step | Verified lower | Prior record | Native work |
|---|---:|---:|---:|---:|
| d1 | 16 | 11,015 | 11,015 | 10,398,038,538 |
| d3 | 4 | 7,929 | 7,938 | 555,053,314 |
| d4 | 4 | 11,043 | 11,044 | 819,137,427 |
| d7 | 1 | 4,247 | 4,247 | 21,875,765,425 |
| d10 | 16 | 614 | 621 | 11,470,536,462 |

The [WARM1 route](foundry_face_native.py) checks exact clipped loads in original coordinates, reimports the complete bank with one allowed pivot, checks identical payment and catalog totals, replays a standalone proof and audits the arithmetic independently. The d1, d7 and d10 work column includes native intake through proof emission. The [d3 and d4 route](foundry_face_attach.py) attaches exact rational payments to the archived structural premises and reports standalone native verification work. Their Python packing times are under each native folder. These meters exclude external search CPU, independent repeat checks and earlier catalog generation. The D7 checkpoint is the first successful hard refit, chosen to isolate the three-row result.

## Frozen shortlists on the same adversary

The [selector study](foundry_signal.md) froze eight lists of 24 dormant ordinals per frame. The [restricted game](foundry_face_grade.py) faces every old optimum, using only each list as soft inequalities. A positive margin permits hard refitting of its positive dual support. A zero margin leaves the original objective and activates the saved complete-game fallback. We report the shortlist before fallback. The [policy table](../../../ogi-phylo-results/atg-foundry.uqqJNBeF/face/policies.tsv) charges fallback separately at the measured full-game and refit CPU. All decisions then reset to the same oracle state. The selector study also measures admitting all 24 rows and, separately, autonomous four-batch continuations.

| Policy | Strict gains / 40 | Mean fraction of full margin | Rows admitted | Paid at refit | Paid in a later oracle refit / eligible | Restricted game + refit CPU s |
|---|---:|---:|---:|---:|---:|---:|
| Rule | 28 | 44.19% | 28 | 28 | 13 / 27 | 30.0 |
| History | 28 | 35.53% | 28 | 28 | 3 / 27 | 39.4 |
| Contact | 39 | 94.88% | 49 | 49 | 33 / 40 | 54.9 |
| Direct | 39 | 63.54% | 52 | 51 | 5 / 43 | 54.5 |
| Spectral | 39 | 49.47% | 52 | 51 | 5 / 42 | 45.0 |
| Residual | 39 | 62.25% | 51 | 51 | 4 / 43 | 45.8 |
| Shuffle | 39 | 59.48% | 53 | 52 | 4 / 44 | 37.7 |
| Coherent | 39 | 95.47% | 45 | 45 | 33 / 36 | 36.6 |

Each held frame gets one vote. A payment must exceed \(10^{-9}\). Later-payment denominators omit the last frame in each case. Payment measures overlap with a later **complete-game trajectory**, so this metric structurally favors matching that trajectory. The CPU column excludes the selector's feature and ranking costs. Those add 4.18 s for contact, 9.72 s for direct and 29.21 s for coherent under the selector's allocation. Host contention and LP degeneracy make these timings descriptive. Forty correlated snapshots on four case histories offer little evidence for the 0.59 percentage-point separation between coherent and contact.

Every shortlist failed at the first d7 game. All selected rows had positive current deficits. The seven hidden full-game support rows across the held cases were missed even though six methods usually found some separating set. A full game remains useful precisely when the proposed menu seems exhausted. This failure is also sensitive to feedback timing. Fresh four-batch trajectories in the selector study recovered 4,247 with both direct and contact.

### What the margin misses

The d10 reset trials give a useful counterexample. Contact recovered 98.12% of the full margin on average. Its hard-refit gains summed over 16 independent decisions were 2.1507, versus 5.9070 for history at 69.15% of the margin and 5.2705 for direct at 58.40%. The full game itself gained 2.1129. Conversely, spectral took only 17.13% of the d10 margin but had the largest summed gain among the shortlists on d7, 0.002980. Sums across resets cannot be added to a starting score. These rankings demonstrate sensitivity to the target chosen for supervision.

A useful next test is to move the adversary's cap to the next integer threshold that would change the proof endpoint, then back off toward the old optimum if no menu excludes that cap. At any cap \(z'\) with positive dual objective \(m\) and \(k>0\), the support implies the hard objective is at least \(z'+m/k\) above the base. Compare that forecast with actual hard gains, paid support size, recovery after the next few admissions and complete execution cost. A simple alternative worth matching is extracting positive support from a single complete hard LP. The full-game LP here is most useful for discovering and explaining complementary rows.

## Replay

From the checkout, keep the same sibling archives and Python environment. The original d3 continuation hit a 90-second LP limit after eight successful frames, past the four-frame comparison. A timing repeat at that cap stopped after three. The saved four-step charge uses the 300-second per-LP rerun with byte-identical scored frames. The other complete traces used the original cap. Additional d3 attempts are excluded from the per-trajectory estimate.

~~~sh
export PATH=/tmp/larch-atg/env/bin:$PATH OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1
F=$(realpath ../ogi-phylo-results/atg-foundry.uqqJNBeF)
Z=$F/face
python -B -m unittest discover -s docs/atg -p 'foundry_face*test.py'
python -B docs/atg/foundry_face_exact.py "$Z" --check
python -B docs/atg/foundry_face_circuit.py "$Z" --check
python -B docs/atg/foundry_face_native.py "$Z" d7 first --check
python -B docs/atg/foundry_face_native.py "$Z" d1 end --check
python -B docs/atg/foundry_face_native.py "$Z" d10 end --check
python -B docs/atg/foundry_face_attach.py "$Z" d3 d4 --check
python -B docs/atg/foundry_face_grade.py "$Z" "$F/signal" d1 d3 d4 d7 d10 --check
python -B docs/atg/foundry_face_summary.py "$Z" --check
~~~

For a fresh run, place outputs in an empty directory. The minimax and charging commands re-use the old bank only through the input archive. Frozen selector IDs have meaning only on the same bank and saved state. To change catalogs or starting states, regenerate the lists as well.

~~~sh
Z=$(mktemp -d)
python -B docs/atg/foundry_face.py "$Z" d1 d7 d10 d4
python -B docs/atg/foundry_face.py "$Z" d3 --cap 4
python -B docs/atg/foundry_face_grade.py "$Z" "$F/signal" d1 d3 d4 d7 d10
python -B docs/atg/foundry_face_summary.py "$Z"
python -B docs/atg/foundry_face_native.py "$Z" d7 first
python -B docs/atg/foundry_face_native.py "$Z" d1 end
python -B docs/atg/foundry_face_native.py "$Z" d10 end
python -B docs/atg/foundry_face_attach.py "$Z" d3 d4
python -B docs/atg/foundry_face_exact.py "$Z"
python -B docs/atg/foundry_face_circuit.py "$Z"
~~~
