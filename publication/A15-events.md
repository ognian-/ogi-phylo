# A15 · Joint Fitch events and placement witnesses on d6

[Starting bound](A14-nested.md) · [Native code](../src/topology_family_overlaps.cpp) · [Exact totals](A15-B15/d6-events.tsv) · [Detailed contributions](A15-B15/d6-event-classes.tsv)

**The rerooted optimum-count upper bound falls from 7.075329 × 10⁻¹⁴ to 7.048450 × 10⁻¹⁴ of the A12 ledger.** The relative reduction is 0.380%. It reaches 2.084% on each of the original targets in boxes 4 and 7. All 176 target occurrences in 152 boxes improve. The certified minimum stays 853. The count remains open.

| Exterior model | A14 fraction | A15 fraction | Producer work | Verification work | Peak bytes, producer / verifier |
|---|---:|---:|---:|---:|---:|
| Palette | 6.378475 × 10⁻¹³ | 6.358531 × 10⁻¹³ | 8,161,845,039 | 8,218,777,208 | 169,094,710 / 206,722,282 |
| Rerooted | 7.075329 × 10⁻¹⁴ | 7.048450 × 10⁻¹⁴ | 8,699,362,462 | 8,757,384,833 | 170,508,598 / 208,130,195 |

The counters cover the whole standalone `--regions --overlaps` run, including the A14 comparison. The A14 rerooted producer took 7,323,763,770 work units. The new algorithm targets exterior classes 9 and 10 only. It leaves the much larger classes 3 and 4 for the separate interface experiment.

## Strengthen the fourth event first

For the common 95-tip cut, [A14](A14-events.md) proved that a tree still competitive against class 3 must satisfy at least one of the following root events, indexed in this order.

| Event | Site | Exact masks |
|---|---:|---|
| 1 | 735 | A |
| 2 | 891 | AG |
| 3 | 1170 | A or AT |
| 4 | 1692 | A or AG |

Define $W$ by the **single** root mask A at 1455. For each target in each box repeat the comparison against the same coherent rival, this time suppressing events 1–3 and $W$. Every such comparison leaves the target at least one point worse, including when event 4 holds. The original comparison therefore permits replacing event 4 by $E'_4=E_4\cap W$. Start from the raw sum of the four marginal counts. Retain the A14 placement bound separately as a fallback. This prevents charging the old five-tip subtraction twice.

The [weighted recurrence](../src/topology_family_events.cpp) now has a second mode with nine product states. For two binary patterns, use the same named split at both sites and perform one Fitch join per coordinate. Each retained regional grammar profile contributes its entire multiplicity once to the pair of its two raw masks. A pair of independently chosen profiles could break coherence. The weighted multiset and ban recurrences apply to these product states unchanged. The cache for joint states is separate from the single-site cache.

## Charge shared witnesses once

Write $F_1,F_2,F_3,F_4$ for the strengthened events, so the first three are unchanged. Compute certified lower bounds $L_{ij}$ on $|F_i\cap F_j|$.

* Count $L_{12}$ exactly. For $i=1,2$ start $L_{i4}$ at $\max(0, |E_i\cap E_4| - |E_i\setminus W|)$. Every term on the right is a binary-pair calculation.
* For edge 13 place the two-tip clade $P=$ `0x10100000000000` immediately below the cut root. Its masks at 735 and 1170 are AG and A. In the complementary subtree every tip with A at 735 has T at 1170. Binary joins preserve two implications. A at 735 forces T at 1170, and AG at 735 forces a mask containing T at 1170. So if the **whole** root is A at 735, its other child must supply A there and T at 1170. Joining with P gives AT at 1170. This proves $L_{13}=|P\cap E_1|$ is safe.
* For edge 24 place the tip $R=$ `0x4000000` immediately below the root. When every retained placed tree satisfies event 2, the placed count of $E'_4$ is another lower bound. Take the larger of the two bounds.
* For edge 34 place the tip $Q=$ `0x1000000000000000` immediately below the root. Charge $\max(0, |Q\cap E_3|-|Q\setminus E'_4|)$. This avoids a large ternary-by-binary joint recurrence. Edge 23 uses zero. At 891 only R has state A on the cut. When it is carried alone its first join with a G-only sister gives AG and a further join gives G. Thus event 2 forces R immediately under the root. Its C at 1170 forces C in the joint root mask, excluding event 3.

Each placement requires the complementary clade. Skip it when incompatible with the required hierarchy or explicitly banned. Count the remaining trees with all effective bans. These operations apply to the filtered family of that box only.

For any forest $G$ on the four events,

$$
 |\bigcup_i F_i| \le \sum_i |F_i| - \sum_{ij\in G} L_{ij}.
$$

A tree meeting $k>0$ events accounts for at most $k-1$ forest edges. The native implementation takes a maximum-weight forest. The audit checks all 64 possible edge sets. In `overlaps.tsv` the low to high bits of `forest` correspond to 12, 13, 14, 23, 24 and 34. In boxes 4 and 7 the selected mask is 22, covering 13, 14 and 24. Across both runs 74 of the 176 target rows receive zero forest deduction. Even those rows benefit from the sharper fourth event.

### Further refinement in the offline audit

A different forest can be valid on each tree. Keep the two largest lower bounds in the triangle on 1, 2 and 4. Attach vertex 3 to vertex 1 only in placement P, and to vertex 4 only in placement Q. Those placements are disjoint since they cannot both be immediate children of this 95-tip root. Both placement-specific edges can therefore be charged. The resulting optional offline fraction is 7.048412 × 10⁻¹⁴ in the rerooted experiment. The additional relative gain is only 0.00054%. The main results use the fixed native forest.

## Reproduce

From the checkout, after the [A14 replay](A14-B14.md#reproduce). The command uses the study's verified A13 continuation, R21 witnesses and A14 controls.

```bash
set -eu
data=../ogi-phylo-results
prior="$data/larch3-A14-B14.nva7PCJK/replay"
out=$(mktemp -d)
tests/topology_family/a15_events.sh /path/to/larch3 "$prior" "$out/run"
for f in d6-events.tsv d6-event-classes.tsv; do
  cmp "$out/run/$f" "publication/A15-B15/$f"
done
```

The [panel comparison](../tests/topology_family/a15_events.py) checks that the original ledgers and regional grammars agree with A14, recomputes the strict price implication on all targets and exhaustively checks the small forest objective. The [native unit test](../tests/topology_family/a15_events.cpp) compares 4,096 pairs of six-tip patterns to direct named split recursion. Half the cases include a weighted replacement and nested and crossing bans. It also checks the placement implication under every admissible binary join.

A slower [independent Python diagnostic](../tests/topology_family/a15_events_check.py) reconstructs the local grammars and recounts selected intersections with explicit tuples of Fitch masks. It reuses the A13 Python inclusion–exclusion recurrence. All 42 distinct joint and placement queries in six rerooted boxes agreed in an eight-minute run. A separate verifier control rejected a modified forest mask. An eight-billion-unit producer cutoff stopped without publishing the result.

```bash
python3 -B tests/topology_family/a15_events_check.py "$data" "$prior/reroot" "$out/run/reroot" --boxes 4 7 9 10 11 12
```
