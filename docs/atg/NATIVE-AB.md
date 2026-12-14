# Native search and global certificates, phases A and B

[Plan](IMPLEMENTATION-PLAN.md) · [Phase C, joint steering](NATIVE-C.md) · [Earlier measurements](IMPLEMENTATION-RESULTS.md) · [Public interface](../../README.public.md) · [Run archive](../../../ogi-phylo-results/atg-ab.AcpRA1PF/) · [Portable replay bundle](../../../ogi-phylo-results/atg-ab.AcpRA1PF/Larch3-proofs.zip)

**Two different Startmat trees tied at 59,408. Exchanging their clades produced 59,407 and an indexed path repair reached 59,406.** Both stages ran in C++ and both witness files were reproduced by the public optimizer. On d4, preserving two candidates per width through metric pricing raised the automatic lower bound to **10,920**. A separate proposal extended that receipt to **11,004**, now independently checked by native Larch3.

## What the evidence establishes

The table gives the strongest verified intervals on the pinned original observations. TOTAL counts unit changes with free internal states and includes the edge to the fixed reference unary ancestor. The last column gives the actual change count on that edge in the upper witness. The lower endpoints apply to **all topologies**. Only d5 and d9 have proofs of global optimality.

| Data | Automatic lower in this panel | Best verified lower | Attained TOTAL | Gap | UA |
|---|---:|---:|---:|---:|---:|
| d1 | 10,962 | 10,996 | 11,870 | 874 | 0 |
| d2 | 490 | 490 | 493 | 3 | 0 |
| d3 | 7,771 | 7,858 | 9,364 | 1,506 | 0 |
| d4 | 10,920 | 11,004 | 14,229 | 3,225 | 0 |
| d5 | 392 | 392 | 392 | 0 | 0 |
| d6 | 839 | 839 | 853 | 14 | 0 |
| d7 | 4,205 | 4,208 | 4,247 | 39 | 0 |
| d8 | 2,212 | 2,213 | 2,217 | 4 | 0 |
| d9 | 1,770 | 1,770 | 1,770 | 0 | 0 |
| d10 | 604 | 604 | 629 | 25 | 0 |
| Startmat | 52,783 | 52,783 | 59,406 | 6,623 | 1 |

The d-series upper witnesses were already available. The [automatic width panel](../../../ogi-phylo-results/atg-ab.AcpRA1PF/widths/results.tsv) used the historical work and memory limits with up to 240 seconds per producer. The d1, d3 and d4 improvements in the third column use version 5. For d7 and d8 the [replay driver](../../../ogi-phylo-results/atg-ab.AcpRA1PF/proofs/replay.py) checks two separate receipts per case, matches the reference and named observation hashes and intersects the intervals. The [Startmat receipt](../../../ogi-phylo-results/atg-ab.AcpRA1PF/startmat-59406/) used the original graft DAG and a literal witness, 120 billion work units, 4 GiB and 300 seconds. Its automatic proof took 51.64 seconds and verification took 21.94 seconds on a shared machine. These figures exclude tree discovery.

## A. Native optimizer

The new options are opt-in. The [controller](native-portfolio.md) keeps diverse checked endpoints, accepts up to six external donors and offers results to the live owner. [Exchange](native-exchange.md) interns named leaf covers, uses whole donor partitions and retains exact mask and cost responses within its limits. A full TREE must pass independent scoring, reference and observation checks. Equal-score offers have a chart reserve and admission limit. The current policy can miss a useful tie.

[Indexed repair](native-paths.md) explores three to six edges between changes at the same site, prices the losses and checks a joint candidate. With both `--paid-first` and `--path-releases` it runs after depths zero and one, before regional search. Earlier regional jobs consumed the remaining time on large Startmat inputs. [Adaptive storage](dispatch.md) selects the representation separately for owner and regional charts and preserves the initial choice during an extension. It matched all 18 pinned scores, choosing sparse on 15. It favored memory on d7 and missed a faster sparse alternative on d8.

### Why keep two equal-score trees?

