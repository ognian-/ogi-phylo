# T20 • Forecasting newly useful pairs

At each of 24 held menus we froze two purchases from a scalar predictor and two from a dynamic mode predictor. One decision targets score and named volume over every pair. The other targets a **new joint winner** among currently dormant pairs. A joint winner needs at least one newly bought split from each packet. These tasks have different payoffs. A pair can enable a score improvement with just one useful packet. Both packets can also become jointly useful on ties without any improvement in score.

We sealed the [96 choices](A20-B20/t20-modes-forecast.tsv), 1,872 complete orders including shuffles, and both feature banks at 14:54:05 UTC on 22 December 2026 after the held menus closed and before the +4 labels were generated. The SHA-256 digest of the seal was `08ab05e6c5bceb39c95fb8e6cfdaad846921c4eb909d306679165b95d81800c7`. All 11,750 purchase-time prices, counts and both omissions agreed with the separately priced menus. A further 720 untagged overlay prices and counts checked the first pair at every frame of every menu. The grader rechecked all +4 inclusion-exclusion identities and regenerated each unshuffled held ordering.

## Held forecasts

Each row buys the first choice per menu. Price points and log volume are separate sums of score savings and $\log_2(N_{pair}/N_{active})$ four steps later, each relative to that menu's active grammar. Counts at different prices can move in opposite directions from the score. The final columns count pairs with jointly dependent winners as binary events per pair across the top 4 and 16 of each dormant list. MAP averages precision at the ranks of the new joint winners, then averages over menus with any such winner.

| Predictor | Points | Log volume | Joint top 1, all | Dormant top 4 | Dormant top 16 | Dormant MAP |
|---|---:|---:|---:|---:|---:|---:|
| Direct current price and volume | 6 | 26.165 | 20 | 1 | 2 | .101 |
| Current scalar features | 6 | 9.060 | 19 | 0 | 1 | .047 |
| Add current use-event prices | 6 | 8.029 | 15 | 1 | 5 | .158 |
| Add history, scalar | 6 | 6.011 | 14 | 0 | 2 | .084 |
| Add frozen modes | 6 | 11.891 | 19 | 0 | 2 | .069 |
| Reverse older frames | 6 | 10.891 | 18 | 0 | 2 | .078 |
| Remove projection anchor and contractions | 6 | 10.967 | 19 | 0 | 2 | .071 |
| Add full dynamic modes | 6 | 10.891 | 18 | 0 | 2 | .078 |

**Keep the exact current use-event prices.** Across historical leave-lineage-out tests they located 22 of 44 activations in the top 16, versus six for direct and 20 for full dynamic modes. On fresh lineages they located five of ten, versus two for both alternatives. Every method missed the first dormant pick on all 24 held menus. There were only two positive menus. The current-price model found its first new joint winner at rank three on d6-1 and rank 13 on step8-3. Direct found its first at eight and three respectively. These few events do not establish superiority.

**The aligned mode features recover some useful current geometry.** On all pairs the mode correction increased the scalar model's top-four joint use from 47 to 62 out of 96. Eleven of 20 lineage groups improved, three lost and six tied. All 31 address shuffles scored 12 to 25. But freezing the histories also scored 62 and direct scored 76. The shuffles perturb the relation between past and current geometry, which can degrade a model trained with aligned data even without a useful temporal direction. The tested modes give no reason to switch the default acquisition policy. On the full list all models scored six points. Direct chose three indispensable strict wins and the scalar and dynamic policies each chose two.

[Counts and scores](A20-B20/t20-modes-summary.tsv) · [Per-menu audit](A20-B20/t20-modes-rank.tsv) · [Paired lineage signs and shuffle ranges](A20-B20/t20-modes-controls.tsv)

## Did the gains survive adoption?

The [live test](T20.md) paired each forecast with the best immediate direct choice in its class **at exactly the selected slot count**. Both all-pair predictors tied their matched direct price in every menu at +4, +8 and at the final physical tree. Their total savings from no purchase shrank from six to three points. Both dormant predictors lost one point to matched direct at the terminal tree. The common-cap direct policy spent 176 slots over the 24 menus and retained four points. The all-pair scalar and dynamic policies spent 152 and 163 respectively.

