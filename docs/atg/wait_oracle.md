# Which neutral contacts belong in a repair panel?

[Independent checker](wait_oracle.py) · [Manifest](../../../ogi-phylo-results/atg-wait.5ey9ExxY/oracle/plan.json) · [Exact prices](../../../ogi-phylo-results/atg-wait.5ey9ExxY/oracle/exact.tsv) · [Native calls](../../../ogi-phylo-results/atg-wait.5ey9ExxY/oracle/calls.tsv) · [Summaries](../../../ogi-phylo-results/atg-wait.5ey9ExxY/oracle/summary.tsv)

**Prioritizing contacts under the hub's parent recovered combinations that a positive-only panel missed.** All gains over positive-only came from deliberately planted contexts. On the 32 earlier random and noisy pools, the slot policy lost one change. Unrestricted exchange solved all 52 finite grammars at the lowest aggregate work of the primary native comparisons.

## Scope of the comparison

We reused the [52 rank-probe pools](rank_oracle.md) to investigate the contacts that their positive-voter panels omitted. The checker verifies the pinned files and reconstructs each original owner TREE, committed DAG and distinct donors at the first routing decision. It enumerates all 30,581 named trees from the pooled partitions, computes their original-column parsimony costs including the fixed reference edge, and records the actual contact set of each tree. The 52 pools include 32 random or noisy cases, eight five-seed cases, eight asymmetric seven-seed cases and four [pure triple controls](route_oracle.md). We used these prices to develop the ordering. This is a mechanism test on known pools.

Write $C(U)$ for the minimum TOTAL among trees whose set of new contacts is contained in $U$. Let $B=C(\varnothing)$ and $D_2$ be the minimum over supports of size at most two. The native producer retains a witness at $D_2$ and replaces it on strict improvement. The optional hub $h$ uses the [interaction rule](rank_oracle.md). For contact $i$, positive means $C(h,i)<C(h)$ and neutral means equality. A neutral contact can be expensive if forced. Its optional price allows either contact to be dropped.

All three panels have capacity eight. Positive fills the panel from the highest conditional gains. Slots reserves up to two places for neutral contacts in distinct slots other than the hub's slot. It prefers the hub's parent partition, then a slot unused by the positive prefix, then the lower contact ID. Random reserves the same number of places and picks neutral IDs by seeded hash without slot restrictions. Within each panel the native search prices up to three panel contacts plus the optional hub. The checker independently finds the minimum over exactly this family.

## Matched native runs

Each primary call had a 12 million work allowance, 1 GiB and 30 seconds. Savings are summed from $D_2$, which already saved 224 changes relative to $B$ across the 52 pools. The native ordinary and wide repairs may also use supports beyond two contacts. Wide allows 65,536 extra contacts after initial discovery. The last column counts matches to the unrestricted donor-grammar minimum.

| Native method | No independent triples | With four triple trials | Work without / with trials, millions | Unrestricted hits without / with |
|---|---:|---:|---:|---:|
| Positive | 222 | 236 | 17.23 / 19.30 | 30 / 30 |
| Random, first seed | 245 | 259 | 17.73 / 19.78 | 29 / 29 |
| Slots | 435 | 449 | 19.18 / 21.22 | 29 / 29 |
| Ordinary repair | 222 | — | 17.30 | 30 |
| Wide repair | 460 | — | 26.85 | 31 |
| Unrestricted exchange | 617 | — | 16.50 | 52 |

Without independent triples, slots beat positive on 11 pools, tied on 40 and lost on one. On the five-seed cases the saving rose from 43 to 56 and on the seven-seed cases from 167 to 368. On the 32 earlier pools it fell from 12 to 11. The four pure controls had no hub. With four triple probes, slots beat wide on three pools, tied on 42 and lost on seven.

## Why the parent matters

Contacts under distinct root partitions cannot occur in the same tree. Under a single parent partition, contacts in distinct slots can be combined by choosing their respective child productions and using observed continuations elsewhere. An offline control preferred unused slots globally, ignoring the hub parent. Only 22 of its 92 reserved contacts could occur alongside the hub on an exact two-contact tree. The native parent-first policy raised this to 72, including all 32 reservations on the two planted seed groups. Twelve reserved contacts appeared in the winning trees without independent probes.

In [asym-000](../../../ogi-phylo-results/atg-wait.5ey9ExxY/oracle/asym-000/slots-0/RESULT.json) the hub was 9. The global control added 10 and 12 under a different root. The native panel added 1 and 2. Selecting 1, 5, 7 and 9 scored 902, the best possible using at most four contacts. The positive panel scored 923. Exchange reached 889.

The global control saved 221. Eight native random seeds starting at 799403361 saved 245, 221, 224, 221, 221, 251, 244 and 221, a mean of 231. Independently enumerating all uniform choices of the reserved contacts gave expected aggregate savings of 239.91. Choosing the best possible fill separately in each pool would save 459. Both calculations fix the same positive prefix as slots and include no independent triple trials. The uniform expectation weights each pool once, even when it offers many more choices.

