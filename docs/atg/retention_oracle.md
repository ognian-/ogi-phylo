# Which tied contact should root repair retain?

[Experiment](retention_oracle.py) · [Generated grammars](expand_generated.md) · [Earlier counterfactuals](temporal_probes.md) · [Exact prices](../../../ogi-phylo-results/atg-retain.azY9KPvd/oracle/exact.tsv)

**The triple ranking reached the unrestricted donor-grammar minimum on all 192 cases with planted interactions.** None of the five native first choices improved any of the earlier 96 cases. Only one of those 96 could improve after keeping any single neutral donor, and triple ranked the first such donor third. Unrestricted exchange solved all 288 grammars with the least metered work.

## Experimental question

A contact permits an unobserved adjacency between an existing parent slot and a child partition on the same named cover. Keeping one contact means emitting a donor tree that actually uses exactly that contact, ties the minimum at zero contacts, and has the original named observations. A fresh process can then use that adjacency for free. This changes which combinations fit its bounded repair chart. The unrestricted set of partition trees stays fixed.

For each of 288 archived grammars the oracle reads every previously enumerated named tree, including hard multifurcations and the fixed reference edge. Let $E(S)$ be the minimum cost among trees with exactly contact set $S$, and $C(U)$ the minimum over supports contained in $U$. A candidate $a$ is eligible only when $E(a)=E(\varnothing)$. If forcing $a$ is costly, the optional price can still tie the baseline because the best tree avoids $a$.

| Panel | Trees | Contacts | Forced cheaper | Forced tied | Forced costlier |
|---|---:|---:|---:|---:|---:|
| Earlier 96 | 40,586 | 1,889 | 187 | 419 | 1,283 |
| Five seeds, 120 | 87,480 | 3,600 | 600 | 600 | 2,400 |
| Seven seeds, 72 | 52,488 | 2,160 | 504 | 216 | 1,440 |

For each eligible $a$ compute the marginal savings from keeping it when later offered $b$, namely $C(b)-C(a,b)$. A hidden gain on two later offers is $C(b,c)-C(a,b,c)>0$ with neither individual offer yielding a positive marginal. We checked each orientation separately. There are 189 positive one-offer orientations and 277 hidden two-offer orientations. Only 25 of the latter occur in the earlier panel. Both seeded panels deliberately reward joint changes.

Direct chooses the first eligible numeric ID. Pair maximizes the best single-offer saving, then the sum. Triple compares the largest hidden gain, then the sum of hidden gains, then the pair keys. Remaining ties favor the smaller ID. First choices use the full set of contacts, up to 30 here. Both eligibility and selected rank are determined before any follow-up repair.

Random uses one deterministic hash order at seed 799403361. Temporal compares the standalone score before applying the triple tie-breaks. Each selection is a new process with no earlier-generation evidence. This comparison therefore tests the present-panel part of the temporal score. It cannot establish the value of transporting history across snapshots.

## Matched outcomes

We ran fresh degree-two repair with three expansion neighbors. For every eligible singleton we ran another fresh process adding just its emitted tree as a donor. Repeated selections of the same mark produced identical trees. Five grammars lacked an eligible contact and kept their fresh result. [Results per grammar](../../../ogi-phylo-results/atg-retain.azY9KPvd/oracle/native/choices.tsv) and [totals](../../../ogi-phylo-results/atg-retain.azY9KPvd/oracle/native/summary.tsv) distinguish later repair from the initial tied score.

| Method | Improved over fresh | Changes saved | Improvements using the contact | Grammar minima attained | Work, millions |
|---|---:|---:|---:|---:|---:|
| Unrestricted exchange | 197 | 2,519 | — | 288 | 38.04 |
| Fresh, three neighbors | 0 | 0 | — | 91 | 165.81 |
| Fresh, four neighbors | 18 | 156 | — | 91 | 169.83 |
| Direct | 71 | 761 | 63 | 153 | 532.72 |
| Random | 72 | 972 | 66 | 155 | 533.35 |
| Pair | 71 | 761 | 63 | 153 | 532.57 |
| Triple | 192 | 2,514 | 192 | 283 | 537.49 |
| Temporal | 192 | 2,514 | 192 | 283 | 537.47 |

No first choice worsened the fresh score in this panel. Triple and temporal changed three selections relative to one another, all in earlier grammars, with identical later scores. The earlier cases have 106 tied contacts with a positive pair signal. Choosing by this signal exposes useful combinations but achieves no improvement over fresh repair there. Gains on the constructed panels measure recovery of the planted interaction.

Work sums one selection and its later repair, including the fresh fallback where selection found no tie. The other rows charge one call. All retention orders here pay for degree-three pricing even when they ignore part of it. Reducing the chart to degree two gave the same picks as pair ranking in all 288 cases and reduced selection work from 360.80 million to 163.88 million. The comparison gives no reason to replace unrestricted exchange when it fits. The finite grammar minima impose no global bound on other topologies.