The two 59,408 inputs came from different searches using saved donors. The first combined the 59,416 path result, a graft DAG and an earlier portfolio in [an intermediate build](../../../ogi-phylo-results/atg-ab.AcpRA1PF/live/s1-final/). Its later regional run with adaptive storage [ran out of time at 59,410](../../../ogi-phylo-results/atg-ab.AcpRA1PF/live/s1-release/). The second [started at 59,412](../../../ogi-phylo-results/atg-ab.AcpRA1PF/live/s2-release/) with three saved offers. Exchange produced 59,409, another 59,409 entered the owner, and pure refinement found 59,408. Whether that particular neutral step was necessary remains open.

| Frozen input | Verified exchange | Width | Indexed repair |
|---|---:|---:|---:|
| First twice | 59,408 | 1 | — |
| Second twice | 59,408 | 1 | — |
| First then second | 59,407 | 2 | 59,406 |
| Second then first | 59,407 | 2 | 59,406 |

The [controls and counters](../../../ogi-phylo-results/atg-ab.AcpRA1PF/live/ties/) show that the extra production choices mattered. Both mixed orders used 18,829 products. The forward path pass checked 19,627 quotes and found 34 strict quotes, with multiple quotes able to propose the same gain. A further pass examined 18,888 quotes without improving that witness. The earlier d1–d10 frozen path panel also found no new strict offer in 36,598 quotes. A [live d4 run](../../../ogi-phylo-results/atg-ab.AcpRA1PF/live/d4-release/) completed its bounded menu at 14,240 from 14,242 and 14,241. The historical 14,229 tree remains better.

Exchanging the two distinct 59,406 results in either order and repeating path repair [gave no further gain](../../../ogi-phylo-results/atg-ab.AcpRA1PF/live/ties/last.sh).

The [forward public exchange](../../../ogi-phylo-results/atg-ab.AcpRA1PF/live/s3-path-release/) checked a 59,407 tree, then hit the one-million combination limit while settling the expanded owner. Its terminal chart stayed unresolved. The [reverse order](../../../ogi-phylo-results/atg-ab.AcpRA1PF/live/s5-path-release/) reached the same limit. [Restarting with that tree](../../../ogi-phylo-results/atg-ab.AcpRA1PF/live/s4-path-release/) checked 59,406 and settled the new chart. Regional search finished only four of twenty targets before the time limit. The two public witness files match the frozen driver outputs byte for byte. A restart changes the active grammar. Preserve the old DAG, the checked witness and both ledgers. Neither the finite menu nor the restricted chart proves a global minimum.

## B. Unrestricted lower bounds

### Automatic width search

The [native producer](../../src/larch3_topology_certify.cpp) keeps the ordinary structural receipt before pricing alternative widths on eligible automatic runs. The extra search requires at most 1,024 leaves, enough active sites for a full block and sufficient remaining work and memory. It scores the highest counted seed per width first, then the runners-up. A complete metric price must beat the sealed bound to trigger another structural search. An explicit plan retains its supplied partition.

On d4 the counted winner at width 24 scored 9,245. Two width-32 candidates scored 9,182 and 9,181 under counting, yet the second had the better unrefined metric price. The [one-seed control](../../../ogi-phylo-results/atg-ab.AcpRA1PF/widths/README.md) reached 10,885. Keeping both raised the earlier 10,565 automatic result by 355. The 964-block proof has 10,737 intrinsic, 182 structural surplus and one extra unit from cutoff exclusion. Other automatic panel endpoints matched their controls. Two repeat runs with the original 40-second deadline reached 10,564 and 10,920 under variable load. The improvement depends on available time.

### What version 5 verifies

The [transcriber](native_hybrid.py) takes an untrusted proposal and a version 2 or 3 structural receipt. [Native replay](../../src/topology_certify_verify.cpp) checks the original premises and upper witness, then reconstructs the [mixed inequalities](../../src/topology_certify_hybrid_rows.cpp). This separates discovery, which still uses research scripts and numerical optimization, from acceptance. Verification needs only the supplied receipt and pinned inputs.