An [equal-price volume audit](A20-B20/t20-modes-follow.tsv) shows why even the positive residual effect warrants caution. The dynamic all-pair forecast beat its own direct control in named volume in one of 24 menus at +4 and lost in 12, for a summed log ratio of −8.03. At +8 it won three and lost seven for −5.58. Scalar scored −12.08 and −8.66 against its own controls. At +8 the founder set depends on prior physical adoption. These latter contrasts compare the resulting families and cannot be used to count joint support by subtraction.

[Terminal trajectories](A20-B20/t20-terminal.tsv) · [Matched scores](A20-B20/t20-matched.tsv) · [Costs and omissions](A20-B20/t20-effects.tsv)

## What can change

A joint response can be too expensive or have no derivation at all. The latter cases split into three classes by the number of reachable one-packet events. Each cell below shows the pairs that became jointly useful over the pairs offered in that class. Dormancy concerns the current full offer. The two one-packet events exclude each other.

| Joint margin at purchase | History | Fresh |
|---|---:|---:|
| One | 22 / 336 | 4 / 230 |
| Two | 0 / 119 | 6 / 70 |
| Three or more | 0 / 106 | 0 / 102 |
| Unreachable, one packet reachable | 22 / 3,667 | 0 / 2,196 |
| Unreachable, zero or two reachable | 0 / 1,745 | 0 / 1,025 |

There is a sharp shift. A margin-one gate would lose half of historical activations and six of ten fresh ones. On step8-3 all four new joint winners share packet 4. Each moved from unreachable at −4 to margin one at −2, stayed there at purchase and tied at +4. On d6-1 five of six involve packet 10. Five of six had an unchanging margin two at every exposed frame. **All ten new events extend tied families at the active score.** No historical or held activation required both packets for a strict price win. The nine indispensable strict joint wins in the held bank were all already jointly live at purchase.

For a new experiment, identify the missing continuation at the first clade where a joint event cannot extend to the reference. For reachable states retain both the best event and the one- and two-step alternatives with distinct exterior responses. Buy an exterior intervention and a packet together, varying one while holding the other fixed. Reserve a quota for structurally unreachable pairs. Cluster evaluations by shared packet and lineage. This tests the contribution of a new exterior directly, particularly where a history of unchanged margins gives no warning. Keep separate objectives for tied-family growth and indispensable price wins. None of these conditional prices certifies a global lower bound.

[Margins](A20-B20/t20-modes-margin.tsv) · [Panel frequencies](A20-B20/t20-modes-activation.tsv) · [All newly useful pairs](A20-B20/t20-modes-new.tsv)

## Cost and scope

The historical chart evaluated 2,644,188 tagged profile products with 59,759 Fitch cache misses. The held chart evaluated 1,543,318 products and 42,343 root candidates with 40,231 misses. The counts include building the 180 base charts across the two banks. There were 1,292 historical and 812 held split projections. The [ledger](A20-B20/t20-modes-cost.tsv) records these separately from the price quotes and physical interventions. A bounded cache holds 12,000 joins per active chart. Rank decomposition runs on matrices of packet count by three times packet count. Held chart construction and freezing all rankings took 33 seconds elapsed on a shared host with one BLAS thread. Timing is indicative because CPU frequency varied. These are research diagnostics on a fixed opportunity bank. The [intervention driver](../tests/topology_family/t20_live.py) separately tests the 96 submitted actions in the live optimizer.

## Measuring a dormant purchase

Each menu offers pairs of packets. Both together cost at most 16 split records. Call a pair dormant when no winning tree needs both purchases. A winning tree needs a packet if it uses at least one of that packet's rules that is absent from the active grammar. A later donor can supply such a rule for free. Recompute absence separately at each exposed frame.

The [event chart](../tests/topology_family/t20_modes_chart.py) adds two use bits to each clade and Fitch response. A split takes the union of the children's flags and its own flag. Keep the minimum score and all ties by exact flag set. This retains a second-best route at the same response when that route uses a different set of purchases. Every named binary tree has one unordered split at each clade, so child counts multiply and equal minima add without counting multiple uses of one packet twice. Recompute only changed spans and their ancestors. Include the reference edge.

Let $F_{00},F_{10},F_{01},F_{11}$ be the resulting minimum prices and $F$ their minimum. The pair margin is $F_{11}-F$. An infinite margin means the present grammar has no derivation using both purchases. The number of winning trees requiring both is the count at $F_{11}$ when it ties $F$, and zero otherwise. At purchase the chart checks these quantities against the separately priced menus with either or both packets omitted. A strict price gain requiring both purchases has $F_{11}<\min(F_{00},F_{10},F_{01})$. This is a stronger test than joint use on some tie.