## A tie that matters

[Earlier case 57](../../../ogi-phylo-results/atg-retain.azY9KPvd/oracle/native/prior-057/triple/trace.json) has 16 eligible contacts. The baseline is 54. All five orders pick contact 0 first under this seed. The [fresh repair](../../../ogi-phylo-results/atg-retain.azY9KPvd/oracle/native/prior-057/fresh/RESULT.json) and [repair after retaining 0](../../../ogi-phylo-results/atg-retain.azY9KPvd/oracle/native/prior-057/active-0/RESULT.json) both attain 53.

| Contact | Hidden later offers | Gain over the two offers alone | Attainable total | Best one-offer gain | Zero-based triple rank |
|---|---|---:|---:|---:|---:|
| 0 | 11 and 18 | 1 | 53 | 1 | 0 |
| 11 | 0 and 18 | 1 | 53 | 1 | 1 |
| 21 | 4 and 26 | 1 | 52 | 0 | 2 |
| 26 | 4 and 21 | 1 | 52 | 0 | 3 |

The native ranking rewards the pair gains of 0 and 11. The other two contacts have no pair signal anywhere. Requesting [rank 2](../../../ogi-phylo-results/atg-retain.azY9KPvd/oracle/native/prior-057/rank-2/RESULT.json) explicitly materializes 21 at 54. [Its later repair](../../../ogi-phylo-results/atg-retain.azY9KPvd/oracle/native/prior-057/active-21/RESULT.json) attains 52. [Retaining 26](../../../ogi-phylo-results/atg-retain.azY9KPvd/oracle/native/prior-057/active-26/RESULT.json) produces the same optimum. This reconstructs the missing combination identified in the [earlier expansion study](expand_generated.md#earlier-96-cases).

A possible tie-break is to minimize the final price among triples achieving each candidate's strongest hidden gain. Insert that key after hidden maximum and sum, before pair evidence. In this example it promotes 21. The oracle's `total` rows apply this rule **post hoc**, choosing among already checked native donors. This was designed after examining case 57. It needs an independent test.

## Did the later tree actually use the retained contact?

In the [complete activation sweep](../../../ogi-phylo-results/atg-retain.azY9KPvd/oracle/native/activation.tsv), 278 of 1,235 later repairs beat the corresponding fresh result. In 19 the new winner did **not** use the retained adjacency. A change to the proposal menu can suffice. In [five-seed case 12](../../../ogi-phylo-results/atg-retain.azY9KPvd/oracle/native/stress-012/fresh/trace.json) the first three neighbors are 1, 2 and 4. [Making 1 historical](../../../ogi-phylo-results/atg-retain.azY9KPvd/oracle/native/stress-012/active-1/trace.json) moves 6 into the first three, in original numbering. The winner improves 176 to 173 using 6 and omitting 1.

That observation prompted a separate control. We [ran fresh repair with four neighbors](../../../ogi-phylo-results/atg-retain.azY9KPvd/oracle/four.tsv) on the original inputs. It matched or beat all 19 gains achieved without using the retained contact. Triple still beat this wider control on every planted case. The distinction matters when assigning credit for future improvements to a neutral step.

## Checks and reproduction

The [2,770 selection calls](../../../ogi-phylo-results/atg-retain.azY9KPvd/oracle/native/calls.tsv) cover five orders, the degree-two control, all remaining eligible ranks and 30 cases each with reversed and duplicated inputs, seven sampled rights, and an unavailable rank. We verified panel identities, forced and optional singleton prices, every reported pair, the hidden gain reductions and best partners, all 28 features and both signed scores. Across repeated charts that covers 73,930 rights and 1,018,103 pair rows. The executable emitted 2,706 checked neutral trees. It emitted none on the 34 empty selections and 30 unavailable ranks.

We also checked 1,811 subsequent calls covering the full activation sweep, fresh controls and unrestricted exchange. Every witness was parsed back against the original observations, reference, exact contact support, topology, score and cost on the reference edge. The 288 four-neighbor calls are separate. The [run plan](../../../ogi-phylo-results/atg-retain.azY9KPvd/oracle/native/plan.json) pins the driver, executable and initial price table. All calls use 1,024 MiB and 30 seconds. Each selection allows 100 million native work units.

From the repository root with the sibling archives available, run the following. The two check commands regrade the archived results without a binary.

```sh
Q=../ogi-phylo-results/atg-retain.azY9KPvd
out=$(mktemp -d)
python3 -B docs/atg/retention_oracle.py "$out"
python3 -B docs/atg/retention_oracle.py "$out" --binary "$Q/install/bin/larch3"
PYTHONPATH=docs/atg python3 -B "$Q/oracle/check_four.py" --run "$out"
python3 -B docs/atg/retention_oracle.py "$Q/oracle" --check
PYTHONPATH=docs/atg python3 -B "$Q/oracle/check_four.py"
```