Reserving two places can displace useful contacts. In [prior-031](../../../ogi-phylo-results/atg-wait.5ey9ExxY/oracle/prior-031/positive-0/RESULT.json) positive kept 22, 24 and 26 and reached 20. Slots displaced 24 and 26 and returned the degree-two fallback at 21. This was the only loss to positive.

An offline alternative filled only vacant seats after keeping all positive voters that fit. It saved 436, recovering the loss on prior-031. On these pools almost all the useful reserved choices fit spare capacity. Whether replacing positive voters helps when capacity is scarce remains open.

## A separate test when every pair is flat

An independent trial requires $C(i,j)=B$ for every pair in a triple. The native implementation takes the first individually flat contact per slot, visits triples of distinct slots under one parent first, and prioritizes root partitions by their zero-contact cost. Mixed-parent triples follow in contact-ID order. For a requested $N$ trials, up to $64+128N$ candidate combinations are scanned. The 52 pools contained 96,827 flat triples before this filtering. Only 6,494 could occur as exact three-contact supports and 89 improved the baseline. The first four native trials per pool found three gains, all on the designed controls.

Each control had 4,060 flat triples and 240 feasible exact supports. The table shows one-based positions of the first improvement after taking one representative per slot. The global control visits triples in ID order across all parents. Savings in the three rightmost columns are from $B=D_2$.

| Control | Improving triples | Global first | Parent-first | Four native trials | Eight native trials | Best through three contacts |
|---|---:|---:|---:|---:|---:|---:|
| 000 | 17 | 336 | 1 | 3 | 3 | 7 |
| 001 | 20 | 451 | 6 | 0 | 4 | 9 |
| 002 | 15 | 344 | 4 | 7 | 7 | 8 |
| 003 | 18 | 14 | 4 | 4 | 4 | 5 |

On these four controls, 64 trials still saved only 18. Increasing the trial count cannot recover a contact excluded by the one-representative rule. The eight- and 64-trial diagnostics had a separate 100 million allowance and used 5.35 and 13.85 million work units in aggregate. The degree-three optimum saved 29, the degree-four optimum 46 and unrestricted exchange 58.

**Offline alternative.** At a given parent, enumerate distinct slot triples in order. Visit one child combination per slot triple, then make another pass with the next combination in increasing contact order. Exhaust that parent before moving to the next. Apply the same flat-pair checks and scan limit. On the four controls this saved 14, 18, 19, 23 and 28 at 4, 8, 16, 32 and 64 prices. With 64 prices, the remaining loss of one was on control-002. These offline figures use exhaustive lookups at matched trial counts.

### Native child rotation

The [rotation checker](wait_rotate.py) compared `--neutral-rotate` with the original order on the same [pinned build](../../../ogi-phylo-results/atg-wait.5ey9ExxY/rotate-oracle/plan.json). All [144 native calls](../../../ogi-phylo-results/atg-wait.5ey9ExxY/rotate-oracle/calls.tsv) matched the frozen predictions and passed independent witness checks. At four trials under the usual cap, all 52 scores tied. Rotation raised the number of jointly feasible triples from 166 to 177 out of 208.

The [four-control sweep](../../../ogi-phylo-results/atg-wait.5ey9ExxY/rotate-oracle/summary.tsv) used a 100 million allowance per call. Native rotation reproduced the savings of 14, 18, 19, 23 and 28 above. The original order saved 14, 18, 18, 18 and 18. At 64 trials all 256 rotated triples were feasible and 57 improved the baseline, compared with 120 feasible and eight improving under the original order. Rotation won on three controls and tied on one. Its aggregate work rose from 13.85 to 15.86 million. These controls were used to design the method.

## Reproduction and limitations

All 840 original native invocations completed and the checker replayed their saved outputs offline. It recomputed the panels, triple order, trial costs, minima and winning stage, then checked every emitted TREE against named observations, exact used contacts, TOTAL and actual reference-edge cost. For ties it accepts any attaining derivation in the winning stage. Of these, 832 form the matched comparisons, including seven extra random seeds without independent triples. The other eight cover the longer control diagnostics. A repeated run produced the same call ledger.

These checks establish attainable scores in finite donor grammars. They provide no universal lower bound. Run from the repository root with Python, NumPy and the sibling results checkout. For each driver the first invocation checks the archive and the next two create and check a fresh run.

```sh
Q=../ogi-phylo-results/atg-wait.5ey9ExxY
export OPENBLAS_NUM_THREADS=1
taskset -c 10,12 python3 -B docs/atg/wait_oracle.py "$Q/oracle" --check
out=$(mktemp -d)
taskset -c 10,12 python3 -B docs/atg/wait_oracle.py "$out" --binary "$Q/primary/install/bin/larch3"
taskset -c 10,12 python3 -B docs/atg/wait_oracle.py "$out" --check

taskset -c 10,12 python3 -B docs/atg/wait_rotate.py "$Q/rotate-oracle" --check
out=$(mktemp -d)
taskset -c 10,12 python3 -B docs/atg/wait_rotate.py "$out" --binary "$Q/rotate-build/install/bin/larch3"
taskset -c 10,12 python3 -B docs/atg/wait_rotate.py "$out" --check
```