## Forecasting a change

[Protocol](../tests/topology_family/t20_modes_protocol.txt) · [Forecaster](../tests/topology_family/t20_modes.py) · [Audit](../tests/topology_family/t20_modes_report.py)

The model observes donor frames at offsets −4, −2 and 0. Predictions target +4. The 36 training menus include 12 early and late d10 searches on six groups of founder lineages and 24 repair menus. The 24 held menus use fresh lineages, with 20 distinct groups after combining the two d10 windows. A repair menu is a perturbed witness. Only d10 has de novo searches. These results concern transfer across lineages on already observed alignments.

For each split, project each site onto its three incident branches with the reference in the exterior. Record the excess over the unrestricted one-site floor and the set of cheapest central bases. A packet takes the largest excess per site and the base sets from its strongest single split. Subtract the across-packet mean at each coordinate. Normalize each packet vector. The Gram matrices of the two channels contribute equally to the stationary geometry $K$.

The signed relation starts from a pair's present eligibility. Assign zero weight to an unreachable pair. Otherwise use $2^{-(F_{11}-F)}$, increased by half for an indispensable strict win and by one quarter times the fraction of jointly dependent winners. In each frame remove the least-squares fit of additive endpoint effects **on admitted edges only**. Fill those signed residuals into a symmetric matrix $W_t$, leaving unquoted entries zero. Normalize the stack by its root mean squared Frobenius norm. Normalize $K$ separately.

The transition estimate uses

$$
X=[W_{-4}, W_{-2}, K/2],\quad Y=[W_{-2}, W_0, K/2].
$$

For $X=U\Sigma V^T$, keep four nonzero singular directions and any tie at the cutoff. The regularized map is $A=YV\operatorname{diag}(s/(s^2+0.04))U^T$. Apply $W\mapsto(AW+WA^T)/2$ twice to extrapolate four steps. The ranking reads local entries of the one- and two-step estimates, innovations, cross-frame products and a projected residual. The contraction $G W G$ for each site Gram matrix $G$ also lifts endpoint similarities to pairs. It sums the observed interaction of two partners weighted by their similarities to the proposed pair's endpoints.

The scalar comparison already knows the exact immediate score and count, both omissions, overlap and cost, projected slack, exterior counts, donor usage, event prices and their changes. Both models standardize features within each eligible menu and give each menu equal weight. A second ridge fit uses only the spectral features left after fitting them from the scalar design. Its target is the scalar model's residual. Neither fit uses outcomes from the new lineages. The controls replace both earlier matrices with the current one, swap the two older frames, remove the stationary anchor and pair contractions, or reassign the two earlier matrices together across endpoints within degree strata. Reassignments keep the fitted model and direct features fixed.

## Replay

The audit is a research pipeline using Python and NumPy. The archived run used NumPy 2.5.5 with one BLAS thread. The [T20 acquisition](../tests/topology_family/t20.sh) supplies the frozen menus and the historical labels. From the repository root, prefix each invocation with `PYTHON=/path/to/python` if NumPy is installed outside the default interpreter.

```sh
data=../ogi-phylo-results
temporal=$data/larch3-A20-B20.Y4qyDlQF/temporal
work=/tmp/t20-modes-replay
tests/topology_family/t20_modes.sh train "$data" "$temporal" "$work"
tests/topology_family/t20_modes.sh forecast "$data" "$temporal" "$work"
cmp "$work/forecast.tsv" publication/A20-B20/t20-modes-forecast.tsv
tests/topology_family/t20_modes.sh grade "$data" "$temporal" "$work"
python3 -B tests/topology_family/t20_modes_follow.py "$temporal" "$work"
```

Choose a fresh work directory. On an acquisition run, pass `forecast.tsv` to the live intervention driver and generate the held labels only after forecasting. The [manifest](A20-B20/t20-modes.sha256) binds both charts, every frozen order, all selected pairs, the projection and pricing code, the protocol, the two candidate banks and the old outcomes. Its `code/` entries refer to `tests/topology_family`, its `temporal/` entries to the temporal archive and its other entries to the modes directory. The grading script verifies these bindings before opening held outcomes.