* The frame adds `hybrid_prior`, `hybrid_rows`, `hybrid_prime`, the reduced objective fraction (`hybrid_numerator`, `hybrid_denominator`), its reduced residual (`hybrid_extra_numerator`, `hybrid_extra_denominator`) and `hybrid_lower`. The final lower bound is the larger of the verified original lower and the ceiling of the mixed objective plus its residual.
* Each `topology_certify_hybrid S` record has a zero-based ordinal, kind, index and mass `n/d`. The `w`, `c` and `b` indices identify a checked weighted row, structural clause or block. Bridges use only unconditional block floors. For `m`, the index is a debit and `terms` lists block and tip pairs. The verifier reconstructs distinct projected tuples, including the reference, and proves the required incidence nullity over the binary field.
* A `g` row follows the primitives. Its index is the divisor and its terms identify primitive ordinals and integer multipliers. Ingredients can have zero packing mass. The verifier recomputes the rounded inequality and [checks all signed loads](../../src/topology_certify_hybrid_math.cpp) on sites and occurrence variables with exact arithmetic. No site or occurrence capacity can be spent twice.
* Prime zero omits residual evidence. For 2, 3 or 5 the [residual DP](../../src/topology_certify_hybrid_dp.cpp) minimizes the cost of the remaining variable and slack residues. Different primes price the same slack. Use the strongest completed proof separately. A 4,096-state cap or exhausted meter grants no unproved gain. [Negative tests](../../tests/topology_certify/hybrid_replay.py) cover altered evidence, overdraw, bad cuts and insufficient work.

The [d4 proposal](d4-width.json) came from [five discovery passes](../../../ogi-phylo-results/atg-ab.AcpRA1PF/new-extension/README.md). Their last packing rounded to 11,002. Pooling supports and adding integer cuts gave 55,388,771 / 5,034, rounding to 11,003. A modulo-two residual of 11 / 1,678 fell short of the 331 / 5,034 margin. Modulo three proved an additional 1 / 3, lifting the ceiling to **11,004**. That is 84 above automatic and 43 above the previous offline proof. The [final run](../../../ogi-phylo-results/atg-ab.AcpRA1PF/final-hybrid/results.tsv) regenerated the automatic premise and replayed the extension in 4.05 seconds of verification, using 818,626,770 charged work and 30,275,240 peak owned bytes. The timing excludes proposal generation and automatic certification.

## Reproduction

Build [the public executable](../../README.public.md) with tests enabled for the optional optimizer drivers. To check all 13 receipts in fresh processes from the repository root, use the following commands. The extracted archive includes both tied donors, the final witness, a manifest and separate search instructions.

```sh
R=../ogi-phylo-results/atg-ab.AcpRA1PF
(cd "$R" && sha256sum --check Larch3-proofs.zip.sha256)
stage=$(mktemp -d)
unzip -q "$R/Larch3-proofs.zip" -d "$stage"
python3 -B "$stage/proofs/replay.py" "$PWD/build/larch3"
```

With the sibling research archive present, regenerate d4 from the original Source and attach the saved proposal. Omit the case argument to include the 11 historical controls.

```sh
python3 -B docs/atg/qualify_hybrid.py "$PWD/build/larch3" "$(mktemp -d)" --case d4-width
```

The [public](../../../ogi-phylo-results/atg-ab.AcpRA1PF/tests-path-public.log) and [focused development](../../../ogi-phylo-results/atg-ab.AcpRA1PF/tests-path-private.log) builds passed 35 and 39 CTests. The [Python grammar suite](../../../ogi-phylo-results/atg-ab.AcpRA1PF/tests-spectral.log) passed 18 tests. Both builds replayed the same packaged intervals. The [packaged driver run](../../../ogi-phylo-results/atg-ab.AcpRA1PF/optional-search.log) also matched the final tree byte for byte. The full unrelated project suite and equal-wall-time searches from cold starts remain outside this panel.

## Remaining experiments

1. Compare automatic restarts from capped strict witnesses with keeping a larger chart. Preserve both branches and charge publication costs. Test on held-out donor pairs before promoting the policy.
2. Price a small native pool of incidence labels from unused capacity, then try the cheapest residual primes that could cross the next integer. Measure verified gains per total producer second including discovery.
3. Compare diversity selection, direct compatibility counts and lifted spectral proposals on previously unseen sources. Record unique strict offers before ranking. These results establish a useful pair of donors, while the advantage of a learned or spectral selector remains unmeasured.
